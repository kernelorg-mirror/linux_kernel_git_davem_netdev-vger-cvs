/* $Id: sys32.S,v 1.10 2000-01-11 10:03:41 davem Exp $
 * sys32.S: I-cache tricks for 32-bit compatability layer simple
 *          conversions.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1998 Jakub Jelinek   (jj@ultra.linux.cz)
 */

/* NOTE: call as jump breaks return stack, we have to avoid that */

	.text

	.align		32
	.globl		sys32_mmap
sys32_mmap:
	srl		%o4, 0, %o4
	sethi		%hi(sys_mmap), %g1
	jmpl		%g1 + %lo(sys_mmap), %g0
	 srl		%o5, 0, %o5

	.align		32
	.globl		sys32_lseek
	.globl		sys32_chmod, sys32_chown16, sys32_lchown16, sys32_fchown16, sys32_mknod
	.globl		sys32_setuid16, sys32_getuid16, sys32_setgid16, sys32_getgid16
sys32_lseek:
	sra		%o1, 0, %o1
	sethi		%hi(sys_lseek), %g1
	jmpl		%g1 + %lo(sys_lseek), %g0
	 nop
sys32_chmod:
	sethi		%hi(0xffff), %g2
	sethi		%hi(sys_chmod), %g1
	orcc		%g2, %lo(0xffff), %g2
	jmpl		%g1 + %lo(sys_chmod), %g0
	 and		%o1, %g2, %o1
sys32_chown16:
	sll		%o1, 16, %o1
	sethi		%hi(sys_chown), %g1
	sll		%o2, 16, %o2
	sra		%o1, 16, %o1
	jmpl		%g1 + %lo(sys_chown), %g0
	 sra		%o2, 16, %o2
sys32_lchown16:
	sll		%o1, 16, %o1
	sethi		%hi(sys_lchown), %g1
	sll		%o2, 16, %o2
	sra		%o1, 16, %o1
	jmpl		%g1 + %lo(sys_lchown), %g0
	 sra		%o2, 16, %o2
sys32_fchown16:
	sll		%o1, 16, %o1
	sethi		%hi(sys_fchown), %g1
	sll		%o2, 16, %o2
	sra		%o1, 16, %o1
	jmpl		%g1 + %lo(sys_fchown), %g0
	 sra		%o2, 16, %o2
sys32_mknod:
	sethi		%hi(0xffff), %g2
	sethi		%hi(sys_mknod), %g1
	orcc		%g2, %lo(0xffff), %g2
	jmpl		%g1 + %lo(sys_mknod), %g0
	 and		%o2, %g2, %o2
sys32_setuid16:
	sethi		%hi(0xffff), %g2
	sethi		%hi(sys_setuid), %g1
	or		%g2, %lo(0xffff), %g2
	jmpl		%g1 + %lo(sys_setuid), %g0
	 and		%o0, %g2, %o0
sys32_getuid16:
	/* XXX DUH, need sysctl widget... */
sys32_setgid16:
	sethi		%hi(0xffff), %g2
	sethi		%hi(sys_setgid), %g1
	or		%g2, %lo(0xffff), %g2
	jmpl		%g1 + %lo(sys_setgid), %g0
	 and		%o0, %g2, %o0
sys32_getgid16:
	/* XXX DUH, need sysctl widget... */

	.align		32
	.globl		sys32_sendto, sys32_recvfrom, sys32_getsockopt
sys32_sendto:
	sethi		%hi(sys_sendto), %g1
	jmpl		%g1 + %lo(sys_sendto), %g0
	 srl		%o4, 0, %o4
sys32_recvfrom:
	srl		%o4, 0, %o4
	sethi		%hi(sys_recvfrom), %g1
	jmpl		%g1 + %lo(sys_recvfrom), %g0
	 srl		%o5, 0, %o5
sys32_getsockopt:
	sethi		%hi(sys_getsockopt), %g1
	jmpl		%g1 + %lo(sys_getsockopt), %g0
	 srl		%o4, 0, %o4

	.globl		sys32_bdflush
sys32_bdflush:
	sethi		%hi(sys_bdflush), %g1
	jmpl		%g1 + %lo(sys_bdflush), %g0
	 sra		%o1, 0, %o1

	.align		32
	.globl		sys32_mmap2
sys32_mmap2:
	srl		%o4, 0, %o4
	sethi		%hi(sys_mmap), %g1
	srl		%o5, 0, %o5
	jmpl		%g1 + %lo(sys_mmap), %g0
	 sllx		%o5, 12, %o5
