/* mbus.h:  Various defines for MBUS modules.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/* First the module type values. To find out which you have, just load
 * the mmu control register from ASI_M_MMUREG alternate adress space and
 * shift the value right 28 bits.
 */
/* IMPL field means the company which produced the chip. */
#define MBUS_VIKING        0x4   /* bleech, Texas Instruments Module */
#define MBUS_ROSS          0x1   /* Ross is nice */
#define MBUS_LSI           0x3   /* LSI Logics */
#define MBUS_FMI           0x0   /* Fujitsu Microelectronics Inc. */

/* Now the memory controller definitions */
#define MBUS_MEMCTL_MMC         0x1  /* This be the galaxy */
#define MBUS_MEMCTL_EMC         0x2
#define MBUS_MEMCTL_LMC         0x3
#define MBUS_MEMCTL_SMC         0x5  /* Heh, spam */

/* Ross Module versions */
#define ROSS_604_REV_CDE        0x0   /* revisions c, d, and e */
#define ROSS_604_REV_F          0x1   /* revision f */
#define ROSS_605                0xf   /* revision a, a.1, and a.2 */
#define ROSS_605_REV_B          0xe   /* revision b */

/* TI Viking Module versions */
#define VIKING_REV_12           0x1   /* Version 1.2 or SPARCclassic's CPU */
#define VIKING_REV_2            0x2   /* Version 2.1, 2.2, 2.3, and 2.4 */
#define VIKING_REV_30           0x3   /* Version 3.0 */

/* LSI Logics. */
#define LSI_L64815		0x0

/* Fujitsu */
#define FMI_AURORA		0x4   /* MB8690x */

/* For multiprocessor support we need to be able to obtain the CPU id and
 * the MBUS Module id.
 */

/* The CPU ID is encoded in the trap base register, 16 bits to the left of
 * bit zero, with 3 bits being significant.
 */
#define TBR_ID_SHIFT            0x16

extern inline int get_cpuid(void)
{
	register int retval;
	__asm__ __volatile__("rd %%tbr, %0\n\t"
			     "srl %0, %1, %0\n\t" :
			     "=r" (retval) :
			     "i" (TBR_ID_SHIFT));
	return (retval & 3);
}

extern inline int get_modid(void)
{
	return (get_cpuid() | 0x8);
}

	
