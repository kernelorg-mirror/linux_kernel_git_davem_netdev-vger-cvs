/* softirq.h: 64-bit Sparc soft IRQ support.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC64_SOFTIRQ_H
#define __SPARC64_SOFTIRQ_H

#include <asm/hardirq.h>

/*
 * Software interrupts..
 */
#define get_active_bhs()	(bh_mask & bh_active)

#ifdef __SMP__
#error SMP not supported on sparc64 yet
#else

#define softirq_trylock()	(atomic_read(&intr_count) ? \
				0 : \
				((atomic_set(&intr_count,1)),1))
#define softirq_endlock()	(atomic_set(&intr_count, 0))
#define clear_active_bhs(x)	(bh_active &= ~(x))

extern inline void init_bh(int nr, void (*routine)(void))
{
	bh_base[nr] = routine;
	bh_mask_count[nr] = 0;
	bh_mask |= 1 << nr;
}

#define mark_bh(nr)		(bh_active |= (1 << (nr)))

/*
 * These use a mask count to correctly handle
 * nested disable/enable calls
 */
extern inline void disable_bh(int nr)
{
	bh_mask &= ~(1 << nr);
	bh_mask_count[nr]++;
}

extern inline void enable_bh(int nr)
{
	if (!--bh_mask_count[nr])
		bh_mask |= 1 << nr;
}

/*
 * start_bh_atomic/end_bh_atomic also nest
 * naturally by using a counter
 */
#define start_bh_atomic()	do { atoimc_inc(&intr_count); barrier(); } while(0)
#define end_bh_atomic()		do { barrier(); atomic_dec(&intr_count); } while(0)

#endif /* !(__SMP__) */

#endif /* !(__SPARC64_SOFTIRQ_H) */
