/*
 * drivers/io_req.c  -- new io_request handling layer
 *
 * (C) 1997 Thomas Schoebel-Theuer
 */

#include <linux/io_req.h>
#include <linux/dlists.h>
#include <linux/simp.h>
#include <linux/sched.h>
#include <linux/init.h>
#include <linux/string.h>
#include <linux/timer.h>

#define DEBUG

#define MIN_BLIND ((loff_t)-999)
#define MAX_BLIND ((loff_t)(((unsigned long long)-1)>>1))

/* a /proc interface for this should be implemented later */
static long timeout_offset[MAX_IO_TIMOUTS] = {0, 100, 2000, 10000};
static long pause = 200;
static io_prio_t min_prio = prio_foreground;
static grouplist_anchor groupanchor;

/******************************************************************/

#define STDCMP(x,y)         ((x) < (y))
#define STDEQ(x,y)          ((x) == (y))
#define INIT_MIN(x)         (x) = MIN_BLIND
#define INIT_MAX(x)         (x) = MAX_BLIND

DEF_DLIST(grouplist,struct io_group,grouplink,DEL_FAST)
DEF_DLIST(queuelist,struct io_queue,queuelink,DEL_FAST)
DEF_DLIST(priolist,struct io_request,_i.priolink,DEL_SAFE_REMOVE)

extern inline int devhash(kdev_t x)
{
	return ((int)x ^ ((int)x >> 8)) & (MAX_DEV_HASH-1);
}

DEF_HASH(extern inline,dev,struct io_device,_i.ptrs,
	 kdev_t,dev,STDEQ,devhash)

static struct dev_table dev_table;

static inline void req_first_ctor(void * arg)
{
	struct io_request * req = arg;
	memset(req, 0, sizeof(struct io_request));
	priolist_init(&req->_i.priolink);
}

static inline void req_again_ctor(void * arg)
{
	struct io_request * req = arg;
	req->auto_dealloc = 1;
	req->timout = timout_never;
	req->state = iost_unused;
	req->errors = 0;
	req->callback = NULL;
}

DEF_SIMP_HEADER(io_request,struct io_request,sizeof(struct io_request),0,req_first_ctor,req_again_ctor,(structor)NULL,2)

static struct io_request_simp * io_request_simp = NULL;

static inline void source_ctor(void * arg)
{
	struct io_source * src = arg;
	memset(src, 0, sizeof(struct io_source));
	queuelist_init(&src->_i.queueanchor);
}

DEF_SIMP_HEADER(io_source,struct io_source,sizeof(struct io_source),0,(structor)NULL,source_ctor,(structor)NULL,1)

static struct io_source_simp * io_source_simp = NULL;

static inline void queue_ctor(void * arg)
{
	struct io_queue * q = arg;
	memset(q, 0, sizeof(struct io_queue));
	priolist_init(&q->enteranchor);
}

DEF_SIMP_HEADER(io_queue,struct io_queue,sizeof(struct io_queue),0,(structor)NULL,queue_ctor,(structor)NULL,1)

static struct io_queue_simp * io_queue_simp = NULL;

static inline void dev_ctor(void * arg)
{
	struct io_device * dev = arg;
	memset(dev, 0, sizeof(struct io_device));
}

DEF_SIMP_HEADER(io_device,struct io_device,sizeof(struct io_device),0,(structor)NULL,dev_ctor,(structor)NULL,1)

static struct io_device_simp * io_device_simp = NULL;

static void switch_background(void);

__initfunc(void io_init(void))
{
	io_request_simp = io_request_create();
	io_source_simp = io_source_create();
	io_queue_simp = io_queue_create();
	io_device_simp = io_device_create();
	memset(&dev_table, 0, sizeof(dev_table));
	grouplist_init(&groupanchor);
	timer_table[BACKGR_TIMER].fn = switch_background;
}

/******************************************************************/

static inline int hashfn(unsigned long pos)
{
	return (pos >> 10) & (MAX_IO_HASH-1);
}

DEF_FUZZY(extern inline,1,1,req,MAX_IO_HASH,struct io_request,
	  _i.ptrs,loff_t,STDCMP,hashfn,INIT_MIN,INIT_MAX,4)

/*************************************************************************/

int register_io_device(struct io_device * new_dev)
{
	insert_dev_hash(&dev_table, new_dev);
	return 1;
}

struct io_device * lookup_io_device(kdev_t dev)
{
	return find_dev_hash(&dev_table, dev);
}

void unregister_io_device(struct io_device * old_dev)
{
	remove_dev_hash(&dev_table, old_dev);
}

int make_blocks(void * adr, int totalsize, loff_t offset,
		 struct io_device * iodev, struct io_request * result)
{
	struct mem_region * reg = &result->region;
	int blocks = totalsize / iodev->hd->default_blocksize;
	struct io_target * target;

#ifdef DEBUG
	if(offset + totalsize > iodev->hd->max_size) {
		printk("make_blocks: offset %ld + size %d is exceeding length of partition %ld\n", (long)offset, totalsize, (long)iodev->hd->max_size);
		return 0;
	}
	if(offset % iodev->hd->default_blocksize != 0)
		return 0;
#endif	
	result->req_offset = offset;
	reg->adr = adr;
	reg->len = blocks * iodev->hd->default_blocksize;
	target = iodev->target;
	if(reg->len > target->max_blocksize)
		reg->len = target->max_blocksize;
	if(target->transferable) {
		reg->len = target->transferable(reg);
	}
	return reg->len;
}

/*************************************************************************/

inline void req_put(struct io_request * elem)
{
	if(elem->auto_dealloc) {
		__io_request_free_irq(elem);
	}
}

/*************************************************************************/

static inline
int adjacent(struct io_request * req1, struct io_request * req2)
{
	return req1->req_offset + req1->region.len == req2->req_offset &&
		req1->operation == req2->operation;
}

static /*inline*/
void add_sortlist(struct io_target * targ, struct io_request * elem)
{
	struct io_anchors * base;
	io_prio_t prio;

#ifdef DEBUG
	if(elem->prio > MAX_IO_PRIO-1) {
		printk("add_sortlist: bad prio %d\n", elem->prio);
	}
	if(!elem->iodev)
		printk("add: iodev is NULL\n");
	if(!elem->iodev->target)
		printk("add: target is NULL\n");
#endif
	prio = elem->prio;
	if(prio > targ->_i.maxprio)
		targ->_i.maxprio = prio;
	if(prio > prio_background)
		elem->timout = timout_never;

	elem->state = iost_entered;
	base = &targ->_i.anchor[prio];
	priolist_insert(&base->prioanchor[elem->timout], elem);
	insert_req_hash(&base->hashtable, elem);
}

static /*inline*/
void remove_completely(struct io_request * elem)
{
	struct io_target * targ;
	struct io_anchors * base;
#ifdef DEBUG
	if(elem->prio > MAX_IO_PRIO-1) {
		printk("remove_completely: bad prio %d\n", elem->prio);
	}
	if(!elem->iodev)
		printk("iodev is NULL\n");
	if(!elem->iodev->target)
		printk("target is NULL\n");
	if(elem->state != iost_entered) {
		printk("remove_completely() with bad state %d\n", elem->state);
	}
#endif
	elem->state = iost_delivered;
	priolist_remove(&elem->_i.priolink);
	targ = elem->iodev->target;
	base = &targ->_i.anchor[elem->prio];
	remove_req_hash(&base->hashtable, elem);
}

/*************************************************************************/


struct io_source * new_io_source(struct io_device * connected)
{
	struct io_source * source;
	source = __io_source_alloc(io_source_simp);
	source->device = connected;
	source->target = connected->target;
	return source;
}

void sequence_point(struct io_source * source)
{
	struct io_queue * queue = __io_queue_alloc(io_queue_simp);
	queuelist_append(&source->_i.queueanchor, queue);
}

static void unsequence_point(struct io_source * s)
{
	struct io_queue * q;
	struct io_target * target;
	if(queuelist_empty(&s->_i.queueanchor))
		return;
	q = queuelist_base(s->_i.queueanchor.next);
	queuelist_remove(&q->queuelink);
	target = s->target;
	while(!priolist_empty(&q->enteranchor)) {
		struct io_request * elem = priolist_base(q->enteranchor.next);
#ifdef DEBUG
		if(elem->state != iost_submitted) {
			printk("unsequence_point: bad state\n");
		}
#endif
		priolist_remove(&elem->_i.priolink);
		add_sortlist(target, elem);
	}
	__io_queue_free(q);
}

static void wait_done(struct io_target * target)
{
	int prio;
 again:
	for(prio = 0; prio < MAX_IO_PRIO; prio++) {
		int timout;
		struct io_anchors * base = &target->_i.anchor[prio];
		for(timout = 0; timout < MAX_IO_TIMOUTS; timout++) {
			priolist_anchor * anchor = &base->prioanchor[timout];
			if(!priolist_empty(anchor)) {
				struct io_request * req;
				req = priolist_base(anchor->prev);
				wait_completion(&req, 1);
				goto again;
			}
		}
	}
}

void free_io_source(struct io_source * source)
{
	struct io_target * targ = source->target;
	int flags;

	save_flags(flags);
	cli();
	spin_lock(targ->_i.lock);
	wait_done(targ);
	while(!queuelist_empty(&source->_i.queueanchor)) {
		unsequence_point(source);
		wait_done(targ);
	}
	spin_unlock(targ->_i.lock);
	restore_flags(flags);
	__io_source_free(source);
}

/*************************************************************************/

static inline void trigger(struct io_group * group)
{
	if(group->request_fn)
		group->request_fn();
	else if(group->io_req_fn)
		group->io_req_fn(group);
}

/* Note: for the first implementation, I have choosen to do background
 * IO only on a global basis, not per-io_group. I'm not sure whether
 * using independent timers for each io_group is a good idea,
 * because there _may_ be a performance influence from IO on one group
 * to another, such as different IDE interfaces which could theoretically
 * run in parallel, but may consume the CPU during data transfer. */
static inline void start_timer(void)
{
	timer_table[BACKGR_TIMER].expires = jiffies + pause;
	timer_active |= 1 << BACKGR_TIMER;
}

static inline void stop_timer(int new)
{
	timer_active &= ~(1 << BACKGR_TIMER);
	if(new) {
		min_prio = prio_foreground;
	}
}

static void switch_background(void)
{
	grouplist_link * first;
	grouplist_link * next;

	min_prio = prio_background;
	first = next = &groupanchor;
	while((next = next->next) != first) {
		struct io_group * group = grouplist_base(next);
		trigger(group);
	}
}

static void test_timeouts(struct io_anchors * base)
{
	int j;
	long now = jiffies;
	for(j = 1; j < MAX_IO_TIMOUTS; j++) {
		struct io_request * candidate;
		priolist_anchor * anchor;

		anchor = &base->prioanchor[j];
	again:
		if(priolist_empty(anchor))
			continue;
		candidate = priolist_base(anchor->next);
		if(candidate->time_entered + timeout_offset[j] <= now)
			continue;
		remove_completely(candidate);
		candidate->prio++;
		add_sortlist(candidate->iodev->target, candidate);
		goto again;
	}
}

/*************************************************************************/

void add_requests(struct io_source * source, struct io_request * list[], int nr) {
	int i;
	int flags;
	long time_entered = jiffies;
	struct io_device * iodev = source->device;
	struct io_target * targ;

#ifdef DEBUG
	if(!source->target) printk("add_requests() targ==NULL\n");
	if(!iodev) printk("add_requests() iodev==NULL\n");
#endif
	for(i = 0; i < nr; i++) {
		struct io_request * elem = list[i];
#ifdef DEBUG
		if(elem->prio > MAX_IO_PRIO-1) {
			printk("add_request: attempt to supply wrong prio %d\n", elem->prio);
			elem->prio = MAX_IO_PRIO-1;
		}
		if(elem->state != iost_unused)
			printk("trying to add request with state %d\n", elem->state);
#endif
		elem->time_entered = time_entered;
		elem->source = source;
		elem->iodev = iodev;
		if(iodev->hd)
			elem->req_offset += iodev->hd->start_offset;
	}
	targ = source->target;
	save_flags(flags);
	cli();
	stop_timer(1);
	spin_lock(targ->_i.lock);
	test_timeouts(&targ->_i.anchor[prio_background]);
	iodev->_i.nr_submitted += nr;
	for(i = 0; i < nr; i++) {
		add_sortlist(targ, list[i]);
	}
	spin_unlock(targ->_i.lock);
	restore_flags(flags);
	trigger(targ->group);
}

void raise_prio(struct io_request * list[], int nr, io_prio_t new_min_prio)
{
	int i;
	int flags = 0;
	struct io_target * oldtarget = NULL;

	for(i = 0; i < nr; i++) {
		struct io_request * elem = list[i];
		io_prio_t oldprio = elem->prio;
		if(oldprio >= new_min_prio)
			continue;
		if(elem->state == iost_entered) { 
			struct io_target * target = elem->iodev->target;
			if(target != oldtarget) {
				if(oldtarget) {
					spin_unlock(oldtarget->_i.lock);
					trigger(oldtarget->group);
					restore_flags(flags);
				}
				oldtarget = target;
				save_flags(flags);
				cli();
				spin_lock(target->_i.lock);
				if(new_min_prio > target->_i.maxprio)
					target->_i.maxprio = new_min_prio;
			}
			remove_completely(elem);
			elem->prio = new_min_prio;
			add_sortlist(target, elem);
		} else
			elem->prio = new_min_prio;

	}
	if(oldtarget) {
		spin_unlock(oldtarget->_i.lock);
		trigger(oldtarget->group);
		restore_flags(flags);
	}
}

void retract_requests(struct io_request * list[], int nr)
{
	int i;
	int flags;
	save_flags(flags);
	cli();
	for(i = 0; i < nr; i++) {
		struct io_request * elem = list[i];
		if(elem->state >= iost_delivered)
			continue;
		remove_completely(elem);
		elem->state = iost_done;
	}
	restore_flags(flags);
	wait_completion(list, nr);
}

/* Warning! A race condition may occur if the submitted pointers are
   deallocated in the meantime (by interrupt or during sleep).
   You can ensure correctness by calling this with interrupts disabled
   and with nr==1, then it will be safe. */
void wait_completion(struct io_request * list[], int nr)
{
	int i;
	int flags;
	save_flags(flags);
	cli();
	for(i = nr-1; i >= 0; i--) {
		struct io_request * elem = list[i];
		if(elem->state == iost_done)
			continue;
		if(elem->prio == prio_background) {
			remove_completely(elem);
			elem->prio++;
			add_sortlist(elem->iodev->target, elem);
		}
		sti();
		sleep_on(&elem->_i.delay);
		cli();
	}
	restore_flags(flags);
}

void retract_requests_all(struct io_device * dev)
{
	struct io_target * targ = dev->target;
	int prio;
	int flags;
	save_flags(flags);
	cli();
	for(prio = 0; prio < MAX_IO_PRIO; prio++) {
		int j;
		struct io_anchors * anchor;
		anchor = &targ->_i.anchor[prio];
		for(j = 0; j < MAX_IO_TIMOUTS; j++) {
			struct priolist_link * first;
			struct priolist_link * ptr;
			struct priolist_link * next;
			first = &anchor->prioanchor[j];
			next = first->next;
			while((ptr = next) != first) {
				struct io_request * elem = priolist_base(ptr);
				next = ptr->next;
				if(elem->iodev != dev)
					continue;
				remove_completely(elem);
				elem->state = iost_done;
				req_put(elem);
			}
		}
	}
	restore_flags(flags);
}

void wait_completion_all(struct io_device * dev)
{
	struct io_target * targ = dev->target;
	int prio;
	int flags;
	save_flags(flags);
	cli();
	for(prio = 0; prio < MAX_IO_PRIO; prio++) {
		int j;
		struct io_anchors * anchor;
		anchor = &targ->_i.anchor[prio];
		for(j = 0; j < MAX_IO_TIMOUTS; j++) {
			struct priolist_link * first;
			struct priolist_link * next;
			first = &anchor->prioanchor[j];
			while((next = first->next) != first) {
				struct io_request * req = priolist_base(next);
				wait_completion(&req, 1);
			}
		}
	}
	restore_flags(flags);
}

/*************************************************************************/

static struct io_request * strategy(struct io_constraint * max,
				    struct io_anchors * base)
{
	struct io_request * req;

	if(max->strategy == query_sawtooth) {
		req = find_req_fuzzy(&base->hashtable, max->position_hint, 1);
		if(!req)
			req = find_req_fuzzy(&base->hashtable, 0, 1);
	} else if (max->strategy == query_shortest_distance) {
		struct io_request * next;
		loff_t query_pos = max->position_hint;
		req = find_req_fuzzy(&base->hashtable, query_pos, 0);
		if(!req) {
			req = find_req_fuzzy(&base->hashtable, query_pos, 1);
			if(!req)
				return NULL;
		}
		next = __req_base(req_sort_base(req->_i.ptrs.sortlink.next));
		if(next->req_offset != MAX_BLIND) {
			loff_t diff1 = next->req_offset - query_pos;
			loff_t diff2 = query_pos - req->req_offset;
			if(diff1 <= diff2)
				req = next;
		}
	} else {
		if(priolist_empty(&base->prioanchor[timout_never]))
			return NULL;
		req = priolist_base(base->prioanchor[timout_never].prev);
		return req;
	}
#if 0
	if(max->starv_jiffies &&
	   ++max->_i.starv_counter > max->starv_retry) {
		struct io_request * hungry;
		max->_i.starv_counter = 0;
		hungry = priolist_base(base->prioanchor[timout_never].prev);
		if(req->time_entered - hungry->time_entered > max->starv_jiffies) {
			req = hungry;
		}
	}
#endif
	if(!req)
		return NULL;
	max->position_hint = req->req_offset;
	return req;
}

static
struct io_request * retrieve(struct io_constraint * max,
			     struct io_anchors * base, int prio)
{
	struct io_request * result;
	struct io_request * req;

	req = result = strategy(max, base);
	if(!result)
		return NULL;

	result->cluster_len = 0;
	for(;;) {
		int len, maxlen;
		struct io_request * next;
		
		maxlen = max->max_clusterlen;
		len = req->region.len;
		if(len > maxlen) {
			len = maxlen;
		}
		result->cluster_len += len;
		max->max_clusterlen -= len;
		max->max_chainlen--;

		next = __req_base(req_sort_base(req->_i.ptrs.sortlink.next));
		remove_completely(req);

		if(max->max_clusterlen <= 0 || max->max_chainlen <= 0)
			break;

		if(!adjacent(req, next)) {
#if 1
			/* try to make as long clusters as possible, even
			 * with requests having lower priority */
			int i;
			for(i = 0; i < prio; i++) {
				next = find_req_fuzzy(&(base-prio+i)->hashtable,
						      req->req_offset, 1);
				if(next && adjacent(req, next))
					goto found;
			}
#endif
			break;
		}
	found:
		if(max->can_merge && !max->can_merge(req, next))
			break;
		
		req->cluster_next = next;
		req = next;
	}
	req->cluster_next = NULL;
	return result;
}

static inline
struct io_request * simple_query(struct io_query * query)
{
	struct io_target * targ = query->targets[0];
	int prio;

	for(prio = targ->_i.maxprio; prio >= (int)min_prio; prio--) {
		struct io_anchors * base = &targ->_i.anchor[prio];
		if(!priolist_empty(&base->prioanchor[timout_never])) {
			struct io_constraint tmp;
			struct io_constraint * orig;
			struct io_request * res;
			orig = &query->constr[prio][0];
			memcpy(&tmp, orig, sizeof(struct io_constraint));
			spin_lock(targ->_i.lock);
			res = retrieve(&tmp, base, prio);
			spin_unlock(targ->_i.lock);
			return res;
		}
	}
	start_timer();
	return NULL;
}

static inline
int next_target(struct io_query * query)
{
	if(++query->_i.lasttarget >= query->nr_targets)
		query->_i.lasttarget = 0;
	return query->_i.lasttarget;
}

/* This is assumed to be called with interrupts disabled */
struct io_request * query_requests(struct io_query * query)
{
	int targno;
	int prio;

	stop_timer(0);
	if(query->nr_targets == 1) { /* streamlined default case */
		return simple_query(query);
	}
	targno = next_target(query);
	for(prio = MAX_IO_PRIO-1; prio >= (int)min_prio; prio--) {
		int firsttry = targno;
		do {
			struct io_target * targ = query->targets[targno];
			struct io_anchors * base = &targ->_i.anchor[prio];
			if(!priolist_empty(&base->prioanchor[timout_never])) {
				struct io_constraint tmp;
				struct io_constraint * orig;
				struct io_request * res;
				orig = &query->constr[prio][targno];
				memcpy(&tmp, orig,
				       sizeof(struct io_constraint));
				spin_lock(targ->_i.lock);
				res = retrieve(&tmp, base, prio);
				spin_unlock(targ->_i.lock);
				return res;
			}

			targno = next_target(query);
		} while(targno != firsttry);
	}
	start_timer();
	return NULL;
}

void end_requests(struct io_request * first, int done)
{
	struct io_request * next;
	for(; first; first = next) {
		next = first->cluster_next;
#ifdef DEBUG
		if(first->state != iost_delivered) {
			printk("io_req: end_requests() with bad state %d\n", first->state);
		}
#endif
		if(done)
			first->region.len = 0;
		else if(first->region.len > 0 && first->errors < 10) {
			/* request is not or only partially completed */
			int flags;
			save_flags(flags); 
			cli();
			add_sortlist(first->iodev->target, first);
			restore_flags(flags); 
			continue;
		}
		
		/* signal completion... */
		first->state = iost_done;
		if(first->callback)
			first->callback(first->data);
		wake_up(&first->_i.delay);
		if(!--first->iodev->_i.nr_submitted)
			wake_up(&first->iodev->_i.delay);
		req_put(first);
	}
}

struct io_request * head_done(struct io_request * first, int len)
{
	struct io_request * next;
#ifdef DEBUG
	if(first->state != iost_delivered)
		printk("head_done: bad state %d\n", first->state);
#endif
	if(!io_done(first, len))
		return first;

	next = first->cluster_next;
	first->cluster_next = NULL;
	if(next) {
		next->cluster_len = first->cluster_len;
	}
	end_requests(first, 0);
	return next;
}

/*************************************************************************/

void io_group_init(struct io_group * ini)
{
	memset(ini, 0, sizeof(struct io_group));
	targlist_init(&ini->targanchor);
	grouplist_insert(&groupanchor, ini);
}

void io_target_init(struct io_target * ini, struct io_group * grp)
{
	int i;
	memset(ini, 0, sizeof(struct io_target));
	ini->group = grp;
	targlist_append(&grp->targanchor, ini);
	devlist_init(&ini->devanchor);
	sema_init(&ini->busy_mutex, 1);
	spin_lock_init(&ini->_i.lock);
	for(i = 0; i< MAX_IO_PRIO; i++) {
		int j;
		struct io_anchors * base = &ini->_i.anchor[i];
		init_req_hash(&base->hashtable);
		for(j = 0; j < MAX_IO_TIMOUTS; j++) {
			priolist_init(&base->prioanchor[j]);
		}
	}
}

/*************************************************************************/

struct io_request * req_alloc(void)
{
	struct io_request * res = __io_request_alloc_irq(io_request_simp);
	return res;
}

struct io_device * get_io_device(kdev_t dev, struct io_target * target, int max_access)
{
	struct io_device * res;
	down(&target->busy_mutex);
	res = lookup_io_device(dev);
	if(res) {
		if(res->target != target) {
			up(&target->busy_mutex);
			printk("get_io_device: trying to reconnect a device to a different target\n");
			return NULL;
		}
		if(res->access_count >= max_access) {
			up(&target->busy_mutex);
			return NULL;
		}
		res->access_count++;
	} else {
		res = __io_device_alloc(io_device_simp);
		if(!res) {
			printk("get_io_device() failed to allocate\n");
			return NULL;
		}
		res->access_count = 1;
		res->dev = dev;
		res->target = target;
		res->minor_nr = MINOR(dev);
		devlist_insert(&target->devanchor, res);
		register_io_device(res);
	}
	target->access_count++;
	up(&target->busy_mutex);
	return res;
}

void put_io_device(struct io_device * dev)
{
	struct io_target * target = dev->target;
	down(&target->busy_mutex);
	if(!dev->access_count) {
		printk("put_io_device badly paired\n");
	} else if(!--dev->access_count) {
		while(dev->_i.nr_submitted) {
			sleep_on(&dev->_i.delay);
		}
		unregister_io_device(dev);
		devlist_remove(&dev->devlink);
		__io_device_free(dev);
	}
	up(&target->busy_mutex);
}

/*************************************************************************/

