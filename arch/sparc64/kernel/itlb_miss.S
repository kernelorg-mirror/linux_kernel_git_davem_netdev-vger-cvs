/* $Id: itlb_miss.S,v 1.1 1996-12-26 10:48:22 davem Exp $
 * itlb_miss.S:	Instruction TLB miss code, this is included directly
 *              into the trap table.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

	/* We are in the MMU globals, %g7 contains the physical
	 * address of current->mm->pgd at all times.
	 */

itlb_miss:
	wrpr		%g0, ASI_PHYS_USE_EC, %asi
	ldxa		[%g0] ASI_IMMU, %g1
	sethi		%hi(0x1ff8), %g2
	srlx		%g1, 8, %g3
	or		%g2, %lo(0x1ff8), %g2
	and		%g3, %g2, %g3
	ldxa		[%g7 + %g3] %asi, %g5
	sllx		%g1, 2, %g4
	and		%g4, %g2, %g3
	ldxa		[%g5 + %g3] %asi, %g4
	ldxa		[%g0] ASI_ITLB_TSB_8KB_PTR, %g1
	srlx		%g1, 1, %g1
	and		%g1, %g2, %g3
	ldxa		[%g4 + %g3] %asi, %g2
	brlz,a,pt	%g2, 1f
	 stxa		%g2, [%g0] ASI_ITLB_DATA_IN
	ba,a,pt		sparc64_itlb_refbit_catch
1:
	retry

	nop; nop; nop; nop; nop; nop; nop; nop;
	nop; nop; nop; nop; nop;
