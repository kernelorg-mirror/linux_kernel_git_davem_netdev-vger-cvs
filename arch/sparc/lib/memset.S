#include <asm/cprefix.h>

	.text
	.align 4
	.global C_LABEL(memset), C_LABEL(__memset)
C_LABEL(memset):
C_LABEL(__memset):
	cmp %o2,7
	bleu L18
	mov %o0,%o4
	and %o1,0xff,%o3
	sll %o3,8,%g2
	or %o3,%g2,%o3
	sll %o3,16,%g2
	andcc %o0,3,%g0
	be L20
	or %o3,%g2,%o3
L21:
	stb %o1,[%o4]
	add %o4,1,%o4
	andcc %o4,3,%g0
	bne L21
	add %o2,-1,%o2
L20:
	srl %o2,5,%g3
	cmp %g3,0
	be,a L35
	and %o2,31,%o2
	add %o4,28,%g2
L25:
	st %o3,[%o4]
	st %o3,[%g2-24]
	st %o3,[%g2-20]
	st %o3,[%g2-16]
	st %o3,[%g2-12]
	st %o3,[%g2-8]
	st %o3,[%g2-4]
	st %o3,[%g2]
	add %g2,32,%g2
	addcc %g3,-1,%g3
	bne L25
	add %o4,32,%o4
	and %o2,31,%o2
L35:
	srl %o2,2,%g3
	cmp %g3,0
	be,a L18
	and %o2,3,%o2
L29:
	st %o3,[%o4]
	addcc %g3,-1,%g3
	bne L29
	add %o4,4,%o4
	and %o2,3,%o2
L18:
	cmp %o2,0
	be L32
	nop
L33:
	stb %o1,[%o4]
	addcc %o2,-1,%o2
	bne L33
	add %o4,1,%o4
L32:
	retl
	nop
