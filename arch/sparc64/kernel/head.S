/* $Id: head.S,v 1.2 1996-12-26 17:54:16 davem Exp $
 * head.S: Initial boot code for the Sparc64 port of Linux.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/pstate.h>

#include "ttable.S"

sparc64_boot:
	rdpr	%ver, %g1			/* Get VERSION register.	*/
	mov	%o4, %g2			/* Get OpenPROM vector.		*/

	/* We must be careful, 32-bit OpenBOOT will get confused if it
	 * tries to save away a register window to a 64-bit kernel
	 * stack address.  Flush all windows, disable interrupts,
	 * remap if necessary, jump onto kernel trap table, then kernel
	 * stack, or else we die.
	 */
	flushw						/* Flush register file.      */
	wrpr	%g0, 0xf, %pil				/* Interrupts off.           */

	/* Remap ourselves to upper 64-bit addresses if necessary.
	 * SILO64 will have loaded us to the right location already.
	 */
	mov	%o7, %g4
current_pc:
	call	1f
	 mov	%o7, %g3
1:
	mov	%g4, %o7

	set	current_pc, %g7
	cmp	%g3, %g7
	be	go_to_highmem
	 nop

	/* XXX Do remapping here. */

go_to_highmem:
	set	execute_in_high_mem, %g7
	jmpl	%g7, %g0
	 nop

execute_in_high_mem:

	set	nwindows, %g7
	and	%g1, VERS_MAXWIN, %g5
	add	%g5, 1, %g4
	stx	%g4, [%g7]
	set	nwindowsm1, %g6
	stx	%g5, [%g6]
	set	romvec, %g7
	stx	%g2, [%g7]
	set	prom_sp, %g7
	stx	%sp, [%g7]
	set	sparc64_ttable_tl0, %g5
	wrpr	%g5, %tba
	set	bootup_kernel_stack, %sp
	mov	0, %fp
	wrpr	%g0, PSTATE_KERNEL, %pstate
	wrpr	%g0, WSTATE_KERNEL, %wstate
	wrpr	%g0, 0x0, %tl

	/* XXX Map in PROM 32-bit trampoline code. */
	
	call	prom_init
	 mov	%o4, %o0

	/* Off we go.... */
	call	start_kernel
	 nop

	/* Not reached... */
