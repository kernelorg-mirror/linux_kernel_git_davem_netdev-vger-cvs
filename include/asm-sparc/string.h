/* $Id: string.h,v 1.25 1996-09-30 20:51:47 davem Exp $
 * string.h: External definitions for optimized assembly string
 *           routines for the Linux Kernel.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __SPARC_STRING_H__
#define __SPARC_STRING_H__

/* Really, userland/ksyms should not see any of this stuff. */

#if defined(__KERNEL__) && !defined(EXPORT_SYMTAB)

/* First the mem*() things. */
#define __HAVE_ARCH_BCOPY
#define __HAVE_ARCH_MEMMOVE
#define __HAVE_ARCH_MEMCPY
extern void *__memcpy(void *,const void *,__kernel_size_t);

extern inline void *__constant_memcpy(void *to, const void *from, __kernel_size_t n)
{
	extern void __copy_1page(void *, const void *);

	if(n <= 32) {
		__builtin_memcpy(to, from, n);
	} else {
		switch(n) {
		case 4096:
			__copy_1page(to, from);
			break;
		default:
			__memcpy(to, from, n);
			break;
		}
	}
	return to;
}

extern inline void *__nonconstant_memcpy(void *to, const void *from, __kernel_size_t n)
{
	__memcpy(to, from, n);
	return to;
}

#undef memcpy
#define memcpy(t, f, n) \
(__builtin_constant_p(n) ? \
 __constant_memcpy((t),(f),(n)) : \
 __nonconstant_memcpy((t),(f),(n)))

#define __HAVE_ARCH_MEMSET
extern void *__memset(void *,int,__kernel_size_t);

extern inline void *__constant_c_and_count_memset(void *s, char c, size_t count)
{
	extern void *bzero_1page(void *);
	extern void *__bzero(void *, int, size_t);

	if(!c) {
		if(count == 4096)
			bzero_1page(s);
		else
			__bzero(s, 0, count);
	} else {
		__memset(s, c, count);
	}
	return s;
}

extern inline void *__constant_c_memset(void *s, char c, size_t count)
{
	extern void *__bzero(void *, int, size_t);

	if(!c)
		__bzero(s, 0, count);
	else
		__memset(s, c, count);
	return s;
}

#undef memset
#define memset(s, c, count) \
(__builtin_constant_p(c) ? (__builtin_constant_p(count) ? \
                            __constant_c_and_count_memset((s), (c), (count)) : \
                            __constant_c_memset((s), (c), (count))) \
                         : __memset((s), (c), (count)))

#define __HAVE_ARCH_MEMSCAN

#undef memscan
#define memscan(__arg0, __char, __arg2)						\
({										\
	extern void *__memscan_zero(void *, size_t);				\
	extern void *__memscan_generic(void *, int, size_t);			\
	void *__retval, *__addr = (__arg0);					\
	size_t __size = (__arg2);						\
										\
	if(__builtin_constant_p(__char) && !(__char))				\
		__retval = __memscan_zero(__addr, __size);			\
	else									\
		__retval = __memscan_generic(__addr, (__char), __size);		\
										\
	__retval;								\
})

#define __HAVE_ARCH_MEMCMP
extern inline int memcmp(const void *dest, const void *src, __kernel_size_t count)
{
	extern int __memcmp(const void *, const void *, __kernel_size_t);
	const char *__dest = (const char *) dest;
	const char *__src = (const char *) src;
	int __retval;

	switch(count) {
	case 0:
		__retval = 0;
		break;
	case 1:
		__retval = (__src[0] - __dest[0]);
		break;
	case 2:
		__retval = (__src[0] - __dest[0]);
		if(!(__retval))
			__retval = (__src[1] - __dest[1]);
		break;
	case 3:
		__retval = (__src[0] - __dest[0]);
		if(!(__retval)) {
			__retval = (__src[1] - __dest[1]);
			if(!(__retval))
				__retval = (__src[2] - __dest[2]);
		}
		break;
	default:
		__retval = (__src[0] - __dest[0]);
		if(!(__retval)) {
			__retval = (__src[1] - __dest[1]);
			if(!(__retval)) {
				__retval = (__src[2] - __dest[2]);
				if(!(__retval))
					__retval =
						__memcmp((__dest+3),
							 (__src+3),
							 (count-3));
			}
		}
		break;
	};

	return __retval;
}

/* Now the str*() stuff... */
#define __HAVE_ARCH_STRLEN

#define __HAVE_ARCH_STRNCMP

#undef strncmp
#define strncmp(__arg0, __arg1, __arg2)						\
({										\
	extern int __strncmp(const char *, const char *, __kernel_size_t);	\
	const char *__src = (__arg0);						\
	const char *__dest = (__arg1);						\
	__kernel_size_t __count = (__arg2);					\
	int __retval;								\
										\
	switch(__count) {							\
	case 0: __retval = 0; break;						\
	case 1: __retval = (__src[0] - __dest[0]); break;			\
	case 2: __retval = (__src[0] - __dest[0]);				\
		if(!(__retval) && __src[0])					\
		  __retval = (__src[1] - __dest[1]);				\
		break;								\
	case 3: __retval = (__src[0] - __dest[0]);				\
		if(!(__retval) && __src[0]) {					\
		  __retval = (__src[1] - __dest[1]);				\
		  if(!(__retval) && __src[1])					\
		    __retval = (__src[2] - __dest[2]);				\
		}								\
		break;								\
	default:								\
		__retval = (__src[0] - __dest[0]);				\
		if(!(__retval) && __src[0]) {					\
		  __retval = (__src[1] - __dest[1]);				\
		  if(!(__retval) && __src[1]) {					\
		    __retval = (__src[2] - __dest[2]);				\
		    if(!(__retval) && __src[2])					\
		      __retval = __strncmp((__src+3),(__dest+3),(__count-3));	\
		  }								\
		}								\
		break;								\
	};									\
										\
	__retval;								\
})

#endif /* (__KERNEL__) && !(_KSYMS_INTERNEL) */

#endif /* !(__SPARC_STRING_H__) */
