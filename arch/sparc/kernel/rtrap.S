/* rtrap.S: Return from Sparc trap low-level code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/ptrace.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/winmacro.h>

#define t_psr     l0
#define t_pc      l1
#define t_npc     l2
#define twin_tmp1 l4
#define twin_tmp2 l5
#define twin_tmp3 l6
#define nwinm1    l7

	.globl	ret_trap_entry
ret_trap_entry:
	/* We need to check for a few things which are:
	 * 1) The need to call schedule() because this
	 *    processes quantum is up.
	 * 2) Pending signals for this process, if any
	 *    exist we need to call do_signal() to do
	 *    the needy.
	 *
	 * Else we just check if the rett would land us
	 * in an invalid window, if so we need to grab
	 * it off the user/kernel stack first.
	 */

	/* If we trapped from kernel, skip all these tests. */
	/* Caller has executed 'andcc %t_psr, PSR_PS, %g0' */
	bne	resched_signalchk_done
	sethi	%hi(C_LABEL(need_resched)), %twin_tmp1

resched_p:
	ld	[%twin_tmp1 + %lo(C_LABEL(need_resched))], %twin_tmp2
	sethi	%hi(C_LABEL(current)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp1
	cmp	%twin_tmp2, 0x0
	be	signal_p
	sethi	%hi(C_LABEL(init_task)), %twin_tmp3
	call	C_LABEL(schedule)
	nop

	/* Check again... */
	b	resched_p
	sethi	%hi(C_LABEL(need_resched)), %twin_tmp1

signal_p:
	/* No signals for swapper. */
	or	%twin_tmp3, %lo(C_LABEL(init_task)), %twin_tmp3
	cmp	%twin_tmp3, %twin_tmp1, %g0
	ld	[%twin_tmp1 + TASK_SIGNAL], %twin_tmp2
	be	resched_signalchk_done
	ld	[%twin_tmp1 + TASK_BLOCKED], %twin_tmp3
	andn	%twin_tmp2, %twin_tmp3, %twin_tmp2
	be	resched_signalchk_done
	add	%sp, STACKFRAME_SZ, %o1	! pt_regs arg to do_signal

	/* Build a switch stack to call the c-code. */
	rd	%psr, %g2
	clr	%g3
	sethi	%hi(do_switch_stack), %g6
	rd	%y, %g4
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5

	/* Let do_signal() do the dirty work. */
	mov	%i0, %o3		! users %o0
	mov	%twin_tmp2, %o0		! oldmask
	add	%sp, STACKFRAME_SZ, %o2	! switch_stack ptr
	call	C_LABEL(do_signal)
	mov	%g1, %o4		! users %g1	

	/* Undo our switch stack. */
	sethi	%hi(undo_switch_stack), %g6
	jmpl	%g6 + %lo(undo_switch_stack), %g7
	nop

resched_signalchk_done:
	/* Now we can concentrate on going back from this trap
	 * which has been taken.
	 */
	andcc	%t_psr, PSR_PS, %g0
	bne	ret_trap_kernel
	rd	%psr, %g1

ret_trap_user:
	/* Fix CWP in psr. */
	and	%g1, PSR_CWP, %g1
	andn	%t_psr, 0x1f, %t_psr
	or	%t_psr, %g1, %t_psr
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE

	/* Get the user window mask. */
	sethi	%hi(C_LABEL(current)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp2
	ld	[%twin_tmp2 + THREAD_UMASK], %twin_tmp1

	/* Instead of making every trap low-level routine unload
	 * the pt_regs before calling ret_trap_entry, we should
	 * do it here when we are absolutely certain that we
	 * no longer need to call c-code.
	 */

	/* XXX FIX ME XXX */
	ldd	[%sp + STACKFRAME_SZ + PT_I0], %i0
	ldd	[%sp + STACKFRAME_SZ + PT_I2], %i2
	ldd	[%sp + STACKFRAME_SZ + PT_I4], %i4
	ldd	[%sp + STACKFRAME_SZ + PT_I6], %i6
	orcc	%g0, %twin_tmp1, %g0
	bne	ret_trap_user_uwins_exist
	ld	[%sp + STACKFRAME_SZ + PT_PC], %l1

	/* Compute new %wim value. */
	sethi	%hi(C_LABEL(nwindowsm1)), %twin_tmp3
	ld	[%twin_tmp3 + %lo(C_LABEL(nwindowsm1))], %nwinm1
	rd	%wim, %twin_tmp1
	sll	%twin_tmp1, 0x1, %twin_tmp4
	srl	%twin_tmp1, %nwinm1, %twin_tmp3
	or	%twin_tmp4, %twin_tmp3, %twin_tmp4
	wr	%twin_tmp4, 0x0, %wim
	WRITE_PAUSE

	/* Here comes the architecture specific branch to the
	 * user stack checking routine for return from traps.
	 */
	b	C_LABEL(sun4c_rett_stackchk)
	andcc	%fp, 0x7, %g0	

ret_trap_user_sp_unaligned:
	wr	%twin_tmp1, 0x0, %wim
	WRITE_PAUSE
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE
	call	C_LABEL(rtrap_unaligned_sp)
	add	%sp, STACKFRAME_SZ, %o0		! pt_regs ptr is arg0

	/* Try it all again. */
	b	ret_trap_entry
	nop

ret_trap_user_uwins_exist:


ret_trap_user_stack_is_bolixed:
	wr	%l3, 0x0, %wim
	WRITE_PAUSE
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE
	call	C_LABEL(rtrap_bad_ustack)
	add	%sp, STACKFRAME_SZ, %o0

	/* Try it all again. */
	b	ret_trap_entry
	nop

ret_trap_user_stack_is_ok:
	sethi	%hi(C_LABEL(current)), %g5
	ld	[%g5 + %lo(C_LABEL(current))], %g5
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %l2
	ld	[%g5 + THREAD_TSS_FLAGS], %l3
	or	%l1, %l2, %g2
	andcc	%g2, 0x3, %g0
	bne	ret_trap_user_pc_unaligned
	andcc	%l3, 0x1, %g0
	be	ret_trap_user_noclean
	rd	%wim, %g2

	/* Clean 'em windows. */
	wr	%l0, 0x0, %psr
	WRITE_PAUSE
	wr	%g0, 0x0, %wim		! to allow free movement
	WRITE_PAUSE
	mov	%l0, %g3
	b	ret_trap_user_doclean
	save	%g0, %g0, %g0

ret_trap_user_cleanwin_loop:
	or	%g0, %g0, %l1
	/* XXX more XXX */

ret_trap_user_doclean:

ret_trap_user_noclean:
	ld	[%sp + STACKFRAME_SZ + PT_Y], %g1
	wr	%g1, 0x0, %y
	ld	[%sp + STACKFRAME_SZ + PT_G1], %g1
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g2
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g4
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g6
	/* XXX FINISH UP XXX */

	.globl	C_LABEL(sun4c_rett_stackchk)
C_LABEL(sun4c_rett_stackchk):
	be	1f
	and	%sp, 0xfff, %l0		! delay slot

	b,a	ret_trap_user_stack_is_bolixed

	/* See if we have to check the sanity of one page or two */
1:
	add	%l0, 0x38, %l0
	sra	%sp, 29, %l5
	add	%l5, 0x1, %l5
	andncc	%l5, 0x1, %l5
	be	1f
	andncc	%l0, 0xff8, %g0

	/* %sp is in vma hole, yuck */
	b,a	ret_trap_user_stack_is_bolixed

1:
	be	sun4c_rett_onepage	/* Only one page to check */
	lda	[%sp] ASI_PTE, %l1
sun4c_rett_twopages:
	sra	%l0, 29, %l5
	add	%l5, 0x1, %l5
	andncc	%l5, 0x1, %l5
	be	1f
	lda	[%l0] ASI_PTE, %l1

	/* Second page is in vma hole */
	b,a	ret_trap_user_stack_is_bolixed

1:
	srl	%l1, 29, %l1
	andcc	%l1, 0x4, %g0
	bne	sun4c_rett_onepage
	lda	[%sp] ASI_PTE, %l1	

	/* Second page has bad perms */
	b,a	ret_trap_user_stack_is_bolixed

sun4c_rett_onepage:
	srl	%l1, 29, %l1
	andcc	%l1, 0x4, %g0
	bne,a	rett_user_stack_is_ok_entry2
	ldd	[%sp + RW_L0], %l0

	/* A page had bad page permissions, losing... */
	b,a	rett_user_stack_is_bolixed

	.globl	C_LABEL(sun4c_rett_stackchk)
C_LABEL(srmmu_rett_stackchk):
	bne	ret_trap_user_sp_unaligned
	sethi	%hi(KERNBASE), %g1
	cmp	%g1, %fp
	bleu	ret_trap_user_stack_is_bolixed
	mov	AC_M_SFSR, %g1
	lda	[%g1] ASI_M_MMUREGS, %g0
	lda	[%g0] ASI_M_MMUREGS, %g1
	or	%g1, 0x2, %g1
	sta	%g1, [%g0] ASI_M_MMUREGS
	restore	%g0, %g0, %g0
	LOAD_WINDOW(sp)
	save	%g0, %g0, %g0
	andn	%g1, 0x2, %g1
	sta	%g1, [%g0] ASI_M_MMUREGS
	mov	AC_M_SFAR, %g2
	lda	[%g2] ASI_M_MMUREGS, %g2
	mov	AC_M_SFSR, %g1
	lda	[%g1] ASI_M_MMUREGS, %g1
	andcc	%g1, 0x2, %g0
	bne	ret_trap_user_stack_is_bolixed
	nop
	b	ret_trap_user_stack_ok
	nop
