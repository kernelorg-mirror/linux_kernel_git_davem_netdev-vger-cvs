#ifndef _PPC_SCATTERLIST_H
#define _PPC_SCATTERLIST_H

#include <linux/config.h>

struct scatterlist {
    char *  address;    /* Location data is to be transferred to */
    char * alt_address; /* Location of actual if address is a 
			 * dma indirect buffer.  NULL otherwise */
    unsigned int length;
};

/* see arch/ppc/kernel/pci.c -- Cort */
extern unsigned long ISA_DMA_THRESHOLD;

#endif /* !(_PPC_SCATTERLIST_H) */
