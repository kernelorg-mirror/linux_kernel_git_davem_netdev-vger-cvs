/* memcpy.S: Sparc optimized memcpy code.
 *
 *  Copyright(C) 1995 Linus Torvalds
 *  Copyright(C) 1996 David S. Miller
 *  Copyright(C) 1996 Eddie C. Dost
 *  Copyright(C) 1996 Jakub Jelinek
 *
 * derived from:
 *	e-mail between David and Eddie.
 */

#include <asm/cprefix.h>

/* Both these macros have to start with exactly the same insn */
#define MOVE_BIGCHUNK(src, dst, offset, t0, t1, t2, t3, t4, t5) \
	ldd	[%src + offset + 0x18], %t0; \
	ldd	[%src + offset + 0x10], %t2; \
	ldd	[%src + offset + 0x08], %t4; \
	st	%t0, [%dst + offset + 0x18]; \
	st	%t1, [%dst + offset + 0x1c]; \
	st	%t2, [%dst + offset + 0x10]; \
	st	%t3, [%dst + offset + 0x14]; \
	ldd	[%src + offset + 0x00], %t0; \
	st	%t0, [%dst + offset + 0x00]; \
	st	%t1, [%dst + offset + 0x04]; \
	st	%t4, [%dst + offset + 0x08]; \
	st	%t5, [%dst + offset + 0x0c];

#define MOVE_BIGALIGNCHUNK(src, dst, offset, t0, t1, t2, t3, t4, t5) \
	ldd	[%src + offset + 0x18], %t0; \
	ldd	[%src + offset + 0x10], %t2; \
	ldd	[%src + offset + 0x08], %t4; \
	std	%t0, [%dst + offset + 0x18]; \
	std	%t2, [%dst + offset + 0x10]; \
	ldd	[%src + offset + 0x00], %t0; \
	std	%t4, [%dst + offset + 0x08]; \
	std	%t0, [%dst + offset + 0x00];

#define MOVE_LASTCHUNK(src, dst, offset, t0, t1, t2, t3) \
	ldd	[%src - offset - 0x08], %t0; \
	ldd	[%src - offset - 0x00], %t2; \
	st	%t0, [%dst - offset - 0x08]; \
	st	%t1, [%dst - offset - 0x04]; \
	st	%t2, [%dst - offset - 0x00]; \
	st	%t3, [%dst - offset + 0x04];

	.text
	.align	4

	.globl	C_LABEL(__memcpy), C_LABEL(memcpy), C_LABEL(bcopy)
	.globl	C_LABEL(amemmove), C_LABEL(memmove)
C_LABEL(amemmove):
C_LABEL(memmove):
/* This should be kept as optimized as possible */
	cmp	%o0, %o1
	bleu	1f
	 mov	%o0, %g1

	add	%o1, %o2, %o4
	cmp	%o4, %o0
	bleu	2f
	 xor	%o0, %o1, %o4

/* But I think from now on, we can hold on. Or tell me, is memmoving
 * overlapping regions such a nice game? */

	add	%o1, %o2, %o1
	add	%o0, %o2, %o0
	sub	%o1, 1, %o1
	sub	%o0, 1, %o0
	
reverse_bytes:
	ldub	[%o1], %o4
	subcc	%o2, 1, %o2
	stb	%o4, [%o0]
	sub	%o1, 1, %o1
	bne	reverse_bytes
	 sub	%o0, 1, %o0

	retl
 	 mov	%g1, %o0

/* And here start optimizing again... */

dword_align:
	andcc	%o1, 1, %g0
	be	4f
	 andcc	%o1, 2, %g0

	ldub	[%o1], %g2
	add	%o1, 1, %o1
	stb	%g2, [%o0]
	sub	%o2, 1, %o2
	bne	3f
	 add	%o0, 1, %o0

	lduh	[%o1], %g2
	add	%o1, 2, %o1
	sth	%g2, [%o0]
	sub	%o2, 2, %o2
	b	3f
	 add	%o0, 2, %o0
4:
	lduh	[%o1], %g2
	add	%o1, 2, %o1
	sth	%g2, [%o0]
	sub	%o2, 2, %o2
	b	3f
	 add	%o0, 2, %o0

C_LABEL(bcopy):
	mov	%o0, %o3
	mov	%o1, %o0
	mov	%o3, %o1
C_LABEL(__memcpy):
C_LABEL(memcpy):	/* %o0=dst %o1=src %o2=len */
	mov	%o0, %g1
1:
	xor	%o0, %o1, %o4
2:
	andcc	%o4, 3, %g0
	bne	cannot_optimize
	 cmp	%o2, 7		! 3 might be eaten by align, leaves < 4.

	bleu	cannot_optimize
	 andcc	%o1, 3, %g0

	bne	dword_align
3:
	 andcc	%o1, 4, %g0

	be	2f
	 sethi	%hi(memcpy_table_end), %g7

	ld	[%o1], %o4
	sub	%o2, 4, %o2
	st	%o4, [%o0]
	add	%o1, 4, %o1
	add	%o0, 4, %o0
2:
	andcc	%o2, 0xffffff80, %o3
	be	3f
	 andcc	%o0, 4, %g0

	be	ldd_std + 4
5:
	MOVE_BIGCHUNK(o1, o0, 0x00, o4, o5, g2, g3, g4, g5)
	MOVE_BIGCHUNK(o1, o0, 0x20, o4, o5, g2, g3, g4, g5)
	MOVE_BIGCHUNK(o1, o0, 0x40, o4, o5, g2, g3, g4, g5)
	MOVE_BIGCHUNK(o1, o0, 0x60, o4, o5, g2, g3, g4, g5)
	subcc	%o3, 128, %o3
	add	%o1, 128, %o1
	bne	5b
	 add	%o0, 128, %o0
3:
	andcc	%o2, 0x70, %o3
	be	memcpy_table_end
	 andcc	%o2, 8, %g0

	or	%g7, %lo(memcpy_table_end), %o5
	srl	%o3, 1, %o4
	sub	%o5, %o3, %o5
	add	%o1, %o3, %o1
	sub	%o5, %o4, %o5
	jmp	%o5
	 add	%o0, %o3, %o0

memcpy_table:
	MOVE_LASTCHUNK(o1, o0, 0x68, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x58, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x48, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x38, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x28, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x18, g2, g3, g4, g5)
	MOVE_LASTCHUNK(o1, o0, 0x08, g2, g3, g4, g5)

memcpy_table_end:
	be	1f
	 andcc	%o2, 4, %g0

	ldd	[%o1], %g2
	add	%o0, 8, %o0
	add	%o1, 8, %o1
	st	%g2, [%o0 - 0x08]
	st	%g3, [%o0 - 0x04]
1:
	be	1f
	 andcc	%o2, 2, %g0

	ld	[%o1], %g2
	add	%o1, 4, %o1
	st	%g2, [%o0]
	add	%o0, 4, %o0
1:
	be	1f
	 andcc	%o2, 1, %g0

	lduh	[%o1], %g2
	add	%o1, 2, %o1
	sth	%g2, [%o0]
	add	%o0, 2, %o0
1:
	be	1f
	 nop

	ldub	[%o1], %g2
	stb	%g2, [%o0]
1:
	retl
 	 mov	%g1, %o0
ldd_std:
	MOVE_BIGALIGNCHUNK(o1, o0, 0x00, o4, o5, g2, g3, g4, g5)
	MOVE_BIGALIGNCHUNK(o1, o0, 0x20, o4, o5, g2, g3, g4, g5)
	MOVE_BIGALIGNCHUNK(o1, o0, 0x40, o4, o5, g2, g3, g4, g5)
	MOVE_BIGALIGNCHUNK(o1, o0, 0x60, o4, o5, g2, g3, g4, g5)
	subcc	%o3, 128, %o3
	add	%o1, 128, %o1
	bne	ldd_std
	 add	%o0, 128, %o0

	andcc	%o2, 0x70, %o3
	be	memcpy_table_end
	 andcc	%o2, 8, %g0

	or	%g7, %lo(memcpy_table_end), %o5
	srl	%o3, 1, %o4
	sub	%o5, %o3, %o5
	add	%o1, %o3, %o1
	sub	%o5, %o4, %o5
	jmp	%o5
	 add	%o0, %o3, %o0

cannot_optimize:
	tst	%o2
	be	out
	 /* Do subcc from end_bytes here. If going out, better this than a nop */
end_bytes:
	subcc	%o2, 1, %o2
	ldub	[%o1], %o4
	add	%o1, 1, %o1
	stb	%o4, [%o0]
	bne	end_bytes
	 add	%o0, 1, %o0
out:
	retl
 	 mov	%g1, %o0
