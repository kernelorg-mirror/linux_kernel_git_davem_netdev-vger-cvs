#ifndef __SPARC_DELAY_H
#define __SPARC_DELAY_H

extern unsigned long loops_per_sec;

/*
 * Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu).
 *
 * Delay quick inlined code using 'loops_per_second' which is
 * calculated in calibrate_delay() in main.c (ie. BogoMIPS :-)
 */

extern __inline__ void __delay(unsigned int loops)
{
  __asm__ __volatile__("\n1:\tcmp %0, 0\n\t"
		       "bne,a 1b\n\t"
		       "sub %0, 1, %0\n": "=&r" (loops) : "0" (loops));
}

/* udelay(usecs) is used for very short delays up to 1 millisecond. */
/* On the Sparc (both sun4c and sun4m) we have a free running usec counter
 * available thats already running.
 */

extern volatile unsigned int *master_l10_counter;

extern __inline__ void udelay(unsigned int usecs)
{
	unsigned int ccnt;

	if(!master_l10_counter)
		/* oops, timer not initialized yet */
		return;

	ccnt=*master_l10_counter;
	for(usecs+=1; usecs!=0; usecs--, ccnt=*master_l10_counter)
		while(*master_l10_counter==ccnt)
			; /* spin */

	return;
}

/* calibrate_delay() wants this... */

extern __inline__ unsigned long muldiv(unsigned long a, unsigned long b, unsigned long c)
{
	return ((a*b)/c);
}

#endif /* defined(__SPARC_DELAY_H) */

