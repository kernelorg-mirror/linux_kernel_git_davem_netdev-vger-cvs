/* $Id: irq.h,v 1.2 1997-03-25 03:58:30 davem Exp $
 * irq.h: IRQ registers on the 64-bit Sparc.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

/* XXX Write the sun5 specific code... XXX */

#ifndef _SPARC64_IRQ_H
#define _SPARC64_IRQ_H

#include <linux/linkage.h>

#include <asm/system.h>     /* For NCPUS */

#define NR_IRQS    15

extern void disable_irq(unsigned int);
extern void enable_irq(unsigned int);
extern void init_timers(void (*lvl10_irq)(int, void *, struct pt_regs *));

#ifdef __SMP__
extern void (*set_cpu_int)(int, int);
extern void (*clear_cpu_int)(int, int);
extern void (*set_irq_udt)(int);
#endif

extern int request_fast_irq(unsigned int irq, void (*handler)(int, void *, struct pt_regs *), unsigned long flags, __const__ char *devname);

extern __inline__ void set_softint(unsigned long bits)
{
	/* XXX FIX BINUTILS... -DaveM */
	__asm__ __volatile__("wr	%0, 0x0, %%asr20"
			     : /* No outputs */
			     : "r" (bits));
}

extern __inline__ void clear_softint(unsigned long bits)
{
	/* XXX FIX BINUTILS... -DaveM */
	__asm__ __volatile__("wr	%0, 0x0, %%asr21"
			     : /* No outputs */
			     : "r" (bits));
}

extern __inline__ unsigned long get_softint(void)
{
	unsigned long retval;

	/* XXX FIX BINUTILS... -DaveM */
	__asm__ __volatile__("rd	%%asr22,%0"
			     : "=r" (retval));
	return retval;
}

#endif
