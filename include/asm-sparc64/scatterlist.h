/* $Id: scatterlist.h,v 1.5 1998-12-11 12:08:09 davem Exp $ */
#ifndef _SPARC64_SCATTERLIST_H
#define _SPARC64_SCATTERLIST_H

#include <asm/page.h>

struct scatterlist {
    char *  address;    /* Location data is to be transferred to */
    char * alt_address; /* Location of actual if address is a 
			 * dma indirect buffer.  NULL otherwise */
    unsigned int length;

    __u32 dvma_address; /* A place to hang host-specific addresses at. */
};

#define ISA_DMA_THRESHOLD ((0xfe000000UL) + PAGE_OFFSET)

#endif /* !(_SPARC64_SCATTERLIST_H) */
