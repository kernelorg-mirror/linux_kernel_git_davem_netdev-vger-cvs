/*
 * include/linux/io_req.h  -- new io_request handling layer interface
 *
 * Prototype (C) 1997 Thomas Schoebel-Theuer
 */

/* Please read this general explanation first.
 *
 * An io_request is something that *can* be logically embedded in another
 * structure, such as page descriptors or buffer heads. Think of it as
 * of an "order" to do IO. It is _normally_ allocated by the instance
 * that submits a request; this instance is called "requestor".
 *
 * As a second layer, allocation and deallocation routines for
 * requests are also supplied, but they need not be used in general.
 *
 * The requestors form the frontend, communicating via a *logical*
 * pool of requests with the backends (interrupt routines).
 *
 * 1) Basic functionality of the frontend interface:
 *
 * Submitting requests via add_requests() does *never* block. This
 * enables completely asynchronous IO. You just hand over a set of orders,
 * to be completed independently.
 *
 * The *synchronization* (waiting) is solely performed on a *set*
 * of requests that must be known. Calling wait_completion() will block
 * until all of the requests named in the argument are done.
 *
 * It is important to notice that *anyone* who knows of the existance of
 * a request can wait on it; it can be another process than the one
 * that originally submitted the request. Also, you need not neccessarily
 * wait on a request at all, and there can be many processes waiting
 * on it.
 *
 * 1a) How to generate requests
 *
 * An io_request is for a contiguous memory region, consisting of a series
 * of blocks (hardware sectors) that are both contiguous in memory
 * and on disk. If a request contains a block count that is strictly
 * greater than 1, these blocks (sectors) will be transferred sequentially
 * (although they may be clustered to scatter-gather chains, and may be
 * served with high efficiency if the driver is capable). If you really
 * need independent IO on different blocks (which is normally *not* the
 * case within pages that are divided in 512byte sectors), you may
 * choose to submit a bunch of requests each having block count 1, to get
 * maximal parallelism. Avoiding this, however, is beneficial because
 * of the memory consumtion and other overhead that results from
 * zillions of small requests.
 *
 * The task of generating requests with optimum-sized block counts
 * (where the optimality is device dependent), can be automated by
 * using make_blocks().
 *
 * If neccessary, we can introduce another function for automatically
 * generating sets of cluttered requests; I think this does not
 * logically belong to the io_request layer; another module for
 * space allocation of io_requests would be the right place for that.
 *
 * 2) Basic functionality of the backend interface:
 *
 * The backend is formed by (device) interrupts; they are logically
 * a special type of restricted thread that show up only in the moment
 * when they are triggered.
 *
 * A controller may be in the state "working" (i.e. performing IO)
 * or "idle". If a controller is idle in the moment of an add_requests(),
 * it is triggered (i.e. the interrupt handler is started).
 *
 * It is important to notice that a handler does *not* *initially* *know*
 * when it is invoked what exactly it has to do; it just knows there
 * is work to be done, but it does not know which. To get this knowledge,
 * the *handler* must originate a query_requests() which will return
 * a set of requests that fulfill the needs as specified in the
 * io_query. The "scheduling" is performed by automatically selecting
 * those requests as specified in the io_query; note that the
 * struct io_query may be statically allocated once per controller or not,
 * and its contents may individually change for each query_requests();
 * this is up to the backend, in order to allow for dynamic scheduling
 * policies.
 *
 * The handler then initiates the IO and terminates. When the request is
 * completed, the handler is initiated again by the device interrupt,
 * performs io_done() and end_requests() and starts the next query_requests()
 * for the next IO.
 *
 * Before end_requests() is called with a set of requests, the work that
 * actually has been done must be indicated to each request by calling
 * io_done(). If region.count goes to 0, the request is
 * called *completed*.
 *
 * end_requests() will automatically wake up any frontend process waiting
 * on _completed_ requests, as well as perfoming callbacks if they are
 * specified in the return_status.
 *
 * 2a) Queries
 *
 * The backend may specify a query that delivers more io_requests than
 * it actually can serve. For example, a DMA limit may show up
 * after it is known which requests are delivered. The logic for handling
 * such requests is as follows:
 *
 * Any io_request that has been delivered by query_requests() may be
 * given back unchanged with end_requests(); this indicates that the
 * request cannot be served. Also, the number of blocks that actually
 * have been written may differ from the original number, e.g. when
 * a tape drive reaches EOT. Such situations can be indicated at any
 * time by (not) calling io_done() with appropriate arguments.
 *
 * In order to reduce the need for this "giveback" mechanism as much
 * as possible, some testing can be done *in advance* at query time
 * by using the callback function can_merge(); however note that this
 * requires some foresight, so use this only if you already have this
 * foresight. Your foresight need not be correct, and you can always
 * fallback to the giveback mechanism in case of emergency.
 *
 * 2b) Space allocation for backends
 *
 * The idea is that backends need not use dynamic memory allocation
 * at all. A controller may allocate a fixed number of SCBs /
 * struct scsi_cmnd's (or other adapter-specific local data)
 * that can be used for the limited number of requests that can be
 * outstanding at a time. The SCBs (or parallel structures) are
 * responsible for holding pointers to the io_requests they belong to
 * (*not* vice versa), and multiple SCBs may even point to the same
 * io_request. For this purpose, the io_request contains a reference
 * count to be freely used by those drivers that need it.
 *
 * An alternative to this would be to abolish the count field in
 * struct mem_region and always handle exactly one block; this would
 * simplify things but generally uses more memory. The point is that
 * SCBs are only neccessary for IO that *actually* is under the way,
 * while io_requests are neccessary for everything that *is to be done*
 * somewhen.
 *
 * 3) MP-safety:
 *
 * All operations on sets of requests are atomic, and can be implemented
 * using short spinlocks. Plugs are not neccessary any more, because
 * submitting of a set of requests is in itself atomic.
 *
 * 4) journaling fs, transactions etc:
 *
 * We need a model to specify the *dependencies* of requests ("do B after A")
 * which does not degenerate to a total order, i.e. allows the specification
 * of concurrency as well as dependency.
 *
 * The most general model would be an (acyclic, but otherwise arbitrary)
 * *dependency graph*, having O(n^2) edges for O(n) request nodes in the
 * worst case. I think that would bear too much overhead, and is more
 * general than neccessary.
 * Therefore I propose the following model:
 *
 * The struct io_source can be used to model *independent* sources of
 * requests. E.g., if a requestor allocated two such io_sources, it can
 * submit two independent "streams" (sources) of IO.
 *
 * An io_source contains a counter whose contents can be copied over to
 * the io_requests. If two io_requests have the *same* counter value,
 * they are *independent*; if one of them has a smaller value,
 * it must be completed before the other starts. This allows for
 * parallelism amoung requests in the same group, but *between* the groups
 * there is a dependency that will be automatically observed by
 * query_requests().
 * [Mathematically, the requests are cut into equivalency classes whose
 * members have the same counter value, and ordering is done on the *classes*]
 *
 * Dependencies are only observed if the requests belong
 * to the *same* io_source; checking this is simply done by a pointer
 * comparison on the field "source".
 *
 * Please check whether this model is general emough to fulfill your
 * needs; changing this after having started the implementation could
 * be a lot of work [this is the reason why I did not start implementation
 * yet, though I am very tempted :-) ]
 *
 * 5) loopback drivers and sub-requests:
 *
 * A backend driver may also act as a frontend, by submitting requests.
 * For example, a RAID driver doing query_requests() gets an
 * original request, and it can allocate two new sub-requests (e.g. from
 * a SLAB pool), copy over the neccessary data to it, assign a callback
 * to their status.todo_at_completion taskqueue, establish a parent-son
 * relationship between the original request and the new ones via the
 * sub_requests chain, and submit the sub-requests for independent completion.
 * The device interrupt that completes the first subrequest calls the callback
 * routine that will remove the subrequest from the sub_next chain; the
 * second one will do the same but finally notice that the sub_requests
 * list is empty after that, so it signals the completion of the
 * original (parent) request. Note that this is independent from the
 * completion order, and independent from which interrupt does the execution
 * of the callback routine.
 *
 * 6) Background IO
 *
 * The idea is to give each request either a background or foreground
 * priority. Background requests have the property that they normally
 * cannot be served as long as foreground actions have to be done,
 * and as long as the device/controller has been *idle* for some
 * some time t.
 *
 * Background requests never fill all the tagged command slots (e.g.
 * only one slot), in order to quickly change over to forground IO
 * if such arrive. The idea behind the idle time t is the following:
 * If a device has been idle for some t > > (serive_time_for_one_request),
 * there is a high probability that no foreground request will arrive
 * during the short time the background request is executed; in effect
 * this is a speculation based on the observation that IO is often done
 * in large bulks.
 *
 * In ideal case, the background IO does not disturb the foreground one
 * at all. So the frontend can carelessly submit background requests
 * as soon as a page/buffer/etc is dirty. If such a background request
 * is waited on for some reason, wait_completion() will automatically
 * raise the priority of the requests to foreground before waiting on it;
 * you can also use rise_prio() at any time to do the same, even
 * asynchronously.
 *
 * Submitting background requests for dirty pages may result in additional
 * IO, because the page may get dirty again soon after a background IO on it.
 * However, this does not matter, because only the *idle bandwidth* of
 * the controller is filled. Conversely, if the page is not becoming dirty
 * soon, it's updating is effectively done very sooner than in the old
 * model, and it can be reused for page reclaiming etc without waiting
 * on it. So pressure situations are avoided as long as idle bandwidth
 * is available for what I call *background write ahead*.
 */

/* What is missing:
 *
 * Polling -- how to integrate it? I think an idea would be just to let
 * the backend install itself in tq_immediate, so each timer interrupt
 * or return_from_syscall can do a one-time poll (no busy loop).
 * Perhaps running the same / some other task_queue in the idle thread
 * [cpu_idle()?] would be also an idea? So, if the idle taskqueue is
 * non-empty, the processor performs the busy-wait there, so the polling
 * is often enough if no process is runnable. However if runnable processes
 * exist, the polling may slow down by giving them the CPU in preference,
 * to waste as less CPU as possible (moral: don't use polling for
 * high performance drivers).
 *
 * Realtime IO: how to guarantee IO rates, e.g. for video, audio etc?
 * What *model* to use for specifying that?
 *
 * ... ?
 *
 * please contribute ideas.
 */

#ifndef _IO_REQ_H
#define _IO_REQ_H

#include <linux/io_req_i.h>
#include <linux/kdev_t.h>
#include <linux/tqueue.h>
#include <asm/atomic.h>

typedef int io_prio_t;
#define IOPRIO_BACKGROUND  0
#define IOPRIO_FOREGROUND  2
#define IOPRIO_REALTIME    4
/* intermediate values are for starvation resolvement */

/* note: blocksize defines the io blocksize on the raw device,
 * so (blocksize*count) is the real size of the memory region */
struct mem_region {
	void * adr;
	int blocksize;
	int count;
};

/* this is a high-level description of block devices; it reflects the embedding of partitions in disk devices */
struct io_device {
	/* public read-only */
	char name[16]; /* e.g. to be used in /proc for displaying statistics etc. */
	kdev_t dev;
	struct io_device * embedded_in;
	unsigned long offset; /* with respect to embedded_in */
	unsigned long nr_blocks; /* size of fixed disk / partition in blocks; tapes etc either indicate 0 or the expected size of the medium */
	unsigned long nr_kb; /* same, but in KB */
	int default_blocksize;
	int max_blockcount; /* Do not submit io_requests with req_region.count exceeding this number, if you do not want to limit concurrency unneccessarily; backends should be always programmed to handle arbitrary blockcounts by processing prefixes of the portions delivered by query_requests(), resulting in sequential operation on *large* request counts; so this is in reality just a performance hint to the frontend; a frontend doing sequential IO such as to tapes may safely ignore this */
	int (*transferable)(struct mem_region * test_for_limits); /* if function pointer is non-NULL, call this to see whether a proposed request may cross a DMA or other limit; return the number of blocks that are guessed to be successfully processable; note that the backend should not rely on the frontends observing this always, it is meant as performance improvement, not as a restriction */

	/* private [reserved for the io_request layer] */
	struct io_device_i _i;

	/* ... other space to be used by other kernel parts; idea is to get rid of the MAJOR(dev) / MINOR(dev) and indexing of tables everywhere in the kernel by directly using a pointer where possible; perhaps driver-specific data like struct scsi_device could be collected here as a union like in inodes */
	/* ... */
};

/* initialize the module */
extern void io_init(void);

extern int register_io_device(struct io_device * new_dev); /* register it for retrieval with get_iodevice() */

extern struct io_device * get_iodevice(kdev_t dev); /* use this whenever you just have a kdev_t, but need a pointer to struct io_device */

extern void unregister_io_device(struct io_device * old_dev);

extern int make_blocks(void * adr, int totalsize, struct io_device * iodev, struct mem_region * result); /* uses iodev->default_blocksize, iodev->max_blockcount and iodev->transferable() to find a valid blocking; return the size of the memory region that could be successfully mapped, so the caller may continue generating requests in a loop */

struct io_source {
	/* public read-only */
	struct io_device * iodev;

	/* private [reserved for the io_request layer] */
	struct io_source_i _i;
};

extern struct io_source * new_io_source(struct io_device * connected);

extern void sequence_point(struct io_source * source);

extern void free_io_source(struct io_source * source);


struct return_status {
	int status;
	struct io_request ** to_clear; /* if non-NULL, clear it at completion */
	task_queue todo_at_completion; /* directly called by end_requests() */
};

/* this indicates the normal progress of handling */
typedef enum {
	iost_unused,
	iost_submitted, /* add_request() to a non-active sequence point */
	iost_entered,   /* fully hashed and available for retrieval */
	iost_delivered,
	iost_done,
} io_state;

struct io_request {
	/* ref-counting, to be done by front- and backends if they need */
	atomic_t front_count; /* use this if a request may be shared by multiple frontends */
	atomic_t back_count; /* use this e.g. if many SCBs point to a multi-sector io_request */
	/* public read-write for frontend, read-only for backend */
	struct mem_region req_region;
	unsigned long block_nr; /* on device; blocksize is req_region.blocksize */
	struct io_device * iodev; /* use get_iodevice() if you have only a kdev_t; the idea is to avoid device lookups where possible by using pointers */
	int operation;
	struct io_source * source;
	io_prio_t prio;
	/* read-write for backend, hidden to the frontend */
	struct io_request * sub_requests; /* anchor of the list of sons */
	struct io_request * sub_next;     /* next pointer for that */
	/* read-write for both front- and backend */
	struct return_status status;
	/* public read-only */
	io_state state;
	struct mem_region region; /* automatically computed by query_requests(); adr and blocksize are normally taken over from region, but count may be larger or smaller than req_region.count, depending on existance of adjacent requests or query->max_count{_total,[dev]} */
	/* this is initialized in query_requests(); a cluster is guaranteed to be consecutive on the disk side */
	struct io_request * backend_next_cluster; /* points to the head of next cluster */
	struct io_request * backend_cluster_next; /* next request within same cluster */
	/* private */
	struct io_request_i _i;
};

/* to be called by frontend */

extern void add_requests(struct io_source * source, struct io_request * list[], int nr); /* afterwards state is set to iost_entered */

extern void rise_prio(struct io_request * list[], int nr, io_prio_t new_min_prio); /* can be called by anyone */

extern void retract_requests(struct io_request * list[], int nr); /* afterwards state is guaranteed to be iost_done; waits for completion if already in iost_delivered, otherwise removes directly without wait */

extern void wait_completion(struct io_request * list[], int nr); /* afterwards state is iost_done */
/* Note: if list is NULL in one of the last three procedures, *all* requests
in the queue with indicated optional device are meant. I hope this is sufficient for sync() et al. */

#define MAX_DEVICES_PER_CONTROLLER 32 /* increasing this limit does no much harm, since the number of io_queries is normally very limited (you could blow up memory only by plugging in _sufficiently enough_ adapter cards :@) */

struct io_constraint {
	int max_clusters[MAX_DEVICES_PER_CONTROLLER];
	int max_clusters_total;
	int max_cluster_len[MAX_DEVICES_PER_CONTROLLER]; /* max len of the cluster_next chain => corresponds to sg-limit */
	int max_count[MAX_DEVICES_PER_CONTROLLER]; /* measured in *blocks* */
	int max_count_total;
};

struct io_query {
	int nr_devices;
	struct io_device * devices[MAX_DEVICES_PER_CONTROLLER];
	unsigned long position_hint[MAX_DEVICES_PER_CONTROLLER];
	struct io_constraint max;
	io_prio_t min_prio; /* only deliver requests with prio >= min_prio */
	int (*can_merge)(struct mem_region * a, struct mem_region * b); /* Normally this pointer should be NULL; use it only for DMA limits etc if the giveback mechanism is un{suff,eff}icient and you already have the foresight what can be filtered out; please do not compromize modularity etc for getting the neccessary foresight in all cases at arbitrary costs */
	/* ... */
	/* ... feel free to add what you need ... */

	/* private */
	struct io_query_i _i;
};

/* to be called by backend */

extern struct io_request * query_requests(struct io_query * query); /* result is linked with backend_next_cluster and backend_cluster_next; state is set to iost_delivered */

/* tell what portion (prefix) of the request has been completed */
extern inline void io_done(struct io_request * req, int count)
{
	if(count > req->region.count)
		count = req->region.count;
	req->req_region.count -= count;
	req->req_region.adr += req->region.blocksize * count;
	req->status.status = 0;
}

extern void end_requests(struct io_request * list[], int nr); /* signal completion and set state to iost_done of those requests where compound_region.count is 0 or status.status indicates an error; otherwise reenter the requests (with probably modified compound_region.count) into the internal queues, so they are deliverable by query_requests() again */

extern void end_requests_all(struct io_request * first); /* signal completion of *all* requests as got by query_requests, unconditionally. You need not call io_done() before. */

/*************************************************************************/

/* Pre-defined allocation routines for io_requests,
 * added for convenience.
 * Freeing is done automatically
 */

extern struct io_request * req_alloc(void);

extern inline struct io_request * req_get(struct io_request * original)
{
	atomic_inc(&original->front_count);
	return original;
}


#endif
