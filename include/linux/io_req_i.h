/* Internal representation of the ADT.
 * Please don't use this in any other file than io_req.c.
 */

#define MAX_IO_HASH 32 /* leave this at 32, it's optimal for our load */
#define MAX_IO_PRIO 3
#define MAX_DEV_HASH 64

#include <linux/ghash.h>
#include <asm/spinlock.h>

DEF_FUZZY_STRUCTS(req,MAX_IO_HASH,struct io_request,loff_t)
DEF_HASH_STRUCTS(dev,MAX_DEV_HASH,struct io_device)

DEF_DLIST_LINK(queuelist)
DEF_DLIST_LINK(priolist)

struct io_request_i {
	priolist_link     priolink;
	struct req_ptrs   ptrs;
	struct wait_queue * delay;
	int auto_dealloc;
};

struct io_queue {
	priolist_anchor enteranchor;
	queuelist_link   queuelink;
};

struct io_source_i {
	queuelist_anchor queueanchor;
};

struct io_anchors {
	priolist_anchor  prioanchor;
	struct req_table hashtable;
};

struct io_target_i {
	struct io_anchors anchor[MAX_IO_PRIO];
	spinlock_t lock;
	io_prio_t maxprio;
};

struct io_device_i {
	struct dev_ptrs ptrs;
	int nr_submitted;
	struct wait_queue * delay;
};

struct io_constraint_i {
	int starv_counter;
};

struct io_query_i {
	int lasttarget;
};
