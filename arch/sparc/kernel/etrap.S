/* twclean.S: Sparc trap window preparation for entry into the
 *            Linux kernel.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>
#include <asm/head.h>
#include <asm/page.h>
#include <asm/psr.h>
#include <asm/ptrace.h>
#include <asm/winmacro.h>

/* Registers to not touch at all. */
#define t_psr        l0 /* Set by caller */
#define t_pc         l1 /* Set by caller */
#define t_npc        l2 /* Set by caller */
#define t_wim        l3 /* Set by caller */
#define t_kstack     l5 /* Set right before pt_regs frame is built */
#define t_retpc      l6 /* If you change this, change winmacro.h header file */
#define t_systable   l7 /* Never touch this, could be the syscall table ptr. */
#define curptr       g4 /* Set after pt_regs frame is built */

/* Registers that are available. */
#define twin_tmp     l4 /* If you change this, change SAVE_ALL entry.S macro */

	.text
	.align 4

	/* SEVEN WINDOW PATCH INSTRUCTIONS */
	.globl	tsetup_7win_patch1, tsetup_7win_patch2
	.globl	tsetup_7win_patch3, tsetup_7win_patch4
tsetup_7win_patch1:
	sll	%t_wim, 0x6, %t_wim

tsetup_7win_patch2:
	and	%g2, 0x7f, %g2

tsetup_7win_patch3:
	and	%g1, 0x7f, %g1

tsetup_7win_patch4:
	sll	%t_wim, 0x6, %t_wim
	/* END OF PATCH INSTRUCTIONS */

	/* At trap time, interrupts and all generic traps do the
	 * following:
	 *
	 * rd	%psr, %l0
	 * b	some_handler
	 * rd	%wim, %l3
	 * nop
	 *
	 * Then 'some_handler' if it needs a trap frame (ie. it has
	 * to call c-code and the trap cannot be handled in-window)
	 * then it does the SAVE_ALL macro in entry.S which does:
	 *
	 * sethi	%hi(trap_setup), %l4
	 * jmpl		%l4 + %lo(trap_setup), %l6
	 * mov		1, %l4
	 */

	/* 2 3 4    <-- window number
	 * -----
	 * O T S
	 *
	 * O == Current window before trap
	 * T == Window entered when trap occurred
	 * S == Window we will need to save if (1<<T) == %wim
	 *
	 * Before execution gets here, it must be guarenteed that
	 * %l0 contains trap time %psr, %l1 and %l2 contain the
	 * trap pc and npc, %l3 contains the trap time %wim, and
	 * %l4 (%twin_tmp) contains the value '1'.
	 */

	.globl	trap_setup, tsetup_patch1, tsetup_patch2
	.globl	tsetup_patch3, tsetup_patch4
trap_setup:

	/* Caller has executed 'mov 1, %twin_tmp' */

	/* Calculate mask of trap window.  See if from user
	 * or kernel and branch conditionally.
	 */
	sll	%twin_tmp, %l0, %twin_tmp
	andcc	%l0, PSR_PS, %g0
	be	trap_setup_from_user
	andcc	%twin_tmp, %t_wim, %g0

	/* From kernel:
	 * 1) Allocate more kernel stack
	 * 2) Build pt_regs trap frame
	 * 3) Test if in invalid trap window
	 * 4) branch conditionally
	 */
	sub	%fp, (STACKFRAME_SZ + TRACEREG_SZ), %t_kstack
	std	%t_psr, [%t_kstack + STACKFRAME_SZ + PT_PSR]
	st	%t_npc, [%t_kstack + STACKFRAME_SZ + PT_NPC]
	st	%t_wim, [%t_kstack + STACKFRAME_SZ + PT_WIM]
	st	%g1, [%t_kstack + STACKFRAME_SZ + PT_G1]
	std	%g2, [%t_kstack + STACKFRAME_SZ + PT_G2]
	std	%g4, [%t_kstack + STACKFRAME_SZ + PT_G4]
	std	%g6, [%t_kstack + STACKFRAME_SZ + PT_G6]
	rd	%y, %g2
	std	%i0, [%t_kstack + STACKFRAME_SZ + PT_I0]
	std	%i2, [%t_kstack + STACKFRAME_SZ + PT_I2]
	std	%i4, [%t_kstack + STACKFRAME_SZ + PT_I4]
	std	%i6, [%t_kstack + STACKFRAME_SZ + PT_I6]
	be	1f
	st	%g2, [%t_kstack + STACKFRAME_SZ + PT_Y]

	b,a	trap_setup_kernel_spill

	/* Trap from kernel with a window available.
	 * Just do it...
	 */
1:
	jmpl	%t_retpc, %g0		! return to caller
	mov	%t_kstack, %sp		! jump onto new stack in delay slot

trap_setup_kernel_spill:

	/* From kernel trapped into invalid window:
	 * 1) See if any user windows are alive
	 * 2) Branch if so
	 * 3) Calculate new %wim if only kernel windows
	 * 4) Save
	 * 5) Set new %wim
	 * 6) STORE_WINDOW(sp)
	 * 7) Restore
	 * 8) Return to caller
	 */
	set	C_LABEL(current), %curptr
	ld	[%curptr + THREAD_UMASK], %g2
	orcc	%g0, %g2, %g0
	bne	trap_setup_user_spill
	srl	%t_wim, 0x1, %g2

	/* Spill from kernel, but only kernel windows, adjust %wim
	 * and go.
	 */
tsetup_patch1:
	sll	%t_wim, 0x7, %t_wim	! patched on 7 window Sparcs
	or	%t_wim, %g2, %t_wim
	save	%g0, %g0, %g0
	wr	%t_wim, 0x0, %wim

	/* It is only a kernel window to store, just do it. */
	STORE_WINDOW(sp)
	restore	%g0, %g0, %g0
	jmpl	%t_retpc, %g0		! return to caller
	mov	%t_kstack, %sp		! and onto new kernel stack

trap_setup_from_user:
	/* From user:
	 * 1) Grab kernel stack, don't jump onto it yet
	 * 2) Build pt_regs trap frame
	 * 3) Calculate new uwinmask
	 * 4) Branch based upon whether we are in invalid
	 *    trap window
	 */

	/* Caller has executed: andcc %twin_tmp, %t_wim, %g0 */

	/* We can't use %curptr yet. */
	sethi	%hi(C_LABEL(current)), %t_kstack
	ld	[%t_kstack + %lo(C_LABEL(current))], %t_kstack
	ld	[%t_kstack + TASK_KSTACK_PG], %t_kstack
	add	%t_kstack, (PAGE_SIZE - STACKFRAME_SZ - TRACEREG_SZ), %t_kstack
	andn	%t_kstack, 0x7, %t_kstack

	/* Build pt_regs frame. */
	std	%t_psr, [%t_kstack + STACKFRAME_SZ + PT_PSR]
	st	%t_npc, [%t_kstack + STACKFRAME_SZ + PT_NPC]
	st	%t_wim, [%t_kstack + STACKFRAME_SZ + PT_WIM]
	st	%g1, [%t_kstack + STACKFRAME_SZ + PT_G1]
	std	%g2, [%t_kstack + STACKFRAME_SZ + PT_G2]
	std	%g4, [%t_kstack + STACKFRAME_SZ + PT_G4]
	std	%g6, [%t_kstack + STACKFRAME_SZ + PT_G6]
	rd	%y, %g2
	std	%i0, [%t_kstack + STACKFRAME_SZ + PT_I0]
	std	%i2, [%t_kstack + STACKFRAME_SZ + PT_I2]
	std	%i4, [%t_kstack + STACKFRAME_SZ + PT_I4]
	std	%i6, [%t_kstack + STACKFRAME_SZ + PT_I6]
	st	%g2, [%t_kstack + STACKFRAME_SZ + PT_Y]

	sethi	%hi(C_LABEL(current)), %curptr
	ld	[%curptr + %lo(C_LABEL(current))], %curptr

	/* Condition codes say if we are in the trap window */
	bne	trap_setup_user_spill		! yep we are
	st	%g0, [%curptr + THREAD_W_SAVED]	! delay slot

	/* Trap from user, but not into the invalid window.
	 * Calculate new umask.
	 */
	subcc	%t_wim, %twin_tmp, %g2
	bneg,a	1f
	sub	%g2, 0x1, %g2
1:
	andn	%g2, %twin_tmp, %g2
tsetup_patch2:
	and	%g2, 0xff, %g2			! patched on 7win Sparcs
	st	%g2, [%curptr + THREAD_UMASK]	! store new umask
	jmpl	%t_retpc, %g0			! return to caller
	mov	%t_kstack, %sp			! and onto kernel stack

trap_setup_user_spill:
	/* From user trapped into invalid window:
	 * 1) Store new uwinmask
	 * 2) Save
	 * 3) Set new %wim
	 * 4) Check user stack with mmu-specific routine
	 */
	xnor	%twin_tmp, %g0, %g1

tsetup_patch3:
	and	%g1, 0xff, %g1		! patched on 7win Sparcs
	srl	%t_wim, 0x1, %g2

tsetup_patch4:
	sll	%t_wim, 0x7, %t_wim	! patched on 7win Sparcs
	or	%t_wim, %g2, %g2
	andn	%g1, %g2, %g1
	st	%g1, [%curptr + THREAD_UMASK]

	save	%g0, %g0, %g0

	wr	%g2, 0x0, %wim
	WRITE_PAUSE

	/* Call MMU-architecture dependant stack checking
	 * routine.
	 */
	.globl	C_LABEL(tsetup_mmu_patchme)
C_LABEL(tsetup_mmu_patchme):
	b	C_LABEL(tsetup_sun4c_stackchk)
	andcc	%sp, 0x7, %g0		! first test

trap_setup_user_stack_is_bolixed:
	/* From user/kernel into invalid window w/bad user stack:
	 * 1) Place %sp into tss save area
	 * 2) Place register window into tss save area
	 * 3) Update tss.w_saved counter
	 * 4) Return to caller
	 */
	ld	[%curptr + THREAD_W_SAVED], %g3
	sll	%g3, 0x2, %g3
	add	%curptr, %g3, %g3
	st	%sp, [%g3 + THREAD_STACK_PTRS]
	sub	%g3, %curptr, %g3
	sll	%g3, 0x4, %g3
	add	%curptr, %g3, %g3
	STORE_WINDOW(g3 + THREAD_REG_WINDOW)
	sub	%g3, %curptr, %g3
	srl	%g3, 0x6, %g3
	add	%g3, 0x1, %g3
	st	%g3, [%curptr + THREAD_W_SAVED]

	restore	%g0, %g0, %g0

	jmpl	%t_retpc, %g0
	mov	%t_kstack, %sp

trap_setup_good_ustack:
	/* Caller has executed:	std %l0, [%sp + RW_L0] */
	std	%l2, [%sp + RW_L2]
	std	%l4, [%sp + RW_L4]
	std	%l6, [%sp + RW_L6]
	std	%i0, [%sp + RW_I0]
	std	%i2, [%sp + RW_I2]
	std	%i4, [%sp + RW_I4]
	std	%i6, [%sp + RW_I6]
	restore %g0, %g0, %g0

trap_setup_finish_up:
	jmpl	%t_retpc, %g0
	mov	%t_kstack, %sp

	/* Architecture specific stack checking routines */
	.globl	C_LABEL(tsetup_sun4c_stackchk)
	.globl	C_LABEL(tsetup_srmmu_stackchk)

C_LABEL(tsetup_sun4c_stackchk):
	be	1f
	sra	%sp, 29, %g1

	b,a	trap_setup_user_stack_is_bolixed

1:
	add	%glob_tmp, 0x1, %glob_tmp
	andncc	%glob_tmp, 0x1, %g0
	be	1f
	and	%sp, 0xfff, %glob_tmp		! delay slot

	b,a	trap_setup_user_stack_is_bolixed

	/* See if our dump area will be on more than one
	 * page.
	 */
1:
	add	%glob_tmp, 0x38, %glob_tmp
	andncc	%glob_tmp, 0xff8, %g0
	be	tsetup_sun4c_onepage		! only one page to check
	lda	[%sp] ASI_PTE, %glob_tmp	! have to check first page anyways

tsetup_sun4c_twopages:
	/* Is first page ok permission wise? */
	srl	%glob_tmp, 29, %glob_tmp
	cmp	%glob_tmp, 0x6
	be	1f
	add	%sp, REGWIN_SZ, %glob_tmp	/* Is second page in vma hole? */

	b,a	trap_setup_user_stack_is_bolixed

1:
	sra	%glob_tmp, 29, %glob_tmp
	add	%glob_tmp, 0x1, %glob_tmp
	andncc	%glob_tmp, 0x1, %g0
	be	1f
	add	%sp, REGWIN_SZ, %glob_tmp

	b,a	trap_setup_user_stack_is_bolixed

1:
	lda	[%glob_tmp] ASI_PTE, %glob_tmp

tsetup_sun4c_onepage:
	srl	%glob_tmp, 29, %glob_tmp
	cmp	%glob_tmp, 0x6				! can user write to it?
	be,a	trap_setup_good_ustack			! success
	std	%l0, [%sp + RW_L0]			! fill them slots...

	b,a	trap_setup_user_stack_is_bolixed


C_LABEL(tsetup_srmmu_stackchk):
	/* Check results of callers andcc %sp, 0x7, %g0 */
	bne	trap_setup_user_stack_is_bolixed
	sethi	%hi(KERNBASE), %glob_tmp
	cmp	%glob_tmp, %sp
	bleu	trap_setup_user_stack_is_bolixed

	/* Clear the fault status and turn on the no_fault bit. */
	mov	AC_M_SFSR, %glob_tmp			! delay from above...
	lda	[%glob_tmp] ASI_M_MMUREGS, %g0		! eat SFSR
	lda	[%g0] ASI_M_MMUREGS, %glob_tmp		! read MMU control
	or	%glob_tmp, 0x2, %glob_tmp		! or in no_fault bit
	sta	%glob_tmp, [%g0] ASI_M_MMUREGS		! set it

	/* Dump the registers and cross fingers. */
	STORE_WINDOW(sp)

	/* Clear the no_fault bit and check the status. */
	andn	%glob_tmp, 0x2, %glob_tmp
	sta	%glob_tmp, [%g0] ASI_M_MMUREGS
	mov	AC_M_SFAR, %glob_tmp
	lda	[%glob_tmp] ASI_M_MMUREGS, %g0
	mov	AC_M_SFSR, %glob_tmp
	lda	[%glob_tmp] ASI_M_MMUREGS, %glob_tmp
	andcc	%glob_tmp, 0x2, %g0			! did we fault?
	be,a	trap_setup_finish_up			! cool beans, success
	restore	%g0, %g0, %g0				! back to trap window

	b,a	trap_setup_user_stack_is_bolixed	! we faulted, ugh
