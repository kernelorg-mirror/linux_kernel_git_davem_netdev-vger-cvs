/* $Id: VIS.S,v 1.1 1997-06-19 06:25:20 davem Exp $
 * VIS.S: High speed copy/clear operations utilizing the UltraSparc
 *        Visual Instruction Set.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1996, 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

	/* This code can be used for numerous copy operation variants.
	 * It can be made to work in the kernel, one single instance,
	 * for all of memcpy, copy_to_user, and copy_from_user by setting
	 * the ASI src/dest globals correctly.  Furthermore it can
	 * be used for kernel-->kernel page copies as well, a hook label
	 * is put in here just for this purpose.
	 * XXX Do that last one...
	 *
	 * For userland, compiling this without __KERNEL__ defined makes
	 * it work just fine as a generic libc bcopy and memcpy.
	 */
#ifdef __KERNEL__
#include <asm/head.h>
#include <asm/asi.h>
#else
#define ASI_P			0x80 /* Primary, implicit			*/
#define ASI_S			0x81 /* Secondary, implicit			*/
#define ASI_BLK_COMMIT_P	0xe0 /* Primary, blk store commit		*/
#define ASI_BLK_COMMIT_S	0xe1 /* Secondary, blk store commit		*/
#define ASI_BLK_P		0xf0 /* Primary, blk ld/st			*/
#define ASI_BLK_S		0xf1 /* Secondary, blk ld/st			*/
#define FPRS_FEF		0x04
#endif

#ifdef __KERNEL__
#define FPU_CLEAN_RETL				\
	wr		%g0, 0, %fprs;		\
	sethi		%uhi(KERNBASE), %g4;	\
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

	/* I'm telling you, they really did this chip right.
	 * Perhaps the SunSoft folks should visit some of the
	 * people in Sun Microelectronics and start some brain
	 * cell exchange program...
	 */
#define ASI_BLK_XOR		(ASI_P ^ ASI_BLK_P)

#define	asi_src			%g4
#define asi_dest		%g5

#ifdef __KERNEL__
#define ASI_SETSRC_BLK		wr	asi_src, 0, %asi;
#define ASI_SETSRC_NOBLK	wr	asi_src, ASI_BLK_XOR, %asi;
#define ASI_SETDST_BLK		wr	asi_dest, 0, %asi;
#define ASI_SETDST_NOBLK	wr	asi_dest, ASI_BLK_XOR, %asi;
#define ASIBLK			%asi
#define ASINORMAL		%asi
#define LDUB			lduba
#define LDUH			lduha
#define LDUW			lduwa
#define LDX			ldxa
#define LDD			ldda
#define LDDF			ldda
#define LDBLK			ldda
#define STB			stba
#define STH			stha
#define STW			stwa
#define STD			stda
#define STX			stxa
#define STDF			stda
#define STBLK			stda
#else
#define ASI_SETSRC_BLK
#define ASI_SETSRC_NOBLK
#define ASI_SETDST_BLK
#define ASI_SETDST_NOBLK
#define ASIBLK			%asi
#define ASINORMAL
#define LDUB			ldub
#define LDUH			lduh
#define LDUW			lduw
#define LDD			ldd
#define LDX			ldx
#define LDDF			ldd
#define LDBLK			ldda
#define STB			stb
#define STH			sth
#define STW			stw
#define STD			std
#define STX			stx
#define STDF			std
#define STBLK			stda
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
	ASI_SETDST_NOBLK					\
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
memcpy:		brnz,pt		%o2, VIS_in
		 wr		%g0, ASI_BLK_P, %asi
#else
memcpy:		mov		ASI_BLK_P, asi_src
		brnz,pt		%o2, VIS_in
		 mov		ASI_BLK_P, asi_dest
		.globl			copy_from_user
		.type			copy_from_user,@function
copy_from_user:	mov		ASI_BLK_S, asi_src
		brnz,pt		%o2, VIS_in
		 mov		ASI_BLK_P, asi_dest
		.globl			copy_to_user
		.type			copy_to_user,@function
copy_to_user:	mov		ASI_BLK_P, asi_src
		brnz,pt		%o2, VIS_in
		 mov		ASI_BLK_S, asi_dest
#endif
		retl
		 nop

	.align			32
do_dest_8byte_align:		/* First, slow stuff goes here... */
	mov			8, %g1
	sub			%g1, %o3, %o3
	sub			%o2, %o3, %o2
1:	ASI_SETSRC_NOBLK
	LDUB			[%o1] ASINORMAL, %o4
	add			%o1, 1, %o1
	add			%o0, 1, %o0
	ASI_SETDST_NOBLK
	subcc			%o3, 1, %o3
	bne,pt			%xcc, 1b
	 STB			%o4, [%o0 - 1] ASINORMAL
	b,pt			%xcc, dest_is_8byte_aligned
	 andcc			%o0, 0x38, %o4
do_dest_64byte_align:
	mov			64, %g1
	sub			%g1, %o4, %o4
	sub			%o2, %o4, %o2
	ASI_SETSRC_NOBLK
	alignaddr		%o1, %g0, %g1
	LDDF			[%g1] ASINORMAL, %f4
1:	LDDF			[%g1 + 0x8] ASINORMAL, %f6
	add			%g1, 0x8, %g1
	subcc			%o4, 8, %o4
	ASI_SETDST_NOBLK
	faligndata		%f4, %f6, %f0
	STDF			%f0, [%o0] ASINORMAL
	add			%o1, 8, %o1
	be,pn			%xcc, dest_is_64byte_aligned
	 add			%o0, 8, %o0
	ASI_SETSRC_NOBLK
	LDDF			[%g1 + 0x8] ASINORMAL, %f4
	add			%g1, 8, %g1
	subcc			%o4, 8, %o4
	ASI_SETDST_NOBLK
	faligndata		%f6, %f4, %f0
	STDF			%f0, [%o0] ASINORMAL
	add			%o1, 8, %o1
	ASI_SETSRC_NOBLK
	bne,pn			%xcc, 1b
	 add			%o0, 8, %o0
	b,a,pt			%xcc, dest_is_64byte_aligned
VIS_in:	cmp			%o2, 15				! IEU1	Group
	bleu,pn			%xcc, vis_slp			! CTI
	 cmp			%o2, (64 * 6)			! IEU1	Group
	bl,pn			%xcc, memcpy_noVIS		! CTI
	 andcc			%o0, 7, %o3			! IEU1	Group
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
vis71:FREG_FROB(f30,f32,f34,f36,f38,f40,f42,f44,f48) STORE_SYNC(o0, f48) membar #Sync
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
vis_out:orcc		%o2, %g0, %g0
	bne,pn		%xcc, vis_slp
	 mov		%g1, %o1
vis_ret:FPU_CLEAN_RETL
vis_slk:ASI_SETSRC_NOBLK
	LDDF		[%o1] ASINORMAL, %f2
	add		%o1, 8, %o1
	subcc		%g3, 8, %g3
	ASI_SETDST_NOBLK
	faligndata	%f0, %f2, %f8
	STDF		%f8, [%o0] ASINORMAL
	bl,pn		%xcc, vis_out
	 add		%o0, 8, %o0
	ASI_SETSRC_NOBLK
	LDDF		[%o1] ASINORMAL, %f0
	add		%o1, 8, %o1
	subcc		%g3, 8, %g3
	ASI_SETDST_NOBLK
	faligndata	%f2, %f0, %f8
	STDF		%f8, [%o0] ASINORMAL
	bge,pt		%xcc, vis_slk
	 add		%o0, 8, %o0
	b,a,pt		%xcc, vis_out
vis_slp:ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %o4
	add		%o1, 1, %o1
	add		%o0, 1, %o0
	ASI_SETDST_NOBLK
	subcc		%o2, 1, %o2
	bne,pt		%xcc, vis_slp
	 STB		%o4, [%o0 - 1] ASINORMAL
	b,a,pt		%xcc, vis_ret
	.globl		bcopy
	.type		bcopy,@function
bcopy:	or		%o0, 0, %o3
	addcc		%o1, 0, %o0
	brgez,pt	%o2, memcpy_private
	 or		%o3, 0, %o1
	retl
	 clr		%o0
memcpy_noVIS:
	sub		%o0, %o1, %o4
	andcc		%o4, 3, %o5
	bne,pn		%xcc, 86f
	 andcc		%o1, 3, %g0
	be,a,pt		%xcc, 3f
	 andcc		%o1, 4, %g0
	andcc		%o1, 1, %g0
	be,pn		%xcc, 4f
	 andcc		%o1, 2, %g0
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	add		%o1, 1, %o1
	add		%o0, 1, %o0
	sub		%o2, 1, %o2
	ASI_SETDST_NOBLK
	bne,pn		%xcc, 5f
	 STB		%g2, [%o0 - 1] ASINORMAL
4:	ASI_SETSRC_NOBLK
	LDUH		[%o1] ASINORMAL, %g2
	add		%o1, 2, %o1
	add		%o0, 2, %o0
	ASI_SETDST_NOBLK
	sub		%o2, 2, %o2
	STH		%g2, [%o0 - 2] ASINORMAL
5:	andcc		%o1, 4, %g0
3:	be,pn		%xcc, 2f
	 mov		%o2, %g1
	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %o4
	add		%o1, 4, %o1
	add		%o0, 4, %o0
	ASI_SETDST_NOBLK
	sub		%g1, 4, %g1
	STW		%o4, [%o0 - 4] ASINORMAL
2:	andcc		%g1, -128, %g7
	be,pn		%xcc, 3f
	 andcc		%o0, 4, %g0
	ASI_SETSRC_NOBLK
	be,a,pn		%xcc, 82f + 4
	 LDX		[%o1] ASINORMAL, %o2
5:	MOVE_BIGCHUNK(o1, o0, 0x00, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x20, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x40, o2, o3, o4, o5)
	MOVE_BIGCHUNK(o1, o0, 0x60, o2, o3, o4, o5)
	subcc		%g7, 128, %g7
	add		%o1, 128, %o1
	bne,pt		%xcc, 5b
	 add		%o0, 128, %o0
3:	andcc		%g1, 0x70, %g7
	be,pn		%xcc, 80f
	 andcc		%g1, 8, %g0
79:	rd		%pc, %o5
#ifdef __KERNEL__
	sll		%g7, 1, %o4
#else
	srl		%g7, 1, %o4
	add		%g7, %o4, %o4
#endif
	add		%o1, %g7, %o1
	sub		%o5, %o4, %o5
	jmpl		%o5 + %lo(80f - 79b), %g0
	 add		%o0, %g7, %o0
	MOVE_LASTCHUNK(o1, o0, 0x60, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x50, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x40, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x30, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x20, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x10, g2, g3, o4, o5)
	MOVE_LASTCHUNK(o1, o0, 0x00, g2, g3, o4, o5)
80:	be,pt		%xcc, 81f
	 andcc		%g1, 4, %g0
	ASI_SETSRC_NOBLK
	LDX		[%o1] ASINORMAL, %g2
	add		%o0, 8, %o0
	ASI_SETDST_NOBLK
	STW		%g2, [%o0 - 0x4] ASINORMAL
	add		%o1, 8, %o1
	srlx		%g2, 32, %g2
	STW		%g2, [%o0 - 0x8] ASINORMAL
81:	be,pt		%xcc, 1f
	 andcc		%g1, 2, %g0
	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %g2
	add		%o1, 4, %o1
	ASI_SETDST_NOBLK
	STW		%g2, [%o0] ASINORMAL
	add		%o0, 4, %o0
1:	be,pt		%xcc, 1f
	 andcc		%g1, 1, %g0
	ASI_SETSRC_NOBLK
	LDUH		[%o1] ASINORMAL, %g2
	add		%o1, 2, %o1
	ASI_SETDST_NOBLK
	STH		%g2, [%o0] ASINORMAL
	add		%o0, 2, %o0
1:	be,pt		%xcc, 1f
	 nop
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	ASI_SETDST_NOBLK
	STB		%g2, [%o0] ASINORMAL
1:	SLOW_RETL
82:	MOVE_BIGALIGNCHUNK(o1, o0, 0x00, o2, o3, o4, o5)
	MOVE_BIGALIGNCHUNK(o1, o0, 0x40, o2, o3, o4, o5)
	subcc		%g7, 128, %g7
	add		%o1, 128, %o1
	bne,pt		%xcc, 82b
	 add		%o0, 128, %o0
	andcc		%g1, 0x70, %g7
	be,pn		%xcc, 84f
	 andcc		%g1, 8, %g0
83:	rd		%pc, %o5
#ifdef __KERNEL__
	srl		%g7, 1, %o4
	add		%g7, %o4, %o4
	add		%o1, %g7, %o1
	sub		%o5, %o4, %o5
#else
	add		%o1, %g7, %o1
	sub		%o5, %g7, %o5
#endif
	jmpl		%o5 + %lo(84f - 83b), %g0
	 add		%o0, %g7, %o0
	MOVE_LASTALIGNCHUNK(o1, o0, 0x60, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x50, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x40, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x30, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x20, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x10, g2, g3)
	MOVE_LASTALIGNCHUNK(o1, o0, 0x00, g2, g3)
84:	be,pt		%xcc, 85f
	 andcc		%g1, 4, %g0
	ASI_SETSRC_NOBLK
	LDX		[%o1] ASINORMAL, %g2
	add		%o1, 8, %o1
	ASI_SETDST_NOBLK
	add		%o0, 8, %o0
	STX		%g2, [%o0 - 0x8] ASINORMAL
85:	be,pt		%xcc, 1f
	 andcc		%g1, 2, %g0
	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %g2
	add		%o1, 4, %o1
	ASI_SETDST_NOBLK
	add		%o0, 4, %o0
	STW		%g2, [%o0 - 0x4] ASINORMAL
1:	be,pt		%xcc, 1f
	 andcc		%g1, 1, %g0
	ASI_SETSRC_NOBLK
	LDUH		[%o1] ASINORMAL, %g2
	add		%o1, 2, %o1
	ASI_SETDST_NOBLK
	add		%o0, 2, %o0
	STH		%g2, [%o0 - 0x2] ASINORMAL
1:	be,pt		%xcc, 1f
	 nop
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	ASI_SETDST_NOBLK
	STB		%g2, [%o0] ASINORMAL
1:	SLOW_RETL
86:	andcc		%o0, 3, %g0
	be,pn		%xcc, 61f
	 andcc		%o0, 1, %g0
	be,pn		%xcc, 60f
	 andcc		%o0, 2, %g0
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %o5
	add		%o1, 1, %o1
	ASI_SETDST_NOBLK
	sub		%o2, 1, %o2
	STB		%o5, [%o0] ASINORMAL
	bne,pn		%xcc, 61f
	 add		%o0, 1, %o0
60:	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	LDUB		[%o1 + 1] ASINORMAL, %g3
	add		%o1, 2, %o1
	ASI_SETDST_NOBLK
	sub		%o2, 2, %o2
	STB		%g2, [%o0] ASINORMAL
	STB		%g3, [%o0 + 1] ASINORMAL
	add		%o0, 2, %o0
61:	and		%o1, 3, %g2
	and		%o2, 0xc, %g3
	and		%o1, -4, %o1
	cmp		%g3, 4
	sll		%g2, 3, %g6
	mov		32, %g2
	be,pn		%xcc, 4f
	 sub		%g2, %g6, %g7
	blu,pn		%xcc, 3f
	 cmp		%g3, 0x8
	be,pn		%xcc, 2f
	 srl		%o2, 2, %g3
	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %o3
	add		%o0, -8, %o0
	LDUW		[%o1 + 4] ASINORMAL, %o4
	b,pt		%xcc, 8f
	 add		%g3, 1, %g3
2:	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %o4
	add		%o0, -12, %o0
	LDUW		[%o1 + 4] ASINORMAL, %o5
	add		%g3, 2, %g3
	b,pt		%xcc, 9f
	 add		%o1, -4, %o1
3:	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %g1
	add		%o0, -4, %o0
	LDUW		[%o1 + 4] ASINORMAL, %o3
	srl		%o2, 2, %g3
	b,pt		%xcc, 7f
	 add		%o1, 4, %o1
4:	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %o5
	cmp		%o2, 7
	LDUW		[%o1 + 4] ASINORMAL, %g1
	srl		%o2, 2, %g3
	bleu,pn		%xcc, 10f
	 add		%o1, 8, %o1
	ASI_SETSRC_NOBLK
	LDUW		[%o1] ASINORMAL, %o3
	add		%g3, -1, %g3
5:	sll		%o5, %g6, %g2
	ASI_SETDST_NOBLK
	srl		%g1, %g7, %o4
	or		%g2, %o4, %g2
	STW		%g2, [%o0] ASINORMAL
7:	ASI_SETSRC_NOBLK
	LDUW		[%o1 + 4] ASINORMAL, %o4
	sll		%g1, %g6, %g2
	ASI_SETDST_NOBLK
	srl		%o3, %g7, %o5
	or		%g2, %o5, %g2
	STW		%g2, [%o0 + 4] ASINORMAL
8:	ASI_SETSRC_NOBLK
	LDUW		[%o1 + 8] ASINORMAL, %o5
	sll		%o3, %g6, %g2
	ASI_SETDST_NOBLK
	srl		%o4, %g7, %o3
	or		%g2, %o3, %g2
	STW		%g2, [%o0 + 8] ASINORMAL
9:	ASI_SETSRC_NOBLK
	LDUW		[%o1 + 12] ASINORMAL, %g1
	sll		%o4, %g6, %g2
	ASI_SETDST_NOBLK
	srl		%o5, %g7, %o3
	addcc		%g3, -4, %g3
	or		%g2, %o3, %g2
	add		%o1, 16, %o1
	STW		%g2, [%o0 + 12] ASINORMAL
	add		%o0, 16, %o0
	ASI_SETSRC_NOBLK
	bne,a,pt	%xcc, 5b
	 LDUW		[%o1] ASINORMAL, %o3
10:	sll		%o5, %g6, %g2
	srl		%g1, %g7, %o5
	srl		%g7, 3, %g3
	or		%g2, %o5, %g2
	sub		%o1, %g3, %o1
	ASI_SETDST_NOBLK
	andcc		%o2, 2, %g0
	STW		%g2, [%o0] ASINORMAL
	be,pt		%xcc, 1f
	 andcc		%o2, 1, %g0
	ASI_SETSRC_NOBLK
	add		%o1, 2, %o1
	LDUB		[%o1 - 2] ASINORMAL, %g2
	LDUB		[%o1 - 1] ASINORMAL, %g3
	ASI_SETDST_NOBLK
	add		%o0, 2, %o0
	STB		%g2, [%o0 + 2] ASINORMAL
	STB		%g3, [%o0 + 3] ASINORMAL
1:	be,pt		%xcc, 1f
	 nop
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	ASI_SETDST_NOBLK
	STB		%g2, [%o0 + 4] ASINORMAL
1:	SLOW_RETL
88:	and		%o2, 0xe, %o3
20:	rd		%pc, %o5
	add		%o0, %o3, %o0
#ifdef __KERNEL__
	sll		%o3, 3, %o4
	sll		%o3, 2, %g7
	add		%o4, %g7, %o4
#else
	sll		%o3, 3, %o4
#endif
	sub		%o5, %o4, %o5
	add		%o1, %o3, %o1
	jmpl		%o5 + %lo(89f - 20b), %g0
	 andcc		%o2, 1, %g0
	MOVE_SHORTCHUNK(o1, o0, 0xc, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0xa, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0x8, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0x6, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0x4, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0x2, g2, g3)
	MOVE_SHORTCHUNK(o1, o0, 0x0, g2, g3)
89:	be,pt		%xcc, 1f
	 nop
	ASI_SETSRC_NOBLK
	LDUB		[%o1] ASINORMAL, %g2
	ASI_SETDST_NOBLK
	STB		%g2, [%o0] ASINORMAL
1:	SLOW_RETL
90:	bne,pn		%xcc, 88b
	 andcc		%o2, 8, %g0
	be,pt		%xcc, 1f
	 andcc		%o2, 4, %g0
	ASI_SETSRC_NOBLK
	LDUW		[%o1 + 0x00] ASINORMAL, %g2
	LDUW		[%o1 + 0x04] ASINORMAL, %g3
	ASI_SETDST_NOBLK
	add		%o1, 4, %o1
	STW		%g2, [%o0 + 0x00] ASINORMAL
	STW		%g3, [%o0 + 0x04] ASINORMAL
	add		%o0, 4, %o0
1:	b,pt		%xcc, 81b
	 mov		%o2, %g1

#define ZERO_BIG_BLOCK(base, offset, source)		\
	stxa	source, [base + offset + 0x00] %asi;	\
	stxa	source, [base + offset + 0x08] %asi;	\
	stxa	source, [base + offset + 0x10] %asi;	\
	stxa	source, [base + offset + 0x18] %asi;	\
	stxa	source, [base + offset + 0x20] %asi;	\
	stxa	source, [base + offset + 0x28] %asi;	\
	stxa	source, [base + offset + 0x30] %asi;	\
	stxa	source, [base + offset + 0x38] %asi;

#define ZERO_LAST_BLOCKS(base, offset, source)		\
	stxa	source, [base - offset - 0x38] %asi;	\
	stxa	source, [base - offset - 0x30] %asi;	\
	stxa	source, [base - offset - 0x28] %asi;	\
	stxa	source, [base - offset - 0x20] %asi;	\
	stxa	source, [base - offset - 0x18] %asi;	\
	stxa	source, [base - offset - 0x10] %asi;	\
	stxa	source, [base - offset - 0x08] %asi;	\
	stxa	source, [base - offset - 0x00] %asi;

	/* Well, bzero is a lot easier than to get right than bcopy... */
	/* XXX Christ, optimize this... -DaveM XXX */
	.align		32
	.globl		bzero, __bzero_noasi
bzero:
	wr		%g0, ASI_P, %asi
__bzero_noasi:
	cmp		%o1, 7
	bleu,pn		%xcc, 7f
	 andcc		%o0, 3, %o2
	be,a,pt		%xcc, 4f
	 andcc		%o0, 4, %g0
	cmp		%o2, 1
	be,pn		%xcc, 2f
	 stba		%g0, [%o0 + 0x00] %asi	! XXX EX( ... )
	cmp		%o2, 2
	be,pt		%xcc, 2f
	 stba		%g0, [%o0 + 0x01] %asi	! XXX EX( ... )
	stba		%g0, [%o0 + 0x02] %asi
2:	sub		%o2, 4, %o2
	sub		%o0, %o2, %o0
	add		%o1, %o2, %o1
	andcc		%o0, 4, %g0
4:	be,a,pt		%xcc, 2f
	 andncc		%o1, 0xff, %o3
	stwa		%g0, [%o0] %asi		! XXX EX( ... )
	sub		%o1, 4, %o1
	add		%o0, 4, %o0
	andncc		%o1, 0xff, %o3
2:	be,pn		%xcc, 9f
	 andcc		%o1, 0xf8, %o2
	andcc		%o0, (64 - 1), %g0
	bne,pn		%xcc, __VIS_bzero_cannot_align
	 rd		%asi, %g3
	membar		#StoreStore | #LoadStore
	wr		%g3, (ASI_P ^ ASI_BLK_P), %asi
	fzero		%f0
	fzero		%f2
	faddd		%f0, %f2, %f4
	fmuld		%f0, %f2, %f6
	faddd		%f0, %f2, %f8
	fmuld		%f0, %f2, %f10
	faddd		%f0, %f2, %f12
	fmuld		%f0, %f2, %f14
10:	stda		%f0, [%o0 + 0x00] %asi
	stda		%f0, [%o0 + 0x40] %asi
	stda		%f0, [%o0 + 0x80] %asi
	stda		%f0, [%o0 + 0xc0] %asi
	subcc		%o3, 256, %o3
	/* XXX EX( ... ) XXX */
11:	bne,pt		%xcc, 10b
	 add		%o0, 256, %o0
	wr		%g3, 0x0, %asi
	membar		#Sync
	tst		%o2
9:	be,pn		%xcc, 13f
	 andcc		%o1, 7, %o1
14:	rd		%pc, %o4
	srl		%o2, 1, %o3
	sub		%o4, %o3, %o4
	jmpl		%o4 + (13f - 14b), %g0
	add		%o0, %o2, %o0
12:	ZERO_LAST_BLOCKS(%o0, 0xc8, %g0)
	ZERO_LAST_BLOCKS(%o0, 0x88, %g0)
	ZERO_LAST_BLOCKS(%o0, 0x48, %g0)
	ZERO_LAST_BLOCKS(%o0, 0x08, %g0)
13:	be,pn		%xcc, 8f
	 andcc		%o1, 4, %g0
	be,pn		%xcc, 1f
	andcc		%o1, 2, %g0
	sta		%g0, [%o0] %asi		! XXX EX( ... )
	add		%o0, 4, %o0
1:	be,pn		%xcc, 1f
	 andcc		%o1, 1, %g0
	stha		%g0, [%o0] %asi		! XXX EX( ... )
	add		%o0, 2, %o0
1:	bne,a,pn	%xcc, 8f
	 stba		%g0, [%o0] %asi		! XXX EX( ... )
8:	retl
	 clr		%o0
__VIS_bzero_cannot_align:
	ZERO_BIG_BLOCK(%o0, 0x00, %g0)
	ZERO_BIG_BLOCK(%o0, 0x40, %g0)
	ZERO_BIG_BLOCK(%o0, 0x80, %g0)
	ZERO_BIG_BLOCK(%o0, 0xc0, %g0)
	subcc		%o3, 256, %o3
19:	bne,pt		%xcc, __VIS_bzero_cannot_align
	 add		%o0, 256, %o0
	brnz,pt		%o2, 14b
	 andcc		%o1, 7, %o1
	b,a,pt		%xcc, 13b
7:	be,pn	%xcc, 13b
	 orcc	%o1, 0, %g0
	be,pn	%xcc, 0f
8:	 add	%o0, 1, %o0
	subcc	%o1, 1, %o1
	bne,a,pt %xcc, 8b
	 stba	%g0, [%o0 - 1] %asi		! XXX EX( ... )
0:	retl
	 clr	%o0

#ifdef __KERNEL__
	.align		32
	.globl		__bzero_1page
__bzero_1page:
	mov		8, %o1
	fzero		%f0
	fzero		%f2
	faddd		%f0, %f2, %f4
	fmuld		%f0, %f2, %f6
	faddd		%f0, %f2, %f8
	fmuld		%f0, %f2, %f10
	faddd		%f0, %f2, %f12
	fmuld		%f0, %f2, %f14
	wr		%g0, ASI_BLK_COMMIT_P, %asi
	membar		#StoreStore | #LoadStore
1:	stda		%f0, [%o0 + 0x00] %asi
	stda		%f0, [%o0 + 0x40] %asi
	stda		%f0, [%o0 + 0x80] %asi
	stda		%f0, [%o0 + 0xc0] %asi
	subcc		%o1, 1, %o1
	bne,pt		%icc, 1b
	 add		%o0, 0x100, %o0
	membar		#Sync
	jmpl		%o7 + 0x8, %g0
	 nop
#endif
