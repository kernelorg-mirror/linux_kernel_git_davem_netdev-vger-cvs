#ifndef _SPARC_CONTREGS_H
#define _SPARC_CONTREGS_H

/* contregs.h:  Addresses of registers in the ASI_CONTROL alternate address
 *              space. These are for the mmu's context register, etc.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/* 4 = sun4 (as in sun4 sysmaint student book), c = sun4c (according to davem) */

#define AC_IDPROM     0x00000000    /* 4  ID PROM, R/O, byte, 32 bytes                        */
#define AC_CONTEXT    0x30000000    /* 4c current mmu-context, handy for invalidate()'s ;-)   */
#define AC_SENABLE    0x40000000    /* 4c system dvma/cache enable, plus special reset poking */
#define AC_UDVMA_ENB  0x50000000    /* 4  Not used on Sun boards, byte                        */
#define AC_BUS_ERROR  0x60000000    /* 4  Cleared on read, byte. Probably same as sun4c.      */
#define AC_SYNC_ERR   0x60000000    /*  c what type of synchronous memory error happened      */
#define AC_SYNC_VA    0x60000004    /*  c what virtual address caused the error to occur      */
#define AC_ASYNC_ERR  0x60000008    /*  c what type of asynchronous mem-error happened        */
#define AC_ASYNC_VA   0x6000000c    /*  c what virtual address caused the async-err to happen */
#define AC_LEDS       0x70000000    /* 4  Zero turns on LEDs, byte                            */
#define AC_CACHETAGS  0x80000000    /* 4c direct access to the VAC cache, unused...           */
#define AC_CACHEDDATA 0x90000000    /*  c where the actual VAC cached data sits               */
#define AC_UDVMA_MAP  0xD0000000    /* 4  Not used on Sun boards, byte                        */
#define AC_VME_VECTOR 0xE0000000    /* 4  For non-Autovector VME, byte                        */
#define AC_BOOT_SCC   0xF0000000    /* 4  To bypass MMU and access Zilog 8530 on boot. byte.  */

/* SPARCstation-5. I changed Paul's names to the hardware guy's ones. --P3 */
#define AC_M_PCR      0x0000        /* 5  Processor Control Register */
#define AC_M_CTPR     0x0100        /* 5  Context Table Pointer Register  */
#define AC_M_CXR      0x0200        /* 5  Context Register */
#define AC_M_SFSR     0x0300        /* 5  Synchronous Fault Status Register */
#define AC_M_SFAR     0x0400        /* 5  Synchronous Fault Address Register */
#define AC_M_TRCR     0x1000        /* 5  TLB Replacement Control Register */
#define AC_M_SFSR_CLR 0x1300        /* 5  SFSR with clear on read */
#define AC_M_SFAR_CLR 0x1400        /* 5  SFAR with clear on read */

#endif /* _SPARC_CONTREGS_H */
