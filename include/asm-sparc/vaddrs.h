#ifndef _SPARC_VADDRS_H
#define _SPARC_VADDRS_H

/* asm-sparc/vaddrs.h:  Here will be define the virtual addresses at
 *                      which important I/O addresses will be mapped.
 *                      For instance the timer register virtual address
 *                      is defined here.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#define  TIMER_VADDR    0x3000   /* Next page after where the interrupt enable
				  * register gets mapped at boot.
				  */

/* DMA allocations */
#define  DMAREG_VADDR   0xfe000000  /* DMA control registers */
#define  DMATRANS_BEG   0xfff00000  /* Beginning of DVMA transfer area */
#define  DMATRANS_END   0xfffc0000  /* End of DVMA transfer area */

/* ESP allocations */
#define  ESPREG_VADDR   0xfe001000  /* ESP control registers */

#endif /* !(_SPARC_VADDRS_H) */
