/* $Id: string.h,v 1.21 1996-09-07 19:02:09 davem Exp $
 * string.h: External definitions for optimized assembly string
 *           routines for the Linux Kernel.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC_STRING_H__
#define __SPARC_STRING_H__

#define __HAVE_ARCH_BCOPY
#define __HAVE_ARCH_MEMMOVE
#define __HAVE_ARCH_MEMCPY

#define __HAVE_ARCH_MEMSET

#if 0 /* Planning stage, part 1. */
#define memset(s, c, count) 							\
({										\
	extern void *bzero_page(void *s);					\
	extern void *bzero_2048(void *s);					\
	extern void *bzero_1024(void *s);					\
	extern void *bzero_512(void *s);					\
	extern void *__memset(void *,int,__kernel_size_t);			\
	void *retval;								\
										\
	/* Don't worry, gcc optimizes all this shit completely away. */		\
	if((__builtin_constant_p(c)) && c == 0) {				\
		if(__builtin_constant_p(count)) {				\
			if(count == 4096)					\
				retval = bzero_page(s);				\
			else if(count == 2048)					\
				retval = bzero_2048(s);				\
			else if(count == 1024)					\
				retval = bzero_1024(s);				\
			else if(count == 512)					\
				retval = bzero_512(s);				\
			else							\
				retval = bzero_variable(s, 0, count);		\
		} else {							\
			retval = __memset(s, 0, count);				\
		}								\
	} else {								\
		retval = __memset(s, c, count);					\
	}									\
										\
	retval;									\
})
#endif

#define __HAVE_ARCH_STRLEN

#if 0 /* Planning stage, page 2. */
#define __HAVE_ARCH_STRNCMP

#define strncmp(s, d, count)							\
({										\
	extern int __strncmp(const char *, const char *, __kernel_size_t);	\
	int retval;								\
										\
	/* Again, GCC knows what we are trying to do. */			\
	if(!count || !(retval = (s[0] - d[0])))					\
		if(count < 2 || !(retval = (s[1] - d[1])))			\
			if(count < 3 || !(retval = (s[2] - d[2])))		\
				retval = __strncmp(s, d, count);		\
	retval;									\
})		
#endif

#if 0 /* Planning stage, part 3. */
#define __HAVE_ARCH_MEMSCAN

#define memscan(addr, c, size)							\
({										\
	extern void *__memscan_zero(void *addr, size_t size);			\
	extern void *__memscan_generic(void *addr, int c, size_t size);		\
	void *retval;								\
										\
	if(__builtin_constant_p(c) && !c)					\
		retval = __memscan_zero(addr, size);				\
	else									\
		retval = __memscan_generic(addr, c, size);			\
										\
	retval;									\
})

#endif

#endif /* !(__SPARC_STRING_H__) */
