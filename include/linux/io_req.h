/*
 * include/linux/io_req.h  -- new io_request handling layer interface
 *
 * (C) 1997 Thomas Schoebel-Theuer
 */

/* Please read this general explanation first.
 *
 * An io_request is something that *can* be logically embedded in another
 * structure, such as buffer heads. [Not vice versa as with old requests,
 * where multiple buffer_heads may be embedded in a request].
 * Think of an io_request as of an "order" to do IO. It is _normally_
 * allocated by the instance that submits it; this instance is called
 * "requestor".
 *
 * As a second layer, allocation and deallocation routines for
 * requests are also supplied, but they need not be used in general.
 *
 * The requestors form the frontend, communicating via a *logical*
 * pool of requests with the backends (interrupt routines).
 *
 * 0) Purpose
 *
 * Now the goal is not only to handle block devices, but also character
 * devices with the io_request interface.
 *
 * Character devices as well as _some_ block devices have the property
 * to do IO with individually different block sizes. Even pure block
 * devices may use non-power-of-two sector sizes, such as some
 * special-purpose IBM disks. As a consequence, everything here is
 * measured in *bytes* using a loff_t, and not in sectors as before!
 *
 * Note that tapes may be both used for keeping filesystems on it
 * and for variable-sized blocks, such as some DEC tape formats where
 * newlines are replaced by tape block boundaries. If we don't want
 * to implement two different tape drivers for block device and
 * character device use, unifying the models for blockdevs and chardevs
 * is a *must*.
 *
 * Currently the use for chardevs is only _prepared_, in that the
 * io_device->hd component is not used internally in the request
 * processing; some components will have to be added.
 *
 * 1) Basic functionality of the frontend interface:
 *
 * Submitting requests via add_requests() does *never* block. This
 * enables completely asynchronous IO, as well as generating sub-requests
 * out of an interrupt routine. You just hand over a set of orders,
 * to be completed independently.
 *
 * The *synchronization* (waiting) is solely performed on a *set*
 * of requests that must be known. Calling wait_completion() will block
 * until all of the requests named in the argument are done.
 *
 * It is important to notice that *anyone* who knows of the existance of
 * a request may wait on it; it can be another process than the one
 * that originally submitted the request. Also, you need not neccessarily
 * wait on a request at all, and there can be many processes waiting
 * on it.
 *
 * 1a) How to generate requests
 *
 * An io_request is for a contiguous memory region, consisting of a series
 * of blocks (hardware sectors in old terminology; note that tapes may have
 * individually different block sizes) that are both contiguous in memory
 * and on disk. If a request contains a len that is strictly greater than
 * the blocksize, these blocks will be transferred sequentially
 * (although they may be clustered to scatter-gather chains, and may be
 * served with high efficiency if the driver is capable).
 *
 * The task of generating requests with optimum-sized block counts
 * (where the optimality is device dependent) can be automated by
 * using make_blocks().
 *
 * 2) Basic functionality of the backend interface:
 *
 * The backend is formed by the request function and by (device) interrupts;
 * they are logically a special type of restricted thread that show up only
 * in the moment when they are triggered.
 *
 * A driver may now control multiple hardware groups, for example three
 * scsi adaptors of the same type, or the ide driver serving two independent
 * ide ports on the mainboard. To permit instantiation of such repetitive
 * hardware, the struct io_group is used.
 *
 * An io_group may consist of multiple io_targets, for example a bunch
 * of SCSI disks connceted to a controller.
 *
 * Next in the instance hierarchy, a target may have multiple io_devices
 * assigned to, for example different partitions on a disk.
 *
 * An io_group may be in the state "working" (i.e. performing IO)
 * or "idle". If a controller is idle in the moment of an add_requests()
 * (which is indicated by the existance of a non-NULL request function
 * pointer), it is triggered by calling the request function.
 *
 * The old-style CURRENT variable should be avoided by newly written
 * drivers; for compatibility some defines can be used to alleviate
 * the porting of existing drivers. The reasons for abolishing CURRENT
 * are the following:
 *    i) the old model had side effects when someone changed CURRENT
 *       in a wrong way.
 *   ii) more seriously, the *model* of having *one* *global* CURRENT request
 *       (even if later made device-global) is broken by itself, because
 *       some drivers can handle *sets* of requests in parallel, e.g.
 *       SCSI drivers.
 *  iii) each io_group must have it's own CURRENT, if ever.
 *
 * Well, a driver must somehow remember which requests are currently
 * in progress between different interrupts, so there must be some
 * side-effect way of remembering this information. In contrast to
 * the old model, you *may* now remember such information in the
 * io_target instances if you like, just by not using the predefined
 * _CURRENT() macro, and using the local pointer therein to point
 * to your local instances of your state information as you like.
 *
 * It is important to notice that a device request funnction does *not*
 * *initially* *know* which requests it has to process when it is invoked.
 * To get this knowledge, it must originate a query_requests() which will
 * return a set of requests that fulfill the needs as specified in the
 * io_query. The "scheduling" is performed by automatically selecting
 * those requests as specified in the io_query; note that the
 * struct io_query may be statically allocated once per io_group or per
 * io_target or dynamically or as you like, and its contents may
 * individually change for each query_requests(), in order to allow for
 * dynamic scheduling policies.
 *
 * An io_query may result in a _cluster_, that is a chain of requests having
 * consecutive disk addresses, linked by the cluster_next pointer.
 *
 * The device request function then initiates the IO and terminates.
 * When the io_request is completed, the device interrupt performs
 * io_done() and end_requests() [or head_done() as a predefined combination
 * of both] and starts the request function again
 * which in turn does the next query_requests() for the next IO.
 *
 * Before end_requests() is called with the head request of the cluster list,
 * the work that has actually been done must be indicated to each request
 * by calling io_done(). If io_request->region.len decrements to 0, the
 * request is called *completed*. You can call end_requests() on non-completed
 * requests, either to indicate an error or to automatically re-enter
 * the request(s) into the pool so it will be processed again later.
 * The latter is called givegack-mechanism, in particular useful
 * if some hardware limit (such as track full, or dma buffer limit, etc)
 * is preventing the whole cluster (or even parts of a single request) to
 * be completed in a single sweep.
 *
 * Instead of processing the giveback mechanism if no further request
 * can be served, you may alternatively split the cluster into pieces
 * with process_request(), and immediately give back any rest that
 * is not processable. This way, a SCSI driver may give back everything
 * it cannot process as soon as SCB's are not available, even directly
 * after a query_requests().
 *
 * end_requests() will automatically wake up any frontend process waiting
 * on _completed_ requests, as well as performing callbacks if they are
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
 * request cannot be served. Also, the part of the request length that
 * have been actually processed may differ from the original len, e.g. when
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
 * 3) MP-safety:
 *
 * All operations on sets of requests are atomic, and are implemented
 * using short spinlocks. Plugs are not neccessary any more, because
 * submitting of a set of requests is in itself atomic.
 *
 * 4) journaling fs, transactions etc:
 *
 * Now we have a model to specify the *dependencies* of requests
 * ("do B after A") which does not degenerate to a total order, i.e. we
 * allow the specification of concurrency as well as dependency.
 *
 * The most general model would be an (acyclic, but otherwise arbitrary)
 * *dependency graph*, having O(n^2) edges for O(n) request nodes in the
 * worst case. I think that would bear too much overhead, and is more
 * general than neccessary. Therefore we have a simpler model:
 *
 * The struct io_source can be used to model *independent* sources of
 * requests. E.g., if a requestor allocated two such io_sources, it can
 * submit two independent "streams" (sources) of IO.
 *
 * By calling sequence_point(), an io_source can define a "barrier"
 * for the completion order of requests. All requests that are submitted
 * after a sequence_point() ar guaranteed to complete after any request
 * that has been submitted before. Note that *within* all requests that
 * have been submitted *either* before or after the sequence_point(), the
 * elevator strategy may freely change the order to improve IO performance
 * and latency. However, between the *groups* of requests that have been
 * submitted before and after sequence_point(), the order will be
 * automatically observed by query_requests().
 *
 * These dependencies are only observed if the requests belong
 * to the *same* io_source.
 *
 * 5) loopback drivers and sub-requests:
 *
 * A backend driver may also act as a frontend, by submitting requests.
 * For example, a RAID driver doing query_requests() gets an
 * original request, and it can allocate two new sub-requests (e.g. from
 * req_alloc()), copy over the neccessary data to it, assign a callback
 * to their status, establish a son-parent relationship between the
 * original request and the two new ones via the local pointer,
 * and re-submit the sub-requests for independent completion.
 * The device interrupt that completes the first subrequest will call the
 * callback routine which in turn should decrement the parent's back_count
 * until it goes to 0, then it signals the completion of the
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
 * time t.
 *
 * Background requests should never fill all the tagged command slots (e.g.
 * only one slot), in order to quickly change over to forground IO
 * if such arrive. The idea behind the idle time t is the following:
 * If a device has been idle for some t much larger than 
 * service_time_for_one_request, there is a high probability that no
 * foreground request will arrive during the short time the background
 * request is executed; in effect this is a speculation based on the
 * observation that IO is often done in large bulks.
 *
 * In ideal case, the background IO does not disturb the foreground IO
 * at all, because it only fills idle bandwidth. So the frontend can
 * carelessly submit background requests as soon as a page/buffer/etc
 * is dirty. If such a background request is waited on for some reason,
 * wait_completion() will automatically raise the priority of the requests
 * to foreground before waiting on it; you can also use rise_prio() at any
 * time to do the same, even asynchronously.
 *
 * Submitting background requests for dirty pages may result in additional
 * IO, because the page may get dirty again soon after a background IO on it.
 * However, this does not matter, because only the *idle bandwidth* of
 * the channel is filled. Conversely, if the page is not becoming dirty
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

#include <linux/kdev_t.h>
#include <linux/types.h>
#include <linux/tqueue.h>
#include <linux/dlists.h>
#include <linux/gen_hd.h>
#include <asm/atomic.h>
#include <asm/semaphore.h>

typedef enum {
	prio_background,
	prio_foreground,
	prio_realtime
} io_prio_t;

#include <linux/io_req_i.h>

/* Well, we have no blocksize here any more.
 * This is a preparation for using the io_request layer for character
 * devices also. Note that tapes may have variable-length blocks, even
 * with non-power-of-two blocklengths, and different tape filesystems
 * (like DEC PDP/VAX ones) on the *same* physical tape may even have
 * different blocksizes!
 * So the frontend is responsible for submitting a len (and an offset)
 * the backend can handle.
 * To find out valid len's at the frontend, it is defined to be always
 * safe to use multiples of io_device.default_blocksize if that is not 0.
 */
struct mem_region {
	void * adr;
	long len;           /* total len */
	long blocksize;     /* optional for chardevs or tapes;
			       the len must be a multiple of blocksize */
};

DEF_DLIST_LINK(targlist)

/* To be used only by the backend:
 * The io_group roughly corresponds to what formerly was a
 * "hardware group". Parallelism on independent sub-hardware may be
 * supported by maintaining state information over the ->local pointer.
 * 
 * Note: a driver module may now declare multiple instances of
 * io_groups. For example, the IDE driver can have two for the
 * the two interfaces, each forming a hardware group having it's own
 * physical interrupt, and each controlling two drives. Or when having
 * multiple SCSI adaptors of the same type, each adaptor may have
 * it's own io_group.
 * Because blk.h is sticked to single instances, it is not used any more.
 * A consequence from this is that all arrays from blk.h have moved
 * to io_groups or io_targets or io_devices in form of single variables,
 * depending on how they have been formerly indexed.
 *
 * Note that multiple instances of io_groups with _same_ major_nr
 * may exist; selecting is now *solely* done through 
 * lookup_io_device()->target->group->... instead of the
 * unflexible array indexing through MAJOR(dev) / MINOR(dev).
 * Long-term goal is to use struct io_device* everywhere in the kernel
 * where an *open* device exists, instead of kdev_t. Note that
 * io_devices are meant to be allocated _dynamically_ at the open.
 *
 * This causes some problems with some parts of the kernel, where
 * a close on a device is done without waiting until all active
 * requests have completed. More worse, some filesystems may even
 * generate requests after a close.
 *
 * By accident, I once have created a large directory on ext2 occupying
 * 500MB space. An ls on this dir takes a few minutes, and to shorten
 * this I just wanted to reboot. The effect was that after umount and
 * after the message "System halted" the IO was going on, with no way
 * to stop it!!!
 */
struct io_group {
	/* public */
	void (*request_fn)(void);      /* old-stype device request */
	void (*io_req_fn)(struct io_group * group); 
	                               /* alternative to request_fn, to 
					  support multiple instances with
					  one handler */
	void (*device_intr)(void);     /* replacement for DEVICE_INTR */
	void (*io_dev_intr)(struct io_device * dev); 
	                               /* alternative to device_intr
					  (multiple instances...) */
	char * device_name;
	int major_nr;
	int * blk_size; 
	/* blksize_size / blk_size_bits must be abolished, because it is
	   sticked to power-of-two sizes. Use division and modulo operations
	   instead of shifts if your driver wants to support arbitrary
	   block sizes; that silly small performace impact is not
	   worth to scramble the model. */

	int timeout_value;              /* dynamic replacement for
					   TIMEOUT_VALUE */
	int device_timeout;              /* dto for DEVICE_TIMEOUT */
	struct io_request * default_req; /* replacement for CURRENT for those
					    drivers who need only one
					    instance */
	void * local; 
	/* local data of each driver; using a union here would blow up the
	   #include chains and move virtually everything from implementation
	   files to a global level */
	targlist_anchor targanchor;
	
};

extern void io_group_init(struct io_group * ini);  /* basic initialization */

/* the leading underscores avoid clashes with old defines in blk.h */
#define _DEVICE_INTR(group) ((group).device_intr)
#define _SET_INTR(group,x)  (_DEVICE_INTR(group) = (x)) /* timeout handling must be started separately */
#define _CLEAR_INTR(group)  _SET_INTR(group,NULL) 
#define _CURRENT(group)     ((group).default_req)
#define _SET_TIMER(group) \
((timer_table[(group).device_timeout].expires = jiffies + (group).timeout_value),\
(timer_active |= 1<<(group).device_timeout))
#define _CLEAR_TIMER(group) \
(timer_active &= ~(1<<(group).device_timeout))

DEF_DLIST_LINK(devlist)

/* To be used only by the backend:
 * An io_target roughly corresponds to a _raw_ disk.
 * For an interface to the frontend, an io_device for the raw disk
 * must be added, to hold the minor number etc.
 */
struct io_target {
	/* public */
	targlist_link targlink;
	struct io_group * group;     /* to which interrupt servicing instance
					the drive belongs */
	int device_nr;               /* replacement for DEVICE_NR */
	int access_count;            /* for open() */
	struct semaphore busy_mutex; /* this must be a long-term lock
					instead of a spinlock */
	int max_blocksize;
        /* Do not submit io_requests with region.len exceeding this number,
	   if you do not want to limit concurrency unneccessarily; backends
	   should be always programmed to handle arbitrary blockcounts by
	   processing prefixes of the portions delivered by query_requests(),
	   resulting in sequential operation on *large* request lens; so this
	   is in reality just a performance hint to the frontend; a frontend
	   doing sequential IO such as to tapes may safely ignore this */

	long (*transferable)(struct mem_region * test_for_limits);
	/* if function pointer is non-NULL, this is called to see whether
	   a proposed request may cross a DMA or other limit; it returns
	   the number of blocks that are guessed to be successfully
	   processable; note that the backend should not rely on the
	   frontends observing this always, it is meant as performance
	   improvement, not as a restriction */
	/* Well, does anyone need this really? I'd like to remove it, the
	 * giveback mechanism is more effective as I have seen */

	/* private */
	struct io_target_i _i;
	void * local;
	/* local data of each driver; using a union here would blow up the
	   #include chains and move virtually everything from implementation
	   files to a global level */
	devlist_anchor devanchor;
};

DEF_DLIST(targlist,struct io_target,targlink,DEL_SAFE_REMOVE)

/* basic initialization */
extern void io_target_init(struct io_target * ini, struct io_group * grp);

/* this is a high-level description of devices */
struct io_device {
	/* public */
	devlist_link devlink;
	struct io_target * target;
	kdev_t dev;          /* used for internal hashing; please don't use
				it otherwise, in particular use
				target->group->major_nr and minor_nr instead
				of MAJOR(dev) and MINOR(dev) */
	int minor_nr;        /* to acess the major_nr, use
				device->target->group->major_nr. It's long,
				but in 3NF :-) */
	int access_count;    /* for open() */

	/* the rest is _not_ initialized by get_io_device() */
	char * name;         /* e.g. to be used in /proc for displaying
				statistics etc. */
	struct hd_info * hd; /* Only valid for block devices */

	/* for use by the temporary interface */
	struct io_source * default_source;

	/* private */
	struct io_device_i _i;

	void * local;
	/* local data of each driver; using a union here would blow up the
	   #include chains and move virtually everything from implementation
	   files to a global level */
};

DEF_DLIST(devlist,struct io_device,devlink,DEL_SAFE_REMOVE)

/* Note: this is used *additionally* to register_blkdev() which remains
 * responsible for the fops (vfs interface). So this is *solely* a
 * replacment for the global tables in blk.h.
 */
extern int register_io_device(struct io_device * new_dev);
/* register it for retrieval with lookup_iodevice() */

extern struct io_device * lookup_io_device(kdev_t dev);
/* use this whenever you just have a kdev_t, but need a pointer to
 * struct io_device */

extern void unregister_io_device(struct io_device * old_dev);

extern long make_blocks(void * adr, long totalsize, loff_t offset,
			struct io_device * iodev, struct io_request * result);
/* uses iodev->max_blocksize and iodev->transferable() to find a
   valid blocking; return the size of the
   memory region that could be successfully mapped, so the caller may
   continue generating requests in a loop */


struct io_source {
	/* public read-only */
	struct io_device * device;
	struct io_target * target;

	/* private [reserved for the io_request layer] */
	struct io_source_i _i;
};

extern struct io_source * new_io_source(struct io_device * connected);

/* this replaces plugs, but with the difference that multiple
 * independent instances of io_sources are possible.
 */
extern void sequence_point(struct io_source * source);

extern void free_io_source(struct io_source * source);


struct return_status {
	int errors;
	/* callback */
	void (*callback)(void*);
	void * data;
};

/* this indicates the normal progress of handling */
typedef enum {
	iost_unused,
	iost_submitted, /* add_request() to a non-active sequence point */
	iost_entered,   /* fully hashed and available for retrieval */
	iost_delivered, /* each member of delivered clusterlist */
	iost_done,
} io_state;

DEF_DLIST_LINK(clusterlist)

struct io_request {
	/* for use by the backend solely */
	struct io_request * cluster_next;
	/* local data of each driver; using a union here would blow up the
	   #include chains and move virtually everything from implementation
	   files to a global level */
	void * local;

	/* private */
	struct io_request_i _i;

	/* public */
	/* ref-counting, to be done by front- and backends if they need */
	atomic_t front_count;      /* use this if a request may be shared
				      by multiple frontends */
	atomic_t back_count;       /* use this e.g. if many SCBs point to
				      a multi-sector io_request */

	/* public read-write for frontend, read-only for backend */
	struct mem_region region;
	long cluster_len;          /* Length of cluster as set on query;
				      only present at the first request */
	/*loff_t req_offset;*/     /* on device, in *bytes* */
#       define req_offset _i.ptrs.key
	int operation;
	struct io_source * source;
	struct io_device * iodev;
	io_prio_t prio;

	/* read-write for both front- and backend */
	struct return_status status;

	/* public read-only */
	io_state state;
	long time_entered;

};

/* to be called by frontend */

extern void add_requests(struct io_source * source, struct io_request * list[], int nr);

extern void raise_prio(struct io_request * list[], int nr, io_prio_t new_min_prio);
/* may be called by anyone */

extern void retract_requests(struct io_request * list[], int nr);
/* afterwards state is guaranteed to be iost_done; waits for completion
   if already in iost_delivered, otherwise removes directly without wait */

extern void wait_completion(struct io_request * list[], int nr);
/* afterwards state is iost_done */

/* Note:  functions for processing all requests in the queue with an
   indicated device are missing yet.
   I hope this is sufficient for sync() et al. 
   [not yet implemented] */


#define MAX_TARGETS_PER_CONTROLLER 32
/* increasing this limit does no much harm, since the number of io_queries
   is normally very limited (you could blow up memory only by plugging in 
   _sufficiently enough_ adapter cards :@) */

typedef enum {
	query_sawtooth,          /* The well-known elevator strategy :-) */
	query_shortest_distance, /* now implemented */
	query_as_entered,        /* for chardevs; retrieval is in same order
				    than submission */
} io_strategy_t;

/* specify what to deliver */
struct io_constraint {
	long max_clusterlen;  /* in bytes */
	int max_chainlen;     /* max number of requests */
	io_strategy_t strategy;
	int (*can_merge)(struct io_request * first, struct io_request * snd);
	loff_t position_hint; /* position reached by last query_requests() */
	long   starv_jiffies; /* starvation resolvment */
	int    starv_retry;
	struct io_constraint_i _i;
};

struct io_query {
	struct io_target * targets[MAX_TARGETS_PER_CONTROLLER];
	struct io_constraint max[MAX_TARGETS_PER_CONTROLLER];
	int nr_targets;
	io_prio_t min_prio; /* only deliver requests with prio >= min_prio */

	/* private */
	struct io_query_i _i;
};

/* to be called by backend */

extern struct io_request * query_requests(struct io_query * query);
/* result is a cluster linked with clusterlink */

/* Mark a prefix of the request as completed, return whether complete */
extern inline int io_done(struct io_request * req, long len)
{
	req->status.errors = 0;
	req->req_offset += len;
	req->region.adr += len;
	req->cluster_len -= len;
	req->region.len -= len;
	return req->region.len <= 0;
}

/* tell that the request is in work by removing the head of the clusterlist */
extern inline struct io_request * process_request(struct io_request * first)
{
	struct io_request * tail = first->cluster_next;
	if(tail) {
		tail->cluster_len = first->cluster_len - first->region.len;
		first->cluster_len = first->region.len;
	}
	return tail;
}

extern void end_requests(struct io_request * first, int done);
/* signal completion of *all* requests belonging to the clusterlist,
   unconditionally. If done is set, all requests are regarded completed,
   so you need not call io_done() before in this case. */

extern struct io_request * head_done(struct io_request * first, long len);
/* automatic combination of io_done() with sequential end_requests() on
 * the head of the clusterlist.
   The uncompleted rest is returned. */


/* initialize the module */
extern void io_init(void);

/*************************************************************************/

/* Pre-defined allocation routines for io_requests,
 * added for convenience.
 * Freeing is done automatically.
 */
extern struct io_request * req_alloc(void);

extern inline struct io_request * req_get(struct io_request * original)
{
	atomic_inc(&original->front_count);
	return original;
}

/* end_requests() will call this automatically, so don't use it if
 * front_count has not been incremented.
 */
extern void req_put(struct io_request * del);



extern struct io_device * get_io_device(kdev_t dev, struct io_target * target, int max_access);

extern void put_io_device(struct io_device * dev);

#endif
