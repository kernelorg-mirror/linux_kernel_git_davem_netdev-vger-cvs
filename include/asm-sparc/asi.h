#ifndef _SPARC_ASI_H
#define _SPARC_ASI_H

/* asi.h:  Address Space Identifier values for the sparc.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 *
 * Pioneer work for sun4m: Paul Hatchman (paul@sfe.com.au)
 * Joint edition for sun4c+sun4m: Pete A. Zaitcev <zaitcev@ipmce.su>
 */

/* These are sun4c, beware on other architectures. Although things should
 * be similar under regular sun4's.
 */

#include <linux/config.h>

#define ASI_NULL1        0x0
#define ASI_NULL2        0x1

/* sun4c and sun4 control registers and mmu/vac ops */
#define ASI_CONTROL          0x2
#define ASI_SEGMAP           0x3
#define ASI_PTE              0x4
#define ASI_HWFLUSHSEG       0x5      /* These are to initiate hw flushes of the cache */
#define ASI_HWFLUSHPAGE      0x6
#define ASI_REGMAP           0x6      /* Top level segmaps on Sun4's with MUTANT MMU */
#define ASI_HWFLUSHCONTEXT   0x7


#define ASI_USERTXT      0x8
#define ASI_KERNELTXT    0x9
#define ASI_USERDATA     0xa
#define ASI_KERNELDATA   0xb

/* VAC Cache flushing on sun4c and sun4 */

#define ASI_FLUSHSEG     0xc      /* These are for "software" flushes of the cache */
#define ASI_FLUSHPG      0xd
#define ASI_FLUSHCTX     0xe

/* SPARCstation-5: only 6 bits are decoded. */
/* wo = Write Only, rw = Read Write;        */
/* ss = Single Size, as = All Sizes;        */
#define ASI_M_RES00        0x00
#define ASI_M_UNA01        0x01
#define ASI_M_UNA02        0x02
#define ASI_M_FLUSH_PROBE  0x03   /* Reference MMU Flush/Probe; rw, ss */
#define ASI_M_MMUREGS      0x04   /* MMU Registers; rw, ss */
#define ASI_M_UNA05        0x05
#define ASI_M_DIAGS        0x06   /* Reference MMU Diagnostics */
#define ASI_M_UNA07        0x07
#define ASI_M_USERTXT      0x08   /* Same as ASI_USERTXT; rw, as */
#define ASI_M_KERNELTXT    0x09   /* Same as ASI_KERNELTXT; rw, as */
#define ASI_M_USERDATA     0x0A   /* Same as ASI_USERDATA; rw, as */
#define ASI_M_KERNELDATA   0x0B   /* Same as ASI_KERNELDATA; rw, as */
#define ASI_M_TXTC_TAG     0x0C   /* Instruction Cache Tag; rw, ss */
#define ASI_M_TXTC_DATA    0x0D   /* Instruction Cache Data; rw, ss */
#define ASI_M_DATAC_TAG    0x0E   /* Data Cache Tag; rw, ss */
#define ASI_M_DATAC_DATA   0x0F   /* Data Cache Data; rw, ss */
#define ASI_M_FLUSH_PAGE   0x10   /* Flush I&D Cache Line (page); wo, ss */
#define ASI_M_FLUSH_SEG    0x11   /* Flush I&D Cache Line (seg); wo, ss */
#define ASI_M_FLUSH_REGION 0x12   /* Flush I&D Cache Line (region); wo, ss */
#define ASI_M_FLUSH_CTX    0x13   /* Flush I&D Cache Line (context); wo, ss */
#define ASI_M_FLUSH_USER   0x14   /* Flush I&D Cache Line (user); wo, ss */

#define ASI_M_BYPASS       0x20   /* Reference MMU bypass; rw, as */

#define ASI_M_DCDR         0x39   /* Data Cache Diagnostics Registerl rw, ss */

#ifndef __ASSEMBLY__

/* Better to do these inline with gcc __asm__ statements. */
unsigned ldb_sun4m_bypass(unsigned addr);
unsigned ldw_sun4m_bypass(unsigned addr);

extern __inline__ unsigned int
ldb_sun4m_bypass(unsigned int addr)
{
  unsigned int retval;

  __asm__("lduba [%2] %1, %0\n\t" :
          "=r" (retval) :
          "i" (ASI_M_BYPASS), "r" (addr));

  return retval;
}

extern __inline__ unsigned int
ldw_sun4m_bypass(unsigned int addr)
{
  unsigned int retval;

  __asm__("lda [%2] %1, %0\n\t" :
          "=r" (retval) :
          "i" (ASI_M_BYPASS), "r" (addr));

  return retval;
}

extern __inline__ void
stb_sun4m_bypass(unsigned char value, unsigned int addr)
{
  __asm__("stba %0, [%2] %1\n\t" : :
          "r" (value), "i" (ASI_M_BYPASS), "r" (addr) :
	  "memory");
}

extern __inline__ void
stw_sun4m_bypass(unsigned int value, unsigned int addr)
{
  __asm__("sta %0, [%2] %1\n\t" : :
          "r" (value), "i" (ASI_M_BYPASS), "r" (addr) :
	  "memory");
}

#endif /* !(__ASSEMBLY__) */


#endif /* _SPARC_ASI_H */
