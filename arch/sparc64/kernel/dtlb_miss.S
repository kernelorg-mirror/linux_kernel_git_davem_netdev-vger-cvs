/* $Id: dtlb_miss.S,v 1.2 1996-12-26 17:52:04 davem Exp $
 * dtlb_miss.S:	Data TLB miss code, this is included directly
 *              into the trap table.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

	/* We are in the MMU globals, %g7 contains the physical
	 * address of current->mm->pgd at all times.
	 */

dtlb_miss:
	wrpr		%g0, ASI_PHYS_USE_EC, %asi
	rdpr		%tstate, %g1
	andcc		%g1, TSTATE_PRIV, %g0
	bne,pnt		%xcc, 3f
	 ldxa		[%g0] ASI_DMMU, %g1

1:	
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
	brlz,a,pt	%g2, 2f
	 stxa		%g2, [%g0] ASI_DTLB_DATA_IN
	ba,a,pt		%xcc, sparc64_dtlb_refbit_catch
2:
	retry

3:
	srax		%g1, 19, %g2
	cmp		%g2, -1
	be,pnt		%xcc, 1b
	 sethi		%uhi(_PAGE_VALID | _PAGE_SZ4MB), %g4
	sllx		%g1, 23, %g1
	sllx		%g4, 32, %g4
	or		%g4, (_PAGE_CP | _PAGE_CV | _PAGE_P | _PAGE_W | _PAGE_G), %g4
	srlx		%g1, 41, %g1
	or		%g4, %g1, %g1
	stxa		%g1, [%g0] ASI_DTLB_DATA_IN
	retry
