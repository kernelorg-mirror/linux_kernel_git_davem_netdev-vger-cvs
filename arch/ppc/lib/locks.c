/*
 * $Id: locks.c,v 1.2 1997/09/14 17:15:33 cort Exp $
 *
 * Locks for smp ppc 
 * 
 * Written by Cort Dougan (cort@cs.nmt.edu)
 */


#include <linux/kernel.h>
#include <linux/sched.h>
#include <asm/processor.h>
#include <asm/system.h>
#include <asm/spinlock.h>

#undef INIT_STUCK
#define INIT_STUCK 100000000

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("spin_lock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", lock, cpu, caller, lock->owner_pc & ~3, lock->owner_pc & 3); stuck = INIT_STUCK; }

void _spin_lock(spinlock_t *lock)
{
#if 0	
	unsigned long caller;
	unsigned long val;
	int cpu = smp_processor_id();
	int stuck = INIT_STUCK;

	__asm__ __volatile__("mr %0,31" : "=r" (caller));
again:
	/* try expensive atomic load/store to get lock */
	__asm__ __volatile__("10:lwarx %0,0,%1 \n\t"
			     "stwcx. %2,0,%1 \n\t"
			     "bne- 10b \n\t"
			     : "=r" (val) : "r" (&(lock->lock)), "r" (1) );
	if(val) {
		/* try cheap load until it's free */
		while(lock->lock) {
			STUCK;
			barrier();
		}
		goto again;
	}
	lock->owner_pc = (cpu & 3) | (caller & ~3);
#endif	
}

void _spin_unlock(spinlock_t *lock)
{
	lock->owner_pc = 0;
	__asm__ __volatile__("stw %1,%0":: "m" (&(lock->lock)), "r" (0) : "memory");
}

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("_read_lock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", rw, cpu, caller, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

void _read_lock(rwlock_t *rw)
{
}


#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("read_unlock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", rw, cpu, caller, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

void _read_unlock(rwlock_t *rw)
{
	rw->lock = 0;
}

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("write_lock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", rw, cpu, caller, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

void _write_lock(rwlock_t *rw)
{
}

void _write_unlock(rwlock_t *rw)
{
	rw->owner_pc = 0;
	barrier();
	rw->lock = 0;
}

void __lock_kernel(void)
{
	ll_printk("__lock_kernel()\n");
}

void __unlock_kernel(void)
{
	ll_printk("__unlock_kernel()\n");
}
