/* $Id: etrap.S,v 1.15 1997-05-17 11:50:49 davem Exp $
 * etrap.S: Preparing for entry into the kernel on Sparc V9.
 *
 * Copyright (C) 1996, 1997 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

#include <asm/asi.h>
#include <asm/pstate.h>
#include <asm/ptrace.h>
#include <asm/page.h>
#include <asm/spitfire.h>
#include <asm/head.h>

	/* We assume that pstate, when entering this, has AG and
	 * IE bits set, MG and IG clear.
	 *
	 * We also guarentee for caller that AG %g4 and %g5 will have
	 * their values preserved and left in %l4 and %l5 respectively
	 * for him (fault handling needs this).
	 */

	.text
	.align	32
	.globl	etrap, etrap_irq
etrap:
	rdpr		%pil, %g2
etrap_irq:
	rdpr		%tstate, %g1
	sllx		%g2, 20, %g2
	or		%g1, %g2, %g1

	/* What happens more often? etrap when already in priv or from userland? */
	andcc		%g1, TSTATE_PRIV, %g0
	bne,a,pn	%xcc, 1f
	 sub		%sp, REGWIN_SZ + TRACEREG_SZ - STACK_BIAS, %g2

	/* Just when going from userland to privileged mode,
	 * we have to change this stuff.
	 *
	 * Setup to run in NUCLEUS context, stash user context in
	 * secondary for later trap return.  Note we must not change
	 * trap level until PRIMARY_CONTEXT is set to zero, else
	 * we fall out of NUCLEUS too soon and crash hard.
	 */
	mov		PRIMARY_CONTEXT, %g1
	ldxa		[%g1] ASI_DMMU, %g2
	stxa		%g0, [%g1] ASI_DMMU

	mov		SECONDARY_CONTEXT, %g1
	stxa		%g2, [%g1] ASI_DMMU

	sethi		%uhi(KERNBASE), %g2
	or		%g2, %ulo(KERNBASE), %g2
	sethi		%hi(current_set), %g1
	or		%g1, %lo(current_set), %g1
	sllx		%g2, 32, %g2
	flush		%g2				! needed for set of PRIMARY_CTX
	ldx		[%g1 + %g2], %g1
#ifdef __SMP__
/* FIXME: Fix the above insn for SMP */
#endif
	mov		1, %g2
	sllx		%g2, (PAGE_SHIFT + 1), %g2
	sub		%g2, (TRACEREG_SZ + REGWIN_SZ), %g2
	add		%g1, %g2, %g2
	rdpr		%tstate, %g1
1:
	stx		%g1, [%g2 + REGWIN_SZ + PT_V9_TSTATE]
	rdpr		%tpc, %g1
	rdpr		%tnpc, %g3
	stx		%g1, [%g2 + REGWIN_SZ + PT_V9_TPC]
	rd		%y, %g1
	stx		%g3, [%g2 + REGWIN_SZ + PT_V9_TNPC]
	stx		%g1, [%g2 + REGWIN_SZ + PT_V9_Y]

	wrpr		%g0, 0x0, %tl

	rdpr		%pstate, %g1
	save		%g2, -STACK_BIAS, %sp

	/* Must guarentee that here andcc of TSTATE_PRIV at the top is
	 * still valid in %ccr register.  Don't show this trick to your
	 * mom. -DaveM
	 */
	bne,pn		%xcc, 1f
	 rdpr		%canrestore, %l0
	wrpr		%g0, 0, %canrestore
	wrpr		%l0, 0, %otherwin

	rdpr		%wstate, %l7
	sll		%l7, 3, %l7
	wrpr		%l7, %wstate

1:
	mov		%g1, %l1
	mov		%g4, %l4
	mov		%g5, %l5
	mov		%g7, %l2
	wrpr		%l1, PSTATE_AG, %pstate
	stx		%g1, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G1]
	stx		%g2, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G2]
	stx		%g3, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G3]
	stx		%g4, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G4]
	stx		%g5, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G5]
	stx		%g6, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G6]
	stx		%g7, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_G7]
	stx		%i0, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I0]
	stx		%i1, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I1]
	stx		%i2, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I2]
	stx		%i3, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I3]
	stx		%i4, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I4]
	stx		%i5, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I5]
	stx		%i6, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I6]
	stx		%i7, [%sp + STACK_BIAS + REGWIN_SZ + PT_V9_I7]
	wrpr		%l1, (PSTATE_IE | PSTATE_AG), %pstate
	sethi		%uhi(KERNBASE), %g4
	or		%g4, %ulo(KERNBASE), %g4
	srlx		%sp, (PAGE_SHIFT + 1), %g6
	sllx		%g4, 32, %g4
	jmpl		%l2 + 0x4, %g0
	 sllx		%g6, (PAGE_SHIFT + 1), %g6
#ifdef __SMP__
/* FIXME: Fix the above insn for SMP */
#endif

	.globl	etraptl1
etraptl1:
	rdpr	%tstate, %g1
	ba,pt	%xcc, 1b
	 sub	%sp, REGWIN_SZ + TRACEREG_SZ - STACK_BIAS, %g2
