#ifndef _SPARC_BITOPS_H
#define _SPARC_BITOPS_H

#include <asm/system.h>

/*
 * Copyright 1995, David S. Miller (davem@caip.rutgers.edu).
 */


/* Set bit 'nr' in 32-bit quantity at address 'addr' where bit '0'
 * is in the highest of the four bytes and bit '31' is the high bit
 * within the first byte. Sparc is BIG-Endian. Unless noted otherwise
 * all bit-ops return 0 if bit was previously clear and != 0 otherwise.
 */

/* For now, the sun4c implementation will disable and enable traps
 * in order to insure atomicity. Things will have to be different
 * for sun4m (ie. SMP) no doubt.
 */

extern __inline__ unsigned int set_bit(unsigned int nr, void *vaddr)
{
        int retval;
        unsigned char *addr = (unsigned char *)vaddr;
	unsigned char mask;
        unsigned long flags;

        addr += nr >> 3;
        mask = 1 << (nr & 0x7);
	save_flags(flags);
	cli();
        retval = (mask & *addr) != 0;
        *addr |= mask;
	restore_flags(flags);
        return retval;

}

extern __inline__ unsigned int clear_bit(unsigned int nr, void *vaddr)
{
        int retval;
        unsigned char *addr = (unsigned char *)vaddr;
	unsigned char mask;
        unsigned long flags;

        addr += nr >> 3;
        mask = 1 << (nr & 0x7);
	save_flags(flags);
	cli();
        retval = (mask & *addr) != 0;
        *addr &= ~mask;
	restore_flags(flags);
        return retval;

}

extern __inline__ unsigned int change_bit(unsigned int nr, void *vaddr)
{
        int retval;
        unsigned char *addr = (unsigned char *)vaddr;
	unsigned char mask;
        unsigned long flags;

        addr += nr >> 3;
        mask = 1 << (nr & 0x7);
	save_flags(flags);
	cli();
        retval = (mask & *addr) != 0;
        *addr ^= mask;
	restore_flags(flags);
        return retval;

}

/* The following routine need not be atomic. */

extern __inline__ unsigned int test_bit(int nr, void *vaddr)
{
        unsigned char mask;
        unsigned char *addr = (unsigned char *)vaddr;

        addr += nr >> 3;
        mask = 1 << (nr & 0x7);
        return ((mask & *addr) != 0);

}

/* There has to be a faster way to do this, sigh... */

extern __inline__ unsigned long ffz(unsigned long word)
{
  register unsigned long cnt;

  cnt = 0;

  __asm__ __volatile__("or %%g0, %1, %%g2\n\t"
		       "1: and %%g2, 0x1, %%g1\n\t"
		       "srl %%g2, 0x1, %%g2\n\t"
		       "cmp %%g1, 0\n\t"
		       "bne,a 1b\n\t"
		       "add %0, 0x1, %0\n\t" :
		       "=r" (cnt) :
		       "r" (word) :
		       "g1", "g2");

  return cnt;
}

/* find_next_zero_bit() finds the first zero bit in a bit string of length
 * 'size' bits, starting the search at bit 'offset'. This is largely based
 * on Linus's ALPHA routines, which are pretty portable BTW.
 */

extern __inline__ unsigned long find_next_zero_bit(void *addr, unsigned long size, unsigned long offset)
{
  unsigned long *p = ((unsigned long *) addr) + (offset >> 6);
  unsigned long result = offset & ~31UL;
  unsigned long tmp;

  if (offset >= size)
    return size;
  size -= result;
  offset &= 31UL;
  if (offset) 
    {
      tmp = *(p++);
      tmp |= ~0UL >> (32-offset);
      if (size < 32)
	goto found_first;
      if (~tmp)
	goto found_middle;
      size -= 32;
      result += 32;
    }
  while (size & ~32UL) 
    {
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

/* Linus sez that gcc can optimize the following correctly, we'll see if this
 * holds on the Sparc as it does for the ALPHA.
 */

#define find_first_zero_bit(addr, size) \
        find_next_zero_bit((addr), (size), 0)


#endif /* defined(_SPARC_BITOPS_H) */

