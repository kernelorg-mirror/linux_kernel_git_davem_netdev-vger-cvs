/* switch.S: Sparc task switch code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/head.h>
#include <asm/cprefix.h>
#include <asm/psr.h>
#include <asm/ptrace.h>

/* Context switch code.  I don't feel like playing around with
 * inline gcc-assembly to do this right, so here it is.  The new
 * process's task_struct ptr is passed in %o0.
 *
 * This is still work in progress.
 * ONLY MAKE PROM CALLS FOR DIAGNOSTICS WHEN TRAPS ARE ON!!!!!
 *
 * First successful task switch 05/13/95 21:52:37
 *
 */

/* XXX Lots of problems fixed, but my my my very complicated and
 * XXX contorted, fix dave fix, go linux go
 *
 * XXX ALSO, This completely assumes that schedule() allocate a register
 * XXX window... UGH!
 */
	.align 4
	.globl C_LABEL(sparc_switch_to)
C_LABEL(sparc_switch_to):
	/* Globals are volatile across function calls, use them only
	 * until we save the locals etc.
	 */
	mov	%o0, %g1		/* Save away new proc, used below */
	rd	%psr, %g2

	andn	%g2, PSR_PIL, %g2	/* turn off IRQ levels, leave PSR_ET on */
	wr	%g2, PSR_PIL, %psr	/* NO interrupts please... */
	WRITE_PAUSE

	/* Save state of old process */
	.globl rnop7
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
	save	%sp, -STACKFRAME_SZ, %sp
rnop7:	save	%sp, -STACKFRAME_SZ, %sp
	restore
	restore
	restore
	restore
	restore
	restore

	/* BOGUS: CWP should not change at all... tsk tsk tsk */
	rd	%psr, %g3
	andn	%g2, PSR_CWP, %g2		! integrate with old %psr
	and	%g3, PSR_CWP, %g3		! only care about CWP bits now
	or	%g3, %g2, %g2			! switch saved %psr
	mov	%o7, %g3			! switch saved %pc
	rd	%y, %g4				! switch saved %y
	
	/* Build switch stack */
	sethi	%hi(do_switch_stack), %g6
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5			! switch saved %wim

	/* Save stack ptr we have now... */
	sethi	%hi(C_LABEL(current)), %g3
	ld	[%g3 + %lo(C_LABEL(current))], %g3
	st	%sp, [%g3 + THREAD_KSP]		! save the ksp

	wr	%g2, (PSR_PIL | PSR_ET), %psr	! no traps, no intrs
	WRITE_PAUSE

	/* Load up the new 'current' */
	sethi	%hi(C_LABEL(current)), %g6
	st	%g1, [%g6 + %lo(C_LABEL(current))]
	
	/* Load up new processes stack, we always switch to the kernel stack */

	/* Be CAREFUL, use globals for temporaries, because after we change the
	 * %psr the window could change and you will most likely be accessing
	 * different outs, ins, and locals than you origionally were.
	 */
	ld	[%g1 + THREAD_KSP], %g3

	/* New procs %psr */
	ld	[%g3 + STACKFRAME_SZ + SS_PSR], %g2
	andn	%g2, (PSR_PIL | PSR_ET), %g2
	wr	%g2, PSR_PIL, %psr	/* No ints, no traps */
	WRITE_PAUSE

	/* We could be in a different window NOW. Assume nothing about the
	 * current set of in, out and local registers.
	 */

	/* New procs %wim */
	ld	[%g3 + STACKFRAME_SZ + SS_WIM], %l4
	wr	%l4, 0x0, %wim               /* Use it */

	/* We are now sane, we have a good stack and our state is reflected
	 * properly in 'current'.  Let it rip. Do the rest of the switch
	 * stack stuff.
	 */
	sethi	%hi(undo_switch_stack), %g6
	jmpl	%g6 + %lo(undo_switch_stack), %g7
	mov	%g3, %sp		! new procs switch stack

	andn	%g2, (PSR_PIL | PSR_ET), %g2
	wr	%g2, PSR_PIL, %psr	! Traps on, no interrupts.
	wr	%g2, (PSR_PIL | PSR_ET), %psr
	WRITE_PAUSE

	mov	%g3, %o7		! return %pc
	
	/* cross fingers, return %pc is in %o7 from switch stack unload */
	retl
	wr	%g4, 0x0, %y		! restore saved %y reg

