/* $Id: dtlb_prot.S,v 1.1 1996-12-26 11:46:50 davem Exp $
 * dtlb_prot.S:	Fast TLB protection trap processing.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

dtlb_prot:
	wrpr		%g0, ASI_PHYS_USE_EC, %asi
	ldxa		[%g0] ASI_DMMU, %g1
	sethi		%hi(0x1ff8), %g2
	srlx		%g1, 8, %g3
	or		%g2, %lo(0x1ff8), %g2
	and		%g3, %g2, %g3
	ldxa		[%g7 + %g3] %asi, %g5
	sllx		%g1, 2, %g4
	and		%g4, %g2, %g3
	ldxa		[%g5 + %g3] %asi, %g4
	ldxa		[%g0] ASI_DMMU_TSB_8KB_PTR, %g1
	srlx		%g1, 1, %g1
	and		%g1, %g2, %g3
	ldxa		[%g4 + %g3] %asi, %g2
	andcc		%g2, _PAGE_WRITE, %g0
	be,pnt		sparc64_dtlb_fault
	 or		%g2, (_PAGE_WRITE|_PAGE_W|_PAGE_MODIFIED|_PAGE_ACCESSED), %g2

	/* Blamo... */
	stxa		%g2, [%g4 + %g3] %asi
	stxa		%g2, [%g0] ASI_DTLB_DATA_IN
	retry

	nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop; nop;
