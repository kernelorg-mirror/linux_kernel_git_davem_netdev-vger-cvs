/* $Id: ttable.S,v 1.2 1996-12-26 11:47:09 davem Exp $
 * ttable.S: Sparc V9 Trap Table(s) with SpitFire extensions.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

	.globl	start, _start
	.globl	sparc64_ttable_tl0, sparc64_ttable_tl1
_start:
start:
sparc64_ttable_tl0:
tl0_resv0:	BOOT_KERNEL
tl0_por:	BAD_TRAP(0x1)
tl0_wdr:	BAD_TRAP(0x2)
tl0_xir:	BAD_TRAP(0x3)
tl0_sir:	BAD_TRAP(0x4)
tl0_rse:	BAD_TRAP(0x5)
tl0_resv1:	BAD_TRAP(0x6)
tl0_resv2:	BAD_TRAP(0x7)
tl0_iax:	/* 16 instructions */
tl0_iae:	/* 48 instructions */
tl0_ill:	TRAP(do_ill)
tl0_privop:	/* 120 instructions */
tl0_fpdis:	TRAP(do_fpdis)
tl0_fpieee:	TRAP(do_fpieee)
tl0_fpother:	TRAP(do_fpother)
tl0_tof:	TRAP(do_tof)
tl0_cwin:	CLEAN_WINDOW
tl0_div0:	/* 16 instructions */
tl0_dax:	/* 16 instructions */
tl0_dae:	/* 16 instructions */
tl0_mna:	TRAP(do_mna)
tl0_lddfmna:	TRAP(do_lddfmna)
tl0_stdfmna:	TRAP(do_stdfmna)
tl0_privact:	TRAP(do_privact)
tl0_irq1:	TRAP_IRQ(do_irq, 1)
tl0_irq2:	TRAP_IRQ(do_irq, 2)
tl0_irq3:	TRAP_IRQ(do_irq, 3)
tl0_irq4:	TRAP_IRQ(do_irq, 4)
tl0_irq5:	TRAP_IRQ(do_irq, 5)
tl0_irq6:	TRAP_IRQ(do_irq, 6)
tl0_irq7:	TRAP_IRQ(do_irq, 7)
tl0_irq8:	TRAP_IRQ(do_irq, 8)
tl0_irq9:	TRAP_IRQ(do_irq, 9)
tl0_irq10:	TRAP_IRQ(do_irq, 10)
tl0_irq11:	TRAP_IRQ(do_irq, 11)
tl0_irq12:	TRAP_IRQ(do_irq, 12)
tl0_irq13:	TRAP_IRQ(do_irq, 13)
tl0_irq14:	TRAP_IRQ(do_irq, 14)
tl0_irq15:	TRAP_IRQ(do_irq, 15)
tl0_resv3:	BAD_TRAP(0x50) BAD_TRAP(0x51) BAD_TRAP(0x52) BAD_TRAP(0x53)
tl0_resv4:	BAD_TRAP(0x54) BAD_TRAP(0x55) BAD_TRAP(0x56) BAD_TRAP(0x57)
tl0_resv5:	BAD_TRAP(0x58) BAD_TRAP(0x59) BAD_TRAP(0x5a) BAD_TRAP(0x5b)
tl0_resv6:	BAD_TRAP(0x5c) BAD_TRAP(0x5d) BAD_TRAP(0x5e) BAD_TRAP(0x5f)
tl0_ivec:	TRAP(do_ivec)
tl0_paw:	TRAP(do_paw)
tl0_vaw:	TRAP(do_vaw)
tl0_cee:	TRAP(do_cee)
tl0_iamiss:
#include	"itlb_miss.S"
tl0_damiss:
#include	"dtlb_miss.S"
tl0_daprot:
#include	"dtlb_prot.S"

