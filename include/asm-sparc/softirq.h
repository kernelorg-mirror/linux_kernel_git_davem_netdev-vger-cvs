/* softirq.h: 32-bit Sparc soft IRQ support.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC_SOFTIRQ_H
#define __SPARC_SOFTIRQ_H

#include <asm/hardirq.h>

/*
 * Software interrupts..
 */
#define get_active_bhs()	(bh_mask & bh_active)

#ifdef __SMP__

#include <asm/spinlock.h>

extern spinlock_t global_bh_lock;

extern inline void init_bh(int nr, void (*routine)(void))
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	bh_base[nr] = routine;
	bh_mask_count[nr] = 0;
	bh_mask |= 1 << nr;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

extern inline void mark_bh(int nr)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	bh_active |= (1 << nr);
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

/*
 * These use a mask count to correctly handle
 * nested disable/enable calls
 */
extern inline void disable_bh(int nr)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	bh_mask &= ~(1 << nr);
	bh_mask_count[nr]++;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

extern inline void enable_bh(int nr)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	if (!--bh_mask_count[nr])
		bh_mask |= 1 << nr;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

/*
 * start_bh_atomic/end_bh_atomic also nest
 * naturally by using a counter
 */
extern inline void start_bh_atomic(void)
{
	spin_lock_irq(&global_bh_lock);
	intr_count++;
	spin_unlock_irq(&global_bh_lock);
	synchronize_irq();
}

extern inline void end_bh_atomic(void)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	intr_count--;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

/* These are for irq's testing the lock */
static inline int softirq_trylock(void)
{
	int ret = 0;

	__cli();
	spin_lock(&global_bh_lock);
	if(!intr_count)
		intr_count = ret = 1;
	spin_unlock(&global_bh_lock);
	__sti();
	return ret;
}

static inline void softirq_endlock(void)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	intr_count--;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

static inline void clear_active_bhs(int x)
{
	unsigned long flags;

	spin_lock_irqsave(&global_bh_lock, flags);
	bh_active &= ~x;
	spin_unlock_irqrestore(&global_bh_lock, flags);
}

#else

#define softirq_trylock()	(intr_count ? 0 : ((intr_count=1),1))
#define softirq_endlock()	(intr_count = 0)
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
#define start_bh_atomic()	do { intr_count++; barrier(); } while(0)
#define end_bh_atomic()		do { barrier(); intr_count--; } while(0)

#endif /* __SMP__ */

#endif /* __SPARC_SOFTIRQ_H */
