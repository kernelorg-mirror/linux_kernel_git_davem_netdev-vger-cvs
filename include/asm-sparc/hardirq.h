/* hardirq.h: 32-bit Sparc hard IRQ support.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC_HARDIRQ_H
#define __SPARC_HARDIRQ_H

#include <linux/tasks.h>

extern unsigned int local_irq_count[NR_CPUS];
#define in_interrupt()	(local_irq_count[smp_processor_id()] != 0)
#define hardirq_depth()	(local_irq_count[smp_processor_id()])

#ifndef __SMP__

#define hardirq_trylock(cpu)	((cpu)==0)
#define hardirq_endlock(cpu)	do { } while(0)

#define hardirq_enter(cpu)	(local_irq_count[cpu]++)
#define hardirq_exit(cpu)	(local_irq_count[cpu]--)

#define synchronize_irq()	do { } while(0)

#else

#include <asm/spinlock.h>
#include <asm/system.h>
#include <asm/smp.h>

extern unsigned char global_irq_holder;
extern spinlock_t global_irq_lock;
extern spinlock_t global_irq_mutex;
extern unsigned volatile int global_irq_count;

static inline void release_irqlock(int cpu)
{
	if(global_irq_holder == (unsigned char) cpu) {
		global_irq_holder = NO_PROC_ID;
		global_irq_lock = 0;
	}
}

static inline void hardirq_enter(int cpu)
{
	++local_irq_count[cpu];
	spin_lock(&global_irq_mutex);
	++global_irq_count;
	spin_unlock(&global_irq_mutex);
}

static inline void hardirq_exit(int cpu)
{
	spin_lock(&global_irq_mutex);
	--global_irq_count;
	spin_unlock(&global_irq_mutex);
	--local_irq_count[cpu];
}

static inline int hardirq_trylock(int cpu)
{
	unsigned long flags;
	int ret = 0;

	__save_flags(flags);
	__cli();
	if(spin_trylock(&global_irq_lock)) {
		spin_lock(&global_irq_mutex);
		if(!global_irq_count) {
			ret = global_irq_count = 1;
			++local_irq_count[cpu];
		}
		spin_unlock(&global_irq_mutex);
		spin_unlock(&global_irq_lock);
	}
	if(ret)
		__sti();
	else
		__restore_flags(flags);
	return ret;
}

static inline void hardirq_endlock(int cpu)
{
	__cli();
	hardirq_exit(cpu);
	__sti();
}

extern void synchronize_irq(void);

#endif /* __SMP__ */

#endif /* __SPARC_HARDIRQ_H */
