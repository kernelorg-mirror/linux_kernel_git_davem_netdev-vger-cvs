/*
 * include/asm-ppc/cache.h
 */
#ifndef __ARCH_PPC_CACHE_H
#define __ARCH_PPC_CACHE_H

/* bytes per L1 cache line */
#define        L1_CACHE_BYTES  32      
#define        L1_CACHE_ALIGN(x)       (((x)+(L1_CACHE_BYTES-1))&~(L1_CACHE_BYTES-1))

/*             L2 Cache colouring. */
/*             =================== */

#define L1_CACHE_PAGES		8
/*
 * 750 has a 2-way on-chip L2 up to 1M
 * 128b line size (64b for 256k or 512k).
 * Other chips vary.
 * -- Cort
 *
 * Assume a 256K, direct-mapped, cache.
 * ((256*1024)/PAGE_SIZE = 64).
 * For 512K systems increase to 128. 
 * 
 */
#define	L2_CACHE_COLOURING
#define	L2_COLOUR_NUM		64

#endif
