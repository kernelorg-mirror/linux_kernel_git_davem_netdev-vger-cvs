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

#define  TIMER_VADDR  0xf8003000 /* Next page after where the interrupt enable
				  * register gets mapped at boot.
				  */

#define  IOBASE_VADDR   0xfe000000  /* Base for mapping pages */
#define  IOBASE_LEN     0x00400000  /* Length of the IO area */

#endif /* !(_SPARC_VADDRS_H) */
