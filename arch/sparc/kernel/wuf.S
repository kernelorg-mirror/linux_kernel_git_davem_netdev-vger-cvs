/* wuf.S: Window underflow trap handler for the Sparc.
 *
 * Copyright (C) 1995 David S. Miller
 */

#include <asm/head.h>
#include <asm/cprefix.h>
#include <asm/page.h>
#include <asm/psr.h>
#include <asm/asi.h>
#include <asm/winmacro.h>

/* Just like the overflow handler we define macros for registers
 * with fixed meanings in this routine.
 */
#define t_psr       l0
#define t_pc        l1
#define t_npc       l2
#define t_wim       l3
#define nwinm1      l7
/* Don`t touch the above registers or else you die horribly... */

/* Now macros for the available scratch registers in this routine. */
#define twin_tmp1    l4
#define twin_tmp2    l5
#define twin_tmp3    l6

	.text
	.align	4

	/* The trap entry point has executed the following:
	 *
	 * rd    %psr, %l0          1 cycle
	 * rd    %wim, %l3          1 cycle
	 * b     fill_window_entry
	 * andcc %l0, PSR_PS, %g0   1 cycle
	 */

	/* Datum current->tss.uwinmask contains at all times a bitmask
	 * where for every window 'n' such that 'n' is a user owned
	 * window, the bit (1 << n) will be set in the mask.  All other
	 * bits in the mask will be clear.
	 */

	/* To get an idea of what has just happened to cause this
	 * trap take a look at this diagram:
	 *
	 *      1  2  3  4     <--  Window number
	 *      ----------
	 *      T  O  W  I     <--  Symbolic name
	 *
	 *      O == the window that execution was in when
	 *           the restore was attempted
	 *
	 *      T == the trap itself has save'd us into this
	 *           window
	 *
	 *      W == this window is the one which is now invalid
	 *           and must be made valid
	 *
	 *      I == this window will be the invalid one when we
	 *           are done and return from trap
	 */
	.globl	fill_window_entry
fill_window_entry:
	/* We are now in window 'T' */

	sethi	%hi(C_LABEL(nwindowsm1)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(nwindowsm1))], %nwinm1

	/* Compute what the new %wim is going to be if we retrieve
	 * the proper window off of the stack.
	 */
	srl	%t_wim, %nwinm1, %twin_tmp2
	sll	%t_wim, 0x1, %twin_tmp1
	or	%twin_tmp1, %twin_tmp2, %twin_tmp1

	/* Now store it and branch conditionally based upon where
	 * we have trapped from.
	 */
	wr	%twin_tmp1, 0x0, %wim	/* Make window 'I' invalid */
	be	fwin_from_user
	restore	%g0, %g0, %g0		/* Restore to window 'O' */

	/* Trapped from kernel, we trust that the kernel does not
	 * 'over restore' sorta speak and just grab the window
	 * from the stack and return.  Easy enough.
	 */
fwin_from_kernel:
	restore %g0, %g0, %g0		/* Restore to window 'W' */
	LOAD_WINDOW(sp)	                /* Load it up */
	/* Spin the wheel... */
	save	%g0, %g0, %g0           /* Save to window 'O' */
	save	%g0, %g0, %g0		/* Save to window 'T' */
	/* I'd like to buy a vowel please... */

	/* Now preserve the condition codes in %psr, pause, and
	 * return from trap.  This is the simplest case of all.
	 */
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE
	jmp	%t_pc
	rett	%t_npc
	/* We are done... */

fwin_from_user:
	restore	%g0, %g0, %g0		/* Restore to window 'W' */

	.globl	C_LABEL(fwin_patchme)
C_LABEL(fwin_patchme):
	/* Branch to the architecture specific stack validation
	 * routine.  They can be found below...
	 */
	b	C_LABEL(sun4c_fwin_stackchk)
	andcc	%sp, 0x7, %g0

fwin_user_stack_is_bolixed:
	/* Place a pt_regs frame on the kernel stack, save back
	 * to the trap window and call c-code to deal with this.
	 */
	sethi	%hi(C_LABEL(current)), %l5
	ld	[%l5 + %lo(C_LABEL(current))], %l5
	ld	[%l5 + TASK_KSTACK_PG], %l6
	add	%l6, (PAGE_SIZE - TRACEREG_SZ - STACKFRAME_SZ), %l6
	andn	%l6, 0x7, %l6		! XXX FIX THIS XXX

	/* Load up pt_regs frame. */
	st	%g1, [%l6 + STACKFRAME_SZ + PT_G1]
	mov	%l6, %g1
	std	%g2, [%l6 + STACKFRAME_SZ + PT_G2]
	mov	%l0, %g2
	std	%g4, [%l6 + STACKFRAME_SZ + PT_G4]
	rd	%y, %g1
	std	%g6, [%l6 + STACKFRAME_SZ + PT_G6]
	st	%g1, [%l6 + STACKFRAME_SZ + PT_Y]
	save	%g0, %g0, %g0		/* save to window 'O' */
	rd	%psr, %g4		/* Read %psr in user live window */
	save	%g0, %g0, %g0		/* save to window 'T' */
	mov	%g1, %sp		/* Jump onto kernel %sp being held */
	std	%i0, [%sp + STACKFRAME_SZ + PT_I0]
	std	%i2, [%sp + STACKFRAME_SZ + PT_I2]
	std	%i4, [%sp + STACKFRAME_SZ + PT_I4]
	std	%i6, [%sp + STACKFRAME_SZ + PT_I6]
	std	%t_psr, [%sp + STACKFRAME_SZ + PT_PSR]
	st	%t_npc, [%sp + STACKFRAME_SZ + PT_NPC]
	mov	%t_wim, %wim		/* re-set trap time %wim value */
	/* Sneak in %wim... */
	st	%t_wim, [%sp + STACKFRAME_SZ + PT_WIM]

	/* Fix users window mask and buffer save count. */
	mov	0x1, %g1
	sll	%g1, %g4, %g1
	sethi	%hi(C_LABEL(current)), %l6
	ld	[%l6 + %lo(C_LABEL(current))], %l6
	st	%g1, [%l6 + THREAD_UMASK]	! one live user window still
	st	%g0, [%l6 + THREAD_W_SAVED]	! no uwins in the buffer
	wr	%l0, PSR_ET, %psr		! enable traps
	WRITE_PAUSE
	call	C_LABEL(do_bad_user_restore)	! call c-code
	add	%sp, STACKFRAME_SZ, %o0		! pt_regs ptr is arg0

	/* Return from trap if C-code actually fixes things, if it
	 * doesn't then we never get this far as the process will
	 * be given the look of death from Commander Peanut.
	 */
	b	ret_trap_entry
	nop

fwin_user_stack_is_ok:
	/* The users stack area is kosher and mapped, load the
	 * window and fall through to the finish up routine.
	 */
	ldd	[%sp + RW_L0], %l0
fwin_user_stack_is_ok_entry2:		! to fill delay slots...
	ldd	[%sp + RW_L2], %l2
	ldd	[%sp + RW_L4], %l4
	ldd	[%sp + RW_L6], %l6
	ldd	[%sp + RW_I0], %i0
	ldd	[%sp + RW_I2], %i2
	ldd	[%sp + RW_I4], %i4
	ldd	[%sp + RW_I6], %i6

	/* Round and round she goes... */
	save	%g0, %g0, %g0		/* Save to window 'O' */
	save	%g0, %g0, %g0		/* Save to window 'T' */
	/* Where she'll trap nobody knows... */

fwin_user_finish_up:
	/* Check if the user wants it's windows to be clean for it.
	 * We check this in the tss for this process, we are in the
	 * trap window (the next window the process will 'save' to)
	 * and thus take the opportunity to clean the local registers
	 * in there.  We cannot touch any of the registers we have
	 * just loaded, the user expects them to be as they were
	 * beforehand.
	 */
	sethi	%hi(C_LABEL(current)), %twin_tmp1
fwin_user_finish_up_entry2:		! fill the delay slots
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp1
	ld	[%twin_tmp1 + THREAD_TSS_FLAGS], %twin_tmp1
	andcc	%twin_tmp1, TSS_FLAGS_CLEANWINS, %g0
	be	fwin_noclean
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE

	/* Place the return pc and npc into a safe place and
	 * zero out the locals.
	 */
	mov	%t_pc, %o6
	mov	%t_npc, %o7
	or	%g0, %g0, %l0
	or	%g0, %g0, %l1
	or	%g0, %g0, %l2
	or	%g0, %g0, %l3
	or	%g0, %g0, %l4
	or	%g0, %g0, %l5
	jmp	%o6
	rett	%o7
	/* We are done... */

fwin_noclean:
	WRITE_PAUSE	
	jmp	%t_pc
	rett	%t_npc
	/* We are done... */

	/* Here come the architecture specific checks for stack.
	 * mappings.  Note that unlike the window overflow handler
	 * we only need to check whether the user can read from
	 * the appropriate addresses.  Also note that we are in
	 * an invalid window which will be loaded, and this means
	 * that until we actually load the window up we are free
	 * to use any of the local registers contained within.
	 *
	 * On success these routine branch to fwin_user_stack_is_ok
	 * if the area at %sp is user readable and the window still
	 * needs to be loaded, else fwin_user_finish_up if the
	 * routine has done the loading itself.  On failure (bogus
	 * user stack) the routine shall branch to the label called
	 * fwin_user_stack_is_bolixed.
	 *
	 * Contrary to the arch-specific window overflow stack
	 * check routines in wof.S, these routines are free to use
	 * any of the local registers they want to as this window
	 * does not belong to anyone at this point, however the
	 * outs and ins are still verbotten as they are part of
	 * 'someone elses' window possibly.
	 */

	.align	4
	.globl	C_LABEL(sun4c_fwin_stackchk)
C_LABEL(sun4c_fwin_stackchk):
	/* Caller did 'andcc %sp, 0x7, %g0' */
	bne	fwin_user_stack_is_bolixed

	/* See if we have to check the sanity of one page or two */
	and	%sp, 0xfff, %l0		! delay slot for above
	add	%l0, 0x38, %l0
	sra	%sp, 29, %l5
	add	%l5, 0x1, %l5
	andncc	%l5, 0x1, %l5
	bne	fwin_user_stack_is_bolixed	/* %sp is in vma hole, yuck */
	andncc	%l0, 0xff8, %g0
	be	sun4c_fwin_onepage		/* Only one page to check */
	lda	[%sp] ASI_PTE, %l1
sun4c_fwin_twopages:
	sra	%l0, 29, %l5
	add	%l5, 0x1, %l5
	andncc	%l5, 0x1, %l5
	bne	fwin_user_stack_is_bolixed	/* Second page is in vma hole */
	lda	[%l0] ASI_PTE, %l1
	srl	%l1, 29, %l1
	andcc	%l1, 0x4, %g0
	be	fwin_user_stack_is_bolixed	/* Second page has bad perms */
	lda	[%sp] ASI_PTE, %l1	

sun4c_fwin_onepage:
	srl	%l1, 29, %l1
	andcc	%l1, 0x4, %g0
	bne	fwin_user_stack_is_ok_entry2
	ldd	[%sp + RW_L0], %l0

	/* First page had bad page permissions, losing... */
	b	fwin_user_stack_is_bolixed
	nop

	.globl	C_LABEL(srmmu_fwin_stackchk)
C_LABEL(srmmu_fwin_stackchk):
	/* Caller did 'andcc %sp, 0x7, %g0' */
	bne	fwin_user_stack_is_bolixed

	/* Check if the users stack is in kernel vma, then our
	 * trial and error technique below would succeed for
	 * the 'wrong' reason.
	 */
	sethi	%hi(KERNBASE), %l5		! delay slot for above
	mov	AC_M_SFSR, %l6
	cmp	%l5, %sp
	bleu	fwin_user_stack_is_bolixed
	lda	[%l6] ASI_M_MMUREGS, %g0	! clear fault status

	/* The technique is, turn off faults on this processor,
	 * just let the load rip, then check the sfsr to see if
	 * a fault did occur.  Then we turn on fault traps again
	 * and branch conditionally based upon what happened.
	 */
	lda	[%g0] ASI_M_MMUREGS, %l5	! read mmu-ctrl reg
	or	%l5, 0x2, %l5			! turn on no-fault bit
	sta	%l5, [%g0] ASI_M_MMUREGS	! store it

	/* Cross fingers and go for it. */
	LOAD_WINDOW(sp)

	/* A penny 'saved'... */
	save	%g0, %g0, %g0			/* Save to window 'O' */
	save	%g0, %g0, %g0			/* Save to window 'T' */
	/* Is a BADTRAP earned... */

	lda	[%g0] ASI_M_MMUREGS, %l5	! load mmu-ctrl again
	andn	%l5, 0x2, %l5			! clear no-fault bit
	sta	%l5, [%g0] ASI_M_MMUREGS	! store it
	mov	AC_M_SFAR, %l6
	lda	[%l6] ASI_M_MMUREGS, %l6	! read fault address
	mov	AC_M_SFSR, %l5
	lda	[%l5] ASI_M_MMUREGS, %l5	! read fault status
	andcc	%l5, 0x2, %g0			! did fault occur?
	be	fwin_user_finish_up_entry2
	sethi	%hi(C_LABEL(current)), %twin_tmp1

	b	fwin_user_stack_is_bolixed	! oh well
	nop					! screw efficiency
