/* $Id: switch.S,v 1.16 1996-03-16 05:24:17 davem Exp $
 * switch.S: Sparc task switch code.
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

#define sw_ntask     g1
#define sw_psr       g2
#define sw_wim       g3
#define sw_tmp       g6
#define sw_ctx       g7

	.align 4
	.globl	switch_7win_patch
switch_7win_patch:
	and	%g6, 0x7f, %g6

/* Context switch code.  The new process's task_struct
 * ptr is passed as the first parameter.
 *
 * First successful task switch 05/13/95 21:52:37
 *
 * Unmatched task switching speed, eat this Sun.
 */
	.globl	C_LABEL(sparc_switch_to)
C_LABEL(sparc_switch_to):
	mov	%o0, %sw_ntask

	rd	%psr, %sw_psr

	mov	1, %g7			! spin counter

	wr	%sw_psr, PSR_ET, %psr	! traps off
	WRITE_PAUSE

	rd	%wim, %g6		! must be read with traps off

	mov	1, %g4			! window mask shit const in g4

	wr	%g0, 0x0, %wim		! clear the world so we can spin
	WRITE_PAUSE

	.globl	switch_patch
switch_patch:
	and	%g6, 0xff, %g6		! wim bit in g6

	restore	%g0, %g0, %g0

	rd	%psr, %g5
	sll	%g4, %g5, %g5
	mov	%g5, %sw_wim
spin:
	andcc	%g5, %g6, %g0
	bne,a	unspin
	 save	%g7, -1, %g7
	STORE_WINDOW(sp)
	restore	%g7, 1, %g7
	rd	%psr, %g5
	b	spin
	 sll	%g4, %g5, %g5

unspin:
	cmp	%g7, 0
	bne,a	unspin
	 save	%g7, -1, %g7
	
	STORE_WINDOW(sp)
	LOAD_CURRENT(sw_tmp, sw_ctx)
	std	%sw_psr, [%sw_tmp + THREAD_KPSR]
	std	%sp, [%sw_tmp + THREAD_KSP]

	/* Load new kernel state. */
	sethi	%hi(C_LABEL(current_set)), %sw_tmp
	st	%sw_ntask, [%sw_tmp + %lo(C_LABEL(current_set))]
	ldd	[%sw_ntask + THREAD_KPSR], %sw_psr
	wr	%sw_psr, PSR_ET, %psr
	WRITE_PAUSE
	wr	%sw_wim, 0x0, %wim
	WRITE_PAUSE
	ldd	[%sw_ntask + THREAD_KSP], %sp
	LOAD_WINDOW(sp)

	wr	%sw_psr, 0x0, %psr		! traps back on
	WRITE_PAUSE

	retl
	 nop

