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
 * First successful task switch 05/13/95 21:52:37
 */
	.align 4
	.globl	C_LABEL(sparc_switch_to), rnop7
C_LABEL(sparc_switch_to):
	save	%sp, -SWSTACK_SZ, %sp
	mov	%i0, %g1

	/* Save kernel state. */
	_SV; _SV; _SV; _SV; _SV; _SV;
rnop7:
	_SV; _RS;
	_RS; _RS; _RS; _RS; _RS; _RS;
	STORE_SWITCH_STACK(sp, i7)
	LOAD_CURRENT(g3)
	st	%sp, [%g3 + THREAD_KSP]

	/* Load new kernel state. */
	wr	%g2, PSR_ET, %psr
	sethi	%hi(C_LABEL(current)), %g6
	st	%g1, [%g6 + %lo(C_LABEL(current))]
	ld	[%g1 + THREAD_KSP], %g6
	ldd	[%g6 + STACKFRAME_SZ + SS_PSR], %g2
	ldd	[%g6 + STACKFRAME_SZ + SS_Y], %g4
	wr	%g5, 0x0, %wim;    WRITE_PAUSE;
	wr	%g2, PSR_ET, %psr; WRITE_PAUSE;
	wr	%g4, 0x0, %y
	LOAD_WINDOW(g6)

	/* Get new context. */
	ld	[%g1 + THREAD_CONTEXT], %g7
	tst	%g7
	bneg	1f			! this must be swapper
	sethi	%hi(AC_CONTEXT), %g4	! else set new context
	stba	%g7, [%g4] ASI_CONTROL

	/* cross fingers, return %pc is in %g3 from
	 * the switch stack unload.
	 */
1:
	wr	%g2, 0x0, %psr		! traps on
	WRITE_PAUSE

	jmp	%g3 + 0x8
	restore	%g0, %g0, %g0		! relinquish switch stack
