#ifndef _PPC_SEMAPHORE_H
#define _PPC_SEMAPHORE_H

/*
 * SMP- and interrupt-safe semaphores..
 *
 * (C) Copyright 1996 Linus Torvalds
 * Adapted for PowerPC by Gary Thomas and Paul Mackerras
 */

#include <asm/atomic.h>
#include <asm/current.h>

/*
 * Semaphores are recursive: we allow the holder process
 * to recursively do down() operations on a semaphore that
 * the process already owns. In order to do that, we need
 * to keep a semaphore-local copy of the owner and the
 * "depth of ownership".
 *
 * NOTE! Nasty memory ordering rules:
 *  - "owner" and "owner_count" may only be modified once you hold the
 *    lock. 
 *  - "owner_count" must be written _after_ modifying owner, and
 *    must be read _before_ reading owner. There must be appropriate
 *    write and read barriers to enforce this.
 *
 * On the PPC, we use wmb (eieio) and rmb (sync) to enforce these
 * ordering rules.
 */

struct semaphore {
	atomic_t count;
	struct task_struct *owner;
	long owner_depth;
	atomic_t waking;
	struct wait_queue *wait;
};

#define semaphore_owner(sem)	((sem)->owner)
#define sema_init(sem, val)	atomic_set(&((sem)->count), (val))

#define MUTEX		((struct semaphore) \
			 { ATOMIC_INIT(1), 0, 0, ATOMIC_INIT(0), NULL })
#define MUTEX_LOCKED	((struct semaphore) \
			 { ATOMIC_INIT(0), 0, 1, ATOMIC_INIT(0), NULL })

extern void __down(struct semaphore * sem);
extern int  __down_interruptible(struct semaphore * sem);
extern void __up(struct semaphore * sem);

/*
 * These two (wake_one_more and waking_non_zero) _must_ execute
 * atomically wrt each other.
 *
 * This is trivially done with load_locked/store_cond,
 * i.e. load with reservation and store conditional on the ppc.
 */

static inline void wake_one_more(struct semaphore * sem)
{
	atomic_inc(&sem->waking);
}

static inline int waking_non_zero(struct semaphore *sem, struct task_struct *tsk)
{
	int ret, tmp;
	long owner_depth = sem->owner_depth;

	/* Atomic decrement sem->waking iff it is > 0 */
	__asm__ __volatile__(
		"1:	lwarx %1,0,%2\n"	/* tmp = sem->waking */
		"	cmpwi 0,%1,0\n"		/* test tmp */
		"	addic %1,%1,-1\n"	/* --tmp */
		"	ble- 2f\n"		/* exit if tmp was <= 0 */
		"	stwcx. %1,0,%2\n"	/* update sem->waking */
		"	bne- 1b\n"		/* try again if update failed*/
		"	li %0,1\n"		/* ret = 1 */
		"2:"
		: "=r" (ret), "=&r" (tmp)
		: "r" (&sem->waking), "0" (0)
		: "cr0", "memory");

	ret |= ((owner_depth != 0) & (sem->owner == tsk));
	if (ret) {
		sem->owner = tsk;
		wmb();
		++sem->owner_depth;
	}

	return ret;
}

extern inline void down(struct semaphore * sem)
{
	if (atomic_dec_return(&sem->count) >= 0) {
		sem->owner = current;
		wmb();
		sem->owner_depth = 1;
		mb();
	} else
		__down(sem);
}

extern inline int down_interruptible(struct semaphore * sem)
{
	int ret = 0;

	if (atomic_dec_return(&sem->count) >= 0) {
		sem->owner = current;
		wmb();
		sem->owner_depth = 1;
		mb();
	} else
		ret = __down_interruptible(sem);
	return ret;
}

extern inline void up(struct semaphore * sem)
{
	int depth = --sem->owner_depth;

	wmb();
	if (atomic_inc_return(&sem->count) <= 0 && depth == 0)
		__up(sem);
}	

#endif /* !(_PPC_SEMAPHORE_H) */
