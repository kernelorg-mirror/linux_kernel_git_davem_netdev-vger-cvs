/* $Id: VIScopy.S,v 1.4 1997-06-23 06:19:50 davem Exp $
 * VIScopy.S: High speed copy operations utilizing the UltraSparc
 *            Visual Instruction Set.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1996, 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

#include "VIS.h"

	/* VIS code can be used for numerous copy/set operation variants.
	 * It can be made to work in the kernel, one single instance,
	 * for all of memcpy, copy_to_user, and copy_from_user by setting
	 * the ASI src/dest globals correctly.  Furthermore it can
	 * be used for kernel-->kernel page copies as well, a hook label
	 * is put in here just for this purpose.
	 *
	 * For userland, compiling this without __KERNEL__ defined makes
	 * it work just fine as a generic libc bcopy and memcpy.
	 */
	 
#ifdef __KERNEL__
#define FPU_CLEAN_RETL				\
	wr		%g0, 0, %fprs;		\
	sethi		%uhi(KERNBASE), %g4;	\
	clr		%o0;			\
	retl;					\
	 sllx		%g4, 32, %g4;
#define SLOW_RETL				\
	sethi		%uhi(KERNBASE), %g4;	\
	rd		%pic, %g6;		\
	sllx		%g4, 32, %g4;		\
	retl;					\
	 clr		%o0;
#else
#define FPU_CLEAN_RETL	\
	retl;		\
	 nop
#define SLOW_RETL	\
	retl;		\
	 clr	%o0;
#endif

#define FREG_FROB(f1, f2, f3, f4, f5, f6, f7, f8, f9)		\
	faligndata		%f1, %f2, %f48;			\
	faligndata		%f2, %f3, %f50;			\
	faligndata		%f3, %f4, %f52;			\
	faligndata		%f4, %f5, %f54;			\
	faligndata		%f5, %f6, %f56;			\
	faligndata		%f6, %f7, %f58;			\
	faligndata		%f7, %f8, %f60;			\
	faligndata		%f8, %f9, %f62;

#define MAIN_LOOP_CHUNK(src, dest, fdest, fsrc, len, jmptgt)	\
	LDBLK			[%src] ASIBLK, %fdest;		\
	add			%src, 0x40, %src;		\
	ASI_SETDST_BLK						\
	add			%dest, 0x40, %dest;		\
	subcc			%len, 0x40, %len;		\
	be,pn			%xcc, jmptgt;			\
	 STBLK			%fsrc, [%dest - 0x40] ASIBLK;	\
	ASI_SETSRC_BLK

#define LOOP_CHUNK1(src, dest, len, branch_dest)		\
	MAIN_LOOP_CHUNK(src, dest, f0,  f48, len, branch_dest)
#define LOOP_CHUNK2(src, dest, len, branch_dest)		\
	MAIN_LOOP_CHUNK(src, dest, f16, f48, len, branch_dest)
#define LOOP_CHUNK3(src, dest, len, branch_dest)		\
	MAIN_LOOP_CHUNK(src, dest, f32, f48, len, branch_dest)

#define STORE_SYNC(dest, fsrc)					\
	STBLK			%fsrc, [%dest] ASIBLK;		\
	add			%dest, 0x40, %dest;

#define STORE_JUMP(dest, fsrc, target)				\
	STBLK			%fsrc, [%dest] ASIBLK;		\
	ba,pt			%xcc, target;			\
	 add			%dest, 0x40, %dest;

#ifndef __KERNEL__
#define VISLOOP_PAD nop; nop; nop; nop;	nop; \
		    nop; nop; nop; nop; \
		    nop; nop; nop; nop; \
		    nop; nop; nop; nop; nop; nop;
#else
#define VISLOOP_PAD nop; nop; nop; nop;	nop; \
		    nop; nop; nop; nop; \
		    nop; nop; nop; nop;
#endif

#define FINISH_VISCHUNK(dest, f0, f1, left)			\
	ASI_SETDST_SPECIAL					\
	subcc			%left, 8, %left;		\
	bl,pn			%xcc, vis_out;			\
	 faligndata		%f0, %f1, %f48;			\
	STDF			%f48, [%dest] ASINORMAL;	\
	add			%dest, 8, %dest;

#define UNEVEN_VISCHUNK(dest, f0, f1, left)			\
	subcc			%left, 8, %left;		\
	bl,pn			%xcc, vis_out;			\
	 fsrc1			%f0, %f1;			\
	ba,a,pt			%xcc, vis_slk;

	/* Macros for non-VIS memcpy code. */
#define MOVE_BIGCHUNK(src, dst, offset, t0, t1, t2, t3)			\
	ASI_SETSRC_NOBLK						\
	LDX			[%src + offset + 0x00] ASINORMAL, %t0; 	\
	LDX			[%src + offset + 0x08] ASINORMAL, %t1; 	\
	LDX			[%src + offset + 0x10] ASINORMAL, %t2; 	\
	LDX			[%src + offset + 0x18] ASINORMAL, %t3; 	\
	ASI_SETDST_NOBLK						\
	STW			%t0, [%dst + offset + 0x04] ASINORMAL; 	\
	srlx			%t0, 32, %t0;				\
	STW			%t0, [%dst + offset + 0x00] ASINORMAL; 	\
	STW			%t1, [%dst + offset + 0x0c] ASINORMAL; 	\
	srlx			%t1, 32, %t1;				\
	STW			%t1, [%dst + offset + 0x08] ASINORMAL; 	\
	STW			%t2, [%dst + offset + 0x14] ASINORMAL; 	\
	srlx			%t2, 32, %t2;				\
	STW			%t2, [%dst + offset + 0x10] ASINORMAL; 	\
	STW			%t3, [%dst + offset + 0x1c] ASINORMAL;	\
	srlx			%t3, 32, %t3;				\
	STW			%t3, [%dst + offset + 0x18] ASINORMAL;

#define MOVE_BIGALIGNCHUNK(src, dst, offset, t0, t1, t2, t3)		\
	ASI_SETSRC_NOBLK						\
	LDX			[%src + offset + 0x00] ASINORMAL, %t0; 	\
	LDX			[%src + offset + 0x08] ASINORMAL, %t1; 	\
	LDX			[%src + offset + 0x10] ASINORMAL, %t2; 	\
	LDX			[%src + offset + 0x18] ASINORMAL, %t3; 	\
	ASI_SETDST_NOBLK						\
	STX			%t0, [%dst + offset + 0x00] ASINORMAL; 	\
	STX			%t1, [%dst + offset + 0x08] ASINORMAL; 	\
	STX			%t2, [%dst + offset + 0x10] ASINORMAL; 	\
	STX			%t3, [%dst + offset + 0x18] ASINORMAL; 	\
	ASI_SETSRC_NOBLK						\
	LDX			[%src + offset + 0x20] ASINORMAL, %t0; 	\
	LDX			[%src + offset + 0x28] ASINORMAL, %t1; 	\
	LDX			[%src + offset + 0x30] ASINORMAL, %t2; 	\
	LDX			[%src + offset + 0x38] ASINORMAL, %t3; 	\
	ASI_SETDST_NOBLK						\
	STX			%t0, [%dst + offset + 0x20] ASINORMAL; 	\
	STX			%t1, [%dst + offset + 0x28] ASINORMAL; 	\
	STX			%t2, [%dst + offset + 0x30] ASINORMAL; 	\
	STX			%t3, [%dst + offset + 0x38] ASINORMAL;

#define MOVE_LASTCHUNK(src, dst, offset, t0, t1, t2, t3)		\
	ASI_SETSRC_NOBLK						\
	LDD			[%src - offset - 0x10] ASINORMAL, %t0;	\
	LDD			[%src - offset - 0x08] ASINORMAL, %t2; 	\
	ASI_SETDST_NOBLK						\
	STW			%t0, [%dst - offset - 0x10] ASINORMAL; 	\
	STW			%t1, [%dst - offset - 0x0c] ASINORMAL; 	\
	STW			%t2, [%dst - offset - 0x08] ASINORMAL; 	\
	STW			%t3, [%dst - offset - 0x04] ASINORMAL;

#define MOVE_LASTALIGNCHUNK(src, dst, offset, t0, t1)			\
	ASI_SETSRC_NOBLK						\
	LDX			[%src - offset - 0x10] ASINORMAL, %t0; 	\
	LDX			[%src - offset - 0x08] ASINORMAL, %t1; 	\
	ASI_SETDST_NOBLK						\
	STX			%t0, [%dst - offset - 0x10] ASINORMAL; 	\
	STX			%t1, [%dst - offset - 0x08] ASINORMAL;

#define MOVE_SHORTCHUNK(src, dst, offset, t0, t1)			\
	ASI_SETSRC_NOBLK						\
	LDUB			[%src - offset - 0x02] ASINORMAL, %t0; 	\
	LDUB			[%src - offset - 0x01] ASINORMAL, %t1; 	\
	ASI_SETDST_NOBLK						\
	STB			%t0, [%dst - offset - 0x02] ASINORMAL; 	\
	STB			%t1, [%dst - offset - 0x01] ASINORMAL;

		.align			32
		.globl			memcpy
		.type			memcpy,@function
memcpy_private:
#ifndef __KERNEL__
memcpy:		brnz,pt		%o2, VIS_in			! CTI	Group
		 wr		%g0, ASI_BLK_P, %asi		! LSU	Group
		retl						! CTI	Group
		 clr		%o0				! IEU0	Group
#else
		.globl			__memcpy
		.type			__memcpy,@function
__memcpy:
memcpy:		mov		ASI_BLK_P, asi_src		! IEU0	Group
		mov		ASI_BLK_XOR, asi_destxor_reg	! IEU1
		brnz,pt		%o2, VIS_in			! CTI
		 mov		ASI_BLK_P, asi_dest		! IEU0	Group
		sethi		%uhi(KERNBASE), %g4		! IEU1
		retl						! CTI
		 sllx		%g4, 32, %g4			! IEU0	Group
		nop

		.globl			copy_page
		.type			copy_page,@function
copy_page:	wr		%g0, FPRS_FEF, %fprs		! FPU	Group
		sethi		%hi(8192), %o2			! IEU1	Group
		mov		ASI_BLK_P, asi_src		! IEU0
		mov		ASI_XOR_SPECIAL, asi_destxor_reg! IEU0	Group
		b,pt		%xcc, dest_is_64byte_aligned	! CTI
		 mov		ASI_BLK_COMMIT_P, asi_dest	! IEU1

		.align			32
		.globl			__copy_from_user
		.type			__copy_from_user,@function
__copy_from_user:mov		ASI_BLK_S, asi_src		! IEU0	Group
		mov		ASI_BLK_XOR, asi_destxor_reg	! IEU1	Group
		brnz,pt		%o2, VIS_in			! CTI
		 mov		ASI_BLK_P, asi_dest		! IEU0	Group

		.globl			__copy_to_user
		.type			__copy_to_user,@function
__copy_to_user:	mov		ASI_BLK_P, asi_src		! IEU0	Group
		mov		ASI_BLK_XOR, asi_destxor_reg	! IEU1	Group
		brnz,pt		%o2, VIS_in			! CTI
		 mov		ASI_BLK_S, asi_dest		! IEU0	Group
		sethi		%uhi(KERNBASE), %g4		! IEU1
		clr		%o0				! IEU0	Group
		retl						! CTI
		 sllx		%g4, 32, %g4			! IEU0	Group
#endif

	.align			32
do_dest_8byte_align:		/* First, slow stuff goes here... */
	mov			8, %g1				! IEU0	Group
	sub			%g1, %g2, %g2			! IEU0	Group
	sub			%o2, %g2, %o2			! IEU0	Group
1:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB			[%o1] ASINORMAL, %o4		! Load	Group
	add			%o1, 1, %o1			! IEU0
	add			%o0, 1, %o0			! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	subcc			%g2, 1, %g2			! IEU1	Group
	bne,pt			%xcc, 1b			! CTI
	 STB			%o4, [%o0 - 1] ASINORMAL	! Store
	b,pt			%xcc, dest_is_8byte_aligned	! CTI	Group
	 andcc			%o0, 0x38, %o4			! IEU1
do_dest_64byte_align:
	mov			64, %g1				! IEU0	Group
	sub			%g1, %o4, %o4			! IEU0	Group
	sub			%o2, %o4, %o2			! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	alignaddr		%o1, %g0, %g1			! GRU	Group
	LDDF			[%g1] ASINORMAL, %f4		! Load	Group
1:	LDDF			[%g1 + 0x8] ASINORMAL, %f6	! Load	Group
	add			%g1, 0x8, %g1			! IEU0	Group
	subcc			%o4, 8, %o4			! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	faligndata		%f4, %f6, %f0			! GRU	Group
	STDF			%f0, [%o0] ASINORMAL		! Store
	add			%o1, 8, %o1			! IEU0	Group
	be,pn			%xcc, dest_is_64byte_aligned	! CTI
	 add			%o0, 8, %o0			! IEU1
	ASI_SETSRC_NOBLK					! LSU	Group
	LDDF			[%g1 + 0x8] ASINORMAL, %f4	! Load	Group
	add			%g1, 8, %g1			! IEU0
	subcc			%o4, 8, %o4			! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	faligndata		%f6, %f4, %f0			! GRU	Group
	STDF			%f0, [%o0] ASINORMAL		! Store
	add			%o1, 8, %o1			! IEU0
	ASI_SETSRC_NOBLK					! LSU	Group
	bne,pn			%xcc, 1b			! CTI	Group
	 add			%o0, 8, %o0			! IEU0
	b,a,pt			%xcc, dest_is_64byte_aligned	! CTI	Group 5 bubbles
VIS_in:	membar		  #LoadStore | #StoreStore | #StoreLoad	! LSU	Group
	cmp			%o2, 15				! IEU1	Group
	bleu,pn			%xcc, vis_slp			! CTI
	 cmp			%o2, (64 * 6)			! IEU1	Group
	bl,pn			%xcc, memcpy_noVIS		! CTI
	 andcc			%o0, 7, %g2			! IEU1	Group
	bne,pn			%xcc, do_dest_8byte_align	! CTI
	 andcc			%o0, 0x38, %o4			! IEU1	Group
dest_is_8byte_aligned:
	bne,pn			%xcc, do_dest_64byte_align	! CTI
	 wr			%g0, FPRS_FEF, %fprs		! FPU	Group
dest_is_64byte_aligned:
	membar			#StoreLoad			! LSU	Group
	subcc			%o2, 0x40, %g7			! IEU1	Group
	mov			%o1, %g1			! IEU0
	andncc			%g7, (0x40 - 1), %g7		! IEU1	Group
	srl			%g1, 3, %g2			! IEU0
	sub			%o2, %g7, %g3			! IEU0	Group
	andn			%o1, (0x40 - 1), %o1		! IEU1
	and			%g2, 7, %g2			! IEU0	Group
	andncc			%g3, 0x7, %g3			! IEU1
	sub			%g3, 0x10, %g3			! IEU0	Group
	sub			%o2, %g7, %o2			! IEU1
	alignaddr		%g1, %g0, %g0			! GRU	Group
	add			%g1, %g7, %g1			! IEU0	Group
	subcc			%o2, %g3, %o2			! IEU1
	ASI_SETSRC_BLK						! LSU	Group
	LDBLK			[%o1 + 0x00] ASIBLK, %f0	! LSU	Group
	add			%g1, %g3, %g1			! IEU0
	LDBLK			[%o1 + 0x40] ASIBLK, %f16	! LSU	Group
	sub			%g7, 0x80, %g7			! IEU0
	LDBLK			[%o1 + 0x80] ASIBLK, %f32	! LSU	Group
								! Clk1	Group 8-(
								! Clk2	Group 8-(
								! Clk3	Group 8-(
								! Clk4	Group 8-(
vispc:	rd			%pc, %o5			! PDU	Group 8-(
	addcc			%o5, %lo(vis00 - vispc), %o5	! IEU1	Group
	sll			%g2, 9, %g2			! IEU0
	jmpl			%o5 + %g2, %g0			! CTI	Group brk forced
	 addcc			%o1, 0xc0, %o1			! IEU1	Group
	.align			512		/* OK, here comes the fun part... */
vis00:FREG_FROB(f0, f2, f4, f6, f8, f10,f12,f14,f16) LOOP_CHUNK1(o1, o0, g7, vis01)
      FREG_FROB(f16,f18,f20,f22,f24,f26,f28,f30,f32) LOOP_CHUNK2(o1, o0, g7, vis02)
      FREG_FROB(f32,f34,f36,f38,f40,f42,f44,f46,f0)  LOOP_CHUNK3(o1, o0, g7, vis03)
      b,a,pt			%xcc, vis00
vis01:FREG_FROB(f16,f18,f20,f22,f24,f26,f28,f30,f32) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f32,f34,f36,f38,f40,f42,f44,f46,f0)  STORE_JUMP(o0, f48, finish_f0)
vis02:FREG_FROB(f32,f34,f36,f38,f40,f42,f44,f46,f0)  STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f0, f2, f4, f6, f8, f10,f12,f14,f16) STORE_JUMP(o0, f48, finish_f16)
vis03:FREG_FROB(f0, f2, f4, f6, f8, f10,f12,f14,f16) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f16,f18,f20,f22,f24,f26,f28,f30,f32) STORE_JUMP(o0, f48, finish_f32)
      VISLOOP_PAD
vis10:FREG_FROB(f2, f4, f6, f8, f10,f12,f14,f16,f18) LOOP_CHUNK1(o1, o0, g7, vis11)
      FREG_FROB(f18,f20,f22,f24,f26,f28,f30,f32,f34) LOOP_CHUNK2(o1, o0, g7, vis12)
      FREG_FROB(f34,f36,f38,f40,f42,f44,f46,f0, f2)  LOOP_CHUNK3(o1, o0, g7, vis13)
      b,a,pt			%xcc, vis10
vis11:FREG_FROB(f18,f20,f22,f24,f26,f28,f30,f32,f34) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f34,f36,f38,f40,f42,f44,f46,f0, f2)  STORE_JUMP(o0, f48, finish_f2)
vis12:FREG_FROB(f34,f36,f38,f40,f42,f44,f46,f0, f2)  STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f2, f4, f6, f8, f10,f12,f14,f16,f18) STORE_JUMP(o0, f48, finish_f18)
vis13:FREG_FROB(f2, f4, f6, f8, f10,f12,f14,f16,f18) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f18,f20,f22,f24,f26,f28,f30,f32,f34) STORE_JUMP(o0, f48, finish_f34)
      VISLOOP_PAD
vis20:FREG_FROB(f4, f6, f8, f10,f12,f14,f16,f18,f20) LOOP_CHUNK1(o1, o0, g7, vis21)
      FREG_FROB(f20,f22,f24,f26,f28,f30,f32,f34,f36) LOOP_CHUNK2(o1, o0, g7, vis22)
      FREG_FROB(f36,f38,f40,f42,f44,f46,f0, f2, f4)  LOOP_CHUNK3(o1, o0, g7, vis23)
      b,a,pt			%xcc, vis20
vis21:FREG_FROB(f20,f22,f24,f26,f28,f30,f32,f34,f36) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f36,f38,f40,f42,f44,f46,f0, f2, f4)  STORE_JUMP(o0, f48, finish_f4)
vis22:FREG_FROB(f36,f38,f40,f42,f44,f46,f0, f2, f4)  STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f4, f6, f8, f10,f12,f14,f16,f18,f20) STORE_JUMP(o0, f48, finish_f20)
vis23:FREG_FROB(f4, f6, f8, f10,f12,f14,f16,f18,f20) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f20,f22,f24,f26,f28,f30,f32,f34,f36) STORE_JUMP(o0, f48, finish_f36)
      VISLOOP_PAD
vis30:FREG_FROB(f6, f8, f10,f12,f14,f16,f18,f20,f22) LOOP_CHUNK1(o1, o0, g7, vis31)
      FREG_FROB(f22,f24,f26,f28,f30,f32,f34,f36,f38) LOOP_CHUNK2(o1, o0, g7, vis32)
      FREG_FROB(f38,f40,f42,f44,f46,f0, f2, f4, f6)  LOOP_CHUNK3(o1, o0, g7, vis33)
      b,a,pt			%xcc, vis30
vis31:FREG_FROB(f22,f24,f26,f28,f30,f32,f34,f36,f38) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f38,f40,f42,f44,f46,f0, f2, f4, f6)  STORE_JUMP(o0, f48, finish_f6)
vis32:FREG_FROB(f38,f40,f42,f44,f46,f0, f2, f4, f6)  STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f6, f8, f10,f12,f14,f16,f18,f20,f22) STORE_JUMP(o0, f48, finish_f22)
vis33:FREG_FROB(f6, f8, f10,f12,f14,f16,f18,f20,f22) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f22,f24,f26,f28,f30,f32,f34,f36,f38) STORE_JUMP(o0, f48, finish_f38)
      VISLOOP_PAD
vis40:FREG_FROB(f8, f10,f12,f14,f16,f18,f20,f22,f24) LOOP_CHUNK1(o1, o0, g7, vis41)
      FREG_FROB(f24,f26,f28,f30,f32,f34,f36,f38,f40) LOOP_CHUNK2(o1, o0, g7, vis42)
      FREG_FROB(f40,f42,f44,f46,f0, f2, f4, f6, f8)  LOOP_CHUNK3(o1, o0, g7, vis43)
      b,a,pt			%xcc, vis40
vis41:FREG_FROB(f24,f26,f28,f30,f32,f34,f36,f38,f40) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f40,f42,f44,f46,f0, f2, f4, f6, f8)  STORE_JUMP(o0, f48, finish_f8)
vis42:FREG_FROB(f40,f42,f44,f46,f0, f2, f4, f6, f8)  STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f8, f10,f12,f14,f16,f18,f20,f22,f24) STORE_JUMP(o0, f48, finish_f24)
vis43:FREG_FROB(f8, f10,f12,f14,f16,f18,f20,f22,f24) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f24,f26,f28,f30,f32,f34,f36,f38,f40) STORE_JUMP(o0, f48, finish_f40)
      VISLOOP_PAD
vis50:FREG_FROB(f10,f12,f14,f16,f18,f20,f22,f24,f26) LOOP_CHUNK1(o1, o0, g7, vis51)
      FREG_FROB(f26,f28,f30,f32,f34,f36,f38,f40,f42) LOOP_CHUNK2(o1, o0, g7, vis52)
      FREG_FROB(f42,f44,f46,f0, f2, f4, f6, f8, f10) LOOP_CHUNK3(o1, o0, g7, vis53)
      b,a,pt			%xcc, vis50
vis51:FREG_FROB(f26,f28,f30,f32,f34,f36,f38,f40,f42) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f42,f44,f46,f0, f2, f4, f6, f8, f10) STORE_JUMP(o0, f48, finish_f10)
vis52:FREG_FROB(f42,f44,f46,f0, f2, f4, f6, f8, f10) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f10,f12,f14,f16,f18,f20,f22,f24,f26) STORE_JUMP(o0, f48, finish_f26)
vis53:FREG_FROB(f10,f12,f14,f16,f18,f20,f22,f24,f26) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f26,f28,f30,f32,f34,f36,f38,f40,f42) STORE_JUMP(o0, f48, finish_f42)
      VISLOOP_PAD
vis60:FREG_FROB(f12,f14,f16,f18,f20,f22,f24,f26,f28) LOOP_CHUNK1(o1, o0, g7, vis61)
      FREG_FROB(f28,f30,f32,f34,f36,f38,f40,f42,f44) LOOP_CHUNK2(o1, o0, g7, vis62)
      FREG_FROB(f44,f46,f0, f2, f4, f6, f8, f10,f12) LOOP_CHUNK3(o1, o0, g7, vis63)
      b,a,pt			%xcc, vis60
vis61:FREG_FROB(f28,f30,f32,f34,f36,f38,f40,f42,f44) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f44,f46,f0, f2, f4, f6, f8, f10,f12) STORE_JUMP(o0, f48, finish_f12)
vis62:FREG_FROB(f44,f46,f0, f2, f4, f6, f8, f10,f12) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f12,f14,f16,f18,f20,f22,f24,f26,f28) STORE_JUMP(o0, f48, finish_f28)
vis63:FREG_FROB(f12,f14,f16,f18,f20,f22,f24,f26,f28) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f28,f30,f32,f34,f36,f38,f40,f42,f44) STORE_JUMP(o0, f48, finish_f44)
      VISLOOP_PAD
vis70:FREG_FROB(f14,f16,f18,f20,f22,f24,f26,f28,f30) LOOP_CHUNK1(o1, o0, g7, vis71)
      FREG_FROB(f30,f32,f34,f36,f38,f40,f42,f44,f46) LOOP_CHUNK2(o1, o0, g7, vis72)
      FREG_FROB(f46,f0, f2, f4, f6, f8, f10,f12,f14) LOOP_CHUNK3(o1, o0, g7, vis73)
      b,a,pt			%xcc, vis70
vis71:FREG_FROB(f30,f32,f34,f36,f38,f40,f42,f44,f46) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f46,f0, f2, f4, f6, f8, f10,f12,f14) STORE_JUMP(o0, f48, finish_f14)
vis72:FREG_FROB(f46,f0, f2, f4, f6, f8, f10,f12,f14) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f14,f16,f18,f20,f22,f24,f26,f28,f30) STORE_JUMP(o0, f48, finish_f30)
vis73:FREG_FROB(f14,f16,f18,f20,f22,f24,f26,f28,f30) STORE_SYNC(o0, f48) membar #Sync
      FREG_FROB(f30,f32,f34,f36,f38,f40,f42,f44,f46) STORE_JUMP(o0, f48, finish_f46)
      VISLOOP_PAD
finish_f0:	FINISH_VISCHUNK(o0, f0,  f2,  g3)
finish_f2:	FINISH_VISCHUNK(o0, f2,  f4,  g3)
finish_f4:	FINISH_VISCHUNK(o0, f4,  f6,  g3)
finish_f6:	FINISH_VISCHUNK(o0, f6,  f8,  g3)
finish_f8:	FINISH_VISCHUNK(o0, f8,  f10, g3)
finish_f10:	FINISH_VISCHUNK(o0, f10, f12, g3)
finish_f12:	FINISH_VISCHUNK(o0, f12, f14, g3)
finish_f14:	UNEVEN_VISCHUNK(o0, f14, f0,  g3)
finish_f16:	FINISH_VISCHUNK(o0, f16, f18, g3)
finish_f18:	FINISH_VISCHUNK(o0, f18, f20, g3)
finish_f20:	FINISH_VISCHUNK(o0, f20, f22, g3)
finish_f22:	FINISH_VISCHUNK(o0, f22, f24, g3)
finish_f24:	FINISH_VISCHUNK(o0, f24, f26, g3)
finish_f26:	FINISH_VISCHUNK(o0, f26, f28, g3)
finish_f28:	FINISH_VISCHUNK(o0, f28, f30, g3)
finish_f30:	UNEVEN_VISCHUNK(o0, f30, f0,  g3)
finish_f32:	FINISH_VISCHUNK(o0, f32, f34, g3)
finish_f34:	FINISH_VISCHUNK(o0, f34, f36, g3)
finish_f36:	FINISH_VISCHUNK(o0, f36, f38, g3)
finish_f38:	FINISH_VISCHUNK(o0, f38, f40, g3)
finish_f40:	FINISH_VISCHUNK(o0, f40, f42, g3)
finish_f42:	FINISH_VISCHUNK(o0, f42, f44, g3)
finish_f44:	FINISH_VISCHUNK(o0, f44, f46, g3)
finish_f46:	UNEVEN_VISCHUNK(o0, f46, f0,  g3)
vis_out:orcc		%o2, %g0, %g0				! IEU1	Group
	bne,pn		%xcc, vis_slp				! CTI
	 mov		%g1, %o1				! IEU0
vis_ret:membar		#StoreLoad | #StoreStore		! LSU	Group
	FPU_CLEAN_RETL
vis_slk:ASI_SETSRC_NOBLK					! LSU	Group
	LDDF		[%o1] ASINORMAL, %f2			! Load	Group
	add		%o1, 8, %o1				! IEU0
	subcc		%g3, 8, %g3				! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	faligndata	%f0, %f2, %f8				! GRU	Group
	STDF		%f8, [%o0] ASINORMAL			! Store
	bl,pn		%xcc, vis_out				! CTI
	 add		%o0, 8, %o0				! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDDF		[%o1] ASINORMAL, %f0			! Load	Group
	add		%o1, 8, %o1				! IEU0
	subcc		%g3, 8, %g3				! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	faligndata	%f2, %f0, %f8				! GRU	Group
	STDF		%f8, [%o0] ASINORMAL			! Store
	bge,pt		%xcc, vis_slk				! CTI
	 add		%o0, 8, %o0				! IEU0	Group
	b,a,pt		%xcc, vis_out				! CTI	Group 5 bubbles
vis_slp:ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %o4			! LOAD
	add		%o1, 1, %o1				! IEU0
	add		%o0, 1, %o0				! IEU1
	ASI_SETDST_SPECIAL					! LSU	Group
	subcc		%o2, 1, %o2				! IEU1
	bne,pt		%xcc, vis_slp				! CTI
	 STB		%o4, [%o0 - 1] ASINORMAL		! Store	Group
	b,a,pt		%xcc, vis_ret				! CTI	Group 5 bubbles
	.globl		bcopy
	.type		bcopy,@function
bcopy:	or		%o0, 0, %o3				! IEU0	Group
	addcc		%o1, 0, %o0				! IEU1
	brgez,pt	%o2, memcpy_private			! CTI
	 or		%o3, 0, %o1				! IEU0	Group
	retl							! CTI	Group brk forced
	 clr		%o0					! IEU0
memcpy_noVIS:
	sub		%o0, %o1, %o4				! IEU0	Group
	andcc		%o4, 3, %o5				! IEU1
	bne,pn		%xcc, 86f				! CTI
	 andcc		%o1, 3, %g0				! IEU1	Group
	be,a,pt		%xcc, 3f				! CTI
	 andcc		%o1, 4, %g0				! IEU1	Group
	andcc		%o1, 1, %g0				! IEU1	Group
	be,pn		%xcc, 4f				! CTI
	 andcc		%o1, 2, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 1, %o1				! IEU0
	add		%o0, 1, %o0				! IEU1
	sub		%o2, 1, %o2				! IEU0	Group
	ASI_SETDST_NOBLK					! LSU	Group
	bne,pn		%xcc, 5f				! CTI	Group
	 STB		%g2, [%o0 - 1] ASINORMAL		! Store
4:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUH		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 2, %o1				! IEU0
	add		%o0, 2, %o0				! IEU1
	ASI_SETDST_NOBLK					! LSU	Group
	sub		%o2, 2, %o2				! IEU0
	STH		%g2, [%o0 - 2] ASINORMAL		! Store	Group + bubble
5:	andcc		%o1, 4, %g0				! IEU1
3:	be,pn		%xcc, 2f				! CTI
	 mov		%o2, %g1				! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %o4			! Load	Group
	add		%o1, 4, %o1				! IEU0
	add		%o0, 4, %o0				! IEU1
	ASI_SETDST_NOBLK					! LSU	Group
	sub		%g1, 4, %g1				! IEU0	Group
	STW		%o4, [%o0 - 4] ASINORMAL		! Store
2:	andcc		%g1, -128, %g7				! IEU1	Group
	be,pn		%xcc, 3f				! CTI
	 andcc		%o0, 4, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	be,a,pn		%xcc, 82f + 4				! CTI	Group
	 LDX		[%o1] ASINORMAL, %o2			! Load
5:	MOVE_BIGCHUNK(o1, o0, 0x00, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x20, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x40, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x60, o2, o3, o4, o5)
	subcc		%g7, 128, %g7				! IEU1	Group
	add		%o1, 128, %o1				! IEU0
	bne,pt		%xcc, 5b				! CTI
	 add		%o0, 128, %o0				! IEU0	Group
3:	andcc		%g1, 0x70, %g7				! IEU1	Group
	be,pn		%xcc, 80f				! CTI
	 andcc		%g1, 8, %g0				! IEU1	Group
								! Clk1 8-(
								! Clk2 8-(
								! Clk3 8-(
								! Clk4 8-(
79:	rd		%pc, %o5				! PDU	Group
#ifdef __KERNEL__
	sll		%g7, 1, %o4				! IEU0	Group
	add		%o1, %g7, %o1				! IEU0
	sub		%o5, %o4, %o5				! IEU1
	jmpl		%o5 + %lo(80f - 79b), %g0		! CTI	Group brk forced
	 add		%o0, %g7, %o0				! IEU0	Group
#else
	srl		%g7, 1, %o4				! IEU0	Group
	add		%g7, %o4, %o4				! IEU0	Group
	add		%o1, %g7, %o1				! IEU1
	sub		%o5, %o4, %o5				! IEU0
	jmpl		%o5 + %lo(80f - 79b), %g0		! CTI	Group brk forced
	 add		%o0, %g7, %o0				! IEU0	Group
#endif
	MOVE_LASTCHUNK(o1, o0, 0x60, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x50, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x40, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x30, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x20, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x10, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x00, g2, g3, o4, o5)
80:	be,pt		%xcc, 81f				! CTI
	 andcc		%g1, 4, %g0				! IEU1
	ASI_SETSRC_NOBLK					! LSU	Group
	LDX		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o0, 8, %o0				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	STW		%g2, [%o0 - 0x4] ASINORMAL		! Store	Group
	add		%o1, 8, %o1				! IEU1
	srlx		%g2, 32, %g2				! IEU0	Group
	STW		%g2, [%o0 - 0x8] ASINORMAL		! Store
81:	be,pt		%xcc, 1f				! CTI
	 andcc		%g1, 2, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 4, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	STW		%g2, [%o0] ASINORMAL			! Store	Group
	add		%o0, 4, %o0				! IEU0
1:	be,pt		%xcc, 1f				! CTI
	 andcc		%g1, 1, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUH		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 2, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	STH		%g2, [%o0] ASINORMAL			! Store	Group
	add		%o0, 2, %o0				! IEU0
1:	be,pt		%xcc, 1f				! CTI
	 nop							! IEU1
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %g2			! Load	Group
	ASI_SETDST_NOBLK					! LSU	Group
	STB		%g2, [%o0] ASINORMAL			! Store	Group + bubble
1:	SLOW_RETL
82:	MOVE_BIGALIGNCHUNK(o1, o0, 0x00, o2, o3, o4, o5)
	MOVE_BIGALIGNCHUNK(o1, o0, 0x40, o2, o3, o4, o5)
	subcc		%g7, 128, %g7				! IEU1	Group
	add		%o1, 128, %o1				! IEU0
	bne,pt		%xcc, 82b				! CTI
	 add		%o0, 128, %o0				! IEU0	Group
	andcc		%g1, 0x70, %g7				! IEU1
	be,pn		%xcc, 84f				! CTI
	 andcc		%g1, 8, %g0				! IEU1	Group
								! Clk1 8-(
								! Clk2 8-(
								! Clk3 8-(
								! Clk4 8-(
83:	rd		%pc, %o5				! PDU	Group
#ifdef __KERNEL__
	srl		%g7, 1, %o4				! IEU0	Group
	add		%g7, %o4, %o4				! IEU0	Group
	add		%o1, %g7, %o1				! IEU1
	sub		%o5, %o4, %o5				! IEU0	Group
	jmpl		%o5 + %lo(84f - 83b), %g0		! CTI	Group brk forced
	 add		%o0, %g7, %o0				! IEU0	Group
#else
	add		%o1, %g7, %o1				! IEU0	Group
	sub		%o5, %g7, %o5				! IEU1
	jmpl		%o5 + %lo(84f - 83b), %g0		! CTI	Group brk forced
	 add		%o0, %g7, %o0				! IEU0	Group
#endif
	MOVE_LASTALIGNCHUNK(o1, o0, 0x60, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x50, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x40, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x30, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x20, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x10, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x00, g2, g3)
84:	be,pt		%xcc, 85f				! CTI	Group
	 andcc		%g1, 4, %g0				! IEU1
	ASI_SETSRC_NOBLK					! LSU	Group
	LDX		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 8, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	add		%o0, 8, %o0				! IEU0	Group
	STX		%g2, [%o0 - 0x8] ASINORMAL		! Store
85:	be,pt		%xcc, 1f				! CTI
	 andcc		%g1, 2, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 4, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	add		%o0, 4, %o0				! IEU0	Group
	STW		%g2, [%o0 - 0x4] ASINORMAL		! Store
1:	be,pt		%xcc, 1f				! CTI
	 andcc		%g1, 1, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUH		[%o1] ASINORMAL, %g2			! Load	Group
	add		%o1, 2, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	add		%o0, 2, %o0				! IEU0	Group
	STH		%g2, [%o0 - 0x2] ASINORMAL		! Store
1:	be,pt		%xcc, 1f				! CTI
	 nop							! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %g2			! Load	Group
	ASI_SETDST_NOBLK					! LSU	Group
	STB		%g2, [%o0] ASINORMAL			! Store	Group + bubble
1:	SLOW_RETL
86:	andcc		%o0, 3, %g0				! IEU1	Group
	be,pn		%xcc, 61f				! CTI
	 andcc		%o0, 1, %g0				! IEU1	Group
	be,pn		%xcc, 60f				! CTI
	 andcc		%o0, 2, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %o5			! Load	Group
	add		%o1, 1, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	sub		%o2, 1, %o2				! IEU0	Group
	STB		%o5, [%o0] ASINORMAL			! Store
	bne,pn		%xcc, 61f				! CTI
	 add		%o0, 1, %o0				! IEU0	Group
60:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %g2			! Load	Group
	LDUB		[%o1 + 1] ASINORMAL, %g3		! Load	Group
	add		%o1, 2, %o1				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	sub		%o2, 2, %o2				! IEU0	Group
	STB		%g2, [%o0] ASINORMAL			! Store	Group
	STB		%g3, [%o0 + 1] ASINORMAL		! Store	Group
	add		%o0, 2, %o0				! IEU0
61:	and		%o1, 3, %g2				! IEU1
	and		%o2, 0xc, %g3				! IEU0	Group
	and		%o1, -4, %o1				! IEU1
	cmp		%g3, 4					! IEU1	Group
	sll		%g2, 3, %g6				! IEU0
	mov		32, %g2					! IEU0	Group
	be,pn		%xcc, 4f				! CTI
	 sub		%g2, %g6, %g7				! IEU1
	blu,pn		%xcc, 3f				! CTI
	 cmp		%g3, 0x8				! IEU1	Group
	be,pn		%xcc, 2f				! CTI
	 srl		%o2, 2, %g3				! IEU0
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %o3			! Load	Group
	add		%o0, -8, %o0				! IEU0
	LDUW		[%o1 + 4] ASINORMAL, %o4		! Load	Group
	b,pt		%xcc, 8f				! CTI
	 add		%g3, 1, %g3				! IEU0
2:	ASI_SETSRC_NOBLK					! LDU	Group
	LDUW		[%o1] ASINORMAL, %o4			! Load	Group
	add		%o0, -12, %o0				! IEU0
	LDUW		[%o1 + 4] ASINORMAL, %o5		! Load	Group
	add		%g3, 2, %g3				! IEU0
	b,pt		%xcc, 9f				! CTI
	 add		%o1, -4, %o1				! IEU1	Group
3:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %g1			! Load	Group
	add		%o0, -4, %o0				! IEU0
	LDUW		[%o1 + 4] ASINORMAL, %o3		! Load	Group
	srl		%o2, 2, %g3				! IEU0
	b,pt		%xcc, 7f				! CTI
	 add		%o1, 4, %o1				! IEU0	Group
4:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %o5			! Load	Group
	cmp		%o2, 7					! IEU1
	LDUW		[%o1 + 4] ASINORMAL, %g1		! Load	Group
	srl		%o2, 2, %g3				! IEU0
	bleu,pn		%xcc, 10f				! CTI
	 add		%o1, 8, %o1				! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1] ASINORMAL, %o3			! Load	Group
	add		%g3, -1, %g3				! IEU0
5:	sll		%o5, %g6, %g2				! IEU0	Group
	ASI_SETDST_NOBLK					! LSU	Group
	srl		%g1, %g7, %o4				! IEU0	Group
	or		%g2, %o4, %g2				! IEU0	Group
	STW		%g2, [%o0] ASINORMAL			! Store
7:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1 + 4] ASINORMAL, %o4		! Load	Group
	sll		%g1, %g6, %g2				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	srl		%o3, %g7, %o5				! IEU0
	or		%g2, %o5, %g2				! IEU0	Group
	STW		%g2, [%o0 + 4] ASINORMAL		! Store
8:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1 + 8] ASINORMAL, %o5		! Load	Group
	sll		%o3, %g6, %g2				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	srl		%o4, %g7, %o3				! IEU0	Group
	or		%g2, %o3, %g2				! IEU0	Group
	STW		%g2, [%o0 + 8] ASINORMAL		! Store
9:	ASI_SETSRC_NOBLK					! LSU	Group
	LDUW		[%o1 + 12] ASINORMAL, %g1		! Load	Group
	sll		%o4, %g6, %g2				! IEU0
	ASI_SETDST_NOBLK					! LSU	Group
	srl		%o5, %g7, %o3				! IEU0	Group
	addcc		%g3, -4, %g3				! IEU1
	or		%g2, %o3, %g2				! IEU0	Group
	add		%o1, 16, %o1				! IEU1
	STW		%g2, [%o0 + 12] ASINORMAL		! Store
	add		%o0, 16, %o0				! IEU0	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	bne,a,pt	%xcc, 5b				! CTI	Group
	 LDUW		[%o1] ASINORMAL, %o3			! Load (XXX right? XXX)
10:	sll		%o5, %g6, %g2				! IEU0	Group
	srl		%g1, %g7, %o5				! IEU0	Group
	srl		%g7, 3, %g3				! IEU0	Group
	or		%g2, %o5, %g2				! IEU0	Group
	sub		%o1, %g3, %o1				! IEU1
	ASI_SETDST_NOBLK					! LSU	Group
	andcc		%o2, 2, %g0				! IEU1	Group
	STW		%g2, [%o0] ASINORMAL			! Store
	be,pt		%xcc, 1f				! CTI
	 andcc		%o2, 1, %g0				! IEU1	Group
	ASI_SETSRC_NOBLK					! LSU	Group
	add		%o1, 2, %o1				! IEU0	Group
	LDUB		[%o1 - 2] ASINORMAL, %g2		! Load	Group
	LDUB		[%o1 - 1] ASINORMAL, %g3		! Load	Group
	ASI_SETDST_NOBLK					! LSU	Group
	add		%o0, 2, %o0				! IEU0	Group
	STB		%g2, [%o0 + 2] ASINORMAL		! Store	Group
	STB		%g3, [%o0 + 3] ASINORMAL		! Store	Group
1:	be,pt		%xcc, 1f				! CTI
	 nop							! IEU0
	ASI_SETSRC_NOBLK					! LSU	Group
	LDUB		[%o1] ASINORMAL, %g2			! Load	Group
	ASI_SETDST_NOBLK					! LSU	Group
	STB		%g2, [%o0 + 4] ASINORMAL		! Store	Group + bubble
1:	SLOW_RETL

		.align		32
		.globl		__memmove
		.type		__memmove,@function
__memmove:	cmp		%o0, %o1
		bleu,pt		%xcc, memcpy_private
		 sub		%o0, %o1, %o4
		add		%o1, %o2, %o3
		cmp		%o3, %o0
		bleu,pt		%xcc, memcpy_private
		 add		%o1, %o2, %o4
		add		%o0, %o2, %o5

		sub		%o4, 1, %o1
		sub		%o5, 1, %o0
1:		ldub		[%o1], %o4
		subcc		%o2, 1, %o2
		sub		%o1, 1, %o1
		stb		%o4, [%o0]
		bne,pt		%icc, 1b
		 sub		%o0, 1, %o0

		retl
		 clr		%o0
