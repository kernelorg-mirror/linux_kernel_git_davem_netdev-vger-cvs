/* Internal representation of the ADT.
 * Please don't use this in any other file than io_req.c.
 */

#define MAX_IO_HASH 32 /* leave this at 32, it's optimal for our load */
#define MAX_IO_PRIO 3
#define MAX_DEV_HASH 64

#include <linux/ghash.h>
#include <asm/spinlock.h>

DEF_HASH_FUZZY_STRUCTS(req,MAX_IO_HASH,struct io_request)

DEF_HASH_STRUCTS(dev,MAX_DEV_HASH,struct io_device)

DEF_DLIST_LINK(enterlist)
DEF_DLIST_LINK(queuelist)
DEF_DLIST_LINK(priolist)

struct io_request_i {
	struct req_ptrs ptrs;
	enterlist_link    enterlink;
	priolist_link     priolink;
	struct io_queue * father;
	struct wait_queue * delay;
	int auto_dealloc;
};

struct io_queue {
	enterlist_anchor enteranchor;
	queuelist_link   queuelink;
	struct io_source * father;
};

struct io_source_i {
	queuelist_anchor queueanchor;
};

struct io_hash_table {
	struct req_table table;
	struct io_request * last;
};

/* Don't care of space too much, this is not used very often */
struct io_target_i {
	struct io_hash_table priotable[MAX_IO_PRIO];
	priolist_anchor prioanchor[MAX_IO_PRIO];
	spinlock_t lock;
	io_prio_t maxprio;
};

struct io_device_i {
	struct dev_ptrs ptrs;
};

struct io_query_i {
	int lasttarget;
};
