/*
 * $Id: locks.c,v 1.1 1997/09/10 20:23:52 cort Exp $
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
if(!--stuck) { ll_printk("???_lock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", lock, cpu, caller, lock->owner_pc & ~3, lock->owner_pc & 3); stuck = INIT_STUCK; }

void _spin_lock(spinlock_t *lock)
{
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
}

int _spin_trylock(spinlock_t *lock)
{
	unsigned long val;
	unsigned long caller;
	int cpu = smp_processor_id();
	
	__asm__ __volatile__("mr %0,31" : "=r" (caller));
	/* try expensive atomic load/store to get lock */
	__asm__ __volatile__("10:lwarx %0,0,%1 \n\t"
			     "stwcx. %2,0,%1 \n\t"
			     "bne- 10b \n\t"
			     : "=r" (val) : "r" (&(lock->lock)), "r" (1) );
	if(!val) {
		/* We got it, record our identity for debugging. */
		lock->owner_pc = (cpu & 3) | (caller & ~3);
	}
        return val == 0;
}

void _spin_unlock(spinlock_t *lock)
{
	lock->owner_pc = 0;
	__asm__ __volatile__("stw %1,%0":: "m" (&(lock->lock)), "r" (0) : "memory");
}

void _spin_lock_irq(spinlock_t *lock)
{
	unsigned long caller;
	unsigned long val;
	int cpu = smp_processor_id();
	int stuck = INIT_STUCK;

	__cli();
	__asm__ __volatile__("mr %0,31" : "=r" (caller));
again:
	__asm__ __volatile__("10:lwarx %0,0,%1 \n\t"
			     "stwcx. %2,0,%1 \n\t"
			     "bne- 10b \n\t"
			     : "=r" (val) : "r" (&(lock->lock)), "r" (1) );
	if(val) {
		while(lock->lock) {
			STUCK;
			barrier();
		}
		goto again;
	}
	lock->owner_pc = (cpu & 3) | (caller & ~3);
}

void _spin_unlock_irq(spinlock_t *lock)
{
	lock->owner_pc = 0;
	__asm__ __volatile__("stw %1,%0":: "m" (&(lock->lock)), "r" (0) : "memory");
	__sti();
}

/* Caller macro does __save_and_cli(flags) for us. */
void _spin_lock_irqsave(spinlock_t *lock)
{
	unsigned long caller;
	unsigned long val;
	int cpu = smp_processor_id();
	int stuck = INIT_STUCK;

	__asm__ __volatile__("mr %0,31" : "=r" (caller));
again:
	__asm__ __volatile__("10:lwarx %0,0,%1 \n\t"
			     "stwcx. %2,0,%1 \n\t"
			     "bne- 10b \n\t"
			     : "=r" (val) : "r" (&(lock->lock)), "r" (1) );
	if(val) {
		while(lock->lock) {
			STUCK;
			barrier();
		}
		goto again;
	}
	lock->owner_pc = (cpu & 3) | (caller & ~3);
}

void _spin_unlock_irqrestore(spinlock_t *lock)
{
	lock->owner_pc = 0;
	__asm__ __volatile__("stw %1,%0":: "m" (&(lock->lock)), "r" (0) : "memory");
}

#undef INIT_STUCK
#define INIT_STUCK 100000000

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("read_lock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", rw, cpu, caller, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

void _read_lock(rwlock_t *rw)
{
}

#undef INIT_STUCK
#define INIT_STUCK 100000000

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("read_unlock(%p) CPU#%d stuck at %08lx, owner PC(%08lx):CPU(%lx)\n", rw, cpu, caller, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

void _read_unlock(rwlock_t *rw)
{
	rw->lock = 0;
}

void _write_lock(rwlock_t *rw)
{
}

void _write_unlock(rwlock_t *rw)
{
	rw->lock = 0;
}

void _read_lock_irq(rwlock_t *rw)
{
}

void _read_unlock_irq(rwlock_t *rw)
{
	rw->lock = 0;
}

void _write_lock_irq(rwlock_t *rw)
{
}

void _write_unlock_irq(rwlock_t *rw)
{
	rw->lock = 0;
}

/* Caller does __save_and_cli(flags) for us. */
void _read_lock_irqsave(rwlock_t *rw)
{
}

void _read_unlock_irqrestore(rwlock_t *rw)
{
	rw->lock = 0;
}

/* Caller does __save_and_cli(flags) for us. */
void _write_lock_irqsave(rwlock_t *rw)
{
}

void _write_unlock_irqrestore(rwlock_t *rw)
{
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
