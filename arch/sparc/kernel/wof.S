/* wof.S: Sparc window overflow handler.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/contregs.h>
#include <asm/page.h>
#include <asm/ptrace.h>
#include <asm/psr.h>
#include <asm/asi.h>

#include "winmacro.h"

/* WARNING: This routine is hairy and _very_ complicated, but it
 *          must be as fast as possible as it handles the allocation
 *          of register windows to the user and kernel.  If you touch
 *          this code be _very_ careful as many other pieces of the
 *          kernel depend upon how this code behaves.  You have been
 *          duly warned...
 */

/* We define macro's for registers which have a fixed
 * meaning throughout this entire routine.
 */
#define t_psr       l0
#define t_pc        l1
#define t_npc       l2
#define t_wim       l3
#define saved_g5    l5
#define saved_g6    l6
#define nwinm1      l7
/* DO NOT TOUCH THE ABOVE REGISTERS OR ELSE YOU WILL GET BOLIXED! */

/* Now we give macro definitions to registers which can be modified
 * within this handler at all times until we finish up.
 */
#define twin_tmp    l4
#define glob_tmp1   g5
#define glob_tmp2   g6

	.text
	.align	4
	.globl	spill_window_entry 

	/* The trap entry point has done the following:
	 *
	 * rd    %psr, %l0            1 cycle
	 * rd    %wim, %l3            1 cycle
	 * b     spill_window_entry
	 * andcc %l0, PSR_PS, %g0     1 cycle
	 */

	/* Datum current->tss.uwinmask contains at all times a bitmask
	 * where for every window 'n' such that 'n' is a user owned
	 * window, the bit (1 << n) will be set in the mask.  All other
	 * bits in the mask will be clear.
	 */

	/* I have noted in the left columns before two-instruction
	 * combinations how they would fit in the HyperSparc pipeline
	 * for convenience.  It takes around 42 cycles for a kernel
	 * spill with no active user windows in the set.  For the
	 * kernel spills with live user windows and a sane user stack
	 * the numbers are 64 for sun4c and 57 for the srmmu.  For
	 * a user spill with a sane user stack you eat around 62
	 * cycles on the sun4c and 55 on the srmmu.  These are the
	 * common cases, not the nut cases so we don't try too hard
	 * to optimize for those.
	 */

spill_window_entry:
	sethi	%hi(C_LABEL(nwindowsm1)), %twin_tmp
/* 1 */	ld	[%twin_tmp + %lo(C_LABEL(nwindowsm1))], %nwinm1
/* 1 */	mov	%g5, %saved_g5
/* 1 */	mov	%g6, %saved_g6

	/* Compute what the new %wim will be if we save the
	 * window properly in this trap handler.
	 *
	 * XXX This bit shifting trick to calculate the new %wim is cute,
	 * XXX but me thinks there is an even better solution hiding out
	 * XXX somewhere... think dave think...
	 */
/* 1 */	srl	%t_wim, 0x1, %twin_tmp
/* 1 */	sll	%t_wim, %nwinm1, %glob_tmp1

	/* The trap entry point has set the condition codes
	 * up for us to see if this is from user or kernel.
	 * See head.S and include/asm-sparc/head.h for the
	 * scoop.  We finish the calculation of what the
	 * new %wim will be in the delay slot.
	 */
	be	spwin_fromuser
/* 1 */	or	%glob_tmp1, %twin_tmp, %glob_tmp1
	
	sethi	%hi(C_LABEL(current)), %glob_tmp2
/* 1 */	ld	[%glob_tmp2 + %lo(C_LABEL(current))], %glob_tmp2
	ld	[%glob_tmp2 + THREAD_UMASK], %twin_tmp
/* 1 */	cmp	%twin_tmp, 0x0
	bne	spwin_exist_uwins
/* 1 */	andn	%twin_tmp, %glob_tmp1, %twin_tmp

	/* Save into the window which must be saved and do it.
	 * Basically if we are here, this means that we trapped
	 * from kernel mode with only kernel windows in the register
	 * file.
	 */
/* 1 */	save	%g0, %g0, %g0
/* 1 */	wr	%glob_tmp1, 0x0, %wim
/* 3 */	WRITE_PAUSE			/* SUN4M's suck... */

spwin_no_userwins_from_kernel:
	/* Hold your breath... */
/* 16*/	STORE_WINDOW(sp)
/* 1 */	restore	%g0, %g0, %g0
/* 1 */	wr	%t_psr, 0x0, %psr
/* 3 */	WRITE_PAUSE			! Take *no* chances...
/* 1 */	mov	%saved_g5, %g5
/* 1 */	mov	%saved_g6, %g6
/* 1 */	jmp	%t_pc
/* 1 */	rett	%t_npc
	/* We are done... */

spwin_exist_uwins:
	/* To get to here, we trapped from kernel mode but there
	 * exist some live user windows in the register file, thus
	 * they must be dealt with.  The code that branched to us
	 * has left the 'current' task_struct ptr in %glob_tmp2
	 * so we take advantage of this fact, stash away the calculated
	 * new user 'live' window mask.
	 */
/* 1 */	st	%twin_tmp, [%glob_tmp2 + THREAD_UMASK]	

spwin_fromuser:
	/* Wow, user windows have to be dealt with, this is dirty
	 * and messy as all hell.  And difficult to follow if you
	 * are approaching the infamous register window trap handling
	 * problem for the first time. DONT LOOK!
	 *
	 * Note that how the execution path works out, the new %wim
	 * will be left for us in the first global temporary
	 * %glob_tmp1.  We cannot set the new %wim first because we
	 * need to save into the appropriate window without inducing
	 * a trap (traps are off, we'd get a watchdog wheee)...
	 */
/* 1 */	save	%g0, %g0, %g0		! Go to where the saving will occur
/* 1 */	wr	%glob_tmp1, 0x0, %wim	! Now is safe to set new %wim
/* 3 */	WRITE_PAUSE

	.globl	C_LABEL(spwin_patchme)
C_LABEL(spwin_patchme):
	/* This instruction branches to a routine which will check
	 * to validity of the users stack pointer by whatever means
	 * are necessary.  This means that this is architecture
	 * specific and thus this branch instruction will need to
	 * be patched at boot time once the machine type is known.
	 * This routine _shall not_ touch %glob_tmp2 under any
	 * circumstances whatsoever!  It will branch back to the
	 * label 'spwin_good_ustack' if the stack is ok but still
	 * needs to be dumped (SRMMU for instance will not need to
	 * do this) or 'spwin_finish_up' if the stack is ok and the
	 * registers have already been saved.  If the stack is found
	 * to be bogus for some reason the routine shall branch to
	 * the label 'spwin_user_stack_is_bolixed' which will take
	 * care of things at that point.
	 */
	b	C_LABEL(spwin_sun4c_stackchk)
/* 1 */	andcc	%sp, 0x7, %g0			! first stack sanity check...

spwin_good_ustack:
	/* The users stack is ok and we can safely save it at
	 * %sp.
	 */
/* 1 */	std	%l0, [%sp + RW_L0]
spwin_good_ustack_entry2:		/* To fill delay slots... */
/* 1 */	std	%l2, [%sp + RW_L2]
/* 1 */	std	%l4, [%sp + RW_L4]
/* 1 */	std	%l6, [%sp + RW_L6]
/* 1 */	std	%i0, [%sp + RW_I0]
/* 1 */	std	%i2, [%sp + RW_I2]
/* 1 */	std	%i4, [%sp + RW_I4]
/* 1 */	std	%i6, [%sp + RW_I6]
/* 1 */	restore	%g0, %g0, %g0

spwin_finish_up:
	/* We have spilled successfully, and we have properly stored
	 * the appropriate window onto the stack.  Being back in the
	 * trap window (the one the user will be using once his/her
	 * 'save' succeeds) we have to check whether the process
	 * wants it's windows cleaned for it. This is done here.
	 */
	ld	[%glob_tmp2 + THREAD_TSS_FLAGS], %twin_tmp

	/* Restore saved globals */
/* 1 */	mov	%saved_g5, %g5
/* 1 */	mov	%saved_g6, %g6
/* 1 */	andcc	%twin_tmp, TSS_FLAGS_CLEANWINS, %g0
/* 1 */	be	spwin_noclean
/* 1 */	wr	%t_psr, 0x0, %psr	/* single-step instruction, sigh... */
/* 3 */	WRITE_PAUSE
/* 1 */	mov	%t_pc, %o6
/* 1 */	mov	%t_npc, %o7
	/* Squeek, squeek, squeek... */
/* 1 */	or      %g0, %g0, %l0	/* Clear locals... */
/* 1 */ or      %g0, %g0, %l1
/* 1 */	or      %g0, %g0, %l2
/* 1 */	or      %g0, %g0, %l3
/* 1 */	or      %g0, %g0, %l4
/* 1 */	or      %g0, %g0, %l5
/* 1 */	or      %g0, %g0, %l6
/* 1 */	or      %g0, %g0, %o0	/* then the outs... */
/* 1 */	or      %g0, %g0, %o1
/* 1 */	or      %g0, %g0, %o2
/* 1 */	or      %g0, %g0, %o3
/* 1 */	or      %g0, %g0, %o4
/* 1 */	or      %g0, %g0, %o5
/* 1 */	jmp	%o6		/* then we jump onto our stack which the */
/* 1 */	rett	%o7		/* Solaris kernel does all the time...   */
spwin_noclean:
/* 3 */	WRITE_PAUSE
/* 1 */	jmp	%t_pc
/* 1 */	rett	%t_npc
	/* We are done... */

spwin_user_stack_is_bolixed:
	/* Wheee, user has trashed his/her stack.  We have to decide
	 * how to proceed based upon whether we came from kernel mode
	 * or not.  If we came from kernel mode, toss the window into
	 * a special buffer and proceed, the kernel _needs_ a window
	 * and we could be in an interrupt handler so timing is crucial.
	 * If we came from user land we build a full stack frame and call
	 * c-code to gun down the process.
	 */
/* 1 */	rd	%psr, %glob_tmp1
spwin_user_stack_is_bolixed_entry2:	/* For delay slot concerns */
/* 1 */	andcc	%glob_tmp1, PSR_PS, %g0
	bne	spwin_bad_ustack_from_kernel
/* 1 */	ld	[%glob_tmp2 + THREAD_W_SAVED], %glob_tmp1

	/* Oh well, throw this one window into the per-task window
	 * buffer, the first one.
	 */
/* 1 */	st	%sp, [%glob_tmp2 + THREAD_STACK_PTRS]
/* 16*/	STORE_WINDOW(glob_tmp2 + THREAD_REG_WINDOW)
/* 1 */	restore	%g0, %g0, %g0

	/* Back in the trap window. */
	mov	1, %glob_tmp1
/* 1 */	st	%glob_tmp1, [%glob_tmp2 + THREAD_W_SAVED]

	/* Compute new user window mask. */
	rd	%wim, %twin_tmp
/* 1 */	or	%twin_tmp, %t_wim, %twin_tmp
/* 1 */	xnor	%twin_tmp, %g0, %twin_tmp
/* 1 */	mov	-0x2, %glob_tmp1
/* 1 */	sll	%glob_tmp1, %nwinm1, %glob_tmp1
	andn	%twin_tmp, %glob_tmp1, %twin_tmp
/* 1 */	st	%twin_tmp, [%glob_tmp2 + THREAD_UMASK]

	/* Jump onto kernel stack for this process... */
	ld	[%glob_tmp2 + TASK_KSTACK_PG], %sp
/* 1 */	add	%sp, (PAGE_SIZE - TRACEREG_SZ - STACKFRAME_SZ), %sp
	/* XXX FIX FIX FIX XXX */
/* 1 */	andn	%sp, 0x7, %sp		/* XXX We will fix this soon XXX */
	/* XXX SHOULD NOT BE NECESSARY FOR EFFICIENCY AND SANITY XXX */

	/* Restore the saved globals and build a pt_regs frame. */
/* 1 */	mov	%saved_g5, %g5
/* 1 */	mov	%saved_g6, %g6

/* 1 */	std	%t_psr, [%sp + STACKFRAME_SZ + PT_PSR]
/* 1 */	rd	%y, %twin_tmp
/* 1 */	st	%t_npc, [%sp + STACKFRAME_SZ + PT_NPC]
/* 1 */	st	%twin_tmp, [%sp + STACKFRAME_SZ + PT_Y]
/* 1 */	rd	%wim, %twin_tmp
/* 1 */	st	%twin_tmp, [%sp + STACKFRAME_SZ + PT_G0]
/* 1 */	st	%g1, [%sp + STACKFRAME_SZ + PT_G1]
/* 1 */	std	%g2, [%sp + STACKFRAME_SZ + PT_G2]
/* 1 */	std	%g4, [%sp + STACKFRAME_SZ + PT_G4]
/* 1 */	std	%g6, [%sp + STACKFRAME_SZ + PT_G6]
/* 1 */	std	%i0, [%sp + STACKFRAME_SZ + PT_I0]
/* 1 */	std	%i2, [%sp + STACKFRAME_SZ + PT_I2]
/* 1 */	std	%i4, [%sp + STACKFRAME_SZ + PT_I4]
/* 1 */	std	%i6, [%sp + STACKFRAME_SZ + PT_I6]

	/* Turn on traps and call c-code to deal with it. */
/* 1 */	wr	%t_psr, PSR_ET, %psr
/* 3 */	WRITE_PAUSE

	call	C_LABEL(do_bad_user_save)
/* 1 */	add	%sp, STACKFRAME_SZ, %o0		! pt_regs ptr is arg0

	/* Return from trap if C-code actually fixes things, if it
	 * doesn't then we never get this far as the process will
	 * be given the look of death from Commander Peanut.
	 */
	b	ret_trap_entry
/* 1 */	nop

spwin_bad_ustack_from_kernel:
	/* The kernel provoked a spill window trap, but the window we
	 * need to save is a user one and the process has trashed its
	 * stack pointer.  We need to be quick, so we throw it into
	 * a per-process window buffer until we can properly handle
	 * this later on.
	 *
	 * Because of the way the execution path works, %glob_tmp2
	 * still contains the 'current' task_struct ptr.
	 */
	/* ld	[%glob_tmp2 + THREAD_W_SAVED], %glob_tmp1 */
	/* Done for us by caller in delay slot... */

	/* Figure out where to store this based upon how many
	 * user windows are in the buffer already (a maximum
	 * of (nwindows - 1) can ever be in there because once
	 * the set of user windows are flushed out only kernel
	 * windows will be left.  Only window spills from kernel
	 * mode ever execute this code.
	 */
/* 1 */	sll	%glob_tmp1, 0x2, %glob_tmp1
/* 1 */	add	%glob_tmp1, %glob_tmp2, %glob_tmp1
	st	%sp, [%glob_tmp1 + THREAD_STACK_PTRS]
/* 1 */	sub	%glob_tmp1, %glob_tmp2, %glob_tmp1

	/* Find where to store the window itself now that the
	 * %sp for this window is in place for later analysis.
	 * How this works is any number 'n' shifted left by 6
	 * is equal to 'n * sizeof(reg_window)' and it is already
	 * shifted left twice for us above.
	 */
/* 1 */	sll	%glob_tmp1, 0x4, %glob_tmp1
/* 1 */	add	%glob_tmp1, %glob_tmp2, %glob_tmp1
/* 16*/	STORE_WINDOW(glob_tmp1 + THREAD_REG_WINDOW)

	/* Now increment THREAD_W_SAVED, we just stored one more
	 * than was origionally there.  Don't look...
	 */
/* 1 */	sub	%glob_tmp1, %glob_tmp2, %glob_tmp1
/* 1 */	srl	%glob_tmp1, 0x6, %glob_tmp1
/* 1 */	add	%glob_tmp1, 0x1, %glob_tmp1
	
	/* %glob_tmp2 if you have been paying attention kiddies still
	 * contains the 'current' task_struct ptr.  It has not been
	 * modified yet.  Update tss.w_saved
	 */	
	st	%glob_tmp1, [%glob_tmp2 + THREAD_W_SAVED]
/* 1 */	restore	%g0, %g0, %g0

	/* Restore globals, condition codes in the %psr and
	 * return from trap.
	 */
/* 1 */	mov	%saved_g5, %g5
/* 1 */	mov	%saved_g6, %g6
/* 1 */	wr	%t_psr, 0x0, %psr
/* 3 */	WRITE_PAUSE
/* 1 */	jmp	%t_pc
/* 1 */	rett	%t_npc
	/* We are done... */

/* Undefine the register macros which would only cause trouble
 * if used below.  This helps find 'stupid' coding errors that
 * produce 'odd' behavior.  The routines below are allowed to
 * make usage of glob_tmp1 and t_psr so we leave them defined.
 */
#undef twin_tmp
#undef glob_tmp2
#undef t_pc
#undef t_npc
#undef t_wim
#undef saved_g5
#undef saved_g6
#undef nwinm1

/* Now come the per-architecture window overflow stack checking routines.
 * As noted above %glob_tmp2 cannot be touched by this routine at all.
 */

	.globl	C_LABEL(spwin_sun4c_stackchk)
C_LABEL(spwin_sun4c_stackchk):
	/* See if the stack is in the address space hole but first,
	 * check results of callers andcc %sp, 0x7, %g0
	 */
	bne	spwin_user_stack_is_bolixed
/* 1 */	sra	%sp, 29, %glob_tmp1
/* 1 */	add	%glob_tmp1, 0x1, %glob_tmp1
/* 1 */	andncc	%glob_tmp1, 0x1, %g0
	bne	spwin_user_stack_is_bolixed

	/* See if our dump area will be on more than one
	 * page.
	 */
/* 1 */	and	%sp, 0xfff, %glob_tmp1		! delay slot of above...
/* 1 */	add	%glob_tmp1, 0x38, %glob_tmp1
/* 1 */	andncc	%glob_tmp1, 0xff8, %g0
	be	spwin_sun4c_secondpage		! only one page to check
/* 1 */	lda	[%sp] ASI_PTE, %glob_tmp1	! have to check first page anyways

spwin_sun4c_twopages:
	/* Is first page ok permission wise? */
/* 1 */	srl	%glob_tmp1, 29, %glob_tmp1
/* 1 */	cmp	%glob_tmp1, 0x6
	bne	spwin_user_stack_is_bolixed
/* 1 */	add	%sp, REGWIN_SZ, %glob_tmp1	/* Is second page in the address */
/* 1 */	sra	%glob_tmp1, 29, %glob_tmp1	/* space hole? */
/* 1 */	add	%glob_tmp1, 0x1, %glob_tmp1
	andncc	%glob_tmp1, 0x1, %g0
/* 1 */	bne	spwin_user_stack_is_bolixed
	add	%sp, REGWIN_SZ, %glob_tmp1
/* 1 */	lda	[%glob_tmp1] ASI_PTE, %glob_tmp1

spwin_sun4c_secondpage:
/* 1 */	srl	%glob_tmp1, 29, %glob_tmp1
/* 1 */	cmp	%glob_tmp1, 0x6				! can user write to it?
	bne	spwin_user_stack_is_bolixed_entry2	! see above...
/* 1 */	rd	%psr, %glob_tmp1

	b	spwin_good_ustack_entry2		! success
/* 1 */	std	%l0, [%sp + RW_L0]			! fill them slots...

	/* This is a generic SRMMU routine.  As far as I know this
	 * works for all current v8/srmmu implementations, we'll
	 * see...
	 */
	.globl	C_LABEL(spwin_srmmu_stackchk)
C_LABEL(spwin_srmmu_stackchk):
	/* Because of SMP concerns and speed we play a trick.
	 * We disable fault traps in the MMU control register,
	 * Execute the stores, then check the fault registers
	 * to see what happens.  I can hear Linus now
	 * "disgusting... broken hardware...".
	 *
	 * But first, check to see if the users stack has ended
	 * up in kernel vma, then we would succeed for the 'wrong'
	 * reason... ;(  Note that the 'sethi' below assumes the
	 * kernel is page aligned, which should always be the case.
	 */
	/* Check results of callers andcc %sp, 0x7, %g0 */
	bne	spwin_user_stack_is_bolixed
/* 1 */	sethi	%hi(KERNBASE), %glob_tmp1
/* 1 */	cmp	%glob_tmp1, %sp
	bleu	spwin_user_stack_is_bolixed

	/* Clear the fault status and turn on the no_fault bit. */
/* 1 */	mov	AC_M_SFSR, %glob_tmp1			! delay from above...
/* 1 */	lda	[%glob_tmp1] ASI_M_MMUREGS, %g0		! eat SFSR
/* 1 */	lda	[%g0] ASI_M_MMUREGS, %glob_tmp1		! read MMU control
	or	%glob_tmp1, 0x2, %glob_tmp1		! or in no_fault bit
/* 1 */	sta	%glob_tmp1, [%g0] ASI_M_MMUREGS		! set it

	/* Dump the registers and cross fingers. */
/* 16*/	STORE_WINDOW(sp)

	/* Clear the no_fault bit and check the status. */
	andn	%glob_tmp1, 0x2, %glob_tmp1
/* 1 */	sta	%glob_tmp1, [%g0] ASI_M_MMUREGS
	mov	AC_M_SFAR, %glob_tmp1
/* 1 */	lda	[%glob_tmp1] ASI_M_MMUREGS, %g0
	mov	AC_M_SFSR, %glob_tmp1
/* 1 */	lda	[%glob_tmp1] ASI_M_MMUREGS, %glob_tmp1
	andcc	%glob_tmp1, 0x2, %g0			! did we fault?
/* 1 */	bne	spwin_user_stack_is_bolixed_entry2	! yes we did, ugh
/* 1 */	rd	%psr, %glob_tmp1			! fill the slot...

	/* Success... */
	b	spwin_finish_up				! cool beans, success
/* 1 */	restore	%g0, %g0, %g0
