/* 4ctlb.S:   Inline management of the sun4c TLB for kernel faults.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/page.h>

#define VMALLOC_FIRST_ADDR     SUN4C_VMALLOC_START

/* We keep track of vmalloc information in this little table. */
#define VMMAP_SIZE   2
#define VMMAP_PAGES  255

	.globl C_LABEL(tlb_vmmap)
	.align 4
C_LABEL(tlb_vmmap):
	.skip (VMMAP_PAGES * VMMAP_SIZE)

/* The structure that keeps track of pseg allocation for user/kernel
 * pages looks something like this:
 *
 * struct pseg {
 *	unsigned long addr_ctx; /* encodes ctx + virt addr */
 * };
 * struct pseg pseg_maps[255];
 *
 * The addr_ctx entry looks like this:
 *
 *  31                      12   11    0
 * ---------------------------------------
 * | Virtual Address of Segmap | Context |
 * ---------------------------------------
 */
#define PSEGMAP_SIZE     4
#define PSEGMAP_ENTRIES  256

	.globl C_LABEL(pseg_maps)
C_LABEL(pseg_maps):
	.skip (PSEGMAP_SIZE * PSEGMAP_ENTRIES)

/* We allocate psegs in a LRU fashion using the following
 * two tables of unsigned bytes.
 */
#define PSEGUSED_SIZE    1
#define PSEGUSED_ENTRIES 256
#define PSEGFREE_SIZE    1
#define PSEGFREE_ENTRIES 256

	.globl C_LABEL(psegused)

C_LABEL(psegused):
	.skip (PSEGUSED_SIZE * PSEGUSED_ENTRIES)

	.globl C_LABEL(psegfree)

C_LABEL(psegfree):
	.skip (PSEGFREE_SIZE * PSEGFREE_ENTRIES)

/* The value psegu_oldest tells which is the oldest member in
 * the psegused table.
 */
	.globl C_LABEL(psegu_oldest)
	.align 4

C_LABEL(psegu_oldest):
	.word 0

/* The following tables, the actual routines, and the trap table,
 * *MUST* be hard locked into the tlb so that their pages can
 * always be translated during a page fault.  If you do not heed
 * these words you will halt and catch fire instantly.
 */

/* On the often case, if there is already a pseg and this is just
 * a normal kernel page (not vmalloc) we take approx 26 insns,
 * for the vmalloc page case + pseg already loaded it's around
 * 31 if the translations are in the tlb_vmmap already.  For the
 * pseg not mapped, but free pseg available the numbers increase
 * by about 20 or so instructions, for fullblown re-allocation
 * it gets a lot worse.  If the tlb_vmmap doesn't have the translation
 * yet, we have to dive all the way into the mm/ code, which only
 * happens once for each vmalloc page, then we handle it normally.
 */

	.text
	.globl C_LABEL(sun4c_ktlb_load), C_LABEL(s4ctlb_patchme)
	.align 4

C_LABEL(sun4c_ktlb_load):
	/* Entire routine:
	 * %l3 --- virtual address of the fault
	 * %l7 --- jmpl address if we have to return to caller
	 */
	sethi	%hi(AC_SYNC_ERR), %l4
	lda	[%l4 + 0x4] ASI_CONTROL, %l3
	/* Page align */
	sethi	%hi(0xfffff000), %l4
	or	%l4, %lo(0xfffff000), %l4
	and	%l3, %l4, %l3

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
C_LABEL(s4ctlb_patchme):
	subcc	%l4, INVALID_PSEG, %g0
	bne	pte_load
	nop
	/* 6 */

	/* Nope, have to grab one, de-allocate it, and flush the
	 * cache.
	 */

	/* See if we can get one from the free-list first */
	sethi	%hi(C_LABEL(psegfree)), %l5
	or	%l5, %lo(C_LABEL(psegfree)), %l5
	ldub	[%l5], %l4
C_LABEL(s4ctlb_patchme2):
	subcc	%l4, INVALID_PSEG, %g0
	be	pseg_deload
	nop
	/* 12 */

	/* Great, we have a free one, load it and go */
	stuba	%l4, [%l3] ASI_SEGMAP
	/* Update free-list */
fl_update_loop:
	ldub	[%l5 + 1], %l4
	stub	%l4, [%l5]
	subcc	%l4, 0x0, %g0
	bne	fl_update_loop
	add	%l5, 0x1, %l5

	/* We can now go and load the pte */
	b	pte_load
	nop

pseg_deload:
	/* Oh geese, have to de-allocate a pseg that is in use
	 * which takes a bit of work actually.
	 */
	sethi	%hi(C_LABEL(psegu_oldest)), %l4
	ld	[%l4 + %lo(C_LABEL(psegu_oldest))], %l5
	sethi	%hi(C_LABEL(psegused)), %l6
	or	%l6, %lo(C_LABEL(psegused)), %l6
	ld	[%l6 + %l5], %l5
	/* %l5 contains the pseg we will de-allocate */
	sethi	%hi(C_LABEL(pseg_maps)), %l6
	or	%l6, %lo(C_LABEL(pseg_maps)), %l6
	sll	%l5, 0x2, %l5
	add	%l6, %l5, %l6
	ld	[%l6], %l5
	/* %l5 now contains the addr_ctx value */
	sethi	%hi(AC_CONTEXT), %l4
	lduba	[%l4] ASI_CONTROL, %l4
	/* Create new addr_ctx value to store back */
	or	%l3, %l4, %l4
	st	%l4, [%l6]

	/* Save current context, and jump into new one */
	sethi	%hi(AC_CONTEXT), %l4
	lduba	[%l4] ASI_CONTROL, %l6		! saved current context	
	stuba	%l5, [%l4] ASI_CONTROL

	sethi	%hi(0xfffc0000), %l4
	and	%l5, %l4, %l5
	/* %l5 has the base virtual address of the virtual
	 * segment.
	 */
	sethi	%hi(0x00040000), %l4
	add	%l5, %l4, %l4
	/* Flush the virtual cache */
	sta	%g0, [%l4] ASI_HWFLUSHSEG
vcache_loop:
	sub	%l4, PAGE_SIZE, %l4
	subcc	%l5, %l4, %g0
	bne,a	vcache_loop
	sta	%g0, [%l4] ASI_HWFLUSHSEG

	/* Place invalid segmap here now */
C_LABEL(s4ctlb_patchme3):
	or	%g0, INVALID_PSEG, %l4
	sta	%l4, [%l5] ASI_SEGMAP

	/* Return to our regularly scheduled program */
	sethi	%hi(AC_CONTEXT), %L4
	stuba	%l6, [%l4] ASI_CONTROL

	sethi	%hi(C_LABEL(psegu_oldest)), %l4
	ld	[%l4 + %lo(C_LABEL(psegu_oldest))], %l5
	sethi	%hi(C_LABEL(psegused)), %l6
	or	%l6, %lo(C_LABEL(psegused)), %l6
	ldub	[%l6 + %l5], %l6
	stuba	%l6, [%l3] ASI_SEGMAP
	add	%l5, 0x1, %l5
	and	%l5, (PSEGUSED_ENTRIES - 1), %l5
	st	%l5, [%l4 + %lo(C_LABEL(psegu_oldest))]
	/* fall through, phew... */
pte_load:
	/* Ok we have a sane pseg loaded at the fault vaddr.
	 * Check whether it is in the vmalloc area though.
	 */
	sethi	%hi(VMALLOC_FIRST_ADDR), %l5
	subcc	%l3, %l5, %g0
	bge	pte_load_vmaddr
	/* delay slot, soup up direct mapping translation */
	srl	%l3, PAGE_SHIFT, %l4
	sethi	%hi(0xffff0000), %l6
	andn	%l4, %l6, %l4
	sethi	%hi((PTE_V | PTE_W | PTE_P)), %l6
	or	%l6, %l4, %l4
	/* Load it in and finish the trap */
	b	sun4c_ktlb_exit
	sta	%l4, [%l3] ASI_PTE

pte_load_vmaddr:
	/* This is a vmalloc page, ok determine where we can find
	 * the entry in our table, if not a zero then load it, else
	 * we return control to the calling fault handler to let
	 * the rest of the kernel have a look.
	 */
	and	%l4, 0xff, %l4
	sll	%l4, 0x1, %l4

	sethi	%hi(C_LABEL(tlb_vmmap)), %l6
	or	%l6, %lo(C_LABEL(tlb_vmmap)), %l6
	lduh	[%l6 + %l4], %l5
	subcc	%l5, 0x0, %g0
	be	pte_ldvmaddr_nodice
	/* delay slot, create pte entry */
	sethi	%hi((PTE_V | PTE_W | PTW_P)), %l6
	or	%l6, %l5, %l5
	/* Load it in */
	b	sun4c_ktlb_exit
	sta	%l5, [%l3] ASI_PTE


pte_ldvmaddr_nodice:
	/* Oh well... */
	jmpl	%l7, %g0
	nop

sun4c_ktlb_exit:
	/* Restore condition codes */
	wr	%l0, 0x0, %psr
	nop
	jmp	%l1
	rett	%l2
