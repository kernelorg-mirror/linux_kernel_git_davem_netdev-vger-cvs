/* rtrap.S: Return from Sparc trap low-level code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/page.h>
#include <asm/ptrace.h>
#include <asm/psr.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/winmacro.h>

	/* AIEEE, this code is scary! */

#define t_psr     l0
#define t_pc      l1
#define t_npc     l2
#define t_wim     l3
#define twin_tmp1 l4
#define twin_tmp2 l5
#define twin_tmp3 l6
#define nwinm1    l7

	/* 7 WINDOW SPARC PATCH INSTRUCTIONS */
	.globl	rtrap_7win_patch1, rtrap_7win_patch2, rtrap_7win_patch3
	.globl	rtrap_7win_patch4, rtrap_7win_patch5
rtrap_7win_patch1:
	srl	%t_wim, 0x6, %l5

rtrap_7win_patch2:
	and	%l5, 0xff, %l5

rtrap_7win_patch3:
	srl	%g1, 7, %g2

rtrap_7win_patch4:
	srl	%g2, 6, %g2

rtrap_7win_patch5:
	and	%g1, 0x7f, %g1
	/* END OF PATCH INSTRUCTIONS */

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

	.globl	ret_trap_entry, rtrap_patch1, rtrap_patch2
	.globl	rtrap_patch3, rtrap_patch4, rtrap_patch5
ret_trap_entry:
	/* If we trapped from kernel, skip all these tests. */
	/* Caller has executed 'andcc %t_psr, PSR_PS, %g0' */
	bne	ret_trap_kernel
	mov	2, %g1

resched_p:
	sethi	%hi(C_LABEL(need_resched)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(need_resched))], %twin_tmp2

	sethi	%hi(C_LABEL(current)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp1

	cmp	%twin_tmp2, 0x0
	be	signal_p
	sethi	%hi(C_LABEL(init_task)), %twin_tmp3

	call	C_LABEL(schedule)
	nop

	/* Try to return again... */
	b	ret_trap_entry
	nop

signal_p:
	/* No signals for swapper. */
	or	%twin_tmp3, %lo(C_LABEL(init_task)), %twin_tmp3
	cmp	%twin_tmp3, %twin_tmp1
	ld	[%twin_tmp1 + TASK_SIGNAL], %twin_tmp2
	be	ret_trap_user
	ld	[%twin_tmp1 + TASK_BLOCKED], %twin_tmp3

	andncc	%twin_tmp2, %twin_tmp3, %twin_tmp2
	be	ret_trap_user
	add	%sp, STACKFRAME_SZ, %o1	! pt_regs arg to do_signal

	/* Build a switch stack to call the c-code. */
	rd	%psr, %g2
	clr	%g3
	sethi	%hi(do_switch_stack), %g6
	rd	%y, %g4
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5

	/* Let do_signal() do the dirty work. */
	mov	%twin_tmp2, %o0		! oldmask
	add	%sp, STACKFRAME_SZ, %o2	! switch_stack ptr
	call	C_LABEL(do_signal)

	/* Undo our switch stack. */
	sethi	%hi(undo_switch_stack), %g6
	jmpl	%g6 + %lo(undo_switch_stack), %g7
	nop

ret_trap_user:
	/* Check if the user wants an AST trap. */
	sethi	%hi(C_LABEL(current)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp2
	ld	[%twin_tmp2 + THREAD_TSS_FLAGS], %twin_tmp1
	srl	%twin_tmp1, 31, %twin_tmp1
	andcc	%twin_tmp1, 0x1, %twin_tmp1
	be,a	ret_trap_noast
	ld	[%twin_tmp2 + THREAD_W_SAVED], %twin_tmp1

	/* Do the AST thing... */
	wr	%l0, 0x0, %psr		/* I HATE SPARC */
	wr	%l0, PSR_ET, %psr	/* ENGINEERS    */
	WRITE_PAUSE

	call	C_LABEL(do_ast)
	add	%sp, STACKFRAME_SZ, %o0	

	b	ret_trap_entry		! try things again
	nop

ret_trap_noast:
	orcc	%g0, %twin_tmp1, %g0
	be,a	ret_trap_nobufwins
	ld	[%twin_tmp2 + THREAD_UMASK], %twin_tmp1

	wr	%l0, 0x0, %psr
	wr	%l0, PSR_ET, %psr
	WRITE_PAUSE

	call	C_LABEL(do_bad_user_rett)
	add	%sp, STACKFRAME_SZ, %o0

	b	ret_trap_entry
	nop

ret_trap_nobufwins:
	/* Load up the user's out registers */
	ldd	[%sp + STACKFRAME_SZ + PT_I0], %i0
	ldd	[%sp + STACKFRAME_SZ + PT_I2], %i2
	ldd	[%sp + STACKFRAME_SZ + PT_I4], %i4
	ldd	[%sp + STACKFRAME_SZ + PT_I6], %i6

	/* If there are already live user windows in the
	 * set we can return from trap safely.
	 */
	orcc	%g0, %twin_tmp1, %g0
	bne	ret_trap_userwins_ok
	ld	[%sp + STACKFRAME_SZ + PT_PC], %t_pc
	
	/* Calculate new %wim, we have to pull a register
	 * window from the users stack.
	 */
	rd	%wim, %t_wim
	sll	%t_wim, 0x1, %l4
rtrap_patch1:
	srl	%t_wim, 0x7, %l5		! patched on 7win Sparcs
	or	%l5, %l4, %l5
rtrap_patch2:
	and	%l5, 0xff, %l5		! patched on 7win Sparcs

	wr	%l5, 0x0, %wim
	WRITE_PAUSE

	/* Here comes the architecture specific branch to the
	 * user stack checking routine for return from traps.
	 */
	b	C_LABEL(sun4c_rett_stackchk)
	andcc	%fp, 0x7, %g0	

ret_trap_userwins_ok:
	sethi	%hi(C_LABEL(current)), %twin_tmp1
	ld	[%twin_tmp1 + %lo(C_LABEL(current))], %twin_tmp1
	ld	[%twin_tmp1 + THREAD_TSS_FLAGS], %twin_tmp2
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %t_npc
	or	%t_pc, %t_npc, %g2
	andcc	%g2, 0x3, %g0
	bne	ret_trap_unaligned_pc
	nop

	andcc	%twin_tmp2, TSS_FLAGS_CLEANWINS, %g0
	be,a	ret_trap_user_noclean
	wr	%t_psr, 0x0, %psr

	rd	%wim, %g2
	wr	%g0, 0x0, %wim		! round and round we go...
	WRITE_PAUSE

	mov	%l0, %g3
	ba	ret_trap_doclean_loop
	save	%g0, %g0, %g0

ret_trap_doclean:
	or	%g0, %g0, %l1
	or	%g0, %g0, %l2
	or	%g0, %g0, %l3
	or	%g0, %g0, %l4
	or	%g0, %g0, %l5
	or	%g0, %g0, %l6
	or	%g0, %g0, %l7
	or	%g0, %g0, %o0
	or	%g0, %g0, %o1
	or	%g0, %g0, %o2
	or	%g0, %g0, %o3
	or	%g0, %g0, %o4
	or	%g0, %g0, %o5
	or	%g0, %g0, %o6
	or	%g0, %g0, %o7

	save	%g0, %g0, %g0

ret_trap_doclean_loop:
	rd	%psr, %g1
	srl	%g2, %g1, %g1
	andcc	%g1, 0x1, %g0
	be,a	ret_trap_doclean
	or	%g0, %g0, %l0

	wr	%g3, 0x0, %psr
	WRITE_PAUSE

	wr	%g2, 0x0, %wim
	WRITE_PAUSE

	ld	[%sp + STACKFRAME_SZ + PT_Y], %g1
	wr	%g1, 0x0, %y
	ld	[%sp + STACKFRAME_SZ + PT_G1], %g1
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g2
	ldd	[%sp + STACKFRAME_SZ + PT_G4], %g4
	ldd	[%sp + STACKFRAME_SZ + PT_G6], %g6
	mov	%t_pc, %o6
	mov	%t_npc, %o7
	or	%g0, %g0, %l0
	or	%g0, %g0, %l1
	or	%g0, %g0, %l2
	or	%g0, %g0, %l3
	or	%g0, %g0, %l4
	or	%g0, %g0, %l5
	or	%g0, %g0, %l6
	or	%g0, %g0, %l7
	or	%g0, %g0, %o0
	or	%g0, %g0, %o1
	or	%g0, %g0, %o2
	or	%g0, %g0, %o3
	or	%g0, %g0, %o4
	or	%g0, %g0, %o5
	jmp	%o6
	rett	%o7

ret_trap_user_noclean:
	WRITE_PAUSE
	ld	[%sp + STACKFRAME_SZ + PT_Y], %g1
	wr	%g1, 0x0, %y
	ld	[%sp + STACKFRAME_SZ + PT_G1], %g1
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g2
	ldd	[%sp + STACKFRAME_SZ + PT_G4], %g4
	ldd	[%sp + STACKFRAME_SZ + PT_G6], %g6
	jmp	%t_pc
	rett	%t_npc
	
ret_trap_unaligned_pc:
	add	%sp, STACKFRAME_SZ, %o0
	ld	[%sp + STACKFRAME_SZ + PT_PC], %o1
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %o2
	call	C_LABEL(do_memaccess_unaligned)
	ld	[%sp + STACKFRAME_SZ + PT_PSR], %o3

ret_trap_kernel:
	wr	%t_psr, 0x0, %psr
	WRITE_PAUSE

	/* Will the rett land us in the invalid window? */
	/* Done by caller: mov 0x2, %g1 */
	sll	%g1, %t_psr, %g1
rtrap_patch3:
	srl	%g1, 8, %g2	! patched on 7win Sparcs
	or	%g1, %g2, %g1
	rd	%wim, %g2
	andcc	%g2, %g1, %g0
	be	1f		! Nope, just return from the trap
	wr	%t_psr, 0x0, %psr

	/* We have to grab a window before returning. */
	sll	%g2, 0x1, %g1
rtrap_patch4:
	srl	%g2, 7,  %g2	! patched on 7win Sparcs
	or	%g1, %g2, %g1
rtrap_patch5:
	and	%g1, 0xff, %g1	! patched on 7win Sparcs

	wr	%g1, 0x0, %wim
	WRITE_PAUSE

	restore	%g0, %g0, %g0

	LOAD_WINDOW(sp)

	b	2f
	save	%g0, %g0, %g0

1:
	WRITE_PAUSE
2:
	/* Reload the entire frame in case this is from a
	 * kernel system call or whatever...
	 */
	ld	[%sp + STACKFRAME_SZ + PT_Y], %g1
	wr	%g1, 0x0, %y
	ldd	[%sp + STACKFRAME_SZ + PT_I0], %i0
	ldd	[%sp + STACKFRAME_SZ + PT_I2], %i2
	ldd	[%sp + STACKFRAME_SZ + PT_I4], %i4
	ldd	[%sp + STACKFRAME_SZ + PT_I6], %i6
	ld	[%sp + STACKFRAME_SZ + PT_G1], %g1
	ldd	[%sp + STACKFRAME_SZ + PT_G2], %g2
	ldd	[%sp + STACKFRAME_SZ + PT_G4], %g4
	ldd	[%sp + STACKFRAME_SZ + PT_G6], %g6
	ld	[%sp + STACKFRAME_SZ + PT_PC], %t_pc
	ld	[%sp + STACKFRAME_SZ + PT_NPC], %t_npc

	jmp	%t_pc
	rett	%t_npc

ret_trap_user_stack_is_bolixed:
	wr	%t_wim, 0x0, %wim
	WRITE_PAUSE

	wr	%t_psr, 0x0, %psr
	wr	%t_psr, PSR_ET, %psr
	WRITE_PAUSE

	call	C_LABEL(do_bad_user_rett)
	add	%sp, STACKFRAME_SZ, %o0

	/* Try it all again. */
	b	ret_trap_entry
	nop

	.globl	C_LABEL(sun4c_rett_stackchk)
C_LABEL(sun4c_rett_stackchk):
	be	1f
	and	%fp, 0xfff, %g1		! delay slot

	b,a	ret_trap_user_stack_is_bolixed

	/* See if we have to check the sanity of one page or two */
1:
	add	%g1, 0x38, %g1
	sra	%fp, 29, %g2
	add	%g2, 0x1, %g2
	andncc	%g2, 0x1, %g2
	be	1f
	andncc	%g1, 0xff8, %g0

	/* %sp is in vma hole, yuck */
	b,a	ret_trap_user_stack_is_bolixed

1:
	be	sun4c_rett_onepage	/* Only one page to check */
	lda	[%fp] ASI_PTE, %g2
sun4c_rett_twopages:
	sra	%g1, 29, %g2
	add	%g2, 0x1, %g2
	andncc	%g2, 0x1, %g2
	be	1f
	lda	[%g1] ASI_PTE, %g2

	/* Second page is in vma hole */
	b,a	ret_trap_user_stack_is_bolixed

1:
	srl	%g2, 29, %g2
	andcc	%g2, 0x4, %g0
	bne	sun4c_rett_onepage
	lda	[%fp] ASI_PTE, %g2

	/* Second page has bad perms */
	b,a	ret_trap_user_stack_is_bolixed

sun4c_rett_onepage:
	srl	%g2, 29, %g2
	andcc	%g2, 0x4, %g0
	bne,a	1f
	restore	%g0, %g0, %g0

	/* A page had bad page permissions, losing... */
	b,a	ret_trap_user_stack_is_bolixed

	/* Whee, things are ok, load the window and continue. */
1:
	LOAD_WINDOW(sp)
	b	ret_trap_userwins_ok
	save	%g0, %g0, %g0

	.globl	C_LABEL(sun4c_rett_stackchk)
C_LABEL(srmmu_rett_stackchk):
	bne	ret_trap_user_stack_is_bolixed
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

	b	ret_trap_userwins_ok
	nop
