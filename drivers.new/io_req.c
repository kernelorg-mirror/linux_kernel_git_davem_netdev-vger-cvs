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
#include <asm/hardirq.h>

#define DEBUG

static struct simp * io_req_simp = NULL;
static struct simp * io_source_simp = NULL;
static struct simp * io_queue_simp = NULL;
static struct simp * io_device_simp = NULL;

/******************************************************************/

DEF_DLIST(enterlist,struct io_request,_i.enterlink,DEL_FAST)
DEF_DLIST(queuelist,struct io_queue,queuelink,DEL_FAST)
DEF_DLIST(priolist,struct io_request,_i.priolink,DEL_FAST)

static /*inline*/ int hashfn(unsigned long pos)
{
	return (pos >> 2) & (MAX_IO_HASH-1);
}

#define STDCMP(x,y) ((x) > (y))
#define STDEQ(x,y) ((x) == (y))

DEF_HASH_FUZZY(extern /*inline*/, 1, req, MAX_IO_HASH, struct io_request, _i.ptrs,
	       loff_t, offset, STDCMP, STDEQ, hashfn)

/*************************************************************************/

extern inline int devhash(kdev_t x)
{
	return ((int)x ^ ((int)x >> 8)) & (MAX_DEV_HASH-1);
}

DEF_HASH(extern inline,dev,struct io_device,_i.ptrs,
	 kdev_t,dev,STDEQ,devhash)

static struct dev_table dev_table;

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

long make_blocks(void * adr, long totalsize, loff_t offset,
		 struct io_device * iodev, struct io_request * result)
{
	struct mem_region * reg = &result->region;
	long blocks = totalsize / iodev->hd->default_blocksize;
	struct io_target * target;

#ifdef DEBUG
	if(offset + totalsize > iodev->hd->max_size) {
		printk("make_blocks: offset %ld + size %ld is exceeding length of partition %ld\n", (long)offset, totalsize, (long)iodev->hd->max_size);
		return 0;
	}
#endif	
	result->offset = offset;
	if(offset % iodev->hd->default_blocksize != 0)
		return 0;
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

static /*inline*/
void add_to_hash(struct io_target * targ, struct io_request * elem)
{
	struct io_hash_table * base = &targ->_i.priotable[elem->prio];
	insert_req_hash(&base->table, elem);
#if 0
	if((base->table.nr_entries % 20) == 0)
		printk("[%d]", base->table.nr_entries);
#endif
	priolist_insert(&targ->_i.prioanchor[elem->prio], elem);
	elem->state = iost_entered;
	if(elem->prio > targ->_i.maxprio)
		targ->_i.maxprio = elem->prio;
}

static
void add_request(struct io_source * source, struct io_target * targ, struct io_request * elem)
{
	struct io_queue * q;
	q = queuelist_base(source->_i.queueanchor.next);
#ifdef DEBUG
	if(elem->prio > MAX_IO_PRIO-1 || elem->prio < 0) {
		printk("add_request: attempt to supply wrong prio %d\n", elem->prio);
		elem->prio = MAX_IO_PRIO-1;
	}
#endif
	elem->_i.father = q;
	enterlist_append(&q->enteranchor, elem);
	if(q->queuelink.next == &source->_i.queueanchor)
		add_to_hash(targ, elem);
	else
		elem->state = iost_submitted;
}

static void unsequence_point(struct io_queue * q);

static /*inline*/
void remove_completely(struct io_request * elem)
{
	if(elem->state == iost_entered) {
		struct io_hash_table * base;
#ifdef DEBUG
		if(elem->prio > MAX_IO_PRIO-1 || elem->prio < 0) {
			printk("remove_completely: bad prio %d\n", elem->prio);
			panic("no repair possible");
		}
		if(!elem->iodev)
			printk("iodev is NULL\n");
		if(!elem->iodev->target)
			printk("target is NULL\n");
#endif
		base = &elem->iodev->target->_i.priotable[elem->prio];
		remove_req_hash(&base->table, elem);
		priolist_remove(&elem->_i.priolink);
	}
	if(elem->state == iost_entered || elem->state == iost_submitted) {
		enterlist_remove(&elem->_i.enterlink);
		if(enterlist_empty(&elem->_i.father->enteranchor)) {
			unsequence_point(elem->_i.father);
		}
	} else {
#ifdef DEBUG
		printk("remove_completely() with bad state %d\n", elem->state);
#endif
	}
	elem->state = iost_delivered;
}

/*************************************************************************/


struct io_source * new_io_source(struct io_device * connected)
{
	struct io_source * source;
	source = __simp_alloc(io_source_simp);
	source->device = connected;
	source->target = connected->target;
	sequence_point(source);
	return source;
}

void sequence_point(struct io_source * source)
{
	struct io_queue * queue = __simp_alloc(io_queue_simp);
	queue->father = source;
	queuelist_append(&source->_i.queueanchor, queue);
}

static void unsequence_point(struct io_queue * q)
{
	struct io_queue * next = queuelist_base(q->queuelink.next);
	if(q != queuelist_base(&q->father->_i.queueanchor)
	   && !enterlist_empty(&q->enteranchor)) {
		struct io_source * source = q->father;
		struct io_target * target = source->target;
		struct enterlist_link * ptr;
		queuelist_remove(&q->queuelink);
		simp_free(q);
		ptr = next->enteranchor.next;
		while(ptr != &next->enteranchor) {
			struct io_request * elem = enterlist_base(ptr);
#ifdef DEBUG
			if(elem->state != iost_submitted) {
				printk("io_req: bad state\n");
			}
#endif
			add_to_hash(target, elem);

			ptr = ptr->next;
		}
	}
}

void free_io_source(struct io_source * source)
{
	struct io_target * targ = source->target;
	struct io_queue * left;
	int count = 0;
	int flags;

	save_flags(flags);
	cli();
	spin_lock(targ->_i.lock);
	(void)targ; /* inhibit compiler warning if macro is defined empty.
		     * better would be to define the macro as voiding the
		     * argument */
	for(;;) {
		left = queuelist_base(source->_i.queueanchor.next);
		if(left->queuelink.next == &source->_i.queueanchor)
			break;
		if(++count == 100) {
			printk("io_req: free_io_source() with busy sequence points\n");
		}
		unsequence_point(left);
		spin_unlock(targ->_i.lock);
		restore_flags(flags);
		schedule(); /* or what else can I do??? */
		cli();
		spin_lock(targ->_i.lock);
	}
	count = 0;
	while(!enterlist_empty(&left->enteranchor)) {
		struct io_request * elem;
		elem = enterlist_base(left->enteranchor.next);
		if(!count++) {
			printk("io_req: free_io_source with busy requests\n");
		}
		spin_unlock(targ->_i.lock);
		restore_flags(flags);
		wait_completion(&elem, 1);
		cli();
		spin_lock(targ->_i.lock);
	}
	spin_unlock(targ->_i.lock);
	restore_flags(flags);
	simp_free(left);
	simp_free(source);
}

/*************************************************************************/

static /*inline*/ void trigger(struct io_group * group)
{
	if(group->request_fn)
		group->request_fn();
	else if(group->io_req_fn)
		group->io_req_fn(group);
}

void add_requests(struct io_source * source, struct io_request * list[], int nr) {
	int i;
	int flags;
	struct io_device * iodev = source->device;
	struct io_target * targ = source->target;

#ifdef DEBUG
	if(!targ) printk("add_requests() targ==NULL\n");
	if(!iodev) printk("add_requests() iodev==NULL\n");
	if(!iodev->hd) printk("add_requests() iodev->hd==NULL\n");
#endif
	save_flags(flags);
	cli();
	spin_lock(targ->_i.lock);
	for(i = 0; i< nr; i++) {
		struct io_request * elem = list[i];
		if(elem->state != iost_unused)
			printk("trying to add request with state %d\n", elem->state);
		elem->source = source;
		elem->iodev = iodev;
		if(iodev->hd)
			elem->offset += iodev->hd->start_offset;
		add_request(source, targ, elem);
	}
	spin_unlock(targ->_i.lock);
	trigger(targ->group);
	restore_flags(flags);
}

void raise_prio(struct io_request * list[], int nr, io_prio_t new_min_prio)
{
	int i;
	int flags = 0;
	struct io_target * oldtarget = NULL;
	for(i = 0; i< nr; i++) {
		struct io_request * elem = list[i];
		io_prio_t oldprio = elem->prio;
		if(oldprio >= new_min_prio)
			continue;
		if(elem->state == iost_entered || 
		   elem->state == iost_submitted) {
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
			add_to_hash(target, elem);
		}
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
	int flags = 0;
	struct io_target * oldtarget = NULL;
	for(i = 0; i < nr; i++) {
		struct io_request * elem = list[i];
		if(elem->state == iost_submitted || elem->state == iost_entered) {
			struct io_target * target = elem->iodev->target;
			if(target != oldtarget) {
				if(oldtarget) {
					spin_unlock(oldtarget->_i.lock);
					restore_flags(flags);
				}
				oldtarget = target;
				save_flags(flags);
				cli();
				spin_lock(target->_i.lock);
			}
			enterlist_remove(&elem->_i.enterlink);
		}
		if(elem->state == iost_entered) {
			remove_completely(elem);
		}
		elem->state = iost_done;
	}
	if(oldtarget) {
		spin_unlock(oldtarget->_i.lock);
		restore_flags(flags);
	}
	wait_completion(list, nr);
}

void wait_completion(struct io_request * list[], int nr)
{
	int i;
	for(i = nr-1; i >= 0; i--) {
		struct io_request * elem = list[i];
		if(elem->state == iost_done)
			continue;
		sleep_on(&elem->_i.delay);
	}
}

/*************************************************************************/

/* change this to allow short gaps in "adjacent" blocks */
static /*inline*/
int adjacent(struct io_request * req1, struct io_request * req2)
{
	return req1->offset + req1->region.len == req2->offset;
}

static /*inline*/
struct io_request * strategy(struct io_query * query, int dev,
				    io_prio_t prio, struct io_target * target)
{
	struct io_request * req;
	struct io_hash_table * base = NULL;

	switch(query->strategy) {
	case query_as_entered:
		return priolist_base(target->_i.prioanchor[prio].prev);

	case query_sawtooth:
	default:
		base = &target->_i.priotable[prio];
		if(base->last && base->last->_i.ptrs.next_sorted)
			req = base->last->_i.ptrs.next_sorted;
		else 
			req = find_req_hash_fuzzy(&base->table, query->position_hint[dev]);
		if(!req) {
				/* start over sawtooth... */
			req = base->table.sorted_list;
		}
	}

	if(!req)
		return NULL;

	while(req->_i.ptrs.prev_sorted &&
	      adjacent(req->_i.ptrs.prev_sorted, req))
		req = req->_i.ptrs.prev_sorted;

	if(base)
		base->last = req->_i.ptrs.prev_sorted;
	return req;

}

struct query_state {
	struct io_request * res;
	struct io_request * ptr;
	struct io_constraint status;
	int done;
};

static void retrieve(struct io_query * query, int dev, io_prio_t prio,
		     struct io_target * target,
		     struct query_state * qstate)
{
	struct io_request * req;
	int max_cluster_chainlen;

	if(--qstate->status.max_clusters_total < 0) {
		qstate->done = 1;
		return;
	}
	if(--qstate->status.max_clusters[dev] < 0)
		return;

	req = strategy(query, dev, prio, target);
	if(!req)
		return;

	if(!qstate->res)
		qstate->res = req;
	else
		qstate->ptr->backend_next_cluster = req;
	qstate->ptr = req;
	req->backend_cluster_next = NULL;
	req->backend_next_cluster = NULL;

	max_cluster_chainlen = qstate->status.max_cluster_chainlen[dev];
	/* Generate clusters ... */
	for(;;) {
		long len, maxlen;
		struct io_request * next;

		maxlen = qstate->status.max_len[dev];
		if(!maxlen || maxlen > qstate->status.max_len_total)
			maxlen = qstate->status.max_len_total;
		len = req->region.len;
		if(len > maxlen) {
			len = maxlen;
		}
		req->req_len = len;
		qstate->status.max_len_total -= len;
		qstate->status.max_len[dev] -= len;

		if(qstate->status.max_len_total <= 0) {
			qstate->done = 1;
			break;
		}
		if(qstate->status.max_len[dev] <= 0)
			break;

		if(--max_cluster_chainlen < 0)
			break;

		if(len <= 0)
			break;

		next = req->_i.ptrs.next_sorted;
		if(!next || !adjacent(req, next))
			break;
		if(query->can_merge &&
		   !query->can_merge(&req->region, &next->region))
			break;
		
		req->backend_cluster_next = next;
		next->backend_cluster_next = NULL;
		next->backend_next_cluster = NULL;
		remove_completely(req);
		req = next;
	}
	query->position_hint[dev] = req->offset + req->region.len;
	remove_completely(req);
}

static /*inline*/
struct io_request * simple_query(struct io_query * query,
				 struct query_state * qstate)
{
	struct io_target * targ = query->targets[0];
	int prio;
	qstate->status.max_len[0] = 0;
	qstate->status.max_len_total = query->max.max_len_total;
	qstate->status.max_clusters[0] = query->max.max_clusters[0];
	qstate->status.max_clusters_total = query->max.max_clusters_total;
	qstate->status.max_cluster_chainlen[0] = query->max.max_cluster_chainlen[0];
	for(prio = targ->_i.maxprio; prio >= (int)query->min_prio; prio--) {
		if(!priolist_empty(&targ->_i.prioanchor[prio])) {
			spin_lock(targ->_i.lock);
			retrieve(query, 0, prio, targ, qstate);
			spin_unlock(targ->_i.lock);
			if(qstate->done)
				return qstate->res;
		}
	}
	return qstate->res;
}

static /*inline*/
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
	struct query_state qstate;

	qstate.ptr = qstate.res = NULL;
	qstate.done = 0;
	if(query->nr_targets == 1) { /* streamlined default case */
		return simple_query(query, &qstate);
	}
	memcpy(&qstate.status, &query->max, sizeof(qstate.status));
	targno = next_target(query);
	for(prio = MAX_IO_PRIO-1; prio >= (int)query->min_prio; prio--) {
		int firsttry = targno;
		do {
			struct io_target * targ = query->targets[targno];
			if(!priolist_empty(&targ->_i.prioanchor[prio])) {
				spin_lock(targ->_i.lock);
				retrieve(query, targno, prio, targ, &qstate);
				spin_unlock(targ->_i.lock);
				if(qstate.done)
					return qstate.res;
			}

			targno = next_target(query);
		} while(targno != firsttry);
	}
	return qstate.res;
}

static /*inline*/
void end_request(struct io_request * elem)
{
	if(elem->state == iost_done)
		return;
	if(elem->state != iost_delivered) {
		printk("io_req: end_requests() with bad state %d\n", elem->state);
	}
	if(elem->region.len > 0 && elem->status.errors < 10) {
		/* request is only partially completed */
		int flags;
                save_flags(flags); 
		cli();
		add_request(elem->source /*??*/, elem->iodev->target, elem);
		/* race against sequence_point() not yet removed */
                restore_flags(flags); 
		return;
	}
	
	/* signal completion... */
	elem->state = iost_done;
#if 1
	if(elem->status.callback)
		elem->status.callback(elem->status.data);
#else
	run_task_queue(&elem->status.todo_at_completion);
#endif
	wake_up(&elem->_i.delay);
	req_put(elem);
}


void end_requests(struct io_request * list[], int nr)
{
	int i;
	for(i = 0; i < nr; i++) {
		struct io_request * elem = list[i];
		end_request(elem);
	}
}

void end_requests_all(struct io_request * first)
{
	struct io_request * next_cluster = first->backend_next_cluster;
	for(;;) {
		struct io_request * cluster_next = first->backend_cluster_next;
		first->region.len = 0;
		end_request(first);
		if(cluster_next) {
			first = cluster_next;
			continue;
		}
		if(!next_cluster)
			break;
		first = next_cluster;
		next_cluster = first->backend_next_cluster;
	}
}

/*************************************************************************/

void io_group_init(struct io_group * ini)
{
	memset(ini, 0, sizeof(struct io_group));
	targlist_init(&ini->targanchor);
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
		priolist_init(&ini->_i.prioanchor[i]);
	}
}

/*************************************************************************/

struct io_request * req_alloc(void)
{
	struct io_request * res;
	int count = 0;
	for(;;) {
		res = __simp_alloc_irq(io_req_simp);
		if(res)
			break;
		/* Whee, if no memory for IO is available, we have a
		 * big problem now... */
		if(in_interrupt()) {
			int flags;
			int i;
			save_flags(flags);
			for(i = -100000; i < count; i++) {
				sti();
			}
			restore_flags(flags);
		} else {
			schedule();
		}
		if(++count == 1000)
			printk("req_alloc: dangerous memory shortage in io_request allocation\n");
	}
	return res;
}

void req_put(struct io_request * elem)
{
	if(elem->_i.auto_dealloc && 
	   !atomic_dec_and_test(&elem->front_count)) {
		__simp_free_irq(elem);
	}
}

void dev_ctor(void * arg)
{
	struct io_device * dev = arg;
	memset(dev, 0, sizeof(struct io_device));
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
		res = simp_alloc(io_device_simp);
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
		unregister_io_device(dev);
		devlist_remove(&dev->devlink);
		simp_free(dev);
	}
	up(&target->busy_mutex);
}

/*************************************************************************/

static void req_first_ctor(void * arg)
{
	struct io_request * req = arg;
	memset(req, 0, sizeof(struct io_request));
	atomic_set(&req->front_count, 1);
	req->_i.auto_dealloc = 1;
}

static void req_again_ctor(void * arg)
{
	struct io_request * req = arg;
	atomic_set(&req->front_count, 1);
	req->state = iost_unused;
	req->status.errors = 0;
#if 1
	req->status.callback = NULL;
#endif
}

static void source_ctor(void * arg)
{
	struct io_source * src = arg;
	memset(src, 0, sizeof(struct io_source));
	queuelist_init(&src->_i.queueanchor);
}

static void queue_ctor(void * arg)
{
	struct io_queue * q = arg;
	memset(q, 0, sizeof(struct io_queue));
	enterlist_init(&q->enteranchor);
}

__initfunc(void io_init(void))
{
	io_req_simp = simp_create("io_req", sizeof(struct io_request),
				  req_first_ctor, req_again_ctor, NULL);
	io_source_simp = simp_create("io_source", sizeof(struct io_source),
				     source_ctor, source_ctor, NULL);
	io_queue_simp = simp_create("io_queue", sizeof(struct io_queue),
				     queue_ctor, queue_ctor, NULL);
	io_device_simp = simp_create("io_device", sizeof(struct io_device),
				     dev_ctor, dev_ctor, NULL);
	memset(&dev_table, 0, sizeof(dev_table));
}
