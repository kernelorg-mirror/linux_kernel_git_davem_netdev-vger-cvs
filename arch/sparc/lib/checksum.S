/* checksum.S: Sparc optimized checksum code.
 *
 *  Copyright(C) 1995 Linus Torvalds
 *  Copyright(C) 1995 Miguel de Icaza
 *  Copyright(C) 1996 David S. Miller
 *
 * derived from:
 *	Linux/Alpha checksum c-code
 *      Linux/ix86 inline checksum assembly
 *      RFC1071 Computing the Internet Checksum (esp. Jacobsons m68k code)
 *	David Mosberger-Tang for optimized reference c-code
 *	BSD4.4 portable checksum routine
 */

#include <asm-sparc/cprefix.h>

	/* This new code is somewhat better than the original code,
	 * I'm sure I'll be able to find an even better way some day.
	 */

#define CSUM_BIGCHUNK_FIRST(ptr, sum, offset, tmp0, tmp1)		\
	ld	[ptr + offset + 0x18], tmp1; addcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x14], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x10], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x0c], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x08], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x04], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x00], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x3c], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x38], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x34], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x30], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x2c], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x28], tmp1; addxcc	tmp0, sum, sum;	\
	ld	[ptr + offset + 0x24], tmp0; addxcc	tmp1, sum, sum;	\
	ld	[ptr + offset + 0x20], tmp1; addxcc	tmp0, sum, sum;	\
	addxcc	tmp1, sum, sum;

#define CSUM_BIGCHUNK(ptr, accum, offset, tmp0, tmp1)					\
	ld	[ptr + offset + 0x1c], tmp0;	ld	[ptr + offset + 0x18], tmp1;	\
	addxcc	tmp0, accum, accum;		ld	[ptr + offset + 0x14], tmp0;	\
	addxcc	tmp1, accum, accum;		ld	[ptr + offset + 0x10], tmp1;	\
	addxcc	tmp0, accum, accum;		ld	[ptr + offset + 0x0c], tmp0;	\
	addxcc	tmp1, accum, accum;		ld	[ptr + offset + 0x08], tmp1;	\
	addxcc	tmp0, accum, accum;		ld	[ptr + offset + 0x04], tmp0;	\
	addxcc	tmp1, accum, accum;		ld	[ptr + offset + 0x00], tmp1;	\
	addxcc	tmp0, accum, accum;		addxcc	tmp1, accum, accum;

	/* Can anyone do better than this? */
#define CSUM_WORD_ALIGN(ptr, csum, len, tmp0, tmp1)	\
	lduh	[ptr + 0x00], tmp0;			\
	sub	len, 2, len;				\
	sll	tmp0, 16, tmp0;				\
	add	ptr, 2, ptr;				\
	addcc	tmp0, csum, csum;			\
	srl	csum, 16, tmp1;				\
	addx	%g0, tmp1, tmp0;			\
	sll	csum, 16, csum;				\
	sll	tmp0, 16, tmp1;				\
	srl	csum, 16, csum;				\
	or	tmp1, csum, csum;

#define CSUM_DO_END_WORDS(ptr, csum, nwords, tmp)	\
	ld	[ptr + 0x00], tmp;			\
csum_end_word_loop:					\
	add	ptr, 4, ptr;				\
	addcc	tmp, csum, csum;			\
	addx	%g0, csum, csum;			\
	subcc	nwords, 1, nwords;			\
	bne,a	csum_end_word_loop;			\
	 ld	[ptr + 0x00], tmp;

	.text
	.align	4
	.globl	C_LABEL(csum_partial)
C_LABEL(csum_partial):				! %o0 = buf, %o1 = len, %o2 = sum
	andcc	%o0, 0x2, %g0			! check for word alignment
	be,a	0f				! yep, it is aligned already
	 cmp	%o1, 0x20			! optimization possible?
	CSUM_WORD_ALIGN(%o0, %o2, %o1, %o4, %o5)
	cmp	%o1, 0x20			! optimization possible?
0:	bge	1f				! yep, go for it
	 subcc	%o1, 0x80, %o1			! see if full 128 is possible
	b	3f				! no optimization, small buffer
	 andcc	%o1, 0x1c, %g1			! compute remaining words
1:	bge,a	csum_partial_do_it_all		! more than 128 bytes to go
	 ld	[%o0 + 0x00 + 0x1c], %o4	! yada yada
	addcc	%o1, 0x40, %o1			! can we do 64 bytes?
	bcc	2f				! branch if sign did not change
	 subcc	%o0, 0x60, %o0			! detract buf ptr, force clear carry
	b	csum_partial_do_half		! at least 64 bytes to go
	 add	%o0, 0x20, %o0			! indeed, carry is clear
2:	b	csum_partial_do_quarter		! at least 32 bytes to go
	 add	%o1, 0x20, %o1			! indeed, carry is clear
csum_partial_do_it_all:	CSUM_BIGCHUNK_FIRST(%o0, %o2, 0x00, %o4, %o5)
csum_partial_do_half:	CSUM_BIGCHUNK(%o0, %o2, 0x40, %o4, %o5)
csum_partial_do_quarter:CSUM_BIGCHUNK(%o0, %o2, 0x60, %o4, %o5)
	addx	%g0, %o2, %o2			! get remaining carry bit
	subcc	%o1, 0x80, %o1			! try to do another 128
	add	%o0, 0x80, %o0			! advance buf ptr
	bge,a	csum_partial_do_it_all		! all right
	 ld	[%o0 + 0x00 + 0x1c], %o4	! get ahead of ourselves
	addcc	%o1, 0x40, %o1			! can we do 64 more bytes?
	bcs,a	csum_partial_do_half		! yes, if the sign changed
	 subcc	%o0, 0x40, %o0			! indeed, clears carry flag
	addcc	%o1, 0x20, %o1			! can we do 32 more bytes?
	bcs,a	csum_partial_do_quarter		! yes, if the sign changed
	 subcc	%o0, 0x60, %o0			! indeed, clears carry flag
	andcc	%o1, 0x1c, %g1			! mask nword bits in len
3:	be	5f				! less than 4 bytes remaining
	 srl	%g1, 2, %g1			! compute nwords into %g1
	CSUM_DO_END_WORDS(%o0, %o2, %g1, %o4)
5:	andcc	%o1, 3, %o1			! anything left? (clears carry bit)
	be	7f				! nope, get outta here
	 addcc	%o1, -1, %g0			! only 1 byte left? (clears carry bit)
	bne	2f				! nope, at least 1 halfword remains
	 subcc	%o1, 2, %o1			! figure out if only halfword remains
	b	4f				! just one byte left
	 or	%g0, %g0, %o4			! fake out zero halfword
2:	lduh	[%o0 + 0x00], %o4		! get halfword
	be	6f				! branch if no further byte remains
	 add	%o0, 2, %o0			! advance buf ptr either way
	sll	%o4, 16, %o4			! position halfword for below
4:	ldub	[%o0 + 0x00], %o5		! get last byte in buffer
	sll	%o5, 8, %o5			! position for big endian
	or	%o5, %o4, %o4			! or with %o4 virtual halfword
6:	addcc	%o4, %o2, %o2			! perform final addition to csum
7:	retl					! return from procedure
	 addx	%g0, %o2, %o0			! yes, this is valid in all cases

#define CSUMCOPY_BIGCHUNK_FIRST(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ldd	[src + offset + 0x10], t2;  ldd		[src + offset + 0x08], t4;	\
	st	t0, [dest + offset + 0x18]; addcc	t0, sum, sum;			\
	st	t1, [dest + offset + 0x1c]; addxcc	t1, sum, sum;			\
	st	t2, [dest + offset + 0x10]; addxcc	t2, sum, sum;			\
	ldd	[src + offset + 0x00], t0;						\
	st	t3, [dest + offset + 0x14]; addxcc	t3, sum, sum;			\
	st	t4, [dest + offset + 0x08]; addxcc	t4, sum, sum;			\
	st	t5, [dest + offset + 0x0c]; addxcc	t5, sum, sum;			\
	ldd	[src + offset + 0x38], t2;						\
	st	t0, [dest + offset + 0x00]; addxcc	t0, sum, sum;			\
	st	t1, [dest + offset + 0x04]; addxcc	t1, sum, sum;			\
	ldd	[src + offset + 0x30], t4;						\
	st	t2, [dest + offset + 0x38]; addxcc	t2, sum, sum;			\
	st	t3, [dest + offset + 0x3c]; addxcc	t3, sum, sum;			\
	ldd	[src + offset + 0x28], t0;						\
	st	t4, [dest + offset + 0x30]; addxcc	t4, sum, sum;			\
	st	t5, [dest + offset + 0x34]; addxcc	t5, sum, sum;			\
	ldd	[src + offset + 0x20], t2;						\
	st	t0, [dest + offset + 0x28]; addxcc	t0, sum, sum;			\
	st	t1, [dest + offset + 0x2c]; addxcc	t1, sum, sum;			\
	st	t2, [dest + offset + 0x20]; addxcc	t2, sum, sum;			\
	st	t3, [dest + offset + 0x24]; addxcc	t3, sum, sum;

#define CSUMCOPY_BIGCHUNK(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ldd	[src + offset + 0x18], t0;  ldd		[src + offset + 0x10], t2;	\
	ldd	[src + offset + 0x08], t4;						\
	st	t0, [dest + offset + 0x18]; addxcc	t0, sum, sum;			\
	st	t1, [dest + offset + 0x1c]; addxcc	t1, sum, sum;			\
	st	t2, [dest + offset + 0x10]; addxcc	t2, sum, sum;			\
	ldd	[src + offset + 0x00], t0;						\
	st	t3, [dest + offset + 0x14]; addxcc	t3, sum, sum;			\
	st	t4, [dest + offset + 0x08]; addxcc	t4, sum, sum;			\
	st	t5, [dest + offset + 0x0c]; addxcc	t5, sum, sum;			\
	st	t0, [dest + offset + 0x00]; addxcc	t0, sum, sum;			\
	st	t1, [dest + offset + 0x04]; addxcc	t1, sum, sum;

#define CSUMCOPY_WORD_ALIGN(src, dest, csum, len, tmp0, tmp1)		\
	lduh	[src + 0x00], tmp0;					\
	sub	len, 2, len;						\
	sth	tmp0, [dest + 0x00];					\
	add	src, 2, src;						\
	sll	tmp0, 16, tmp0;						\
	addcc	tmp0, csum, csum;					\
	add	dest, 2, dest;						\
	srl	csum, 16, tmp1;						\
	addx	%g0, tmp1, tmp0;					\
	sll	csum, 16, csum;						\
	srl	csum, 16, csum;						\
	sll	tmp0, 16, tmp1;						\
	or	tmp1, csum, csum;

#define CSUMCOPY_DWORD_ALIGN(src, dest, csum, len, tmp0)		\
	ld	[src + 0x00], tmp0;					\
	sub	len, 4, len;						\
	st	tmp0, [dest + 0x00];					\
	add	src, 4, src;						\
	addcc	tmp0, csum, csum;					\
	add	dest, 4, dest;						\
	addx	%g0, csum, csum;

#define CSUMCOPY_DO_END_WORDS(src, dest, csum, nwords, tmp)	\
	ld	[src + 0x00], tmp;				\
ccopy_end_word_loop:						\
	add	src, 4, src;					\
	addcc	tmp, csum, csum;				\
	st	tmp, [dest + 0x00];				\
	addx	%g0, csum, csum;				\
	subcc	nwords, 1, nwords;				\
	add	dest, 4, dest;					\
	bne,a	ccopy_end_word_loop;				\
	 ld	[src + 0x00], tmp;

	.align	4
	.globl	C_LABEL(csum_partial_copy)
C_LABEL(csum_partial_copy):			! %o0=src, %o1=dest, %o2=len, %o3=sum
	cmp	%o2, 4				! very small buffer?
	bl	5f				! yes, avoid upcoming nonsense
	 andcc	%o0, 2, %g0			! at least word src aligned?
	be	0f				! yep
	 andcc	%o1, 3, %g0			! can we optimize given this alignment?
	CSUMCOPY_WORD_ALIGN(%o0, %o1, %o3, %o2, %o4, %o5)
	andcc	%o1, 3, %g0			! can we optimize given this alignment?
0:	be	0f				! yes, we can work with this alignment
	 cmp	%o2, 0x24			! optimization possible?
	b,a	csum_partial_copy_unaligned	! deep poo...
0:	bge	0f				! optimization possible
	 andcc	%o0, 0x4, %g0			! at least word src aligned?
	b	ccmerge				! no optimization, small buffer
	 andcc	%o2, 0x3c, %g1			! get nwords in %g1
0:	be,a	1f				! is dword aligned
	 subcc	%o2, 0x80, %o2			! see if full 128 is possible
	CSUMCOPY_DWORD_ALIGN(%o0, %o1, %o3, %o2, %o4)
	subcc	%o2, 0x80, %o2			! see if full 128 is possible
1:	bge,a	ccopy_all			! more than 128 bytes to go
	 ldd	[%o0 + 0x00 + 0x18], %o4	! yada yada
	addcc	%o2, 0x40, %o2			! can we do 64 bytes?
	bcc	2f				! branch if sign did not change
	 subcc	%o0, 0x60, %o0			! detract src ptr, force clear carry
	sub	%o1, 0x40, %o1			! detract dest ptr
	b	ccopy_half			! at least 64 bytes to go
	 add	%o0, 0x20, %o0			! indeed, carry is clear
2:	sub	%o1, 0x60, %o1			! detract dest ptr
	b	ccopy_quarter			! at least 32 bytes to go
	 add	%o2, 0x20, %o2			! indeed, carry is clear
ccopy_all:    CSUMCOPY_BIGCHUNK_FIRST(%o0, %o1, %o3, 0x00, %o4, %o5, %g2, %g3, %g4, %g5)
ccopy_half:   CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x40, %o4, %o5, %g2, %g3, %g4, %g5)
ccopy_quarter:CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x60, %o4, %o5, %g2, %g3, %g4, %g5)
	addx	%g0, %o3, %o3			! get remaining carry bit
	add	%o1, 0x80, %o1			! advance dest ptr
	subcc	%o2, 0x80, %o2			! try to do another 128
	add	%o0, 0x80, %o0			! advance src ptr
	bge,a	ccopy_all			! all right
	 ldd	[%o0 + 0x00 + 0x18], %o4	! get ahead of ourselves
	addcc	%o2, 0x40, %o2			! can we do 64 more bytes?
	sub	%o1, 0x40, %o1			! get dest ptr ready
	bcs,a	ccopy_half			! yes, if the sign changed
	 subcc	%o0, 0x40, %o0			! indeed, clears carry flag
	addcc	%o2, 0x20, %o2			! can we do 32 more bytes?
	sub	%o1, 0x20, %o1			! get dest ptr ready
	bcs,a	ccopy_quarter			! yes, if the sign changed
	 subcc	%o0, 0x60, %o0			! indeed, clears carry flag
	andcc	%o2, 0x1c, %g1			! mask nword bits in len
	add	%o1, 0x60, %o1			! undo what we just did
ccmerge:be	5f				! less than 4 bytes remaining
	 srl	%g1, 2, %g1			! compute nwords into %g1
	CSUMCOPY_DO_END_WORDS(%o0, %o1, %o3, %g1, %o4)
5:	andcc	%o2, 3, %o2			! anything left? (clears carry bit)
	be	7f				! nope, get outta here
	 addcc	%o2, -1, %g0			! only 1 byte left? (clears carry bit)
	bne	2f				! nope, at least 1 halfword remains
	 subcc	%o2, 2, %o2			! figure out if only halfword remains
	b	0f				! just one byte left
	 or	%g0, %g0, %o4			! fake out zero halfword
2:	lduh	[%o0 + 0x00], %o4		! get halfword
	add	%o0, 2, %o0			! advance src ptr
	sth	%o4, [%o1 + 0x00]		! copy halfword
	be	6f				! branch if no further byte remains
	 add	%o1, 2, %o1			! advance dest ptr either way
	sll	%o4, 16, %o4			! position halfword for below
0:	ldub	[%o0 + 0x00], %o5		! get last byte in buffer
	stb	%o5, [%o1 + 0x00]		! XXX bad stall
	sll	%o5, 8, %o5			! position for big endian
	or	%o5, %o4, %o4			! or with %o4 virtual halfword
6:	addcc	%o4, %o3, %o3			! perform final addition to csum
7:	retl					! return from procedure
	 addx	%g0, %o3, %o0			! yes, this is valid in all cases

	/* This are the un-fun parts. */
csum_partial_copy_unaligned:
	andcc	%o1, 1, %g0
	be	ccopy_dest_hword_aligned
	 cmp	%o2, 0x20
	b,a	ccopy_dest_byte_aligned

#undef CSUMCOPY_BIGCHUNK_FIRST
#undef CSUMCOPY_BIGCHUNK
#undef CSUMCOPY_DO_END_WORDS

#define CSUMCOPY_BIGCHUNK_FIRST(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ld	[src + offset + 0x18], t1;	addcc	t0, sum, sum;			\
	ld	[src + offset + 0x14], t2;	addxcc	t1, sum, sum;			\
	ld	[src + offset + 0x10], t3;	addxcc	t2, sum, sum;			\
	sth	t0, [dest + offset + 0x1e];	sth	t1, [dest + offset + 0x1a];	\
	sth	t2, [dest + offset + 0x16];	sth	t3, [dest + offset + 0x12];	\
	addxcc	t3, sum, sum;			srl	t0, 16, t0;			\
	ld	[src + offset + 0x0c], t4;	srl	t1, 16, t1;			\
	ld	[src + offset + 0x08], t5;	srl	t2, 16, t2;			\
	sth	t0, [dest + offset + 0x1c];	sth	t1, [dest + offset + 0x18];	\
	sth	t2, [dest + offset + 0x14];	srl	t3, 16, t3;			\
	addxcc	t4, sum, sum;			sth	t4, [dest + offset + 0x0e];	\
	sth	t3, [dest + offset + 0x10];	srl	t4, 16, t4;			\
	addxcc	t5, sum, sum;			ld	[src + offset + 0x04], t0;	\
	ld	[src + offset + 0x00], t1;	sth	t4, [dest + offset + 0x0c];	\
	addxcc	t0, sum, sum;			addxcc	t1, sum, sum;			\
	sth	t5, [dest + offset + 0x0a];	sth	t0, [dest + offset + 0x06];	\
	srl	t0, 16, t0;			sth	t1, [dest + offset + 0x02];	\
	srl	t1, 16, t1;			sth	t0, [dest + offset + 0x04];	\
	sth	t1, [dest + offset + 0x00];	srl	t5, 16, t5;			\
	sth	t5, [dest + offset + 0x08];	ld	[src + offset + 0x3c], t0;	\
	ld	[src + offset + 0x38], t1;	addxcc	t0, sum, sum;			\
	ld	[src + offset + 0x34], t2;	addxcc	t1, sum, sum;			\
	ld	[src + offset + 0x30], t3;	addxcc	t2, sum, sum;			\
	sth	t0, [dest + offset + 0x3e];	sth	t1, [dest + offset + 0x3a];	\
	sth	t2, [dest + offset + 0x36];	sth	t3, [dest + offset + 0x32];	\
	addxcc	t3, sum, sum;			srl	t0, 16, t0;			\
	ld	[src + offset + 0x2c], t4;	srl	t1, 16, t1;			\
	ld	[src + offset + 0x28], t5;	srl	t2, 16, t2;			\
	sth	t0, [dest + offset + 0x3c];	sth	t1, [dest + offset + 0x38];	\
	sth	t2, [dest + offset + 0x34];	srl	t3, 16, t3;			\
	addxcc	t4, sum, sum;			sth	t4, [dest + offset + 0x2e];	\
	sth	t3, [dest + offset + 0x30];	srl	t4, 16, t4;			\
	addxcc	t5, sum, sum;			ld	[src + offset + 0x24], t0;	\
	ld	[src + offset + 0x20], t1;	sth	t4, [dest + offset + 0x2c];	\
	addxcc	t0, sum, sum;			addxcc	t1, sum, sum;			\
	sth	t5, [dest + offset + 0x2a];	sth	t0, [dest + offset + 0x26];	\
	srl	t0, 16, t0;			sth	t1, [dest + offset + 0x22];	\
	srl	t1, 16, t1;			sth	t0, [dest + offset + 0x24];	\
	sth	t1, [dest + offset + 0x20];	srl	t5, 16, t5;			\
	sth	t5, [dest + offset + 0x28];

#define CSUMCOPY_BIGCHUNK(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ld	[src + offset + 0x1c], t0;	ld	[src + offset + 0x18], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x14], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x10], t3;	\
	addxcc	t2, sum, sum;			sth	t0, [dest + offset + 0x1e];	\
	sth	t1, [dest + offset + 0x1a];	sth	t2, [dest + offset + 0x16];	\
	sth	t3, [dest + offset + 0x12];	addxcc	t3, sum, sum;			\
	srl	t0, 16, t0;			ld	[src + offset + 0x0c], t4;	\
	srl	t1, 16, t1;			ld	[src + offset + 0x08], t5;	\
	srl	t2, 16, t2;			sth	t0, [dest + offset + 0x1c];	\
	sth	t1, [dest + offset + 0x18];	sth	t2, [dest + offset + 0x14];	\
	srl	t3, 16, t3;			addxcc	t4, sum, sum;			\
	sth	t4, [dest + offset + 0x0e];	sth	t3, [dest + offset + 0x10];	\
	srl	t4, 16, t4;			addxcc	t5, sum, sum;			\
	ld	[src + offset + 0x04], t0;	ld	[src + offset + 0x00], t1;	\
	sth	t4, [dest + offset + 0x0c];	addxcc	t0, sum, sum;			\
	addxcc	t1, sum, sum;			sth	t5, [dest + offset + 0x0a];	\
	sth	t0, [dest + offset + 0x06];	srl	t0, 16, t0;			\
	sth	t1, [dest + offset + 0x02];	srl	t1, 16, t1;			\
	sth	t0, [dest + offset + 0x04];	sth	t1, [dest + offset + 0x00];	\
	srl	t5, 16, t5;			sth	t5, [dest + offset + 0x08];

#define CSUMCOPY_DO_END_WORDS(src, dest, csum, nwords, tmp)	\
	ld	[src + 0x00], tmp;				\
chalf_end_word_loop:						\
	add	src, 4, src;					\
	sth	tmp, [dest + 0x02];				\
	addcc	tmp, csum, csum;				\
	add	dest, 4, dest;					\
	srl	tmp, 16, tmp;					\
	sth	tmp, [dest - 0x04];				\
	addx	%g0, csum, csum;				\
	subcc	nwords, 1, nwords;				\
	bne,a	chalf_end_word_loop;				\
	 ld	[src + 0x00], tmp;

ccopy_dest_hword_aligned:
	bge,a	1f
	 subcc	%o2, 0x80, %o2
	b	chmerge
	 andcc	%o2, 0x1c, %g1
1:	bge,a	ccopyhw_all
	 ld	[%o0 + 0x00 + 0x1c], %o4
	addcc	%o2, 0x40, %o2
	bcc	2f
	 subcc	%o0, 0x60, %o0
	sub	%o1, 0x40, %o1
	b	ccopyhw_half
	 add	%o0, 0x20, %o0
2:	sub	%o1, 0x60, %o1
	b	ccopyhw_quarter
	 add	%o2, 0x20, %o2
ccopyhw_all:   CSUMCOPY_BIGCHUNK_FIRST(%o0, %o1, %o3, 0x00, %o4, %o5, %g2, %g3, %g4, %g5)
ccopyhw_half:   CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x40, %o4, %o5, %g2, %g3, %g4, %g5)
ccopyhw_quarter:CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x60, %o4, %o5, %g2, %g3, %g4, %g5)
	addx	%g0, %o3, %o3
	add	%o1, 0x80, %o1
	subcc	%o2, 0x80, %o2
	add	%o0, 0x80, %o0
	bge,a	ccopyhw_all
	 ld	[%o0 + 0x00 + 0x1c], %o4
	addcc	%o2, 0x40, %o2
	sub	%o1, 0x40, %o1
	bcs,a	ccopyhw_half
	 subcc	%o0, 0x40, %o0
	addcc	%o2, 0x20, %o2
	sub	%o1, 0x20, %o1
	bcs,a	ccopyhw_quarter
	 subcc	%o0, 0x60, %o0
	andcc	%o2, 0x1c, %g1
	add	%o1, 0x60, %o1
chmerge:be	5b
	 srl	%g1, 2, %g1
	CSUMCOPY_DO_END_WORDS(%o0, %o1, %o3, %g1, %o4)
	b,a	5b

	/* Please, for your own mental safety, do not look at the rest of
	 * this code.
	 */

#undef CSUMCOPY_BIGCHUNK_FIRST
#undef CSUMCOPY_BIGCHUNK
#undef CSUMCOPY_DO_END_WORDS

#define CSUMCOPY_BIGCHUNK_FIRST(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ld	[src + offset + 0x18], t1;	addcc	t0, sum, sum;			\
	ld	[src + offset + 0x14], t2;	addxcc	t1, sum, sum;			\
	ld	[src + offset + 0x10], t3;	addxcc	t2, sum, sum;			\
	addxcc	t3, sum, sum;								\
	stb	t0, [dest + offset + 0x1f];	stb	t1, [dest + offset + 0x1b];	\
	stb	t2, [dest + offset + 0x17];	stb	t3, [dest + offset + 0x13];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x1e];	\
	stb	t4, [dest + offset + 0x1d];	stb	t5, [dest + offset + 0x1c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x1a];	\
	stb	t4, [dest + offset + 0x19];	stb	t5, [dest + offset + 0x18];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x16];	\
	stb	t4, [dest + offset + 0x15];	stb	t5, [dest + offset + 0x14];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x12];	\
	stb	t4, [dest + offset + 0x11];	stb	t5, [dest + offset + 0x10];	\
	ld	[src + offset + 0x0c], t0;	ld	[src + offset + 0x08], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x04], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x00], t3;	\
	addxcc	t2, sum, sum;			addxcc	t3, sum, sum;			\
	stb	t0, [dest + offset + 0x0f];	stb	t1, [dest + offset + 0x0b];	\
	stb	t2, [dest + offset + 0x07];	stb	t3, [dest + offset + 0x03];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x0e];	\
	stb	t4, [dest + offset + 0x0d];	stb	t5, [dest + offset + 0x0c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x0a];	\
	stb	t4, [dest + offset + 0x09];	stb	t5, [dest + offset + 0x08];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x06];	\
	stb	t4, [dest + offset + 0x05];	stb	t5, [dest + offset + 0x04];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x02];	\
	stb	t4, [dest + offset + 0x01];	stb	t5, [dest + offset + 0x00];	\
	ld	[src + offset + 0x3c], t0;	ld	[src + offset + 0x38], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x34], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x30], t3;	\
	addxcc	t2, sum, sum;			addxcc	t3, sum, sum;			\
	stb	t0, [dest + offset + 0x3f];	stb	t1, [dest + offset + 0x3b];	\
	stb	t2, [dest + offset + 0x37];	stb	t3, [dest + offset + 0x33];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x3e];	\
	stb	t4, [dest + offset + 0x3d];	stb	t5, [dest + offset + 0x3c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x3a];	\
	stb	t4, [dest + offset + 0x39];	stb	t5, [dest + offset + 0x38];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x36];	\
	stb	t4, [dest + offset + 0x35];	stb	t5, [dest + offset + 0x34];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x32];	\
	stb	t4, [dest + offset + 0x31];	stb	t5, [dest + offset + 0x30];	\
	ld	[src + offset + 0x2c], t0;	ld	[src + offset + 0x28], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x24], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x20], t3;	\
	addxcc	t2, sum, sum;			addxcc	t3, sum, sum;			\
	stb	t0, [dest + offset + 0x2f];	stb	t1, [dest + offset + 0x2b];	\
	stb	t2, [dest + offset + 0x27];	stb	t3, [dest + offset + 0x23];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x2e];	\
	stb	t4, [dest + offset + 0x2d];	stb	t5, [dest + offset + 0x2c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x2a];	\
	stb	t4, [dest + offset + 0x29];	stb	t5, [dest + offset + 0x28];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x26];	\
	stb	t4, [dest + offset + 0x25];	stb	t5, [dest + offset + 0x24];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x22];	\
	stb	t4, [dest + offset + 0x21];	stb	t5, [dest + offset + 0x20];

#define CSUMCOPY_BIGCHUNK(src, dest, sum, offset, t0, t1, t2, t3, t4, t5)		\
	ld	[src + offset + 0x1c], t0;	ld	[src + offset + 0x18], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x14], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x10], t3;	\
	addxcc	t2, sum, sum;			addxcc	t3, sum, sum;			\
	stb	t0, [dest + offset + 0x1f];	stb	t1, [dest + offset + 0x1b];	\
	stb	t2, [dest + offset + 0x17];	stb	t3, [dest + offset + 0x13];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x1e];	\
	stb	t4, [dest + offset + 0x1d];	stb	t5, [dest + offset + 0x1c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x1a];	\
	stb	t4, [dest + offset + 0x19];	stb	t5, [dest + offset + 0x18];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x16];	\
	stb	t4, [dest + offset + 0x15];	stb	t5, [dest + offset + 0x14];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x12];	\
	stb	t4, [dest + offset + 0x11];	stb	t5, [dest + offset + 0x10];	\
	ld	[src + offset + 0x0c], t0;	ld	[src + offset + 0x08], t1;	\
	addxcc	t0, sum, sum;			ld	[src + offset + 0x04], t2;	\
	addxcc	t1, sum, sum;			ld	[src + offset + 0x00], t3;	\
	addxcc	t2, sum, sum;			addxcc	t3, sum, sum;			\
	stb	t0, [dest + offset + 0x0f];	stb	t1, [dest + offset + 0x0b];	\
	stb	t2, [dest + offset + 0x07];	stb	t3, [dest + offset + 0x03];	\
	srl	t0, 8, t0;			srl	t0, 8, t4;			\
	srl	t0, 16, t5;			stb	t0, [dest + offset + 0x0e];	\
	stb	t4, [dest + offset + 0x0d];	stb	t5, [dest + offset + 0x0c];	\
	srl	t1, 8, t1;			srl	t1, 8, t4;			\
	srl	t1, 16, t5;			stb	t1, [dest + offset + 0x0a];	\
	stb	t4, [dest + offset + 0x09];	stb	t5, [dest + offset + 0x08];	\
	srl	t2, 8, t2;			srl	t2, 8, t4;			\
	srl	t2, 16, t5;			stb	t2, [dest + offset + 0x06];	\
	stb	t4, [dest + offset + 0x05];	stb	t5, [dest + offset + 0x04];	\
	srl	t3, 8, t3;			srl	t3, 8, t4;			\
	srl	t3, 16, t5;			stb	t3, [dest + offset + 0x02];	\
	stb	t4, [dest + offset + 0x01];	stb	t5, [dest + offset + 0x00];	\

#define CSUMCOPY_DO_END_WORDS(src, dest, csum, nwords, tmp)	\
	ld	[src + 0x00], tmp;				\
cbyte_end_word_loop:						\
	add	src, 4, src;					\
	stb	tmp, [dest + 0x3];				\
	addcc	tmp, csum, csum;				\
	add	dest, 4, dest;					\
	srl	tmp, 8, tmp;					\
	addx	%g0, csum, csum;				\
	stb	tmp, [dest - 0x2];				\
	srl	tmp, 8, tmp;					\
	subcc	nwords, 1, nwords;				\
	stb	tmp, [dest - 0x3];				\
	srl	tmp, 8, tmp;					\
	stb	tmp, [dest - 0x4];				\
	bne,a	cbyte_end_word_loop;				\
	 ld	[src + 0x00], tmp;

ccopy_dest_byte_aligned:
	bge,a	1f
	 subcc	%o2, 0x80, %o2
	b	cbmerge
	 andcc	%o2, 0x1c, %g1
1:	bge,a	ccopyb_all
	 ld	[%o0 + 0x00 + 0x1c], %o4
	addcc	%o2, 0x40, %o2
	bcc	2f
	 subcc	%o0, 0x60, %o0
	sub	%o1, 0x40, %o1
	b	ccopyb_half
	 add	%o0, 0x20, %o0
2:	sub	%o1, 0x60, %o1
	b	ccopyb_quarter
	 add	%o2, 0x20, %o2
ccopyb_all:   CSUMCOPY_BIGCHUNK_FIRST(%o0, %o1, %o3, 0x00, %o4, %o5, %g2, %g3, %g4, %g5)
ccopyb_half:   CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x00, %o4, %o5, %g2, %g3, %g4, %g5)
ccopyb_quarter:CSUMCOPY_BIGCHUNK(%o0, %o1, %o3, 0x00, %o4, %o5, %g2, %g3, %g4, %g5)
	addx	%g0, %o3, %o3
	add	%o1, 0x80, %o1
	subcc	%o2, 0x80, %o2
	add	%o0, 0x80, %o0
	bge,a	ccopyb_all
	 ld	[%o0 + 0x00 + 0x1c], %o4
	addcc	%o2, 0x40, %o2
	sub	%o1, 0x40, %o1
	bcs,a	ccopyb_half
	 subcc	%o0, 0x40, %o0
	addcc	%o2, 0x20, %o2
	sub	%o1, 0x20, %o1
	bcs,a	ccopyb_quarter
	 subcc	%o0, 0x60, %o0
	andcc	%o2, 0x1c, %g1
	add	%o1, 0x60, %o1
cbmerge:be	5b
	 srl	%g1, 2, %g1
	CSUMCOPY_DO_END_WORDS(%o0, %o1, %o3, %g1, %o4)
	b,a	5b
