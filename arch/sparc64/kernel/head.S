/* $Id: head.S,v 1.13 1997-03-08 20:28:19 miguel Exp $
 * head.S: Initial boot code for the Sparc64 port of Linux.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1996 David Sitsky (David.Sitsky@anu.edu.au)
 * Copyright (C) 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 * Copyright (C) 1997 Miguel de Icaza (miguel@nuclecu.unam.mx)
 */

#include <linux/version.h>
#include <asm/pstate.h>
#include <asm/ptrace.h>
#include <asm/spitfire.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/errno.h>
#include <asm/lsu.h>
	
/*                                                                                                 
 * Values to set AG %g7 to when we do a spill or fill trap.  This allows for                       
 * quick detection if an MMU-related trap occured from a spill or fill                             
 * handler, which must be handled specially.                                                       
 */                                                                                                
#define TRAP_SPILLFILL_CLEAR 0                                                                     
#define TRAP_IN_SPILL        1                                                                     
#define TRAP_IN_FILL         2                                                                     

/* This section from from _start to sparc64_boot_end should fit into
 * 0xffff.f800.0000.4000 to 0xffff.f800.0000.8000 and will be sharing space
 * with bootup_user_stack, which is from 0xffff.f800.0000.4000 to
 * 0xffff.f800.0000.6000 and bootup_kernel_stack, which is from
 * 0xffff.f800.0000.6000 to 0xffff.f800.0000.8000. 
 */

	.text
	.globl	start, _start
_start:
start:
bootup_user_stack:
! 0xfffff80000004000
	b	sparc64_boot
	 nop

/* This stuff has to be in sync with SILO and other potential boot loaders
 * Fields should be kept upward compatible and whenever any change is made,
 * HdrS version should be incremented.
 */
        .ascii  "HdrS"
        .word   LINUX_VERSION_CODE
        .half   0x0201          /* HdrS version */
root_flags:
        .half   1
root_dev:
        .half   0
ram_flags:
        .half   0
ramdisk_image:
        .word   0
ramdisk_size:
        .word   0
        .word   reboot_command

	/* We must be careful, 32-bit OpenBOOT will get confused if it
	 * tries to save away a register window to a 64-bit kernel
	 * stack address.  Flush all windows, disable interrupts,
	 * remap if necessary, jump onto kernel trap table, then kernel
	 * stack, or else we die.
	 *
	 * PROM entry point is on %o4
	 */
sparc64_boot:
	flushw					/* Flush register file.      */
	
	mov	(LSU_CONTROL_IC|LSU_CONTROL_DC|LSU_CONTROL_IM|LSU_CONTROL_DM), %g1
	stxa	%g1, [%g0] ASI_LSU_CONTROL

	/*
	 * Make sure there is no corruption, do a retry.  There
	 * is probably a much better way to do this, but this seems
	 * to work.
	 */
	wrpr	%g0, 1, %tl
	set	go_continue, %g1
	set	KERNBASE, %g2
	sub	%g1, %g2, %g1
	wrpr	%g1, %tpc
	add	%g1, 4, %g1
	wrpr	%g1, %tnpc
	retry

go_continue:
	/*
	 * Make sure we are in privileged mode, have address masking,
         * using the ordinary globals and have enabled floating
         * point.
         */                                                                                

	wrpr	%g0, 0xf, %pil			/* Interrupts off.           */
	wrpr    %g0, (PSTATE_PRIV|PSTATE_PEF), %pstate

        /*
	 * Set the alternate global %g7 to TRAP_SPILLFILL_CLEAR
	 * so the spill/fill window handlers will work.
	 */
	rdpr    %pstate, %l1
	wrpr    %l1, PSTATE_AG, %pstate
	mov     TRAP_SPILLFILL_CLEAR, %g7
	wrpr    %l1, 0x0, %pstate                                                          
	
        mov     %o4, %l0                ! copy prom entry point
        mov     %o4, %g7                ! put it here as well


	/* Check if we are mapped where we expect to be in virtual
	 * memory.  The Solaris /boot elf format bootloader
	 * will peek into our elf header and load us where
	 * we want to be, otherwise we have to re-map.
	 *
	 * Some boot loaders don't place the jmp'rs address
	 * in %o7, so we do a pc-relative call to a local
	 * label, then see what %o7 has.
	 */
	mov	%o7, %g4		! save %o7
current_pc:
	call	1f
	 nop
1:
	mov	%o7, %g3
got_pc:
	mov	%g4, %o7		! previous %o7

	/* Check the run time program counter. */

	setx	current_pc, %g4, %g5
	cmp	%g3, %g5
	be	%xcc,sun4u_init
	 nop

create_mappings:
	/* %g5 holds the tlb data */
        sethi   %uhi(_PAGE_VALID | _PAGE_SZ4MB), %g5
        sllx    %g5, 32, %g5
        or      %g5, (_PAGE_CP | _PAGE_CV | _PAGE_P | _PAGE_L | _PAGE_W | _PAGE_G), %g5

	/* We aren't mapped in at KERNBASE, so we need to create
	 * an I and D tlb entry to map KERNBASE to 0.  Both entries
	 * are 4 Megs mappings and are locked in.
	 */
	setx	KERNBASE, %g4, %g1	! Tag value
	mov     %g0, %g4
	set	TLB_TAG_ACCESS, %g3           /* 0x30 */

	stxa	%g1, [%g3] ASI_IMMU           /* 0x50 */
	stxa	%g5, [%g4] ASI_ITLB_DATA_IN   /* 0x54 */
	MEMBAR  #Sync

	/* Put KERNBASE into the I/D Tag Access Register (TAR) */
	stxa	%g1, [%g3] ASI_DMMU           /* 0x58 */
	stxa    %g5, [%g4] ASI_DTLB_DATA_IN
	MEMBAR  #Sync

	nop
	nop	
	MEMBAR	#Sync
	
	b	go_to_highmem
	 nop

/* Now do a non-relative jump so that PC is in high-memory */
go_to_highmem:
	setx	sun4u_init, %g3, %g1
	jmpl     %g1,%g0
	 nop

sun4u_init:
#if 0
	/* Remap our prom interface code */
	sethi	%hi(__p1275_loc), %g7
	or	%g7, (_PAGE_CP | _PAGE_CV | _PAGE_P | _PAGE_W | _PAGE_G | _PAGE_L), %g7
	/* The lock bit has to be removed from this page later on, 
	   but before firing up init we will use PROM a lot, so we
	   lock it there now... */
	sethi	%uhi(_PAGE_VALID), %g5
	sethi	%hi(0x8000), %g3
	sllx	%g5, 32, %g5
	mov	TLB_TAG_ACCESS, %g6
	or	%g5, %g7, %g5
	stxa	%g3, [%g6] ASI_IMMU
	stxa	%g5, [%g6] ASI_ITLB_DATA_IN
	membar	#Sync
	flush	%g3
	stxa	%g3, [%g6] ASI_DMMU
	stxa	%g5, [%g6] ASI_DTLB_DATA_IN
	membar	#Sync
	flush	%g3
#endif
	
	/* we put on %g4 the base address */
	sethi	%uhi(sun4u_init),%g4
	or      %g4,%ulo(sun4u_init),%g4
	sllx    %g4,32,%g4
	
	/* make sure %o0 is clean */
	mov	%g0, %o0
	
	/* Save %o6 into prom_sp, which is what the %sp should
	 * be set to whenever we call a prom routine.  See the 
	 * goto_prom routine below.  
	 */
	sethi %hi(prom_sp), %o0
	or    %o0,%lo(prom_sp),%o0
	stx   %o6, [%o0 + %g4]
	
	/*
	 * Save %g7 into prom_entry, which is the entry point 
	 * to all the prom routines.
	 */
	sethi %hi(prom_entry), %o0
	or    %o0,%lo (prom_entry), %o0
	stx   %g7, [%o0 + %g4]

	/* Compute the number of windows in this machine
	 * store this in nwindows and nwindowsm1
	 */
	rdpr	%ver, %g1			/* Get VERSION register.	*/
	sethi   %hi(nwindows), %g2
	and     %g1, VERS_MAXWIN, %g5
	or	%g2,%lo(nwindows),%g2
	add	%g5, 1, %g6
	add	%g2, (nwindows - nwindowsm1), %g3
	stx     %g6, [%g2 + %g4]
	stx     %g5, [%g3 + %g4]

	sethi	%hi(init_task), %g6
	or	%g6, %lo(init_task), %g6
	add	%g6, %g4, %g6			! g6 usage is fixed as well

	call	prom_init
	 mov	%o4, %o0			! OpenPROM cif handler

	t       1
	sethi	%hi(sparc64_ttable_tl0), %g5
	add	%g5, %g4, %g5
	wrpr	%g5, %tba

	sethi	%hi(bootup_kernel_stack + 0x2000 - STACK_BIAS - REGWIN_SZ), %g5
	or	%g5, %lo(bootup_kernel_stack + 0x2000 - STACK_BIAS - REGWIN_SZ), %g5
	add	%g5, %g4, %sp
	mov	0, %fp
	wrpr	%g0, PSTATE_PEF | PSTATE_PRIV, %pstate
	wrpr	%g0, 0, %wstate
	wrpr	%g0, 0x0, %tl

	/* Off we go.... */
	call	start_kernel
	 nop
	/* Not reached... */

sparc64_boot_end:
	.skip	0x2000 + _start - sparc64_boot_end
bootup_user_stack_end:

bootup_kernel_stack:
	.skip	0x2000

! 0xfffff80000008000

#include "ttable.S"

        .global root_flags
        .global ram_flags
        .global root_dev
        .global ramdisk_image
        .global ramdisk_size

	.data
	.align	8
	.globl	nwindows, nwindowsm1 
nwindows:	.xword	0
nwindowsm1:	.xword	0
	.globl  prom_sp, prom_entry
prom_sp:	.xword 0
prom_entry:	.xword 0
	.section	".fixup",#alloc,#execinstr
	.globl	__ret_efault
__ret_efault:
	ret
	 restore %g0, -EFAULT, %o0
