/* strlen_user.S: Sparc strlen from userspace.
 *
 *  Copyright(C) 1996 David S. Miller
 */

#include <asm/cprefix.h>
#include <asm/ptrace.h>

	.text
	.align	4

	.globl	C_LABEL(__strlen_user)
C_LABEL(__strlen_user):
	/* %o0 = str */
	ld	[%g6 + THREAD_EX_COUNT], %g1
	set	strlen_failure, %g2
	add	%g1, 1, %g3
	st	%o7, [%g6 + THREAD_EX_PC]
	st	%g3, [%g6 + THREAD_EX_COUNT]
	st	%g2, [%g6 + THREAD_EX_EXPC]

	mov	0, %o1
1:
	ldub	[%o0], %o2
	cmp	%o2, 0
	add	%o0, 1, %o0
	bne	1b
	 add	%o1, 1, %o1

	st	%g1, [%g6 + THREAD_EX_COUNT]
	retl
	 mov	%o1, %o0

strlen_failure:
	jmpl	%g3 + 0x8, %g0
	 mov	0, %o0
