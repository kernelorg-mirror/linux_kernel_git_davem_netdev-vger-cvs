/* arch/sparc/kernel/entry.S:  Sparc trap low-level entry points.
 *
 * Sparc traps are so ugly, this code is going to go through a lot
 * of changes as I find out more interesting things. See head.S for
 * the trap table and how it works, this will show you how we get
 * to these routines.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */


#include <asm/head.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/ptrace.h>
#include <asm/psr.h>
#include <asm/cprefix.h>
#include <asm/vaddrs.h>
#include <asm/memreg.h>
#include <asm/page.h>
#include <asm/winmacro.h>
#include <asm/errno.h>

#define NR_SYSCALLS 255      /* Each OS is different... */

/* All trap entry points _must_ begin with this macro or else you
 * lose.  It makes sure the kernel has a proper window so that
 * c-code can be called.  Some day for SMP we'll grab klock here.
 */
#define SAVE_ALL \
	sethi	%hi(trap_setup), %l4; \
	jmpl	%l4 + %lo(trap_setup), %l6; \
	mov	1, %l4;

/* All traps low-level code here must end with this macro.
 * For SMP configurations the ret_trap_entry routine will
 * have to appropriate code to actually release the kernel
 * entry lock.
 */
#define RESTORE_ALL \
	ld	[%sp + STACKFRAME_SZ + PT_PSR], %l0; \
	b	ret_trap_entry; \
	andcc	%l0, PSR_PS, %g0

/* First, KGDB low level things.  This is almost verbatim
 * from the sparc-stub.c asm() statement in the gdb
 * distribution, placed here for convenience.
 */
	.reserve trapstack, 1000 * 4, "bss", 8

	.data
	.align	4

in_trap_handler:
	.word	0

	.text
	.align 4

! This function is called when any SPARC trap (except window overflow or
! underflow) occurs.  It makes sure that the invalid register window is still
! available before jumping into C code.  It will also restore the world if you
! return from handle_exception.

	.globl C_LABEL(trap_low)
C_LABEL(trap_low):
	rd	%psr, %l0
	rd	%wim, %l3

	srl	%l3, %l0, %l4		! wim >> cwp
	cmp	%l4, 1
	bne	window_fine		! Branch if not in the invalid window
	nop

! Handle window overflow

	mov	%g1, %l4		! Save g1, we use it to hold the wim
	srl	%l3, 1, %g1		! Rotate wim right
	tst	%g1
	bg	good_wim		! Branch if new wim is non-zero
	nop

! At this point, we need to bring a 1 into the high order bit of the wim.
! We have to be careful because the write all ones into wim trick does not
! work with certain V7 Sparc chips.

	sethi	%hi(C_LABEL(nwindowsm1)), %g1
	mov	0x1, %l4
	ld	[%g1 + %lo(C_LABEL(nwindowsm1))], %g1
	sll	%l4, %g1, %g1		! %g1 is now most significant %wim bit
	wr	%g0, 0x0, %wim		! Clear wim so that subsequent save
	WRITE_PAUSE

good_wim:
	save	%g0, %g0, %g0		! Slip into next window
	wr	%g1, 0x0, %wim		! Install the new wim

	std	%l0, [%sp + 0 * 4]	! save L & I registers
	std	%l2, [%sp + 2 * 4]
	std	%l4, [%sp + 4 * 4]
	std	%l6, [%sp + 6 * 4]

	std	%i0, [%sp + 8 * 4]
	std	%i2, [%sp + 10 * 4]
	std	%i4, [%sp + 12 * 4]
	std	%i6, [%sp + 14 * 4]

	restore	%g0, %g0, %g0		! Go back to trap window.
	mov	%l4, %g1		! Restore %g1

window_fine:
	sethi	%hi(in_trap_handler), %l4
	ld	[%lo(in_trap_handler) + %l4], %l5
	tst	%l5
	bg	recursive_trap
	inc	%l5

	set	trapstack+1000*4, %sp	! Switch to trap stack

recursive_trap:
	st	%l5, [%lo(in_trap_handler) + %l4]
	sub	%sp,(16+1+6+1+72)*4,%sp	! Make room for input & locals
 					! + hidden arg + arg spill
					! + doubleword alignment
					! + registers[72] local var

	std	%g0, [%sp + (24 + 0) * 4] ! registers[Gx]
	std	%g2, [%sp + (24 + 2) * 4]
	std	%g4, [%sp + (24 + 4) * 4]
	std	%g6, [%sp + (24 + 6) * 4]

	std	%i0, [%sp + (24 + 8) * 4] ! registers[Ox]
	std	%i2, [%sp + (24 + 10) * 4]
	std	%i4, [%sp + (24 + 12) * 4]
	std	%i6, [%sp + (24 + 14) * 4]

#if 0 /* Not yet... have to write the support code in sparc-stub.c first */
	andcc	%l0, PSR_EF, %g0
	be	fp_nogood
	nop

	std	%f0, [%sp + (24 + 16) * 4] ! registers[fx]
	std	%f2, [%sp + (24 + 18) * 4]
	std	%f4, [%sp + (24 + 20) * 4]
	std	%f6, [%sp + (24 + 22) * 4]
	std	%f8, [%sp + (24 + 24) * 4]
	std	%f10, [%sp + (24 + 26) * 4]
	std	%f12, [%sp + (24 + 28) * 4]
	std	%f14, [%sp + (24 + 30) * 4]
	std	%f16, [%sp + (24 + 32) * 4]
	std	%f18, [%sp + (24 + 34) * 4]
	std	%f20, [%sp + (24 + 36) * 4]
	std	%f22, [%sp + (24 + 38) * 4]
	std	%f24, [%sp + (24 + 40) * 4]
	std	%f26, [%sp + (24 + 42) * 4]
	std	%f28, [%sp + (24 + 44) * 4]
	std	%f30, [%sp + (24 + 46) * 4]
fp_nogood:
#endif

	rd	%y, %l4
	rd	%tbr, %l5
	st	%l4, [%sp + (24 + 64) * 4] ! Y
	st	%l0, [%sp + (24 + 65) * 4] ! PSR
	st	%l3, [%sp + (24 + 66) * 4] ! WIM
	st	%l5, [%sp + (24 + 67) * 4] ! TBR
	st	%l1, [%sp + (24 + 68) * 4] ! PC
	st	%l2, [%sp + (24 + 69) * 4] ! NPC

					! CPSR and FPSR not impl

	or	%l0, 0xf20, %l4
	wr	%l4, 0x0, %psr		! Turn on traps, disable interrupts

	call	C_LABEL(handle_exception)
	add	%sp, 24 * 4, %o0	! Pass address of registers

! Reload all of the registers that arent on the stack

	ld	[%sp + (24 + 1) * 4], %g1 ! registers[Gx]
	ldd	[%sp + (24 + 2) * 4], %g2
	ldd	[%sp + (24 + 4) * 4], %g4
	ldd	[%sp + (24 + 6) * 4], %g6

	ldd	[%sp + (24 + 8) * 4], %i0 ! registers[Ox]
	ldd	[%sp + (24 + 10) * 4], %i2
	ldd	[%sp + (24 + 12) * 4], %i4
	ldd	[%sp + (24 + 14) * 4], %i6

	ldd	[%sp + (24 + 64) * 4], %l0 ! Y & PSR
	ldd	[%sp + (24 + 68) * 4], %l2 ! PC & NPC

	restore	%g0, %g0, %g0		! Ensure that previous window is valid
	save	%g0, %g0, %g0		!  by causing a window_underflow trap

	wr	%l0, 0x0, %y
	wr	%l1, 0x0, %psr		! Make sure that traps are disabled
					! for rett

	sethi	%hi(in_trap_handler), %l4
	ld	[%lo(in_trap_handler) + %l4], %l5
	dec	%l5
	st	%l5, [%lo(in_trap_handler) + %l4]

	jmpl	%l2, %g0		! Restore old PC
	rett	%l3			! Restore old nPC

	/* Low level floppy interrupt handler. */
	.align 4
	.globl C_LABEL(floppy_hardint)
C_LABEL(floppy_hardint):
	/* Can only use regs %l3->%l7:
	 * %l3 -- base address of fdc registers
	 * %l4 -- doing_pdma upon entry, AUXIO reg vaddr after
	 * %l5 -- pdma_vaddr
	 * %l6 -- pdma_size
	 * %l7 -- floppy_softint
	 */

	/* Do we have work to do? */
	sethi	%hi(C_LABEL(doing_pdma)), %l4
	ld	[%l4 + %lo(C_LABEL(doing_pdma))], %l4
	cmp	%l4, 0
	be	floppy_dosoftint
	nop

	/* Load fdc register base */
	sethi	%hi(C_LABEL(fdc_status)), %l3
	ld	[%l3 + %lo(C_LABEL(fdc_status))], %l3

	/* Setup register addresses */
	sethi	%hi(C_LABEL(pdma_vaddr)), %l5	! transfer buffer
	ld	[%l5 + %lo(C_LABEL(pdma_vaddr))], %l4
	sethi	%hi(C_LABEL(pdma_size)), %l5	! bytes to go
	ld	[%l5 + %lo(C_LABEL(pdma_size))], %l6
next_byte:
	ldub	[%l3], %l7
	andcc	%l7, 0x80, %g0		! Does fifo still have data
	bz	floppy_fifo_emptied	! fifo has been emptied...
	andcc	%l7, 0x20, %g0		! in non-dma mode still?
	bz	floppy_overrun		! nope, overrun
	andcc	%l7, 0x40, %g0		! 0=write 1=read
	bz	floppy_write
	sub	%l6, 0x1, %l6

	/* Ok, actually read this byte */
	ldub	[%l3 + 0x1], %l7
	orcc	%g0, %l6, %g0
	stb	%l7, [%l4]
	bne	next_byte
	add	%l4, 0x1, %l4

	b	floppy_tdone
	nop

floppy_write:
	/* Chuck writes for now... they shouldnt happen */
	st	%g0, [%g0]	! barf

	/* Ok, actually write this byte */
	ldub	[%l4], %l7
	orcc	%g0, %l6, %g0
	stb	%l7, [%l3 + 0x1]
	bne	next_byte
	add	%l4, 0x1, %l4

	/* fall through... */
floppy_tdone:
	sethi	%hi(C_LABEL(pdma_vaddr)), %l5
	st	%l4, [%l5 + %lo(C_LABEL(pdma_vaddr))]
	sethi	%hi(C_LABEL(pdma_size)), %l5
	st	%l6, [%l5 + %lo(C_LABEL(pdma_size))]
	/* Flip terminal count pin */
	sethi	%hi(AUXIO_VADDR), %l4
	ldub	[%l4 + %lo(AUXIO_VADDR) + 0x3], %l5
	or	%l5, 0xf4, %l5
	stb	%l5, [%l4 + %lo(AUXIO_VADDR) + 0x3]

	/* Kill some time so the bits set */
	WRITE_PAUSE
	WRITE_PAUSE

	ldub	[%l4 + %lo(AUXIO_VADDR) + 0x3], %l5
	andn	%l5, 0x04, %l5
	or	%l5, 0xf0, %l5
	stb	%l5, [%l4 + %lo(AUXIO_VADDR) + 0x3]

	/* Prevent recursion */
	sethi	%hi(C_LABEL(doing_pdma)), %l4
	b	floppy_dosoftint
	st	%g0, [%l4 + %lo(C_LABEL(doing_pdma))]

	/* We emptied the FIFO, but we haven't read everything
	 * as of yet.  Store the current transfer address and
	 * bytes left to read so we can continue when the next
	 * fast IRQ comes in.
	 */
floppy_fifo_emptied:
	sethi	%hi(C_LABEL(pdma_vaddr)), %l5
	st	%l4, [%l5 + %lo(C_LABEL(pdma_vaddr))]
	sethi	%hi(C_LABEL(pdma_size)), %l7
	st	%l6, [%l7 + %lo(C_LABEL(pdma_size))]

	/* Restore condition codes */
	wr	%l0, 0x0, %psr
	WRITE_PAUSE

	jmp	%l1
	rett	%l2

floppy_overrun:
	sethi	%hi(C_LABEL(pdma_vaddr)), %l5
	st	%l4, [%l5 + %lo(C_LABEL(pdma_vaddr))]
	sethi	%hi(C_LABEL(pdma_size)), %l5
	st	%l6, [%l5 + %lo(C_LABEL(pdma_size))]
	/* Prevent recursion */
	sethi	%hi(C_LABEL(doing_pdma)), %l4
	st	%g0, [%l4 + %lo(C_LABEL(doing_pdma))]

	/* fall through... */
floppy_dosoftint:
	rd	%wim, %l3
	SAVE_ALL

	/* Set a reasonable PIL. */
	andn	%l0, PSR_PIL, %l4
	or	%l4, (11 << 8), %l4
	wr	%l4, 0x0, %psr
	wr	%l4, PSR_ET, %psr
	WRITE_PAUSE

	mov	11, %o0			! floppy irq level
	call	C_LABEL(floppy_interrupt)
	add	%sp, STACKFRAME_SZ, %o1	! struct pt_regs *regs

	RESTORE_ALL
	

	/* Bad trap handler */
	.globl bad_trap_handler
bad_trap_handler:
	SAVE_ALL
	mov	%l7, %o0		! trap number
	mov	%l0, %o1		! psr
	call	C_LABEL(do_hw_interrupt)
	mov	%l1, %o2		! pc
	RESTORE_ALL
	
	.align 4
	.globl sparc_timer
sparc_timer:
	SAVE_ALL

	/* start atomic operation with respect to software interrupts */
	sethi	%hi(C_LABEL(intr_count)), %l4
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	add	%l5, 0x1, %l5
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	sethi	%hi(C_LABEL(master_l10_limit)), %l4
	ld	[%l4 + %lo(C_LABEL(master_l10_limit))], %l4
	ld	[%l4], %g0			! read the limit register

	/* Enable traps to call c-code */
	andn	%l0, PSR_PIL, %l4
	or	%l4, (10 << 8), %l4
	wr	%l4, 0x0, %psr
	wr	%l4, PSR_ET, %psr
	WRITE_PAUSE

	mov	10, %o0			! irq level
	call	C_LABEL(do_IRQ)
	add	%sp, STACKFRAME_SZ, %o1	! pt_regs ptr

stimer_checkbh:
	sethi	%hi(C_LABEL(intr_count)), %l4
1:
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	subcc	%l5, 0x1, %l5
	bne,a	2f	/* IRQ within IRQ, get out of here... */
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	sethi	%hi(C_LABEL(bh_active)), %l3
	ld	[%l3 + %lo(C_LABEL(bh_active))], %g2
	sethi	%hi(C_LABEL(bh_mask)), %l3
	ld	[%l3 + %lo(C_LABEL(bh_mask))], %g3
	andcc	%g2, %g3, %g0
	be,a	2f
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]
	call	C_LABEL(do_bottom_half)	
	nop
	/* Try again... */
	b	1b
	sethi	%hi(C_LABEL(intr_count)), %l4
	
2:
	RESTORE_ALL

/* For now all IRQ's not registered get sent here. handler_irq() will
 * see if a routine is registered to handle this interrupt and if not
 * it will say so on the console.
 */

	.align 4
	.globl real_irq_entry
real_irq_entry:
	SAVE_ALL

	/* start atomic operation with respect to software interrupts */
	sethi	%hi(C_LABEL(intr_count)), %l4
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	add	%l5, 0x1, %l5
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	/* Enable traps to call c-code properly */
	andn	%l0, PSR_PIL, %l4
	sll	%l7, 0x8, %l5
	or	%l5, %l4, %l4
	wr	%l4, 0x0, %psr
	wr	%l4, PSR_ET, %psr
	WRITE_PAUSE

	mov	%l7, %o0		! irq level
	call	C_LABEL(handler_irq)
	add	%sp, STACKFRAME_SZ, %o1	! pt_regs ptr

rie_checkbh:
	sethi	%hi(C_LABEL(intr_count)), %l4
1:
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	subcc	%l5, 0x1, %l5
	bne,a	2f	/* IRQ within IRQ, get out of here... */
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	sethi	%hi(C_LABEL(bh_active)), %l3
	ld	[%l3 + %lo(C_LABEL(bh_active))], %g2
	sethi	%hi(C_LABEL(bh_mask)), %l3
	ld	[%l3 + %lo(C_LABEL(bh_mask))], %g3
	andcc	%g2, %g3, %g0
	be,a	2f
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]
	call	C_LABEL(do_bottom_half)	
	nop
	/* Try again... */
	b	1b
	sethi	%hi(C_LABEL(intr_count)), %l4
	
2:
	RESTORE_ALL

/* Soft IRQ's are handled just like hard IRQ's except that we
 * need to clear the IRQ line ourselves (in the interrupt reg)
 * and we don't take care of bottom-half handlers here.  We'll
 * just deal with it at the next clock tick, and since software
 * IRQ's relatively don't happen that often....
 * XXX BIG XXX Turn the software IRQ bit we need to clear into
 * XXX BIG XXX an element reference in an array that we can set
 * XXX BIG XXX a boot time based upon arch type
 * XXX BIG XXX OR... rewrite the appropriate IRQ trap table
 * XXX BIG XXX entries once the arch is detected (sun4/4c or sun4m)
 *
 * XXX EVEN BIGGER XXX Linux has bh_handlers for software interrupts
 * XXX EVEN BIGGER XXX so we do not even have to worry about this
 * XXX EVEN BIGGER XXX brain damaged software interrupt mechanism.
 */

	.align 4
	.globl soft_irq_entry
soft_irq_entry:
	SAVE_ALL

	/* We have tucked the bit to clear in the int reg into
	 * %l4, take care of it now before we do anything else.
	 */
	sethi	%hi(INTREG_VADDR), %l5
	ldsb	[%l5 + %lo(INTREG_VADDR)], %l6
	andn	%l6, %l4, %l6
	stb	%l6, [%l5 + %lo(INTREG_VADDR)]

	/* start atomic operation with respect to software interrupts */
	sethi	%hi(C_LABEL(intr_count)), %l4
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	add	%l5, 0x1, %l5
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	or	%l0, PSR_PIL, %l4
	wr	%l4, 0x0, %psr		! grrr!
	wr	%l4, PSR_ET, %psr	! double grrr!

	mov	%l7, %o0	
	add	%sp, STACKFRAME_SZ, %o1
	call	C_LABEL(handler_irq)
	nop

	sethi	%hi(C_LABEL(intr_count)), %l4
	ld	[%l4 + %lo(C_LABEL(intr_count))], %l5
	subcc	%l5, 0x1, %l5
	st	%l5, [%l4 + %lo(C_LABEL(intr_count))]

	RESTORE_ALL

	/* This routine handles illegal isntructions and privileged
	 * instruction attempts from user code.
	 */
	.align 4
	.globl bad_instruction
bad_instruction:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(do_illegal_instruction)
	mov	%l0, %o3
	RESTORE_ALL

	.align	4
	.globl	priv_instruction
priv_instruction:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(do_priv_instruction)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles unaligned data accesses.
	 */
	.align 4
	.globl mna_handler
mna_handler:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(do_memaccess_unaligned)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles floating point disabled traps.
	 */
	.align 4
	.globl fpd_trap_handler
fpd_trap_handler:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(do_fpd_trap)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Floating Point Exceptions.
	 */
	.align 4
	.globl fpe_trap_handler
fpe_trap_handler:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(do_fpe_trap)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Tag Overflow Exceptions.
	 */
	.align 4
	.globl do_tag_overflow
do_tag_overflow:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_tag_overflow)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Watchpoint Exceptions.
	 */
	.align 4
	.globl do_watchpoint
do_watchpoint:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_watchpoint)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Register Access Exceptions.
	 */
	.align 4
	.globl do_reg_access
do_reg_access:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_reg_access)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Co-Processor Disabled Exceptions.
	 */
	.align 4
	.globl do_cp_disabled
do_cp_disabled:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_cp_disabled)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Unimplemented FLUSH Exceptions.
	 */
	.align 4
	.globl do_bad_flush
do_bad_flush:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_bad_flush)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Co-Processor Exceptions.
	 */
	.align 4
	.globl do_cp_exception
do_cp_exception:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_cp_exception)
	mov	%l0, %o3
	RESTORE_ALL

	/* This routine handles Hardware Divide By Zero Exceptions.
	 */
	.align 4
	.globl do_hw_divzero
do_hw_divzero:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr		! re-enable traps
	add	%sp, STACKFRAME_SZ, %o0
	mov	%l1, %o1
	mov	%l2, %o2
	call	C_LABEL(handle_hw_divzero)
	mov	%l0, %o3
	RESTORE_ALL

	/* The getcc software trap.  The user wants the condition codes from
	 * the %psr in register %g1.
	 */

	.align 4
	.globl getcc_trap_handler
getcc_trap_handler:
	/* Shit, one more instruction and I could do this inline. */
	sll	%l0, 0x8, %g1	! give user
	srl	%g1, 28, %g1	! only ICC bits in %psr
	jmp	%l2		! advance over trap instruction
	rett	%l2 + 0x4	! like this...

	/* The setcc software trap.  The user has condition codes in %g1
	 * that it would like placed in the %psr.  Be careful not to flip
	 * any unintentional bits!
	 */

	.align 4
	.globl setcc_trap_handler
setcc_trap_handler:
	sll	%g1, 0x14, %l4
	set	PSR_ICC, %l5
	andn	%l0, %l5, %l0	! clear ICC bits in current %psr
	and	%l4, %l5, %l4	! clear non-ICC bits in user value
	or	%l4, %l0, %l4	! or them in... mix mix mix
	wr	%l4, 0x0, %psr	! set new %psr
	WRITE_PAUSE		! TI scumbags...
	jmp	%l2		! advance over trap instruction
	rett	%l2 + 0x4	! like this...

	.align 4
	.globl linux_trap_nmi
linux_trap_nmi:
	SAVE_ALL
	/* Ugh, we need to clear the IRQ line.  This is now
	 * a very sun4c specific trap hanler...
	 */
	sethi	%hi(C_LABEL(interrupt_enable)), %l5
	ldub	[%l5 + %lo(C_LABEL(interrupt_enable))], %l6
	andn	%l6, INTS_ENAB, %l6
	stb	%l6, [%l5 + %lo(C_LABEL(interrupt_enable))]
	/* Now it is safe to re-enable traps without recursion. */
	wr	%l0, PSR_ET, %psr
	WRITE_PAUSE

	/* Now call the c-code with the pt_regs frame ptr and the
	 * memory error registers as arguments.  The ordering chosen
	 * here is due to unlatching semantics.
	 */
	sethi	%hi(AC_SYNC_ERR), %o0
	add	%o0, 0x4, %o0
	lda	[%o0] ASI_CONTROL, %o2	! sync vaddr
	sub	%o0, 0x4, %o0
	lda	[%o0] ASI_CONTROL, %o1	! sync error
	add	%o0, 0xc, %o0
	lda	[%o0] ASI_CONTROL, %o4	! async vaddr
	sub	%o0, 0x4, %o0
	lda	[%o0] ASI_CONTROL, %o3	! async error
	call	C_LABEL(sparc_lvl15_nmi)
	add	%sp, STACKFRAME_SZ, %o0

	/* Spin forever if we return by accident */
1:
	b	1b
	nop

	.align 4
	.globl sparc_fault
sparc_fault:
	SAVE_ALL
	rd	%tbr, %o1
	wr	%l0, PSR_ET, %psr
	WRITE_PAUSE
	call	C_LABEL(do_sparc_fault)
	add	%sp, STACKFRAME_SZ, %o0
	RESTORE_ALL

/* Build a switch stack, used by sys_fork below and the Sparc
 * context switch switch.S code.  This routine is called
 * with the return address in %g7 since we do not mess with the
 * globals.  You also must pass the following values in the
 * corresponding global registers for this to work correctly:
 *
 * %psr  -- %g2
 * %pc   -- %g3
 * %y    -- %g4
 * %wim  -- %g5
 */
	.globl	do_switch_stack
do_switch_stack:
	/* Allocate... */
	sub	%sp, SWSTACK_SZ, %sp

	/* First load up the stack frame locals and ins */
	std	%l0, [%sp + RW_L0]	/* locals... */
	std	%l2, [%sp + RW_L2]
	std	%l4, [%sp + RW_L4]
	std	%l6, [%sp + RW_L6]
	std	%i0, [%sp + RW_I0]	/* ins... */
	std	%i2, [%sp + RW_I2]
	std	%i4, [%sp + RW_I4]
	std	%i6, [%sp + RW_I6]

	/* Now, switch_stack */
	std	%g2, [%sp + STACKFRAME_SZ + SS_PSR]	! save %psr, %pc
	jmp	%g7 + 0x8
	std	%g4, [%sp + STACKFRAME_SZ + SS_Y]	! save %y, %wim

/* Unload and destroy a switch stack, used by sys_fork below
 * and the Sparc context switch switch.S code.  This routine
 * is called with the return address in %g7 since we do not
 * mess with the globals.   You will receive back the following
 * values in the corresponding global registers from this
 * routine:
 *
 * %psr  -- %g2
 * %pc   -- %g3
 * %y    -- %g4
 * %wim  -- %g5
 */
	.globl	undo_switch_stack
undo_switch_stack:
	/* First unload the ins and locals */
	ldd	[%sp + RW_L0], %l0	/* locals... */
	ldd	[%sp + RW_L2], %l2
	ldd	[%sp + RW_L4], %l4
	ldd	[%sp + RW_L6], %l6
	ldd	[%sp + RW_I0], %i0	/* ins... */
	ldd	[%sp + RW_I2], %i2
	ldd	[%sp + RW_I4], %i4
	ldd	[%sp + RW_I6], %i6

	/* Now the switch_stack stuff */
	ldd	[%sp + STACKFRAME_SZ + SS_PSR], %g2	! load %psr, %pc
	ldd	[%sp + STACKFRAME_SZ + SS_Y], %g4	! load %y, %wim

	/* Deallocate... */
	jmp	%g7 + 0x8
	add	%sp, SWSTACK_SZ, %sp

/* Here is the execve entry point, it is done simply because I need
 * to set pt_regs as the first argument for things to work properly.
 * I cannot play arg games like on the Alpha.
 */
	.globl	C_LABEL(sys_execve)
C_LABEL(sys_execve):
	call	C_LABEL(sparc_execve)
	add	%sp, STACKFRAME_SZ, %o0		! pt_regs *regs arg
	b	C_LABEL(ret_sys_call)
	nop

	/* Easiest to do this here also. */
	.globl	C_LABEL(sys_sigreturn)
C_LABEL(sys_sigreturn):
	call	C_LABEL(do_sigreturn)
	add	%sp, STACKFRAME_SZ, %o0
	b	C_LABEL(ret_sys_call)
	nop

/* Better to do sys_fork here for simplicity.  Take note that when we are
 * called from linux_sparc_syscall we reside in the same window in which
 * the trap was taken, this is why %fp is the user stack ptr.
 */
	.align 4
	.globl C_LABEL(sys_fork)
C_LABEL(sys_fork):
	/* Load up pt_regs arg to do_fork before we change %sp */
	add	%sp, STACKFRAME_SZ, %o2	/* arg3: pt_regs ptr */

	/* Build up fake switch stack... */
	or	%g0, %g0, %g3	/* Catch nasty bugs... */
	rd	%psr, %g2
	sethi	%hi(do_switch_stack), %g6
	rd	%y, %g4
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5
	
	/* Ugh, magic numbers go away ;-( */
	mov	0x111, %o0	/* arg1: (COPYVM | SIGCHLD) */
	call	C_LABEL(do_fork)
	mov	%fp, %o1	/* arg2: User Stack Ptr */

	/* Destroy parents fake switch stack... */
	sethi	%hi(undo_switch_stack), %g6
	jmpl	%g6 + %lo(undo_switch_stack), %g7
	nop

	b	C_LABEL(ret_sys_call)
	nop

/* Normal Linux system calls enter here... */
/* Trying to make this as generic and simple as possible. */

	.align 4
	.globl linux_sparc_syscall
linux_sparc_syscall:
	/* Don't dork with %l7, it holds the pointer to the
	 * system call vector table.  SAVE_ALL does not
	 * modify its value.
	 */
	rd	%wim, %l3
	SAVE_ALL

	/* Turn on traps, turn interrupts off. */
	or	%l0, PSR_PIL, %l5
	wr	%l5, 0x0, %psr
	wr	%l5, PSR_ET, %psr
	WRITE_PAUSE
	
	.globl nop7
	/* Flush windows */
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
nop7:	save	%sp, -STACKFRAME_SZ, %sp
	restore
	restore
	restore
	restore
	restore
	restore

	/* XXX The following is really bogus, the above sequence
	 * XXX when finished should leave us in the same window
	 * XXX we entered in.  This code below should go away.
	 *     -- davem@caip.rutgers.edu 7/6/95
	 */
	rd	%psr, %l6
	and	%l6, PSR_CWP, %l6		! only care about CWP
	andn	%l0, PSR_CWP, %l0
	or	%l0, %l6, %l0			! %l0 is now the new %psr
	std	%l0, [%sp + STACKFRAME_SZ + PT_PSR]	! save it away
	rd	%wim, %l4
	st	%l4, [%sp + STACKFRAME_SZ + PT_G0]

	wr	%l0, PSR_ET, %psr	/* Turn on traps + interrupts */
	WRITE_PAUSE

	/* SAVE_ALL may have blown away %g1, reload it. */
	ld	[%sp + STACKFRAME_SZ + PT_G1], %g1
	/* The system call code may have special flags or'd into
	 * it to indicate returning from the system call to a
	 * different address, check for this.
	 */
#define  SYSCALL_JMP_G2     0x400
#define  SYSCALL_JMP_G7     0x800
	and	%g1, (SYSCALL_JMP_G2 | SYSCALL_JMP_G7), %l4
	andn	%g1, %l4, %g1		! clear them in the syscall code

	cmp	%g1, NR_SYSCALLS
	bleu,a	1f
	sll	%g1, 0x2, %o0

	set	-90, %g1		/* ENOSYS */
	b	C_LABEL(ret_sys_call)
	st	%g1, [%sp + STACKFRAME_SZ + PT_I0]

	/* Remember, trap table entry loaded the syscall table
	 * ptr in %l7.
	 */
1:
	add	%l7, %o0, %l7
	ld	[%l7], %o5		! load up ptr to syscall handler

	/* SAVE_ALL did not modify the user IN registers. */
	mov	%i0, %o0		! load up arguments
	mov	%i1, %o1
	mov	%i2, %o2
	mov	%i3, %o3
	jmpl	%o5, %o7		! Make syscall
	mov	%i4, %o4

	/* Store return value(s). */
	.globl	scall_store_args
scall_store_args:
	std	%o0, [%sp + STACKFRAME_SZ + PT_I0]

	.globl C_LABEL(ret_sys_call)  /* exported for copy_process() */
C_LABEL(ret_sys_call):	 /* Child of a fork returns here */

	ld	[%sp + STACKFRAME_SZ + PT_I0], %o0
	sethi	%hi(PSR_C), %l6
	tst	%o0
	bneg	1f
	ld	[%sp + STACKFRAME_SZ + PT_PSR], %l5

	/* System call success, clear Carry condition code. */		
	andn	%l5, %l6, %l5
	b	2f
	st	%l5, [%sp + STACKFRAME_SZ + PT_PSR]	

1:
	/* System call failure, set Carry condition code.
	 * Also, get abs(errno) to return to the process.
	 */
	sub	%g0, %o0, %o0
	or	%l5, %l6, %l5
	st	%o0, [%sp + STACKFRAME_SZ + PT_I0]
	b	2f
	st	%l5, [%sp + STACKFRAME_SZ + PT_PSR]

	/* %i6 is our frame pointer, the restore done by the rett
	 * instruction will automatically put us back on the users
	 * stack.
	 * Advance the pc and npc past the trap instruction, the copy_process()
	 * code for fork() depends on this being done right before trap return.
	 */
2:
	orcc	%g0, %l4, %g0
	be	4f
	andcc	%l4, SYSCALL_JMP_G2, %g0

	be	3f
	andcc	%l4, SYSCALL_JMP_G7, %g0

	be	4f
	ld	[%sp + STACKFRAME_SZ + PT_G7], %l2
	
3:
	bne	5f
	ld	[%sp + STACKFRAME_SZ + PT_G2], %l2

4:
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %l2

5:
	mov	%l2, %l1	/* pc = npc */
	add	%l2, 0x4, %l2	/* npc= npc+4 */
	st	%l1, [%sp + STACKFRAME_SZ + PT_PC]
	st	%l2, [%sp + STACKFRAME_SZ + PT_NPC]
	RESTORE_ALL

	.globl	do_flush_windows
do_flush_windows:
	SAVE_ALL
	wr	%l0, PSR_ET, %psr
	WRITE_PAUSE
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	save	%sp, -REGWIN_SZ, %sp
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %l2
	st	%l2, [%sp + STACKFRAME_SZ + PT_PC]
	add	%l2, 0x4, %l2
	st	%l2, [%sp + STACKFRAME_SZ + PT_NPC]
	RESTORE_ALL

	/* When we copy out a user window to it's corresponding
	 * stack, we have to do things carefully.  We set a magic
	 * address within the tss which is an address to jump
	 * to if a fault occurs during the copy.  The fault
	 * c-code knows how to handle this properly.
	 */

	.globl	C_LABEL(copy_user_window)
C_LABEL(copy_user_window):
	sethi	%hi(C_LABEL(current)), %o4
	ld	[%o4 + %lo(C_LABEL(current))], %o4
	set	copy_fault_jmp, %o5
	st	%o5, [%o4 + THREAD_FJMP]
	
#define COPY_2REGS(offset) \
	ldd	[%o0 + offset], %o2; \
	std	%o2, [%o1 + offset];

	/* The code in wintrap.c guarentees proper alignment. */
window_copy:
	COPY_2REGS(RW_L0)
	COPY_2REGS(RW_L2)
	COPY_2REGS(RW_L4)
	COPY_2REGS(RW_L6)
	COPY_2REGS(RW_I0)
	COPY_2REGS(RW_I2)
	COPY_2REGS(RW_I4)
	COPY_2REGS(RW_I6)

	/* We didn't fault, wheee... return success */
	st	%g0, [%o4 + THREAD_FJMP]
	retl
	mov	0x0, %o0

	/* To get here, we faulted, clean up and return failure */
copy_fault_jmp:
	sethi	%hi(C_LABEL(current)), %o4
	ld	[%o4 + %lo(C_LABEL(current))], %o4
	st	%g0, [%o4 + THREAD_FJMP]
	retl
	mov	1, %o0

#undef COPY_2REGS

/* End of entry.S */
