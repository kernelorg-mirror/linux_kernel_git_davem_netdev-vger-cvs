/* bitops.h: Bit twiddling, 101...
 *
 * Copyright 1995, David S. Miller (davem@caip.rutgers.edu).
 *
 * Portions derived from Peter Zaitcev's contributions to the
 * ext2 filesystem utilities.
 */

#ifndef _SPARC_BITOPS_H
#define _SPARC_BITOPS_H

#include <asm/system.h>

extern __inline__ int set_bit(int nr, void *addr)
{
	int		mask, retval, flags;
	unsigned long	*ADDR = (unsigned long *) addr;

	ADDR += nr >> 5;
	mask = 1 << (nr & 31);
	save_flags(flags); cli();
	retval = ((mask & *ADDR) != 0);
	*ADDR |= mask;
	restore_flags(flags);
	return retval;
}

extern __inline__ int clear_bit(int nr, void *addr)
{
	int		mask, retval, flags;
	unsigned long	*ADDR = (unsigned long *) addr;

	ADDR += nr >> 5;
	mask = 1 << (nr & 31);
	save_flags(flags); cli();
	retval = ((mask & *ADDR) != 0);
	*ADDR &= ~mask;
	restore_flags(flags);
	return retval;
}

extern __inline__ int change_bit(int nr, void *addr)
{
	int		mask, retval, flags;
	unsigned long	*ADDR = (unsigned long *) addr;

	ADDR += nr >> 5;
	mask = 1 << (nr & 31);
	save_flags(flags); cli();
	retval = ((mask & *ADDR) != 0);
	*ADDR ^= mask;
	restore_flags(flags);
	return retval;
}

/* The following need not be atomic. */
extern __inline__ unsigned int test_bit(int nr, void *addr)
{
	int			mask;
	const unsigned long	*ADDR = (const unsigned long *) addr;

	ADDR += nr >> 5;
	mask = 1 << (nr & 31);
	return ((mask & *ADDR) != 0);
}

extern __inline__ unsigned long ffz(unsigned long word)
{
	register unsigned long bnum = 0;

	__asm__ __volatile__("andcc %1, 1, %%g0\n\t"
			     "be 2f\n\t"
			     "1: srl %1, 1, %1\n\t"
			     "andcc %1, 1, %%g0\n\t"
			     "bne 1b\n\t"
			     "add %0, 1, %0\n\t"
			     "2: \n\t" :
			     "=&r" (bnum), "=&r" (word) :
			     "0" (bnum), "1" (word));

	return bnum;
}

/* find_next_zero_bit() finds the first zero bit in a bit string of length
 * 'size' bits, starting the search at bit 'offset'. This is largely based
 * on Linus's ALPHA routines, which are pretty portable BTW.
 */

extern __inline__ int find_next_zero_bit(void *addr, int size, int offset)
{
	unsigned long *p = ((unsigned long *) addr) + (offset >> 5);
	unsigned long result = offset & ~31UL;
	unsigned long tmp;

	if (offset >= size)
		return size;
	size -= result;
	offset &= 31UL;
	if (offset) {
		tmp = *(p++);
		tmp |= ~0UL >> (32-offset);
		if (size < 32)
			goto found_first;
		if (~tmp)
			goto found_middle;
		size -= 32;
		result += 32;
	}
	while (size & ~32UL) {
		if (~(tmp = *(p++)))
			goto found_middle;
		result += 32;
		size -= 32;
	}
	if (!size)
		return result;
	tmp = *p;

found_first:
	tmp |= ~0UL << size;
found_middle:
	return result + ffz(tmp);
}

#define find_first_zero_bit(addr, size) \
        find_next_zero_bit((addr), (size), 0)

#endif /* defined(_SPARC_BITOPS_H) */
