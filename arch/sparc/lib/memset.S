/* linux/arch/sparc/lib/memset.S: Sparc optimized memset and bzero code
 * Hand optimized from GNU libc's memset
 * Copyright (C) 1991,1996 Free Software Foundation
 * Copyright (C) 1996 Jakub Jelinek <jj@sunsite.mff.cuni.cz>
 * Copyright (C) 1996 David S> Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>

	/* Store 16 bytes at (BASE + OFFSET) using value SOURCE. */
#define ZERO_SMALL_BLOCK(base, offset, source)  \
	st	source, [base + offset + 0x00]; \
	st	source, [base + offset + 0x04]; \
	st	source, [base + offset + 0x08]; \
	st	source, [base + offset + 0x0c];

	/* Store 32 bytes at (BASE + OFFSET) using value SOURCE. */
#define ZERO_MED_BLOCK(base, offset, source)  \
	st	source, [base + offset + 0x00]; \
	st	source, [base + offset + 0x04]; \
	st	source, [base + offset + 0x08]; \
	st	source, [base + offset + 0x0c]; \
	st	source, [base + offset + 0x10]; \
	st	source, [base + offset + 0x14]; \
	st	source, [base + offset + 0x18]; \
	st	source, [base + offset + 0x1c];

	/* Store 64 bytes at (BASE + OFFSET) using value SOURCE. */
#define ZERO_BIG_BLOCK(base, offset, source)    \
	st	source, [base + offset + 0x00]; \
	st	source, [base + offset + 0x04]; \
	st	source, [base + offset + 0x08]; \
	st	source, [base + offset + 0x0c]; \
	st	source, [base + offset + 0x10]; \
	st	source, [base + offset + 0x14]; \
	st	source, [base + offset + 0x18]; \
	st	source, [base + offset + 0x1c]; \
	st	source, [base + offset + 0x20]; \
	st	source, [base + offset + 0x24]; \
	st	source, [base + offset + 0x28]; \
	st	source, [base + offset + 0x2c]; \
	st	source, [base + offset + 0x30]; \
	st	source, [base + offset + 0x34]; \
	st	source, [base + offset + 0x38]; \
	st	source, [base + offset + 0x3c];

	.text
	.align 4
	.globl	C_LABEL(kernel_bzero), C_LABEL(memset), C_LABEL(__memset)
C_LABEL(memset):
C_LABEL(__memset):
	and	%o1, 0xff, %g3
	sll	%g3, 8, %g2
	or	%g3, %g2, %g3
	sll	%g3, 0x10, %g2
	or	%g3, %g2, %g3
	b	memset_body
	 mov	%o2, %o1

C_LABEL(kernel_bzero):
	mov	%g0, %g3

memset_body:
	mov	%o0, %g2
	cmp	%o1, 7
	bleu	memset_rest
	 andcc	%o0, 3, %o2
	
	be	1f
	 srl	%o1, 2, %o3

	cmp	%o2, 3
	be	2f
	 stb	%g3, [%o0]

	cmp	%o2, 2
	be	2f
	 stb	%g3, [%o0 + 0x01]

	stb	%g3, [%o0 + 0x02]
2:
	sub	%o2, 0x04, %o2
	sub	%o0, %o2, %o0
	add	%o1, %o2, %o1	! Now everything is 4 aligned and o1 is len to run
	srl	%o1, 2, %o3
1:
	andcc	%o3, 7, %o2	! o2 = (len >> 2) & 0x7
	be	6f
	 srl	%o1, 5, %o3

	cmp	%o2, 3
	bleu	2f
	 and	%o2, 3, %o2

	ZERO_SMALL_BLOCK(%o0, 0x00, %g3)
	cmp	%o2, 0
	be	6f
	 add	%o0, 16, %o0
	
2:
	cmp	%o2, 1
	be	7f
	 st	%g3, [%o0 + 0x00]

	add	%o0, 4, %o0

	cmp	%o2, 2
	be	7f
	 st	%g3, [%o0 + 0x00]

	add	%o0, 4, %o0
	st	%g3, [%o0 + 0x00]
7:
	add	%o0, 4, %o0
6:
	andcc	%o3, 3, %o2
	be	3f
	 andcc	%o3, -4, %o3
5:
	ZERO_MED_BLOCK(%o0, 0x00, %g3)
	subcc	%o2, 1, %o2
	bne	5b
	 add	%o0, 32, %o0

	andcc	%o3, -4, %o3
3:
	be	9f
	 and	%o1, 3, %o1
4:
	ZERO_BIG_BLOCK(%o0, 0x00, %g3)
	ZERO_BIG_BLOCK(%o0, 0x40, %g3)
	subcc	%o3, 4, %o3
	bne	4b
	 add	%o0, 128, %o0
9:
	orcc	%g0, %o1, %g0
8:
	be	memset_return
	 sub	%o1, 1, %o1

	stb	%g3, [%o0 + 0x00]
	b	9b
	 add	%o0, 1, %o0

memset_rest:
	bne	9b
	 cmp	%o1, 3

	bleu	8b
	 orcc	%g0, %o1, %g0

	st	%g3, [%o0 + 0x00]
	add	%o0, 4, %o0

	b	8b
	 subcc	%o1, 4, %o1

memset_return:
	retl
	 mov	%g3, %o0
