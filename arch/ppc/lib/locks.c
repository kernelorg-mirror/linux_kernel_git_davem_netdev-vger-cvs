/*
 * $Id: locks.c,v 1.3 1997/09/19 07:17:41 cort Exp $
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
	unsigned long nip;
	int cpu = smp_processor_id();
	int stuck = INIT_STUCK;
	
	__asm__ __volatile__("1010: \n\t"
			     "lis %0,1010b@h \n\t"
			     "ori %0,%0,1010b@l \n\t"
			     : "=r" (nip));
again:	
	/* try expensive atomic load/store to get lock */
	__asm__ __volatile__(
		"10: \n\t"
		"lwarx %0,0,%1 \n\t"
		"stwcx. %2,0,%1 \n\t"
		"bne- 10b \n\t"
		: "=r" (val)
		: "r" (&(lock->lock)), "r" ( (cpu&3)|(nip&~3L);
	if(val) {
		/* try cheap load until it's free */
		while(lock->lock) {
			STUCK;
			barrier();
		}
		goto again;
	}
}


void _spin_unlock(spinlock_t *lp)
{
	lp->owner_pc = 0;		 	 	
 	__asm__ __volatile__("stw %1, 0(%0)": 	 	
			     :"r" (&(lp->lock)), 	
			     "r" (0) : "memory");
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
}

void __unlock_kernel(void)
{
}
