/* linux/include/udma.h, Robert Kaiser (rkaiser@sysgo.de)
 * Copyright (c) 1997 by Robert Kaiser.
 *
 * This is a set of routines to support scatter/gather DMA directly
 * from/to buffers in user-space memory.
 *
 */

#ifndef __LINUX_UDMA_H
#define __LINUX_UDMA_H

#include <linux/types.h>

/* structure of a scatter/gather list entry: */
struct udma_sglist {
	void         *address;	/* physical address */
	unsigned int size;		/* size of chunk    */
};

extern int udma_lock(void *user_address, size_t size);
extern int udma_unlock(void *user_address, size_t size);
extern int udma_build_sglist(void *user_address, size_t size,
           int sglist_length, struct udma_sglist *sglist, size_t *pbytes_mapped);

#endif __LINUX_UDMA_H
