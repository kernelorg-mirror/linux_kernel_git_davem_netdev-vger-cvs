/* $Id: dcu.h,v 1.1 2001-03-01 21:48:13 davem Exp $ */
#ifndef _SPARC64_DCU_H
#define _SPARC64_DCU_H

/* UltraSparc-III Data Cache Unit Control Register */
#define DCU_CP		0x0002000000000000UL	/* Physical Cache Enable w/o mmu*/
#define DCU_CV		0x0001000000000000UL	/* Virtual Cache Enable	w/o mmu	*/
#define DCU_ME		0x0000800000000000UL	/* NC-store Merging Enable	*/
#define DCU_RE		0x0000400000000000UL	/* RAW bypass Enable		*/
#define DCU_PE		0x0000200000000000UL	/* PCache Enable		*/
#define DCU_HPE		0x0000100000000000UL	/* HW prefetch Enable		*/
#define DCU_SPE		0x0000080000000000UL	/* SW prefetch Enable		*/
#define DCU_SL		0x0000040000000000UL	/* Secondary load steering Enab	*/
#define DCU_WE		0x0000020000000000UL	/* WCache enable		*/
#define DCU_PM		0x000001fe00000000UL	/* PA Watchpoint Byte Mask	*/
#define DCU_VM		0x00000001fe000000UL	/* VA Watchpoint Byte Mask	*/
#define DCU_PR		0x0000000001000000UL	/* PA Watchpoint Read Enable	*/
#define DCU_PW		0x0000000000800000UL	/* PA Watchpoint Write Enable	*/
#define DCU_VR		0x0000000000400000UL	/* VA Watchpoint Read Enable	*/
#define DCU_VW		0x0000000000200000UL	/* VA Watchpoint Write Enable	*/
#define DCU_DM		0x0000000000000008UL	/* DMMU Enable			*/
#define DCU_IM		0x0000000000000004UL	/* IMMU Enable			*/
#define DCU_DC		0x0000000000000002UL	/* Data Cache Enable		*/
#define DCU_IC		0x0000000000000001UL	/* Instruction Cache Enable	*/

#endif /* _SPARC64_DCU_H */
