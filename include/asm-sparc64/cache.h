/*
 * include/asm-sparc64/cache.h
 */
#ifndef __ARCH_SPARC64_CACHE_H
#define __ARCH_SPARC64_CACHE_H

/* bytes per L1 cache line */
#define        L1_CACHE_BYTES		32 /* Two 16-byte sub-blocks per line. */

#define        L1_CACHE_ALIGN(x)       (((x)+(L1_CACHE_BYTES-1))&~(L1_CACHE_BYTES-1))

/* L2 Cache colouring, mostly straight forward on the Ultra.
 * We probably should size the cache at boot using OBP and
 * use a variable for this, but that might create a bit more
 * overhead than I'd be happy with.  512k is a nice number
 * to use anyways, and it doesn't make the page arrays too large.
 */
#define	L2_CACHE_COLOURING
#define	L2_COLOUR_NUM		64

/* Pages in L1 cache (the data cache on Harvard type setups). */
#define L1_CACHE_PAGES		2

#endif
