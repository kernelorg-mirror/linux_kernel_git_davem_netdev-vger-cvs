/* switch.S: Sparc task switch code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/head.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/cprefix.h>
#include <asm/psr.h>
#include <asm/ptrace.h>
#include <asm/winmacro.h>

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
	.align 4
	.globl	C_LABEL(sparc_switch_to)
C_LABEL(sparc_switch_to):
	/* Globals are volatile across function calls, use them only
	 * until we save the locals etc.
	 */
	mov	%o0, %g1		/* Save away new proc, used below */

	/* Make sure all user/kernel windows are on the stack and
	 * %wim is one window 'behind' us.
	 */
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

	/* Build switch stack. */
	rd	%psr, %g2
	mov	%o7, %g3			! switch saved %pc
	rd	%y, %g4				! switch saved %y
	sethi	%hi(do_switch_stack), %g6
	jmpl	%g6 + %lo(do_switch_stack), %g7
	rd	%wim, %g5			! switch saved %wim

	/* Save stack ptr we have now... */
	sethi	%hi(C_LABEL(current)), %g3
	ld	[%g3 + %lo(C_LABEL(current))], %g3
	st	%sp, [%g3 + THREAD_KSP]		! save the ksp

	/* Disable traps, current %psr has PSR_ET set. */
	wr	%g2, PSR_ET, %psr

	/* Now it is safe to load up the new 'current'. */
	sethi	%hi(C_LABEL(current)), %g6
	st	%g1, [%g6 + %lo(C_LABEL(current))]
	
	/* We are now sane, we have a good stack and our state is reflected
	 * properly in 'current'.  Let it rip. Do the rest of the switch
	 * stack stuff.
	 */
	ld	[%g1 + THREAD_KSP], %g6
	ldd	[%g6 + STACKFRAME_SZ + SS_PSR], %g2
	ldd	[%g6 + STACKFRAME_SZ + SS_Y], %g4

	/* Load in the new kernel %wim then the %psr with traps
	 * enabled.
	 */
	wr	%g5, 0x0, %wim
	WRITE_PAUSE

	wr	%g2, PSR_ET, %psr	! into new cwp, traps off
	WRITE_PAUSE

	LOAD_WINDOW(g6)			! reload origional reg set
	add	%g6, SWSTACK_SZ, %sp	! toss away switch stack
	wr	%g4, 0x0, %y		! restore saved %y reg

	/* New strategy, set new mmu context here, thus we
	 * will need different switches for different mmu
	 * types, oh well...  Here on the sun4c, we flush
	 * the current context before switching to a new
	 * one.
	 */
	ld	[%g1 + THREAD_CONTEXT], %g7
	tst	%g7
	bneg	1f			! swapper has 'any' context
	nop

	/* Move locals aside for a second, to flush the cache. */
	mov	%l4, %g4
	mov	%l6, %g5
	mov	%l7, %g6
	sethi	%hi(C_LABEL(sun4c_ctxflush)), %l6
	ld	[%l6 + %lo(C_LABEL(sun4c_ctxflush))], %l6
	jmpl	%l6, %l4
	nop

	/* Restore locals and change ctx register. */
	mov	%g4, %l4
	mov	%g5, %l6
	mov	%g6, %l7
	sethi	%hi(AC_CONTEXT), %g4
	stba	%g7, [%g4] ASI_CONTROL

	/* cross fingers, return %pc is in %g3 from
	 * the switch stack unload.
	 */
1:
	wr	%g2, 0x0, %psr		! traps on
	WRITE_PAUSE

	jmpl	%g3 + 0x8, %g0		! return %pc
	nop
