/* internal representation of the ADT */

#define MAX_IO_HASH 32 /* leave this at 32, it's optimal for our load */
#define MAX_IO_PRIO 5
#define MAX_DEV_HASH 64

#ifndef NULL
#define NULL 0
#endif

#include <linux/ghash.h>
#include <asm/spinlock.h>

DEF_HASH_FUZZY_STRUCTS(req,MAX_IO_HASH,struct io_request)

DEF_HASH_STRUCTS(dev,MAX_DEV_HASH,struct io_device)

struct io_request_i {
	struct req_ptrs ptrs;
	struct io_queue * father;
	struct io_request * next_req;
	struct io_request * prev_req;
	struct wait_queue * delay;
	int auto_dealloc;
};

struct io_queue {
	struct io_request * anchor_queue;
	struct io_source * father;
	struct io_queue * next_queue;
	struct io_queue * prev_queue;
};

struct io_source_i {
	struct io_queue * latest_queue;
};

struct io_hash_table {
	struct req_table table;
};

/* Don't care of space too much, this is not used very often */
struct io_device_i {
	struct io_hash_table priotable[MAX_IO_PRIO];
	struct dev_ptrs ptrs;
	spinlock_t lock;
};

struct io_query_i {
	int lastdevice;
};
