/*
 * drivers/block/io_req.c  -- new io_request handling layer
 *
 * Prototype (C) 1997 Thomas Schoebel-Theuer
 */

#include <linux/io_req.h>
#include <linux/dlists.h>
#include <linux/simp.h>
#include <linux/sched.h>

static struct simp * io_req_simp = NULL;
static struct simp * io_source_simp = NULL;
static struct simp * io_queue_simp = NULL;

/******************************************************************/

DEF_APPEND(req,struct io_request,_i.next_req,_i.prev_req)
DEF_REMOVE(req,struct io_request,_i.next_req,_i.prev_req)

DEF_APPEND(queue,struct io_queue,next_queue,prev_queue)
DEF_REMOVE(queue,struct io_queue,next_queue,prev_queue)

static inline int hashfn(unsigned long pos)
{
	return (pos >> 2) & (MAX_IO_HASH-1);
}

#define STDCMP(x,y) ((x) > (y))
#define STDEQ(x,y) ((x) == (y))

DEF_HASH_FUZZY(static, req, MAX_IO_HASH, struct io_request, _i.ptrs,
	       unsigned long, block_nr, STDCMP, STDEQ, hashfn)

/*************************************************************************/

static inline int devhash(kdev_t x)
{
	return (int)x & (MAX_DEV_HASH-1);
}

DEF_HASH(static inline,dev,MAX_DEV_HASH,struct io_device,_i.ptrs,
	 kdev_t,dev,STDEQ,devhash)

static struct dev_table dev_table;

int register_io_device(struct io_device * new_dev)
{
	spin_lock_init(new_dev->lock);
	insert_dev_hash(&dev_table, new_dev);
}

struct io_device * get_iodevice(kdev_t dev)
{
	return find_dev_hash(&dev_table, dev);
}

void unregister_io_device(struct io_device * old_dev)
{
	remove_dev_hash(&dev_table, old_dev);
}

int make_blocks(void * adr, int totalsize,
		struct io_device * iodev, 
		struct mem_region * result)
{
	int blocks;
	result->adr = adr;
	result->blocksize = iodev->default_blocksize;
	blocks = totalsize / iodev->default_blocksize;
	if(iodev->max_blockcount < blocks)
		blocks = iodev->max_blockcount;
	result->count = blocks;
	if(iodev->transferable) {
		blocks = iodev->transferable(result);
		result->count = blocks;
	}
	return blocks * iodev->default_blocksize;
}

/*************************************************************************/

struct io_source * new_io_source(struct io_device * connected)
{
	struct io_source * source;
	source = simp_alloc(io_source_simp);
	memset(source, 0, sizeof(struct io_source));
	source->iodev = connected;
	sequence_point(source);
	return source;
}

void sequence_point(struct io_source * source)
{
	struct io_queue * queue = simp_alloc(io_queue_simp);
	memset(queue, 0, sizeof(struct io_queue));
	queue->father = source;
	append_queue(&source->_i.latest_queue, queue);
}

static void unsequence_point(struct io_queue * q)
{
	struct io_queue * next = q->next_queue;
	if(q != next && !q->anchor_queue) {
		struct io_source * source = q->father;
		struct io_device * dev = source->iodev;
		struct io_request * elem;
		remove_queue(&source->_i.latest_queue, q);
		simp_free(q);
		elem = next->anchor_queue;
		if(elem) do {
			struct io_hash_table * base = &dev->_i.priotable[elem->prio];
#ifdef DEBUG
			if(elem->state != iost_submitted) {
				printk("io_req: bad state\n");
			}
#endif
			insert_req_hash(&base->table, elem);
			elem->state = iost_entered;
			elem = elem->_i.next_req;
		} while(elem != next->anchor_queue);
	}
}

void free_io_source(struct io_source * source)
{
	struct io_queue * left;
	struct io_request * elem;
	int count = 0;
	for(;;) {
		left = source->_i.latest_queue;
		if(left == left->next_queue)
			break;
		if(++count == 10) {
			printk("io_req: free_io_source() with busy sequence points\n");
		}
		unsequence_point(left);
		schedule(); /* or what else can I do??? */
	}
	count = 0;
	while((elem = left->anchor_queue)) {
		if(!count++) {
			printk("io_req: free_io_source with busy requests\n");
		}
		wait_completion(&elem, 1);
	}
	simp_free(left);
	simp_free(source);
}

/*************************************************************************/

static
void add_request(struct io_source * source, struct io_device * iodev, struct io_request * elem) {
	struct io_queue * q = source->_i.latest_queue;
	if(elem->prio > MAX_IO_PRIO-1)
		elem->prio = MAX_IO_PRIO-1;
	elem->_i.father = q;
	append_req(&q->anchor_queue, elem);
	elem->state = iost_submitted;
	if(q == q->next_queue) {
		struct io_hash_table * base = &iodev->_i.priotable[elem->prio];
		insert_req_hash(&base->table, elem);
		elem->state = iost_entered;
	}
}

void add_requests(struct io_source * source, struct io_request * list[], int nr) {
	int i;
	unsigned long offset = 0;
	struct io_device * iodev = source->iodev;
	/* this may be improved by remembering the transitive closure */
	while(iodev->embedded_in) {
		offset += iodev->offset;
		iodev = iodev->embedded_in;
	}
	spin_lock(iodev->lock);
	for(i = 0; i< nr; i++) {
		struct io_request * elem = list[i];
		elem->iodev = iodev;
		elem->source = source;
		elem->block_nr += offset;
		add_request(source, iodev, elem);
	}
	spin_unlock(iodev->lock);
}

void rise_prio(struct io_request * list[], int nr, io_prio_t new_min_prio)
{
	int i;
	struct io_device * olddev = NULL;
	for(i = 0; i< nr; i++) {
		struct io_request * elem = list[i];
		io_prio_t oldprio = elem->prio;
		if(oldprio >= new_min_prio)
			continue;
		elem->prio = new_min_prio;
		if(elem->state == iost_entered) {
			struct io_device * dev = elem->iodev;
			struct io_hash_table * base;
			if(dev != olddev) {
				if(olddev)
					spin_unlock(olddev->lock);
				olddev = dev;
				spin_lock(dev->lock);
			}
			base = &dev->_i.priotable[oldprio];
			remove_req_hash(&base->table, elem);
			base = &dev->_i.priotable[elem->prio];
			insert_req_hash(&base->table, elem);
		}
	}
	if(olddev)
		spin_unlock(olddev->lock);
}

void retract_requests(struct io_request * list[], int nr)
{
	int i;
	struct io_device * olddev = NULL;
	for(i = 0; i< nr; i++) {
		struct io_request * elem = list[i];
		if(elem->state == iost_submitted || elem->state == iost_entered) {
			struct io_device * dev = elem->iodev;
			if(dev != olddev) {
				if(olddev) {
					spin_unlock(olddev->lock);
				}
				olddev = dev;
				spin_lock(dev->lock);
			}
			remove_req(&elem->_i.father->anchor_queue, elem);
		}
		if(elem->state == iost_entered) {
			struct io_hash_table * base;
			base = &elem->iodev->_i.priotable[elem->prio];
			remove_req_hash(&base->table, elem);
		}
		elem->state = iost_done;
	}
	if(olddev)
		spin_unlock(olddev->lock);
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

static void remove_completely(struct io_request * elem)
{
	if(elem->state == iost_submitted || elem->state == iost_entered) {
		remove_req(&elem->_i.father->anchor_queue, elem);
		if(!elem->_i.father->anchor_queue) {
			unsequence_point(elem->_i.father);
		}
	}
	if(elem->state == iost_entered) {
		struct io_hash_table * base;
		base = &elem->iodev->_i.priotable[elem->prio];
		remove_req_hash(&base->table, elem);
	}
	elem->state = iost_delivered;
}

/* change this to allow short gaps in "adjacent" blocks */
static int adjacent(struct io_request * req1, struct io_request * req2)
{
	return req1->block_nr + req1->req_region.count == req2->block_nr;
}

struct query_state {
	struct io_request * res;
	struct io_request * ptr;
	int done;
	struct io_constraint status;
};

static void fill(struct io_query * query, int dev,
		 struct io_hash_table * base,
		 struct query_state * qstate)
{
	struct io_request * req;
	int max_clusterlen;

	if(--qstate->status.max_clusters_total <= 0) {
		qstate->done = 1;
		return;
	}
	if(--qstate->status.max_clusters[dev] <= 0)
		return;

	req = find_req_hash_fuzzy(&base->table, query->position_hint[dev]);
	if(!req) {
		/* start over sawtooth... */
		req = base->table.sorted_list;
		if(!req)
			return;
	}
	while(adjacent(req->_i.ptrs.prev_sorted, req))
		req = req->_i.ptrs.prev_sorted;

	if(!qstate->res)
		qstate->res = req;
	else
		qstate->ptr->backend_next_cluster = req;
	qstate->ptr = req;
	req->backend_cluster_next = NULL;
	req->backend_next_cluster = NULL;

	memcpy(&req->region, &req->req_region, sizeof(struct mem_region));
	max_clusterlen = qstate->status.max_cluster_len[dev];
	/* Generate clusters ... */
	for(;;) {
		int count;
		struct io_request * next;

		count = qstate->status.max_count[dev];
		if(count > qstate->status.max_count_total)
			count = qstate->status.max_count_total;
		if(count <= 0)
			break;
		if(count <= req->region.count) {
			req->region.count = count;
		}

		qstate->status.max_count_total -= req->region.count;
		qstate->status.max_count[dev] -= req->region.count;

		if(--max_clusterlen < 0)
			break;

		next = req->_i.ptrs.next_sorted;
		if(!adjacent(req, next))
			break;
		if(query->can_merge &&
		   !query->can_merge(&req->req_region, &next->req_region))
			break;
		
		req->backend_cluster_next = next;
		next->backend_cluster_next = NULL;
		next->backend_next_cluster = NULL;
		remove_completely(req);
		req = next;
	}
	query->position_hint[dev] = req->block_nr + 1;
	remove_completely(req);
	
	if(qstate->status.max_count_total <= 0)
		qstate->done = 1;
}

static inline int next_device(struct io_query * query)
{
	if(++query->_i.lastdevice >= query->nr_devices)
		query->_i.lastdevice = 0;
	return query->_i.lastdevice;
}

struct io_request * query_requests(struct io_query * query)
{
	int trydevice = next_device(query);
	int prio;
	struct query_state qstate;

	qstate.ptr = qstate.res = NULL;
	qstate.done = 0;
	memcpy(&qstate.status, &query->max, sizeof(qstate.status));
	for(prio = MAX_IO_PRIO; prio >= query->min_prio; prio--) {
		int firsttry = trydevice;
		do {
			struct io_device * dev = query->devices[trydevice];
			struct io_hash_table * base;
			base = &dev->_i.priotable[prio];
			if(base->table.nr_entries) {
				spin_lock(dev->lock);
				fill(query, trydevice, base, &qstate);
				spin_unlock(dev->lock);
			}
			if(qstate.done)
				break;

			trydevice = next_device(query);
		} while(trydevice != firsttry);
	}
	return qstate.res;
}

static inline void end_request(struct io_request * elem)
{
	if(elem->state == iost_done)
		return;
	if(elem->state != iost_delivered) {
		printk("io_req: end_requests() with bad state\n");
	}
	if(elem->req_region.count) {
		/* request is only partially completed */
		add_request(elem->source, elem->iodev, elem);
		return;
	}
	
	/* signal completion... */
	elem->state = iost_done;
	if(elem->status.to_clear) {
		*elem->status.to_clear = NULL;
		elem->status.to_clear = NULL;
	}
	run_task_queue(&elem->status.todo_at_completion);
	wake_up(&elem->_i.delay);
	if(elem->_i.auto_dealloc && 
	   !atomic_dec_and_test(&elem->front_count)) {
		simp_free(elem);
	}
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
		first->req_region.count = 0;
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
}

struct io_request * req_alloc(void)
{
	struct io_request * res = simp_alloc(io_req_simp);
	return res;
}

/*************************************************************************/

void io_init(void)
{
	io_req_simp = simp_create("io_req", sizeof(struct io_request),
				  req_first_ctor, req_again_ctor, NULL);
	io_source_simp = simp_create("io_source", sizeof(struct io_source),
				     NULL, NULL, NULL);
	io_queue_simp = simp_create("io_queue", sizeof(struct io_queue),
				     NULL, NULL, NULL);
	memset(&dev_table, 0, sizeof(dev_table));
}



