/* 4ctlb.S:   Inline management of the sun4c TLB for kernel pages.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>

/* The following tables, the actual routines, and the trap table,
 * *MUST* be hard locked into the tlb so that their pages can
 * always be translated during a page fault.  If you do not heed
 * these words you will halt and catch fire instantly.
 */

	.globl C_LABEL(sun4c_ktlb_load)

C_LABEL(sun4c_ktlb_load):
	/* Register allocation
	 *
	 * Entire routine:
	 * %l3 --- virtual address of the fault
	 *
	 * PSEG allocation:
	 * 
	 */
	sethi	%hi(AC_SYNC_ERR), %l4
	lda	[%l4 + 0x4] ASI_CONTROL, %l3

	/* Get a pseg and load it if necessary, this is comprised
	 * of:
	 * 1) If there is a pseg loaded for this address, jump
	 *    to pte loading stuff below.
	 * 2) If there is a free pseg available, load it for
	 *    this address and jump to pte loader below.
	 * 3) If this far, de-allocate a 'used' pseg, clear all
	 *    other references to it and flush caches if necessary.
	 *    Then load it, and fall through to pte loader.
	 */
pseg_alloc:
	lduba	[%l3] ASI_SEGMAP, %l4
	subcc	%l4, INVALID_PSEG, %g0
	bne,a	pte_load
	nop

pte_load:

sun4c_ktlb_exit:
	wr	%l0, 0x0, %psr
	nop
	jmp	%l1
	rett	%l2
