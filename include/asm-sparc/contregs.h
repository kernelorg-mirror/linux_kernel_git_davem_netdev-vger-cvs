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

/* s = presents on Swift, h = HyperSPARC, v = Viking */
#define AC_M_PCR      0x0000        /* shv Processor Control Register */
#define AC_M_CTPR     0x0100        /* shv Context Table Pointer Register  */
#define AC_M_CXR      0x0200        /* shv Context Register */
#define AC_M_SFSR     0x0300        /* shv Synchronous Fault Status Register */
#define AC_M_SFAR     0x0400        /* shv Synchronous Fault Address Register */
#define AC_M_AFSR     0x0500        /*  hv Asynchronous Fault Status Register */
#define AC_M_AFAR     0x0600        /*  hv Asynchronous Fault Address Register */
#define AC_M_RESET    0x0700        /*  hv Reset Register  Aieee! */
#define AC_M_RPR      0x1000        /*  hv Root Pointer Register */
#define AC_M_TSUTRCR  0x1000        /* s   TLB Replacement Control Reg on Tsunami */
#define AC_M_IAPTP    0x1100        /*  hv Instruction Access PTP */
#define AC_M_DAPTP    0x1200        /*  hv Data Access PTP */
#define AC_M_ITR      0x1300        /*  hv Index Tag Register */
#define AC_M_TRCR     0x1400        /*  hv TLB Replacement Control Register */
#define AC_M_SFSRX    0x1300        /* s   Synchronous Fault Status Register prim */
#define AC_M_SFARX    0x1400        /* s   Synchronous Fault Address Register prim */
#define AC_M_RPR1     0x1500        /*  h  Root Pointer Register (entry 2) */
#define AC_M_IAPTP1   0x1600        /*  h  Instruction Access PTP (entry 2) */
#define AC_M_DAPTP1   0x1700        /*  h  Data Access PTP (entry 2) */

#endif /* _SPARC_CONTREGS_H */
