/* slowtlb.S: Make it work first, then make it fast.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/pstate.h>
#include <asm/ptrace.h>
#include <asm/spitfire.h>
#include <asm/page.h>
#include <asm/pgtable.h>

#ifndef DAVEM_DELETE_ME_WHEN_DONE_CODING
	/* Tag Target is:
	 *
	 * --------------------------------------------------
	 * | 0 0 0 | Context | RESERVED |   VADDR<63:22>    |
	 * --------------------------------------------------
	 *  63   61 60     48 47      42 41                0
	 *
	 * DTLB 8KB PTR is:
	 *
	 * -----------------------------------------------
	 * | TSB Base<63:13+N> | VADDR<21+N:13> | 0x0000 |
	 * -----------------------------------------------
	 *  63             13+N 21+N          13 12     0
	 *
	 * Virtual Address is:
	 *
	 * ---------------------------------------------------------------------
	 * | inv bits |  PGD offset  |  PMD offset  | PTE offset | page offset |
	 * ---------------------------------------------------------------------
	 *  63      43 42          33 32          23 22        13 12          0
	 */
#endif

	.globl	dtlb_miss_slow
dtlb_miss_slow:
	/* Debugging. */
	clr	%g1; clr %g2; clr %g3; clr %g4;
	sethi	%uhi(KERNBASE), %g5
	or	%g5, %ulo(KERNBASE), %g5
	sllx	%g5, 32, %g5
	sethi	%hi(phys_base), %g7
	or	%g7, %lo(phys_base), %g7
	ldx	[%g7 + %g5], %g7
	set	swapper_pg_dir, %g5
	add	%g5, %g7, %g7

	sethi		%hi(0x1ff8), %g2
	or		%g2, %lo(0x1ff8), %g2

	mov	TLB_TAG_ACCESS, %g5
	ldxa	[%g5] ASI_DMMU, %g1

	srlx	%g1, PAGE_SHIFT, %g1
	sllx	%g1, PAGE_SHIFT, %g1

	srlx	%g1, 30, %g3		/* PGD offset ptr diff */
	and	%g3, %g2, %g3
	ldxa	[%g7 + %g3] ASI_PHYS_USE_EC, %g5

	srlx	%g1, 20, %g3		/* PMD offset ptr diff */
	and	%g3, %g2, %g3
	ldxa	[%g5 + %g3] ASI_PHYS_USE_EC, %g4

	srlx	%g1, 10, %g3
	and	%g3, %g2, %g3
	ldxa	[%g4 + %g3] ASI_PHYS_USE_EC, %g5

	stxa	%g5, [%g0] ASI_DTLB_DATA_IN
	retry

#if 0 /* Doesn't work... */
	/* First, fetch tag target. */
	ldxa		[%g0] ASI_DMMU, %g1

	/* Mask off everything except for Virtual Address field,
	 * and put it in the proper place.
	 */
	sllx		%g1, 22, %g1

	/* Check for kernel mapping. */
	brlz,pn		%g1, dtlb_miss_slow_kernel
	 nop

dtlb_miss_slow_kwalk_continue:
	/* Compute pgd offset. */
	srlx		%g1, 30, %g3
	sethi		%hi(0x1ff8), %g2
	or		%g2, %lo(0x1ff8), %g2
	and		%g3, %g2, %g3

	/* Load PGD entry, which points to the next level pmd if any. */
	ldxa		[%g7 + %g3] ASI_PHYS_USE_EC, %g5

	/* If zero, no entry, bail out. */
	cmp		%g5, 0
	be,pn		%xcc, dtlb_miss_slow_noentry
	 nop

	/* Compute pmd offset. */
	srlx		%g1, 20, %g3
	and		%g3, %g2, %g3

	ldxa		[%g5 + %g3] ASI_PHYS_USE_EC, %g4

	/* If zero, no entry, bail out. */
	cmp		%g4, 0
	be,pn		%xcc, dtlb_miss_slow_noentry
	 nop

	/* Compute pte offset. */
	ldxa		[%g0] ASI_DMMU_TSB_8KB_PTR, %g1
	srl		%g1, 1, %g1
	and		%g1, %g2, %g1

	ldxa		[%g4 + %g1] ASI_PHYS_USE_EC, %g3
	brlz,a,pt	%g3, 2f
	 stxa		%g3, [%g0] ASI_DTLB_DATA_IN

	ba,a,pt		%xcc, sparc64_dtlb_refbit_catch
2:
	retry

dtlb_miss_slow_noentry:
	t		0x11	! deep poo

dtlb_miss_slow_kernel:
	srax	%g1, 42, %g5
	cmp	%g5, -1
	be,pn	%xcc, dtlb_miss_slow_kwalk_continue
	 nop

	/* Begin computation of kernel TTE entry. */
	sllx	%g1, 23, %g4
	srlx	%g4, 23, %g1

	/* Now _PAGE_PADDR is in place. */
	sethi	%uhi(_PAGE_VALID | _PAGE_SZ4MB), %g6
	sllx	%g6, 32, %g6
	or	%g6, (_PAGE_CP | _PAGE_CV | _PAGE_P | _PAGE_W | _PAGE_G), %g6
	or	%g6, %g1, %g1
	stxa	%g1, [%g0] ASI_DTLB_DATA_IN
	retry
#endif

	/* Slow tlb miss handler for ITLB. */
	.globl	itlb_miss_slow
itlb_miss_slow:
	/* Debugging. */
	clr	%g1; clr %g2; clr %g3; clr %g4;
	sethi	%uhi(KERNBASE), %g5
	sllx	%g5, 32, %g5
	sethi	%hi(phys_base), %g7
	or	%g7, %lo(phys_base), %g7
	ldx	[%g7 + %g5], %g7
	set	swapper_pg_dir, %g5
	add	%g5, %g7, %g7

	ldxa		[%g0] ASI_IMMU, %g1
	sllx		%g1, 22, %g1
	srlx		%g1, 30, %g3
	sethi		%hi(0x1ff8), %g2
	or		%g2, %lo(0x1ff8), %g2
	and		%g3, %g2, %g3
	ldxa		[%g7 + %g3] ASI_PHYS_USE_EC, %g5
	cmp		%g5, 0
	be,pn		%xcc, itlb_miss_slow_noentry
	 nop
	srlx		%g1, 20, %g3
	and		%g3, %g2, %g3
	ldxa		[%g5 + %g3] ASI_PHYS_USE_EC, %g4
	cmp		%g4, 0
	be,pn		%xcc, itlb_miss_slow_noentry
	 nop
	ldxa		[%g0] ASI_IMMU_TSB_8KB_PTR, %g1
	srl		%g1, 1, %g1
	and		%g1, %g2, %g1
	ldxa		[%g4 + %g1] ASI_PHYS_USE_EC, %g3
	brlz,a,pt	%g3, 2f
	 stxa		%g3, [%g0] ASI_ITLB_DATA_IN

	ba,a,pt		%xcc, sparc64_itlb_refbit_catch
2:
	retry

itlb_miss_slow_noentry:
	t		0x11	! deep poo
