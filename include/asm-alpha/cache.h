/*
 * include/asm-alpha/cache.h
 */
#ifndef __ARCH_ALPHA_CACHE_H
#define __ARCH_ALPHA_CACHE_H

#include <linux/config.h>


/* Bytes per L1 (data) cache line.  Both EV4 and EV5 are write-through,
   read-allocate, direct-mapped, physical. */
#define L1_CACHE_BYTES     32
#define L1_CACHE_ALIGN(x)  (((x)+(L1_CACHE_BYTES-1))&~(L1_CACHE_BYTES-1))

/* Level N, N>1, cache colouring.  Hmm, EV5 choices: colour the Scache,
   the Bcache, or both.  Bcache is probably the win, so we go with that
   for now.  TODO: Consider ignoring the real L1 cache and telling the
   allocator the L2 is the L1.  */

/* Most systems have at least 1M board cache.  I think.  Mine do, anyway.  */

#define L2_CACHE_COLOURING
#define L2_COLOUR_NUM      128

#ifdef CONFIG_ALPHA_EV5
/* 21164 and 21164a have 8k Dcache, and 96k Scache, so 1 or 12 depending 
   on how we are planning to optimize.  */
#define L1_CACHE_PAGES     1
#else
/* Hmm 21064 has 8k Dcache; 21064a has 16k.  I don't know what 21066 has.
   Go with 21064a definition, since I'm gessing those are most common?  */
#define L1_CACHE_PAGES     2
#endif

#endif
