/* atomic.h: These really suck for now.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __ARCH_SPARC_ATOMIC__
#define __ARCH_SPARC_ATOMIC__

#ifdef __SMP__
#include <asm/smp.h>
#include <asm/smp_lock.h>
#endif

#ifdef __SMP__

extern volatile unsigned char atom_flag;

extern __inline__ void ALOCK_ACQUIRE(void)
{
	while(ldstub(&atom_flag)) {
		/* XXX STBAR needed here? XXX */
		do {
#ifdef __SMP_PROF__		
			smp_spins[smp_processor_id()]++;
#endif			
		} while(atom_flag);
	}
	/* XXX STBAR needed here? XXX */
	/* Got it. */
}

extern __inline__ void ALOCK_RELEASE(void)
{
	atom_flag = 0;
	/* XXX STBAR needed here? XXX */
}
#else
#define ALOCK_ACQUIRE()
#define ALOCK_RELEASE()
#endif

typedef int atomic_t;

static __inline__ void atomic_add(atomic_t i, atomic_t *v)
{
	unsigned long flags;

	save_flags(flags); cli();
	ALOCK_ACQUIRE();
	*v += i;
	ALOCK_RELEASE();
	restore_flags(flags);
}

static __inline__ void atomic_sub(atomic_t i, atomic_t *v)
{
	unsigned long flags;

	save_flags(flags); cli();
	ALOCK_ACQUIRE();
	*v -= i;
	ALOCK_RELEASE();
	restore_flags(flags);
}

static __inline__ int atomic_sub_and_test(atomic_t i, atomic_t *v)
{
	unsigned long flags, result;

	save_flags(flags); cli();
	ALOCK_ACQUIRE();
	*v -= i;
	result = (*v == 0);
	ALOCK_RELEASE();
	restore_flags(flags);
	return result;
}

static __inline__ void atomic_inc(atomic_t *v)
{
	atomic_add(1, v);
}

static __inline__ void atomic_dec(atomic_t *v)
{
	atomic_sub(1, v);
}

static __inline__ int atomic_dec_and_test(atomic_t *v)
{
	return atomic_sub_and_test(1, v);
}

#endif /* !(__ARCH_SPARC_ATOMIC__) */
