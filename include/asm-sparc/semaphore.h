#ifndef _SPARC_SEMAPHORE_H
#define _SPARC_SEMAPHORE_H

/* Dinky, good for nothing, just barely irq safe, Sparc semaphores. */

#ifdef __KERNEL__

#include <asm/atomic.h>

struct semaphore {
	atomic_t count;
	atomic_t waking;
	struct task_struct * owner;
	int depth;
	struct wait_queue * wait;
};

#define MUTEX ((struct semaphore) { ATOMIC_INIT(1), ATOMIC_INIT(0), NULL, 0, NULL })
#define MUTEX_LOCKED ((struct semaphore) { ATOMIC_INIT(0), ATOMIC_INIT(0), NULL, 1, NULL })

extern void __down(struct semaphore * sem);
extern int __down_interruptible(struct semaphore * sem);
extern void __up(struct semaphore * sem);

#define semaphore_owner(sem)	((sem)->owner)

#define sema_init(sem, val)	atomic_set(&((sem)->count), val)

#define wake_one_more(sem)	atomic_inc(&(sem)->waking)

static __inline__ int waking_non_zero(struct semaphore *sem, struct task_struct *tsk)
{
	int ret;
	int depth = sem->depth;

#ifdef __SMP__
	int tmp;

	__asm__ __volatile__("
		rd	%%psr, %%g1
		or	%%g1, %3, %0
		wr	%0, 0x0, %%psr
		nop; nop; nop;
1:		ldstub	[%2 + 3], %0
		tst	%0
		bne	1b
		ld	[%2], %0
		andn	%0, 0xff, %1
		subcc	%0, 0x1ff, %0
		bl,a	1f
		 mov	0, %0
		mov	%0, %1
		mov	1, %0
1:		st	%1, [%2]
		wr	%%g1, 0x0, %%psr
		nop; nop; nop\n" 
	: "=&r" (ret), "=&r" (tmp)
	: "r" (&sem->waking), "i" (PSR_PIL)
	: "g1", "memory", "cc");
#else
	__asm__ __volatile__("
		rd	%%psr, %%g1
		or	%%g1, %2, %0
		wr	%0, 0x0, %%psr
		nop; nop; nop;
		ld	[%1], %0
		subcc	%0, 1, %0
		bl,a	1f
		 mov	0, %0
		st	%0, [%1]
		mov	1, %0
1:		wr	%%g1, 0x0, %%psr
		nop; nop; nop\n" 
	: "=&r" (ret)
	: "r" (&sem->waking), "i" (PSR_PIL)
	: "g1", "memory", "cc");
#endif
	if (ret || (depth != 0 && semaphore_owner(sem) == tsk)) {
		sem->owner = tsk;
		barrier();
		sem->depth++;
		ret = 1;
	}
	return ret;
}

extern inline void down(struct semaphore * sem)
{
	register atomic_t *ptr asm("g1");
	register int increment asm("g2");

	ptr = (atomic_t *) __atomic_fool_gcc(sem);
	increment = 1;

	__asm__ __volatile__("
	mov	%%o7, %%g4
	call	___atomic_sub
	 add	%%o7, 8, %%o7
	tst	%%g2
	bl	2f
	 mov	1, %%g7
	st	%%g6, [%%g1 + 8]
	st	%%g7, [%%g1 + 12]
1:
	.subsection 2
2:	save	%%sp, -64, %%sp
	mov	%%g1, %%l1
	mov	%%g5, %%l5
	call	%3
	 mov	%%g1, %%o0
	mov	%%l1, %%g1
	ba	1b
	 restore %%l5, %%g0, %%g5
	.previous\n"
	: "=&r" (increment)
	: "0" (increment), "r" (ptr), "i" (__down)
	: "g3", "g4", "g7", "memory", "cc");
}

extern inline int down_interruptible(struct semaphore * sem)
{
	register atomic_t *ptr asm("g1");
	register int increment asm("g2");

	ptr = (atomic_t *) __atomic_fool_gcc(sem);
	increment = 1;

	__asm__ __volatile__("
	mov	%%o7, %%g4
	call	___atomic_sub
	 add	%%o7, 8, %%o7
	tst	%%g2
	bl	2f
	 mov	1, %%g7
	st	%%g6, [%%g1 + 8]
	st	%%g7, [%%g1 + 12]
	clr	%%g2
1:
	.subsection 2
2:	save	%%sp, -64, %%sp
	mov	%%g1, %%l1
	mov	%%g5, %%l5
	call	%3
	 mov	%%g1, %%o0
	mov	%%l1, %%g1
	mov	%%l5, %%g5
	ba	1b
	 restore %%o0, %%g0, %%g2
	.previous\n"
	: "=&r" (increment)
	: "0" (increment), "r" (ptr), "i" (__down_interruptible)
	: "g3", "g4", "g7", "memory", "cc");

	return increment;
}

extern inline void up(struct semaphore * sem)
{
	register atomic_t *ptr asm("g1");
	register int increment asm("g2");

	ptr = (atomic_t *) __atomic_fool_gcc(sem);
	increment = 1;

	__asm__ __volatile__("
	mov	%%o7, %%g4
	call	___atomic_add
	 add	%%o7, 8, %%o7
	tst	%%g2
	ble	2f
	 nop
1:
	.subsection 2
2:	tst	%3
	bg	1b
	 nop
	save	%%sp, -64, %%sp
	mov	%%g1, %%l1
	mov	%%g5, %%l5
	call	%4
	 mov	%%g1, %%o0
	mov	%%l1, %%g1
	ba	1b
	 restore %%l5, %%g0, %%g5
	.previous\n"
	: "=&r" (increment)
	: "0" (increment), "r" (ptr), "r" (--sem->depth), "i" (__up)
	: "g3", "g4", "g7", "memory", "cc");
}	

#endif /* __KERNEL__ */

#endif /* !(_SPARC_SEMAPHORE_H) */
