/* $Id: switch.S,v 1.21 1996-09-19 20:27:07 davem Exp $
 * switch.S: Sparc task switch code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/head.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/cprefix.h>
#include <asm/psr.h>
#include <asm/asmmacro.h>
#include <asm/ptrace.h>
#include <asm/winmacro.h>

#define sw_ntask     g1
#define sw_psr       g4
#define sw_wim       g5
#define sw_tmp       g2
#define sw_ctx       g3
#define curptr       g6

/* Context switch code.  The new process's task_struct
 * ptr is passed as the first parameter.
 *
 * First successful task switch 05/13/95 21:52:37
 *
 * Fastest Sparc switch() in the entire world, yada yada,
 * Sparc gives me a rock solid hardon some times...
 */
	.align 4
	.globl	C_LABEL(sparc_switch_to)
C_LABEL(sparc_switch_to):
	mov	%o0, %sw_ntask

	/* Save kernel state. */
	FLUSH_ALL_KERNEL_WINDOWS; 
	rd	%psr, %sw_psr
	rd	%wim, %sw_wim
	std	%sw_psr, [%curptr + THREAD_KPSR]
	std	%sp, [%curptr + THREAD_KSP]

	/* Load new kernel state. */
	wr	%sw_psr, PSR_ET, %psr
	WRITE_PAUSE
	mov	%sw_ntask, %curptr		! this is atomic... ;-)
#ifdef __SMP__
	rd	%tbr, %sw_psr
	sethi	%hi(C_LABEL(current_set)), %sw_tmp
	or	%sw_tmp, %lo(C_LABEL(current_set)), %sw_tmp
	srl	%sw_psr, 10, %sw_psr
	and	%sw_psr, 0xc, %sw_psr
	st	%curptr, [%sw_tmp + %sw_psr]
#else
	sethi	%hi(C_LABEL(current_set)), %sw_tmp
	st	%curptr, [%sw_tmp + %lo(C_LABEL(current_set))]
#endif
	ldd	[%curptr + THREAD_KPSR], %sw_psr
	wr	%sw_psr, PSR_ET, %psr
	WRITE_PAUSE
	wr	%sw_wim, 0x0, %wim
	WRITE_PAUSE
	ldd	[%curptr + THREAD_KSP], %sp
	LOAD_WINDOW(sp)

	wr	%sw_psr, 0x0, %psr		! traps back on
	WRITE_PAUSE

	retl
	 nop
