#ifndef __ASM_SOFTIRQ_H
#define __ASM_SOFTIRQ_H

/*
 * Software interrupts..
 */
#define get_active_bhs()	(bh_mask & bh_active)
#define clear_active_bhs(x)	atomic_clear_mask((x),&bh_active)

extern inline void init_bh(int nr, void (*routine)(void))
{
	bh_base[nr] = routine;
	bh_mask_count[nr] = 0;
	bh_mask |= 1 << nr;
}

extern inline void mark_bh(int nr)
{
	set_bit(nr, &bh_active);
}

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
extern inline void start_bh_atomic(void)
{
#ifdef __SMP__
	atomic_inc(&intr_count);
	synchronize_irq();
#else
	atomic_inc(&intr_count);
	barrier();
#endif
}

extern inline void end_bh_atomic(void)
{
#ifdef __SMP__
	atomic_dec(&intr_count);
#else
	barrier();
	atomic_dec(&intr_count);
#endif
}

#ifdef __SMP__

/* These are for the irq's testing the lock */
static inline int softirq_trylock(void)
{
	atomic_inc(&intr_count);
	if (atomic_read(&intr_count) != 1) {
		atomic_dec(&intr_count);
		return 0;
	}
	return 1;
}

#define softirq_endlock()	atomic_dec(&intr_count)

#else

/* These are for the irq's testing the lock */
#define softirq_trylock()	(atomic_read(&intr_count) ? \
				0 : \
				((atomic_set(&intr_count,1)),1))
#define softirq_endlock()	(atomic_set(&intr_count, 0))

#endif

#endif
