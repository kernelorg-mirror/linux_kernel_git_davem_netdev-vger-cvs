/*
 * include/asm-i386/cache.h
 */
#ifndef __ARCH_I386_CACHE_H
#define __ARCH_I386_CACHE_H

/*
 *	Dont screw up user programs that happen to pull these in. In fact
 *	keep them right out of namespace
 */


#ifdef __KERNEL__
/* bytes per L1 cache line */
#if    CPU==586 || CPU==686
#define        L1_CACHE_BYTES  32
#else
#define        L1_CACHE_BYTES  16
#endif

#define        L1_CACHE_ALIGN(x)       (((x)+(L1_CACHE_BYTES-1))&~(L1_CACHE_BYTES-1))

/*             L2 Cache colouring. */
/*             =================== */

#if	CPU==386
/* Assume 386s do _not_ have an external cache. */
#undef	L2_CACHE_COLOURING
#elif	CPU==486
/* Assume a small colour for 486's.
 * Some have 2 or 4-way caches, reducing the colour.
 */
#define	L2_CACHE_COLOURING
#define	L2_COLOUR_NUM		16

/* Pages in L1 cache (the data cache on Harvard type setups). */
#define L1_CACHE_PAGES		4

#elif	CPU==586 || CPU==686
/* Assume a 256K, direct-mapped, cache.
 * ((256*1024)/PAGE_SIZE = 64).
 * For 512K systems increase to 128. */
#define	L2_CACHE_COLOURING
#define	L2_COLOUR_NUM		64

/* Pages in L1 cache (the data cache on Harvard type setups). */
#define L1_CACHE_PAGES		8

#else
#error	Add L2 cache definition for your processor.
#endif
#endif

/*
 *	The Linux vm layer isnt capable of handling this feature
 *	without making smaller (<128Mbyte) boxes useless for many
 *	jobs. Turn it off until someone looks into it further - be this
 *	before or after 2.2
 */

#undef L1_CACHE_COLOURING
#undef L2_CACHE_COLOURING
#endif
