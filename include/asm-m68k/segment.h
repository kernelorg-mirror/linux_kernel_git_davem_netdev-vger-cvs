#ifndef _M68K_SEGMENT_H
#define _M68K_SEGMENT_H

/* define constants */
/* Address spaces (FC0-FC2) */
#define USER_DATA     (1)
#define USER_PROGRAM  (2)
#define SUPER_DATA    (5)
#define SUPER_PROGRAM (6)
#define CPU_SPACE     (7)

#define USER_DS       ((mm_segment_t) { USER_DATA })
#define KERNEL_DS     ((mm_segment_t) { SUPER_DATA })

#ifndef __ASSEMBLY__

/*
 * Get/set the SFC/DFC registers for MOVES instructions
 */

static inline mm_segment_t get_fs(void)
{
	mm_segment_t _v;
	__asm__ ("movec %/dfc,%0":"=r" (_v.seg));
	return _v;
}

static inline mm_segment_t get_ds(void)
{
	/* return the supervisor data space code */
	return KERNEL_DS;
}

static inline void set_fs(mm_segment_t val)
{
	__asm__ __volatile__ ("movec %0,%/sfc\n\t"
			      "movec %0,%/dfc\n\t"
			      : /* no outputs */ : "r" (val.seg) : "memory");
}

static inline int segment_eq(mm_segment_t a, mm_segment_t b)
{
	return a.seg == b.seg;
}

#endif /* __ASSEMBLY__ */

#endif /* _M68K_SEGMENT_H */
