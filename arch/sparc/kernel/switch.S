/* switch.S: Sparc task switch code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/head.h>
#include <asm/cprefix.h>
#include <asm/psr.h>
#include <asm/ptrace.h>

/* Context switch code.  I don't feel like playing around with
 * inline gcc-assembly to do this right (this may change some day),
 * so here it is.  The new process's task_struct ptr is passed in
 * %o0.
 *
 * XXX This is still (very much still...) work in progress. XXX
 * XXX I still think this can be done more cleanly.         XXX
 *
 * First successful task switch 05/13/95 21:52:37
 *
 */
	/* 7 WINDOW SPARC PATCH INSTRUCTIONS */
	.align 4
	.globl	switch_7win_patch1, switch_7win_patch2
switch_7win_patch1:	srl	%g3, 0x7, %g5
switch_7win_patch2:	and	%g3, 0x7f, %g3
	/* END OF PATCH INSTRUCTIONS */

	.align 4
	.globl	C_LABEL(sparc_switch_to), switch_patch1, switch_patch2
C_LABEL(sparc_switch_to):
	/* Globals are volatile across function calls, use them only
	 * until we save the locals etc.
	 */
	mov	%o0, %g1		/* Save away new proc, used below */
	rd	%psr, %g2

	or	%g2, PSR_PIL, %g2
	wr	%g2, 0x0, %psr		/* NO interrupts please... */
	WRITE_PAUSE

	/* Make sure all user windows are on the stack. */
	.globl rnop7
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
rnop7:
	/* These two instructions get nop'd out on 7window Sparcs. */
	save	%sp, -STACKFRAME_SZ, %sp
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0
	restore	%g0, %g0, %g0

	/* Build switch stack.  But first turn off both traps
	 * and interrupts so we can catch weird traps happening
	 * in this fragile code.
	 */
	rd	%psr, %g2
	andn	%g2, (PSR_PIL | PSR_ET), %g3
	wr	%g3, 0x0, %psr
	WRITE_PAUSE

	mov	%o7, %g3			! switch saved %pc
	rd	%y, %g4				! switch saved %y
	sethi	%hi(do_switch_stack), %g6
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5			! switch saved %wim

	/* Save stack ptr we have now... */
	sethi	%hi(C_LABEL(current)), %g3
	ld	[%g3 + %lo(C_LABEL(current))], %g3
	st	%sp, [%g3 + THREAD_KSP]		! save the ksp

	/* Now it is safe to load up the new 'current'. */
	sethi	%hi(C_LABEL(current)), %g6
	st	%g1, [%g6 + %lo(C_LABEL(current))]
	
	/* We are now sane, we have a good stack and our state is reflected
	 * properly in 'current'.  Let it rip. Do the rest of the switch
	 * stack stuff.
	 */
	ld	[%g1 + THREAD_KSP], %g4
	mov	0x2, %g3
	ld	[%g4 + STACKFRAME_SZ + SS_PSR], %g2

		/* Calculate new %wim such that the first restore
		 * causes a window underflow to occur.  This
		 * guarentees that the kernel sees a consistent set
		 * of registers and that return to user mode happens
		 * in the proper window.
		 */
		sll	%g3, %g2, %g3
switch_patch1:	srl	%g3, 0x8, %g5
		or	%g3, %g5, %g3
switch_patch2:	and	%g3, 0xff, %g3

		/* New kernel %wim */
		wr	%g3, 0x0, %wim
		WRITE_PAUSE

	/* Just to put us in the right window for
	 * reloading the switch stack.
	 */
	rd	%psr, %g3
	and	%g2, PSR_CWP, %g2
	andn	%g3, PSR_CWP, %g3
	or	%g3, %g2, %g3
	wr	%g3, 0x0, %psr
	WRITE_PAUSE

	sethi	%hi(undo_switch_stack), %g6
	jmpl	%g6 + %lo(undo_switch_stack), %g7
	mov	%g4, %sp

	/* Load in the final kernel %psr with traps
	 * enabled.
	 */
	wr	%g2, 0x0, %psr
	WRITE_PAUSE

	/* cross fingers, return %pc is in %g3 from
	 * the switch stack unload.
	 */
	jmpl	%g3 + 0x8, %g0		! return %pc
	wr	%g4, 0x0, %y		! restore saved %y reg

