/* $Id: blockops.S,v 1.13 1998-05-24 02:53:56 davem Exp $
 * blockops.S: UltraSparc block zero optimized routines.
 *
 * Copyright (C) 1996,1998 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

#include "VIS.h"

#define TOUCH(reg0, reg1, reg2, reg3, reg4, reg5, reg6, reg7)	\
	fmovd	%reg0, %f48; 	fmovd	%reg1, %f50;		\
	fmovd	%reg2, %f52; 	fmovd	%reg3, %f54;		\
	fmovd	%reg4, %f56; 	fmovd	%reg5, %f58;		\
	fmovd	%reg6, %f60; 	fmovd	%reg7, %f62;

	.text
	.align		32
	.globl		__copy_page
	.type		__copy_page,@function
__copy_page: /* g7=callers_o7, %g1=dest, %g2=src, %g3=scratch, %o7=retpc */
	membar		#LoadStore | #StoreStore | #StoreLoad
	wr		%g0, FPRS_FEF, %fprs
	ldda		[%g2] ASI_BLK_P, %f0
	add		%g2, 0x40, %g2
	ldda		[%g2] ASI_BLK_P, %f16
	add		%g2, 0x40, %g2
	sethi		%hi(8192), %g3
1:	TOUCH(f0, f2, f4, f6, f8, f10, f12, f14)
	ldda		[%g2] ASI_BLK_P, %f32
	add		%g2, 0x40, %g2
	sub		%g3, 0x40, %g3
	stda		%f48, [%g1] ASI_BLK_P
	add		%g1, 0x40, %g1
	TOUCH(f16, f18, f20, f22, f24, f26, f28, f30)
	ldda		[%g2] ASI_BLK_P, %f0
	add		%g2, 0x40, %g2
	sub		%g3, 0x40, %g3
	stda		%f48, [%g1] ASI_BLK_P
	add		%g1, 0x40, %g1
	TOUCH(f32, f34, f36, f38, f40, f42, f44, f46)
	ldda		[%g2] ASI_BLK_P, %f16
	add		%g2, 0x40, %g2
	sub		%g3, 0x40, %g3
	stda		%f48, [%g1] ASI_BLK_P
	cmp		%g3, 0x80
	bne,pt		%xcc, 1b
	 add		%g1, 0x40, %g1
	membar		#Sync
	stda		%f0, [%g1] ASI_BLK_P
	add		%g1, 0x40, %g1
	stda		%f16, [%g1] ASI_BLK_P
	membar		#StoreStore | #StoreLoad
	wr		%g0, 0, %fprs
	jmpl		%o7 + 0x8, %g0
	 mov		%g7, %o7

	.align		32
	.globl		__bzero_1page
	.type		__bzero_1page,@function
__bzero_1page:	/* %g7=callers_o7, %g1=scratch, %g2=dest, %o7=retpc */
	wr		%g0, FPRS_FEF, %fprs		! FPU	Group
	fzero		%f0				! FPA	Group
	mov		32, %g1				! IEU0
	fzero		%f2				! FPA	Group
	faddd		%f0, %f2, %f4			! FPA	Group
	fmuld		%f0, %f2, %f6			! FPM
	faddd		%f0, %f2, %f8			! FPA	Group
	fmuld		%f0, %f2, %f10			! FPM

	faddd		%f0, %f2, %f12			! FPA	Group
	fmuld		%f0, %f2, %f14			! FPM
	wr		%g0, ASI_BLK_P, %asi		! LSU	Group
	membar		#StoreLoad | #StoreStore | #LoadStore	! LSU	Group
1:	stda		%f0, [%g2 + 0x00] %asi		! Store	Group
	stda		%f0, [%g2 + 0x40] %asi		! Store	Group
	stda		%f0, [%g2 + 0x80] %asi		! Store	Group
	stda		%f0, [%g2 + 0xc0] %asi		! Store	Group

	subcc		%g1, 1, %g1			! IEU1
	bne,pt		%icc, 1b			! CTI
	 add		%g2, 0x100, %g2			! IEU0	Group
	membar		#StoreStore | #StoreLoad	! LSU	Group
	wr		%g0, 0, %fprs			! FPU	Group
	jmpl		%o7 + 0x8, %g0			! CTI	Group brk forced
	 mov		%g7, %o7
