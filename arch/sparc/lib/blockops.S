/* $Id: blockops.S,v 1.1 1996-09-07 05:40:31 davem Exp $
 * blockops.S: Common block zero optimized routines.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>

	/* Zero out 64 bytes of memory at (buf + offset).
	 * Assumes %g1 contains zero.
	 */
#define BLAST_BLOCK_BIG(buf, offset) \
	std	%g0, [buf + offset + 0x38]; \
	std	%g0, [buf + offset + 0x30]; \
	std	%g0, [buf + offset + 0x28]; \
	std	%g0, [buf + offset + 0x20]; \
	std	%g0, [buf + offset + 0x18]; \
	std	%g0, [buf + offset + 0x10]; \
	std	%g0, [buf + offset + 0x08]; \
	std	%g0, [buf + offset + 0x00];

	/* Profiling evidence indicates that memset() is
	 * commonly called for blocks of size PAGE_SIZE,
	 * 512, 1024, and 2048 (for buffers and pages)
	 * and with a second arg of zero.  We assume in
	 * all of these cases that the buffer is aligned
	 * on at least an 8 byte boundry.
	 *
	 * Therefore we special case them to make them
	 * as fast as possible.  We also have a catch-all
	 * version for variable sizes not in the above
	 * set when the second arg is zero as well.  We
	 * make no alignment assumptions for these cases.
	 * Later when the unaligned trap handler from kernel
	 * mode is complete we can relax this.
	 */

	.text
	.align	4

	.globl	C_LABEL(bzero_page), C_LABEL(bzero_512), C_LABEL(bzero_1024)
	.globl	C_LABEL(bzero_2048), C_LABEL(bzero_variable)
C_LABEL(bzero_page):
	/* %o0 = buf */
	or	%g0, %g0, %g1
	or	%o0, %g0, %o1
	or	%g0, 0x10, %g2
1:
	BLAST_BLOCK_BIG(%o0, 0x00)
	BLAST_BLOCK_BIG(%o0, 0x40)
	BLAST_BLOCK_BIG(%o0, 0x80)
	subcc	%g2, 1, %g2
	BLAST_BLOCK_BIG(%o0, 0xc0)
	bne	1b
	 add	%o0, 0x100, %o0

	retl
	 mov	%o1, %o0

C_LABEL(bzero_512):
	/* %o0 = buf */
	or	%g0, %g0, %g1
	or	%o0, %g0, %o1
	or	%g0, 0x02, %g2
1:
	BLAST_BLOCK_BIG(%o0, 0x00)
	BLAST_BLOCK_BIG(%o0, 0x40)
	BLAST_BLOCK_BIG(%o0, 0x80)
	subcc	%g2, 1, %g2
	BLAST_BLOCK_BIG(%o0, 0xc0)
	bne	1b
	 add	%o0, 0x100, %o0

	retl
	 mov	%o1, %o0

C_LABEL(bzero_1024):
	/* %o0 = buf */
	or	%g0, %g0, %g1
	or	%o0, %g0, %o1
	or	%g0, 0x04, %g2
1:
	BLAST_BLOCK_BIG(%o0, 0x00)
	BLAST_BLOCK_BIG(%o0, 0x40)
	BLAST_BLOCK_BIG(%o0, 0x80)
	subcc	%g2, 1, %g2
	BLAST_BLOCK_BIG(%o0, 0xc0)
	bne	1b
	 add	%o0, 0x100, %o0

	retl
	 mov	%o1, %o0

C_LABEL(bzero_2048):
	/* %o0 = buf */
	or	%g0, %g0, %g1
	or	%o0, %g0, %o1
	or	%g0, 0x08, %g2
1:
	BLAST_BLOCK_BIG(%o0, 0x00)
	BLAST_BLOCK_BIG(%o0, 0x40)
	BLAST_BLOCK_BIG(%o0, 0x80)
	subcc	%g2, 1, %g2
	BLAST_BLOCK_BIG(%o0, 0xc0)
	bne	1b
	 add	%o0, 0x100, %o0

	retl
	 mov	%o1, %o0

C_LABEL(bzero_variable):
	/* %o0 = buf, %o1 = zero (unused), %o2 = length */
	or	%g0, %g0, %g1
	or	%o0, %g0, %o1

	andcc	%o0, 0x07, %g0
	be	2f
	 srl	%o2, 0x08, %g2

	subcc	%o2, 16, %g0
	bleu	7f
	 stb	%g0, [%o0]

1:
	sub	%o2, 1, %o2
	add	%o0, 1, %o0
	andcc	%o2, 0x07, %g0
	bne,a	1b
	 stb	%g0, [%o0]

	srl	%o2, 0x08, %g2
2:
	cmp	%g2, 0x00
	bne,a	4f
	 srl	%o2, 0x04, %g2

3:
	BLAST_BLOCK_BIG(%o0, 0x00)
	BLAST_BLOCK_BIG(%o0, 0x40)
	BLAST_BLOCK_BIG(%o0, 0x80)
	subcc	%g2, 1, %g2
	BLAST_BLOCK_BIG(%o0, 0xc0)
	bne	3b
	 add	%o0, 0x100, %o0

	srl	%o2, 0x04, %g2
4:
	andcc	%g2, 0x0f, %g2
	be,a	6f
	 srl	%o2, 2, %g2

5:
	std	%g0, [%o0 + 0x08]
	subcc	%g2, 1, %g2
	std	%g0, [%o0 + 0x00]
	bne	3b
	 add	%o0, 0x10, %o0

	srl	%o2, 2, %g2
6:
	andcc	%g2, 3, %g2
	be,a	7f
	 andcc	%o2, 3, %o2

0:
	st	%g0, [%o0]
	subcc	%g2, 1, %g2
	bne	0b
	 add	%o0, 4, %o0

	andcc	%o2, 3, %o2
7:
	subcc	%o2, 1, %o2
	stb	%g0, [%o0]
	bne	7b
	 add	%o0, 1, %o0

	retl
	 mov	%o1, %o0
