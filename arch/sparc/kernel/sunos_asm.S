/* sunos_asm.S: SunOS system calls which must have a low-level
 *              entry point to operate correctly.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

	.text
	.align 4

	/* SunOS getpid() returns pid in %o0 and ppid in %o1 */
	.globl	C_LABEL(sunos_getpid)
C_LABEL(sunos_getpid):
	call	C_LABEL(sys_getppid)
	nop	
	call	C_LABEL(sys_getpid)
	mov	%o0, %l0
	retl
	mov	%l0, %o1

	/* SunOS getuid() returns uid in %o0 and euid in %o1 */
	.globl	C_LABEL(sunos_getuid)
C_LABEL(sunos_getuid):
	call	C_LABEL(sys_geteuid)
	nop
	call	C_LABEL(sys_getuid)
	mov	%o0, %l0
	retl
	mov	%l0, %o1

	/* SunOS getgid() returns gid in %o0 and egid in %o1 */
	.globl	C_LABEL(sunos_getgid)
C_LABEL(sunos_getgid):
	call	C_LABEL(sys_getegid)
	nop
	call	C_LABEL(sys_getgid)
	mov	%o0, %l0
	retl
	mov	%l0, %o1


