/* smp_lock.h: SMP locking primitives on Sparc.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC_SMPLOCK_H
#define __SPARC_SMPLOCK_H

#include <asm/smp.h>
#include <asm/bitops.h>
#include <asm/atops.h>
#include <asm/pgtable.h>

#ifdef __SMP__

/* The following acquire and release the master kernel global lock,
 * the idea is that the usage of this mechanmism becomes less and less
 * as time goes on, to the point where they are no longer needed at all
 * and can thus disappear.
 */

/* Do not fuck with this without consulting arch/sparc/lib/locks.S first! */
extern __inline__ void lock_kernel(void)
{
	register klock_t *lp asm("g1");
	register int proc asm("g5");
	lp = &kernel_flag; proc = smp_processor_id();
	__asm__ __volatile__("
	rd	%%psr, %%g3			! save_flags
	or	%%g3, %0, %%g4			! cli
	ldub	%1, %%g2			! get active_kernel_processor
	wr	%%g4, 0, %%psr			! write new flags
	nop; nop; nop;				! let the bits set
	cmp	%%g2, %%g5			! is AKP us
	be	2f				! yep
	 ldstub	[%%g1], %%g2			! test and set
	orcc	%%g2, 0x0, %%g0			! did we get it
	be	2f				! yep, it was clear before
	 mov	%%o7, %%g4			! sneak away ret_pc
	call	___spinlock_waitfor		! call busy wait stub
	 ldub	[%%g1], %%g2			! do first load for that code
1:	stb	%%g5, %1			! set AKP to us
2:	ld	%2, %%g2			! load kernel_counter
	add	%%g2, 1, %%g2			! increment
	st	%%g2, %2			! store it
	wr	%%g3, 0, %%psr			! restore_flags
	nop; nop; nop;				! let the bits set
"	: : "i" (PSR_PIL), "m" (active_kernel_processor), "m" (kernel_counter),
	    "r" (lp), "r" (proc)
	: "g2", "g3", "g4", "memory");
}

/* Release kernel global lock. */
extern __inline__ void unlock_kernel(void)
{
	if(kernel_counter == 0)
		panic("Bogus kernel counter.\n");
	__asm__ __volatile__("
	rd	%%psr, %%g3
	or	%%g3, %0, %%g4
	wr	%%g4, 0, %%psr
	nop; nop; nop;
	ld	%1, %%g2
	subcc	%%g2, 1, %%g2
	bne	1f
	 st	%%g2, %1
	stb	%4, %2
	stb	%%g0, %3
1:	wr	%%g3, 0, %%psr
	nop; nop; nop;
"	: : "i" (PSR_PIL), "m" (kernel_counter), "m" (active_kernel_processor),
	    "m" (kernel_flag), "r" (NO_PROC_ID)
	: "g2", "g3", "g4", "memory");
}

typedef unsigned char spinlock_t;

/* Simple spin lock operations.  There are two variants, one clears IRQ's
 * on the local processor, one does not.
 */
extern __inline__ void spin_lock(spinlock_t *lock)
{
	register spinlock_t *lp asm("g1");
	lp = lock;
	__asm__ __volatile__("
	ldstub	[%%g1], %%g2
	orcc	%%g2, 0x0, %%g0
	be	1f
	 mov	%%o7, %%g4
	call	___spinlock_waitfor
	 ldub	[%%g1], %%g2
1:"	: /* no outputs */
	: "r" (lp)
	: "g2", "g4", "memory");
}

extern __inline__ int spin_trylock(spinlock_t *lock)
{
	unsigned int result;

	__asm__ __volatile__("
	ldstub	[%1], %0
"	: "=r" (result) : "r" (lock) : "memory");

	return (result == 0);
}

extern __inline__ void spin_unlock(spinlock_t *lock)
{
	__asm__ __volatile__("stb	%%g0, [%0]" : : "r" (lock) : "memory");
}

/* These variants clear interrupts and return save_flags() style flags
 * to the caller when acquiring a lock.  To release the lock you must
 * pass the lock pointer as well as the flags returned from the acquisition
 * routine when releasing the lock.
 */
extern __inline__ unsigned long spin_lock_cli(spinlock_t *lock)
{
	spinlock_t *lp asm("g1");
	register unsigned long flags asm("g3");
	lp = lock;
	__asm__ __volatile__("
	rd	%%psr, %%g3
	or	%%g3, %1, %%g4
	wr	%%g4, 0, %%psr
	nop; nop; nop;
	ldstub	[%%g1], %%g2
	orcc	%%g2, 0x0, %%g0
	be	1f
	 mov	%%o7, %%g4
	call	__spinlock_waitfor
	 ldub	[%%g1], %%g2
1:"	: "=r" (flags)
	: "i" (PSR_PIL), "r" (lp)
	: "g2", "g4", "memory");
	return flags;
}

extern __inline__ unsigned long spin_trylock_cli(spinlock_t *lock)
{
	spinlock_t *lp asm("g1");
	register unsigned long flags asm("g3");
	lp = lock;
	__asm__ __volatile__("
	rd	%%psr, %%g3
	or	%%g3, %1, %%g4
	wr	%%g4, 0, %%psr
	nop; nop; nop;
	ldstub	[%%g1], %%g2
	orcc	%%g2, 0x0, %%g0
	be	1f
	 nop
	wr	%%g3, 0, %%psr
	nop; nop;
	mov	0, %%g3
1:"	: "=r" (flags)
	: "i" (PSR_PIL), "r" (lp)
	: "g2", "memory");
	return flags;
}

extern __inline__ void spin_unlock_restore(spinlock_t *lock, unsigned long flags)
{
	__asm__ __volatile__("
	wr	%1, 0, %%psr
	stb	%%g0, [%0]
	nop; nop;
"	: /* no outputs */
	: "r" (lock), "r" (flags)
	: "memory");
}

#endif /* !(__SPARC_SMPLOCK_H) */

#endif /* (__SMP__) */
