/* $Id: scatterlist.h,v 1.2 1997-03-23 03:57:05 davem Exp $ */
#ifndef _SPARC64_SCATTERLIST_H
#define _SPARC64_SCATTERLIST_H

#include <asm/page.h>

struct scatterlist {
    char *  address;    /* Location data is to be transferred to */
    char * alt_address; /* Location of actual if address is a 
			 * dma indirect buffer.  NULL otherwise */
    unsigned int length;

    char * dvma_address; /* A place to hang host-specific addresses at. */
};

#define ISA_DMA_THRESHOLD ((0xe0000000) + PAGE_OFFSET)

#endif /* !(_SPARC64_SCATTERLIST_H) */
