/* checksum.S: Sparc checksum too big to inline for cache reasons.
 *
 *  Copyright(C) 1995 Linus Torvalds
 *  Copyright(C) 1995 Miguel de Icaza
 *  Copyright(C) 1996 David S. Miller
 *
 * derived from:
 *	Alpha checksum c-code
 *      ix86 inline assembly
 *      RFC1071 Computing the Internet Checksum (esp. Jacobsons m68k code)
 */

#include <asm/cprefix.h>

	.text
	.align 4

	/* Every effort has been made to avoid allocating a new
	 * window as that would defeat the entire purpose of
	 * writing this junk in assembler.
	 *
	 * For the purposes of optimization heuristics we assume
	 * an average cache line size of 32 bytes.
	 */

	/* Almost always get ihl=5 for this routine, thus we
	 * optimize in that direction.
	 */
	.globl	C_LABEL(ip_fast_csum)	/* %o0=iph %o1=ihl */
C_LABEL(ip_fast_csum):
	ld	[%o0 + 0x00], %o2
	sub	%o1, 4, %o1
	ld	[%o0 + 0x04], %o3
	ld	[%o0 + 0x08], %o4
	addcc	%o3, %o2, %o2
	addxcc	%o4, %o2, %o2
	ld	[%o0 + 0x0c], %o3
	ld	[%o0 + 0x10], %o4
	addxcc	%o3, %o2, %o2
	addxcc	%o2, %g0, %o2
1:
	addcc	%o4, %o2, %o2
	add	%o0, 0x4, %o0
	addxcc	%o2, %g0, %o2
	subcc	%o1, 0x1, %o1
	be,a	2f
	 sll	%o2, 16, %o1

	b	1b
	 ld	[%o0 + 0x10], %o4

2:
	addcc	%o2, %o1, %o1
	srl	%o1, 16, %o0
	addx	%o0, %g0, %o0
	retl
	 xnor	%g0, %o0, %o0

	.align 4
	.globl	C_LABEL(csum_tcpudp_magic)
C_LABEL(csum_tcpudp_magic):	/* %o0=saddr %o1=daddr %o2=len %o3=proto %o4=sum */
	addcc	%o2, %o3, %o3	! len + proto
	addxcc	%o1, %o3, %o3	! + saddr
	addxcc	%o0, %o3, %o3	! + daddr
	addxcc	%o4, %o3, %o3	! + sum
	addx	%o3, %g0, %o3	! + carry
	sll	%o3, 16, %o1
	addc	%o3, %o1, %o3
	srl	%o3, 16, %o3
	addx	%o3, %g0, %o3	! fold to 16 bits
	retl
	 xnor	%g0, %o3, %o0

	.align 4
	.globl	C_LABEL(csum_fold)
C_LABEL(csum_fold):		/* %o0=sum */
	sll	%o0, 16, %o1
	addcc	%o0, %o1, %o1
	srl	%o1, 16, %o1
	addx	%o1, %g0, %o1
	retl
	 xnor	%g0, %o1, %o0

#if 0
	/* This must be exactly 16 instructions. */
#define CSUM_BIGCHUNK(ptr, accum, offset, tmp1, tmp2) \
	ld	[%ptr + offset + 0x1c], %tmp1;        \
	ld	[%ptr + offset + 0x18], %tmp1;        \
	addxcc	%tmp1, %accum, %accum;                \
	ld	[%ptr + offset + 0x14], %tmp1;        \
	addxcc	%tmp2, %accum, %accum;                \
	ld	[%ptr + offset + 0x10], %tmp2;        \
	addxcc	%tmp1, %accum, %accum;                \
	ld	[%ptr + offset + 0x0c], %tmp1;        \
	addxcc	%tmp2, %accum, %accum;                \
	ld	[%ptr + offset + 0x08], %tmp2;        \
	addxcc	%tmp1, %accum, %accum;                \
	ld	[%ptr + offset + 0x04], %tmp1;        \
	addxcc	%tmp2, %accum, %accum;                \
	ld	[%ptr + offset + 0x00], %tmp2;        \
	addxcc	%tmp1, %accum, %accum;                \
	addxcc	%tmp2, %accum, %accum;
	

	.align 4
	.globl	C_LABEL(csum_partial)
C_LABEL(csum_partial):		/* %o0=buff %o1=len %o2=sum */
	cmp	%o1, 0
	mov	%o0, %g7
	bg	1f
	 andcc	%o0, 1, %g0

	retl
	 clr %o0

1:
	be,a	1f
	 clr	%o2

	ldub	[%o0], %o2
	sub	%o1, 1, %o1
	add	%o0, 1, %o0

1:
	srl	%o1, 1, %g1
	andcc	%g0, %g1, %g0
	be	5f
	 nop

	andcc	%o0, 2, %g0
	be,a	2f
	 srl	%g1, 1, %g1

	lduh	[%o0], %g2
	sub	%o1, 1, %o1
	add	%g2, %o2, %o2
	add	%o0, 2 %o0
	srl	%g1, 1, %g1

2:
	andcc	%g0, g1, %g0
	be,a	4f
	 andcc	%o1, 2, %g0

	clr %g5
1:
	ld	[%o0], %g1
	sub	%g1, 1, %g1
	add	%o0, 4, %o0
	add	%g5, %o2, %o2
	add	%g1, %o2, %o2
	cmp	%g1, %o2
	bgu,a	2f
	 mov	1, %g5

	clr	%g5
2:
	andcc	%g0, %g1, %g0
	bne	1b
	 nop

	andcc	%o1, 2, %g0
4:
	be	5f
	 nop

	lduh	[%o0], %g1
	add	%g1, %o2, %o2
	add	%o0, 2, %o0

5:
	andcc	%o1, 1, %g0
	be	1f
	 nop

	ldub	[%o0], %g1
	sll	%g1, 8, %g1
	add	%g1, %o2, %o2
	sll	%o2, 16, %g1
	addcc	%g1, %o2, %o2
	srl	%o2, 16, %o2
	addx	%g0, %o2, %o2
	andcc	%g7, 1, %g0
	be	1f
	 nop

	srl	%o2, 8, %o3
	and	%o3, 0xff, %o3
	and	%o2, 0xff, %o2
	sll	%o2, 8, %o2
	or	%o3, %o2, %o2

1:
	retl
	 mov	%o2, %o0

#endif
