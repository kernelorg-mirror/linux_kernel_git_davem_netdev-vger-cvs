/* 4ctlb.S:   Inline management of the sun4c TLB for kernel faults.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/page.h>
#include <asm/psr.h>

/* XXX ICK, these should be able to be obtained from pgtable.h
 * XXX but currently that set of files are not assembly ready.
 */
#define SUN4C_VMALLOC_START    0xfe100000
#define PSMAP_VADDR_MASK       0xfffc0000
#define PSMAP_CTX_MASK         0x0000000f
	
#define INVALID_PSEG           127
#define INVALID_BIGPSEG        255

/* We keep track of vmalloc information in this little table. */
#define VMMAP_SIZE   2
#define VMMAP_PAGES  256

	.text
	.globl C_LABEL(tlb_vmmap)
	.align 4
C_LABEL(tlb_vmmap):
	.skip (VMMAP_PAGES * VMMAP_SIZE)

/* The structure that keeps track of pseg allocation for user/kernel
 * pages looks something like this:
 *
 * struct pseg {
 *	unsigned long addr_ctx;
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
#define PSEGUSED_SIZE          1
#define PSEGUSED_ENTRIES       256
#define PSEGFREE_SIZE          1
#define PSEGFREE_ENTRIES       256
#define PSEGLOCK_SIZE          1
#define PSEGLOCK_ENTRIES       256
#define PSEGLOCK_OWNER_SIZE    1
#define PSEGLOCK_OWNER_ENTRIES 256

	.globl C_LABEL(psegused)

C_LABEL(psegused):
	.skip (PSEGUSED_SIZE * PSEGUSED_ENTRIES)

	.globl C_LABEL(psegfree)

C_LABEL(psegfree):
	.skip (PSEGFREE_SIZE * PSEGFREE_ENTRIES)

	.globl C_LABEL(pseglock)

C_LABEL(pseglock):
	.skip (PSEGLOCK_SIZE * PSEGLOCK_ENTRIES)

	.globl C_LABEL(pseglock_owners)

C_LABEL(pseglock_owners):
	.skip (PSEGLOCK_OWNER_SIZE * PSEGLOCK_OWNER_ENTRIES)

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
 * by about 20 or so instructions, for fullblown peg re-allocation
 * it gets a lot worse.  If the tlb_vmmap doesn't have the translation
 * yet, we have to dive all the way into the mm/ code, which only
 * happens once for each vmalloc page, then we handle it normally
 * every time there-afterwards.
 */

	.globl C_LABEL(s4ctlb_pm1big), C_LABEL(s4ctlb_pm2big)
	.globl C_LABEL(s4ctlb_pm3big), C_LABEL(s4ctlb_pm4big)
	.globl C_LABEL(s4ctlb_pm5big), C_LABEL(s4ctlb_pm6big)
	.globl C_LABEL(s4ctlb_pm7big)
	.align 4
C_LABEL(s4ctlb_pm1big):
	subcc	%l4, INVALID_BIGPSEG, %g0
C_LABEL(s4ctlb_pm2big):
	subcc	%l4, INVALID_BIGPSEG, %g0
C_LABEL(s4ctlb_pm3big):
	subcc	%l5, INVALID_BIGPSEG, %g0
C_LABEL(s4ctlb_pm4big):
	subcc	%l4, INVALID_BIGPSEG, %g0
C_LABEL(s4ctlb_pm5big):
	or	%g0, INVALID_BIGPSEG, %l4
C_LABEL(s4ctlb_pm6big):
	and	%l5, INVALID_BIGPSEG, %l5
C_LABEL(s4ctlb_pm7big):
	subcc	%l4, INVALID_BIGPSEG, %g0


	.globl C_LABEL(sun4c_ktlb_load), C_LABEL(s4ctlb_patchme1)
	.globl C_LABEL(s4ctlb_patchme2), C_LABEL(s4ctlb_patchme3)
	.globl C_LABEL(s4ctlb_patchme4), C_LABEL(s4ctlb_patchme5)
	.globl C_LABEL(s4ctlb_patchme6), C_LABEL(s4ctlb_patchme7)
	.globl C_LABEL(sun4c_ktlb_loadend)
	.align 4

#define DEBUG_KTLB_RELOAD

C_LABEL(sun4c_ktlb_load):
	/* Entire routine:
	 * %l3 --- virtual address of the fault
	 * %l7 --- jmpl address if we have to return to caller
	 */

#ifdef DEBUG_KTLB_RELOAD
	/* Enable traps for kadb tracing... */
	wr	%l0, PSR_ET, %psr
	nop
	nop
	nop
#endif

	/* If kadb debugging this, set your breakpoint here */
s4ctlb_bkpt:
	sethi	%hi(AC_SYNC_ERR), %l4
	add	%l4, 0x4, %l4
	lda	[%l4] ASI_CONTROL, %l3
	sethi	%hi(KERNBASE), %l4
	subcc	%l3, %l4, %g0
	bg	1f
	sethi	%hi(0xfffff000), %l4
	/* Oh well, kernel fault on a user page or NULL
	 * ptr dereference by the kernel, let regular
	 * fault handler take care of it.
	 */
	jmpl	%l7 + 0x8, %g0
	nop

1:
	/* Page align */
	or	%l4, %lo(0xfffff000), %l4
	and	%l3, %l4, %l3

	/* Get a pseg and load it if necessary, this is comprised
	 * of:
	 * 1) If there is a pseg loaded for this address, jump
	 *    to pte loading stuff below.
	 * 2) If there is a free pseg available, load it for
	 *    this address and jump to pte loader below.
	 * 3) If this far, de-allocate a 'used' pseg, clear all
	 *    other references to it and flush the cache. Then
	 *    load it, and fall through to pte loader.
	 */
pseg_alloc:
	lduba	[%l3] ASI_SEGMAP, %l4
C_LABEL(s4ctlb_patchme1):
	subcc	%l4, INVALID_PSEG, %g0
	bne	pte_load
	nop

	/* Nope, have to grab one, de-allocate it, and flush the
	 * cache possibly.
	 */

	/* See if we can get one from the free-list first */
	sethi	%hi(C_LABEL(psegfree)), %l5
	or	%l5, %lo(C_LABEL(psegfree)), %l5
	ldub	[%l5], %l4
C_LABEL(s4ctlb_patchme2):
	subcc	%l4, INVALID_PSEG, %g0
	be	pseg_deload
	nop

	/* Great, we have a free one, load it up */
	stba	%l4, [%l3] ASI_SEGMAP

	/* Add to used table. */
	sethi	%hi(C_LABEL(psegused)), %l6
	or	%l6, %lo(C_LABEL(psegused)), %l6
update_psegu_loop:
	ldub	[%l6], %l5
C_LABEL(s4ctlb_patchme3):
	subcc	%l5, INVALID_PSEG, %g0
	bne,a	update_psegu_loop
	add	%l6, 0x1, %l6

	stb	%l4, [%l6]

	/* Make psegmap entry */
	sethi	%hi(C_LABEL(psegused)), %l5
	or	%l5, %lo(C_LABEL(psegused)), %l5
	sub	%l6, %l5, %l5
	sll	%l5, 0x2, %l5
	sethi	%hi(C_LABEL(pseg_maps)), %l6
	or	%l6, %lo(C_LABEL(pseg_maps)), %l6
	add	%l6, %l5, %l6
	sethi	%hi(AC_CONTEXT), %l5
	lduba	[%l5] ASI_CONTROL, %l5
	and	%l5, PSMAP_CTX_MASK, %l5

	/* Segmap align the fault address. */
	sethi	%hi(PSMAP_VADDR_MASK), %l4
	and	%l3, %l4, %l4
	or	%l4, %l5, %l5
	st	%l5, [%l6]

	/* Update free-list */
	sethi	%hi(C_LABEL(psegfree)), %l5
	or	%l5, %lo(C_LABEL(psegfree)), %l5
fl_update_loop:
	ldub	[%l5 + 1], %l4
	stb	%l4, [%l5]
C_LABEL(s4ctlb_patchme4):
	subcc	%l4, INVALID_PSEG, %g0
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

	sethi	%hi(AC_CONTEXT), %l4
	lduba	[%l4] ASI_CONTROL, %l4
	and	%l4, PSMAP_CTX_MASK, %l4

	/* Create new addr_ctx value to store back */
	sethi	%hi(PSMAP_VADDR_MASK), %l5
	and	%l3, %l5, %l5
	or	%l5, %l4, %l4
	ld	[%l6], %l5

	/* %l5 now contains the old addr_ctx value, store new
	 * value calculated in %l4.
	 */
	st	%l4, [%l6]

	/* Save current context, and jump into new one */
	sethi	%hi(AC_CONTEXT), %l4
	lduba	[%l4] ASI_CONTROL, %l6		! saved current context	
	stba	%l5, [%l4] ASI_CONTROL

	sethi	%hi(0xfffc0000), %l4
	and	%l5, %l4, %l5

	/* %l5 has the base virtual address of the virtual
	 * segment.
	 */
	sethi	%hi(PAGE_SIZE), %l4   /* Number of lines to flush */
	add	%l5, %l4, %l4
	/* Flush the virtual cache and clear the ptes */
	sta	%g0, [%l4] ASI_HWFLUSHSEG
vcache_loop:
	sub	%l4, 0x10, %l4        /* 16 bytes per line */
	subcc	%l5, %l4, %g0
	bne	vcache_loop
	sta	%g0, [%l4] ASI_FLUSHSEG

	sethi	%hi(0x00040000), %l4  /* Clear whole segmap of ptes */
	add	%l5, %l4, %l4
	sta	%g0, [%l4] ASI_PTE
clrpte_loop:
	add	%l4, -PAGE_SIZE, %l4
	subcc	%l5, %l4, %g0
	bne	clrpte_loop
	sta	%g0, [%l4] ASI_PTE

	/* Place invalid segmap here now */
C_LABEL(s4ctlb_patchme5):
	or	%g0, INVALID_PSEG, %l4
	sta	%l4, [%l5] ASI_SEGMAP

	/* Return to our regularly scheduled program */
	sethi	%hi(AC_CONTEXT), %l4
	stba	%l6, [%l4] ASI_CONTROL

	sethi	%hi(C_LABEL(psegu_oldest)), %l4
	ld	[%l4 + %lo(C_LABEL(psegu_oldest))], %l5
	sethi	%hi(C_LABEL(psegused)), %l6
	or	%l6, %lo(C_LABEL(psegused)), %l6
	ldub	[%l6 + %l5], %l6
	stba	%l6, [%l3] ASI_SEGMAP

	/* Update psegu_oldest */
	sethi	%hi(C_LABEL(psegused)), %l6
	or	%l6, %lo(C_LABEL(psegused)), %l6

	add	%l5, 0x1, %l5
psu_oldest_loop:
C_LABEL(s4ctlb_patchme6):
	and	%l5, INVALID_PSEG, %l5
	ldub	[%l6 + %l5], %l4
C_LABEL(s4ctlb_patchme7):
	subcc	%l4, INVALID_PSEG, %g0
	be,a	psu_oldest_loop
	add	%l5, 0x1, %l5

	sethi	%hi(C_LABEL(psegu_oldest)), %l4
	st	%l5, [%l4 + %lo(C_LABEL(psegu_oldest))]
	/* fall through, phew... */
pte_load:
	/* Ok we have a sane pseg loaded at the fault vaddr.
	 * Check whether it is in the vmalloc area though.
	 */
	sethi	%hi(SUN4C_VMALLOC_START), %l5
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
	sethi	%hi((PTE_V | PTE_W | PTE_P)), %l6
	or	%l6, %l5, %l5
	/* Load it in */
	b	sun4c_ktlb_exit
	sta	%l5, [%l3] ASI_PTE


pte_ldvmaddr_nodice:
	/* Oh well... */
	jmpl	%l7 + 0x8, %g0
	nop

sun4c_ktlb_exit:
	/* Restore condition codes */
	wr	%l0, 0x0, %psr
	nop
	jmp	%l1
	rett	%l2
C_LABEL(sun4c_ktlb_loadend):
