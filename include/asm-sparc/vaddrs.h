#ifndef _SPARC_VADDRS_H
#define _SPARC_VADDRS_H

/* asm-sparc/vaddrs.h:  Here will be define the virtual addresses at
 *                      which important I/O addresses will be mapped.
 *                      For instance the timer register virtual address
 *                      is defined here.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/* I can see only one reason why we should have statically defined
 * mappings for devices and is the speedup improvements of not loading
 * a pointer and then the value in the assembly code
 */

#define  AUXIO_VADDR  (KERNBASE+0x2000) /* Auxiliary IO register */
#define  TIMER_VADDR  (KERNBASE+0x3000) /* Next page after where the interrupt enable
					 * register gets mapped at boot.
					 */

#define  IOBASE_VADDR   0xfe000000  /* Base for mapping pages */
#define  IOBASE_LEN     0x00400000  /* Length of the IO area */
#define  IOBASE_SUN4C_SEGMAP 100

#endif /* !(_SPARC_VADDRS_H) */
