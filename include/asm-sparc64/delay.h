/* $Id: delay.h,v 1.1 1996-11-20 15:27:37 davem Exp $
 * delay.h: Linux delay routines on the V9.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu).
 */

#ifndef __SPARC64_DELAY_H
#define __SPARC64_DELAY_H

extern unsigned long loops_per_sec;

extern __inline__ void __delay(unsigned long loops)
{
	__asm__ __volatile__("cmp	%0, 0\n\t"
			     "1:\n\t"
			     "bne,pt	%xcc, 1b\n\t"
			     "subcc	%0, 1, %0\n"
			     : "=&r" (loops)
			     : "0" (loops));
}

extern __inline__ void udelay(unsigned long usecs)
{
	usecs *= 0x000010c6f7a0b5edUL;		/* 2**64 / 1000000 */
	__asm__ __volatile__("mulx	%1,%2,%0"
			     : "=r" (usecs)
			     : "r" (usecs), "r" (loops_per_sec));
	__delay(usecs);
}

extern __inline__ unsigned long muldiv(unsigned long a, unsigned long b, unsigned long c)
{
	return (a*b)/c;
}

#endif /* defined(__SPARC64_DELAY_H) */

