/* $Id: memset.S,v 1.3 1996-09-24 05:23:00 davem Exp $
 * memset.S: I doubt you can do this much more efficiently.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/cprefix.h>

	/* Store 32 bytes at (BASE + OFFSET) using value SOURCE. */
#define ZERO_BLOCK_FIRST(base, offset, source)	\
	std	source, [base + offset + 0x08]; \
	std	source, [base + offset + 0x10]; \
	std	source, [base + offset + 0x18]; \

#define ZERO_BLOCK(base, offset, source)	\
	std	source, [base + offset + 0x00]; \
	std	source, [base + offset + 0x08]; \
	std	source, [base + offset + 0x10]; \
	std	source, [base + offset + 0x18]; \

	/* Note: The ordering here is to get better insn pairing. */
#define MEMSET_DO_END_WORDS(base, nwords, source)	\
	st	source, [base + 0x00];			\
memset_end_word_loop:					\
	subcc	nwords, 1, nwords;			\
	add	base, 4, base;				\
	bne,a	memset_end_word_loop;			\
	 st	source, [base + 0x00];

	.text
	.align	4

	.globl	C_LABEL(__memset), C_LABEL(memset), C_LABEL(__bzero)
C_LABEL(memset):
C_LABEL(__memset):
	sll	%o1, 24, %g2			! get 8 bits
	srl	%g2, 8, %g3			! get 8 more
	or	%g2, %g3, %g2			! merge
	srl	%g2, 16, %g3			! get 16 more
	b	1f				! go inside main code
	 or	%g3, %g2, %g3			! merge
C_LABEL(__bzero):
	clr	%g3				! get all 32 bits, as zero
1:
	andcc	%o0, 0x2, %g0			! word aligned?
	mov	%g3, %g2			! another copy in %g2
	mov	%o0, %g4			! for return value later
	be,a	0f				! yep, word aligned
	 andcc	%o0, 4, %g0			! dword aligned?
	add	%o0, 2, %o0			! add now, so store can pair
	sub	%o2, 2, %o2			! detract from len
	sth	%g2, [%o0 - 0x02]		! send the hword
	andcc	%o0, 4, %g0			! dword aligned?
0:
	be,a	0f				! yep, dword aligned
	 cmp	%o2, 0x20			! enough left to optimize?
	add	%o0, 4, %o0			! add now, so store can pair
	sub	%o2, 4, %o2			! detract from len
	st	%g2, [%o0 - 0x04]		! send the word
	cmp	%o2, 0x20			! enough left to optimize?
0:
	bge	1f				! yep, can optimize
	 subcc	%o2, 0x80, %o2			! can we do full 128 bytes?
	b	3f				! small buffer, handled below
	 andcc	%o2, 0x1c, %g1			! any words left?
1:
	bge,a	memset_do_it_all		! yep, can do full 128 bytes
	 std	%g2, [%o0 + 0x00]		! get ahead of ourselves
	addcc	%o2, 0x40, %o2			! maybe can do 64 bytes more?
	bcc	2f				! if sign didnt change, we cant
	 sub	%o0, 0x60, %o0			! adjust dest ptr anyways
	b	memset_do_half			! yes, can do 64 bytes
	 add	%o0, 0x20, %o0			! re-adjust dest ptr up
2:
	b	memset_do_quarter		! can only do 32 bytes more
	 add	%o2, 0x20, %o2			! re-adjust len
memset_do_it_all:	ZERO_BLOCK_FIRST(%o0, 0x00, %g2)
			ZERO_BLOCK(%o0, 0x20, %g2)
memset_do_half:		ZERO_BLOCK(%o0, 0x40, %g2)
memset_do_quarter:	ZERO_BLOCK(%o0, 0x60, %g2)
	subcc	%o2, 0x80, %o2			! can we do full 128 bytes again?
	add	%o0, 0x80, %o0			! adjust dest ptr forward
	bge,a	memset_do_it_all		! yep, can do full 128 bytes
	 std	%g2, [%o0 + 0x00]		! get ahead of ourselves
	andcc	%o2, 0x7c, %g1			! any words left?
3:
	be	5f				! less than 4 bytes to go
	 srl	%g1, 2, %g1			! compute nwords either way
	MEMSET_DO_END_WORDS(%o0, %g1, %g2)
5:
	andcc	%o2, 3, %o2			! anything left at all?
	be	6f				! nope, get out of here
	 addcc	%o2, -1, %g0			! one byte left?
	bne	2f				! nope, at least 2 bytes left
	 subcc	%o2, 2, %g0			! exactly two left?
	stb	%g2, [%o0 + 0x00]		! just one byte, do it to it
	retl					! return
	 mov	%g4, %o0			! give back orig dest ptr
2:
	sth	%g2, [%o0 + 0x00]		! do the one hword
	bne,a	6f				! there is still a trailing byte
	 stb	%g2, [%o0 + 0x02]		! do it to it
6:
	retl					! return
	 mov	%g4, %o0			! give back orig dest ptr
