/* vac.c:   Routines for flushing various amount of the Sparc VAC
 *          (virtual address cache) on the sun4c.
 *
 * Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/vac-ops.h>
#include <asm/page.h>

struct sun4c_vac_props sun4c_vacinfo;

/* Invalidate the entire sun4c VAC, it must be off at this point */
void
sun4c_flush_all(void)
{
	unsigned long begin, end;

	if(sun4c_vacinfo.on)
		panic("SUN4C: AIEEE, trying to invalidate vac while"
                      " it is on.");

	/* Clear 'valid' bit in all cache line tags */
	begin = AC_CACHETAGS;
	end = (AC_CACHETAGS + sun4c_vacinfo.num_bytes);
	while(begin < end) {
		__asm__ __volatile__("sta %%g0, [%0] %1\n\t" : :
				     "r" (begin), "i" (ASI_CONTROL));
		begin += sun4c_vacinfo.linesize;
	}
	return;
}

/* Flush all VAC entries for the current context */
void
sun4c_flush_context(void)
{
	unsigned long addr = 0;
	int flushes, offset;

	if(sun4c_vacinfo.do_hwflushes) {
		flushes = (sun4c_vacinfo.num_bytes >> PAGE_SHIFT);
		offset = PAGE_SIZE;
		do {
			sun4c_hwflush_context(addr);
			addr += offset;
		} while(--flushes);
	} else {
		flushes = (sun4c_vacinfo.num_bytes >>
			   sun4c_vacinfo.log2lsize);
		offset = sun4c_vacinfo.linesize;
		do {
			sun4c_swflush_context(addr);
			addr += offset;
		} while(--flushes);
	}

	return;
}

void
sun4c_flush_segment(unsigned long segment)
{
	unsigned long addr;
	int flushes, offset;

	addr = segment;
	if(sun4c_vacinfo.do_hwflushes) {
		offset = PAGE_SIZE;
		flushes = (sun4c_vacinfo.num_bytes >> PAGE_SHIFT);
		do {
			sun4c_hwflush_segment(addr);
			addr += offset;
		} while(flushes--);
	} else {
		offset = sun4c_vacinfo.linesize;
		flushes = (sun4c_vacinfo.num_bytes >>
			   sun4c_vacinfo.log2lsize);
		do {
			sun4c_swflush_segment(addr);
			addr += offset;
		} while(flushes--);
	}

	return;
}

void
sun4c_flush_page(unsigned long addr)
{
	if(sun4c_vacinfo.do_hwflushes) {
		sun4c_hwflush_page(addr);
	} else {
		int flushes, offset;

		flushes = (PAGE_SIZE >> sun4c_vacinfo.log2lsize);
		offset = sun4c_vacinfo.linesize;
		do {
			sun4c_swflush_page(addr);
			addr += offset;
		} while (--flushes);
	}

	return;
}
  
