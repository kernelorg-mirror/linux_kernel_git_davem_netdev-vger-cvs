/*
 * $Id: locks.c,v 1.4 1997/09/20 06:02:08 cort Exp $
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
if(!--stuck) { ll_printk("spin_lock(%p) CPU#%d nip %08lx\n", lock, cpu, nip); stuck = INIT_STUCK; }

void _spin_lock(spinlock_t *lock)
{
	unsigned long nip;
	unsigned long val;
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
		: "r" (&(lock->lock)), "r" ( (cpu&3)|(nip&~3L) ) );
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
	__asm__ __volatile__(
		"stw %1, 0(%0)"
		:: "r" (&(lp->lock)), "r" (0)
		: "memory");
}
		
#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("_read_lock(%p) CPU#%d\n", rw, cpu, rw->owner_pc & ~3, rw->owner_pc & 3); stuck = INIT_STUCK; }

/*
 * Just like x86, implement read-write locks as a 32-bit counter
 * with the high bit (sign) being the "write" bit.
 * -- Cort
 */
void _read_lock(rwlock_t *rw)
{
	unsigned long stuck = INIT_STUCK;
	int cpu = smp_processor_id();

again:	
	/* get our read lock in there */
	atomic_inc((atomic_t *) &(rw)->lock);
	if ( (signed long)((rw)->lock) < 0) /* someone has a write lock */
	{
		/* turn off our read lock */
		atomic_dec((atomic_t *) &(rw)->lock);
		/* wait for the write lock to go away */
		while ((signed long)((rw)->lock) < 0)
			STUCK;
		/* try to get the read lock again */
		goto again;
	}
}

void _read_unlock(rwlock_t *rw)
{
	atomic_dec((atomic_t *) &(rw)->lock);
}

#undef STUCK
#define STUCK \
if(!--stuck) { ll_printk("write_lock(%p) CPU#%d lock %x)\n", rw, cpu,rw->lock); stuck = INIT_STUCK; }

void _write_lock(rwlock_t *rw)
{
	unsigned long stuck = INIT_STUCK;
	int cpu = smp_processor_id();

again:	
	if ( test_and_set_bit(31,&(rw)->lock) ) /* someone has a write lock */
	{
		while ( (rw)->lock & (1<<31) ) /* wait for write lock */
			STUCK;
		goto again;
	}
	
	if ( (rw)->lock & ~(1<<31)) /* someone has a read lock */
	{
		/* clear our write lock and wait for reads to go away */
		clear_bit(31,&(rw)->lock);
		while ( (rw)->lock & ~(1<<31) )
			STUCK;
		goto again;
	}
}

void _write_unlock(rwlock_t *rw)
{
	clear_bit(31,&(rw)->lock);
}

void __lock_kernel(void)
{
}

void __unlock_kernel(void)
{
}



