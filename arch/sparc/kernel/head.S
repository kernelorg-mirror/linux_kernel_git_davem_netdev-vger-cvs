/* head.S: The initial boot code for the Sparc port of Linux.

   Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)

           This file has to serve three purposes.

	   1) determine the prom-version and cpu/architecture
	   2) print enough useful info before we start to execute
	      c-code that I can possibly begin to debug things
	   3) Hold the vector of trap entry points

   The Sparc offers many challenges to kernel design. Here I will
   document those I have come across thus far. Upon bootup the boot
   prom loads your a.out image into memory. This memory the prom has
   already mapped for you in two places, however as far as I can tell
   the virtual address cache is not turned on although the MMU is
   translating things. You get loaded at 0x4000 exactly and you are
   aliased to 0xf8004000 with the appropriate mmu entries. So, when
   you link a boot-loadable object you want to do something like:

        ld -e start -Ttext 4000 -o mykernel myobj1.o myobj2.o ....

   to produce a proper image.

   At boot time you are given (as far as I can tell at this time)
   one key to figure out what machine you are one and what devices
   are available. The prom when it loads you leaves a pointer to
   the 'rom vector' in register %o0 right before it jumps to your
   starting address. This is a pointer to a struct that is full of
   pointer to functions (ie. printf, halt, reboot), pointers to
   linked lists (ie. memory mappings), and pointer to empirical
   constants (ie. stdin and stdout magic cookies + rom version).
   Starting with this piece of information you can figure out 
   just about anything you want about the machine you are on.

   Although I don't use it now, if you are on a Multiprocessor and
   therefore a v3 or above prom, register %o2 at boot contains a
   function pointer you must call before you proceed to invoke the
   other cpu's on the machine. I have no idea what kind of magic this
   is, give me time.
*/

#include <asm/cprefix.h>
#include <asm/head.h>
#include <linux/version.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/psr.h>
#include <asm/page.h>
#include <asm/kdebug.h>

	.data

/* First thing to go in the data segment is the interrupt stack. */

        .globl  C_LABEL(intstack)
        .globl  C_LABEL(eintstack)
	.align 4
C_LABEL(intstack):
        .skip   4 * PAGE_SIZE                ! 16k = 128 128-byte stack frames
C_LABEL(eintstack):



/* 
 * The following are used with the prom_vector node-ops to figure out
 * the cpu-type 
 */

	.align 4
        .globl  C_LABEL(cputyp)
C_LABEL(cputyp):
        .word   1

	.align 4
	.globl C_LABEL(cputypval)
C_LABEL(cputypval):
	.asciz "sun4c"
	.ascii "     "

C_LABEL(cputypvalend):
C_LABEL(cputypvallen) = C_LABEL(cputypvar) - C_LABEL(cputypval)

	.align 4
/*
 * Sun people can't spell worth damn. "compatability" indeed.
 * At least we *know* we can't spell, and use a spell-checker.
 */

/* Uh, actually Linus it is I who cannot spell. Too much murky
 * Sparc assembly will do this to ya.
 */
C_LABEL(cputypvar):
	.asciz "compatability"

/* Tested on SS-5, SS-10. Probably someone at Sun applied a spell-checker. --P3 */
	.align 4
C_LABEL(cputypvar_sun4m):
	.asciz "compatible"

/* This holds the prom-interface-version number for v0, v2, or v3. */

	.align 4
	.globl 	C_LABEL(prom_iface_vers)
C_LABEL(prom_iface_vers):	
	.skip 4

/* WARNING: evil messages follow */

	.align 4

sun4_notsup:
	.asciz  "Sparc-Linux sun4 support not implemented yet\n\n"
	.align 4

sun4d_notsup:
        .asciz  "Sparc-Linux sun4d support does not exist\n\n"
	.align 4

sun4e_notsup:
        .asciz  "Sparc-Linux sun4e support does not exist\n\n"
	.align 4

/* nice little boot message */

		.align 4
boot_msg:	
	.ascii "Booting Sparc-Linux V0.00PRE-ALPHA Compiled by:	"
	.ascii LINUX_COMPILE_BY
	.ascii "@"
	.ascii LINUX_COMPILE_HOST
	.asciz "\r\n"
	.word  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
	.word  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
	.align 4

pstring1:
	.asciz "Prom Magic Cookie 0x%x  \n"
	.align 4

pstring2:
	.asciz "Interface Version v%d\n"
	.align 4

pstring3:
	.asciz "Prom Revision V%d\n\n"
	.align 4

pstring4:
	.ascii "Total Physical Memory %d bytes\nVM mapped by Prom %d bytes\n"
	.asciz "Available Physical Memory %d bytes\n"
	.align 4


	.text

	.globl C_LABEL(auxio_reg_addr)
C_LABEL(auxio_reg_addr) = (KERNBASE + (PAGE_SIZE*2))

	.globl C_LABEL(clock_reg_addr)
C_LABEL(clock_reg_addr) = (KERNBASE + (PAGE_SIZE*3))

/* Ok, things start to get interesting. We get linked such that 'start'
 * is the entry symbol. However, it is real low in kernel address space
 * and as such a nifty place to place the trap table. We achieve this goal
 * by just jumping to 'gokernel' for the first trap's entry as the sparc
 * never receives the zero trap as it is real special (hw reset).
 *
 * Each trap entry point is the size of 4 sparc instructions (or 4 bytes
 * * 4 insns = 16 bytes). There are 128 hardware traps (some undefined
 * or unimplemented) and 128 software traps (sys-calls, etc.).
 *
 * One of the instructions must be a branch. More often than not this
 * will be to a trap handler entry point because it is completely
 * impossible to handle any trap in 4 insns. I welcome anyone to 
 * challenge this theory. :-)
 *
 * On entry into this table the hardware has loaded the program counter
 * at which the trap occurred into register %l1 and the next program
 * counter into %l2, this way we can return from the trap with a simple
 *
 *         jmp %l1; rett %l2  ! poof...
 *
 * after properly servicing the trap. It wouldn't be a bad idea to load
 * some more information into the local regs since we have technically
 * 2 or 3 instructions to play with besides the jmp to the 'real' trap
 * handler (one can even go in the delay slot). For now I am going to put
 * the %psr (processor status register) and the trap-type value in %l0
 * and %l3 respectively. Also, for IRQ's I'll put the level in %l4.
 */

	.globl	start
	.globl 	_start  /* warning, solaris hack */
	.globl  C_LABEL(trapbase)
_start:   /* danger danger */
start:
C_LABEL(trapbase):
	/* Grrr, this table is basically sun4c specific XXX */
	b gokernel; nop; nop; nop;	! we never get trap #0 it is special 

	TRAP_ENTRY(0x1, sparc_text_fault)/* Instruction Access Exception */
	TRAP_ENTRY(0x2, bad_instruction) /* Illegal Instruction */
	TRAP_ENTRY(0x3, bad_instruction) /* Privileged Instruction */
	TRAP_ENTRY(0x4, my_trap_handler) /* Floating Point Disabled */
	TRAP_ENTRY(0x5, spill_window_entry) /* Window Overflow */
	TRAP_ENTRY(0x6, fill_window_entry)  /* Window Underflow */
	TRAP_ENTRY(0x7, mna_handler)     /* Memory Address Not Aligned */
	TRAP_ENTRY(0x8, my_trap_handler) /* Floating Point Exception */
	TRAP_ENTRY(0x9, sparc_data_fault)/* Data Miss Exception */
	TRAP_ENTRY(0xa, my_trap_handler) /* Tagged Instruction Overflow */
	TRAP_ENTRY(0xb, my_trap_handler) /* Watchpoint Detected */
	TRAP_ENTRY(0xc, my_trap_handler) /* Undefined... */
	TRAP_ENTRY(0xd, my_trap_handler) /* Undefined... */
	TRAP_ENTRY(0xe, my_trap_handler) /* Undefined... */
	TRAP_ENTRY(0xf, my_trap_handler) /* Undefined... */
	TRAP_ENTRY(0x10, my_trap_handler) /* Undefined... */

/* Level'd interrupt entry points, see macro defs above */

        TRAP_ENTRY_INTERRUPT(1)	            /* IRQ Software/SBUS Level 1  */
        TRAP_ENTRY_INTERRUPT(2)             /* IRQ SBUS Level 2           */
        TRAP_ENTRY_INTERRUPT(3)             /* IRQ SCSI/DMA/SBUS Level 3  */
        TRAP_ENTRY_INTERRUPT(4)             /* IRQ Software Level 4       */
        TRAP_ENTRY_INTERRUPT(5)             /* IRQ SBUS/Ethernet Level 5  */
        TRAP_ENTRY_INTERRUPT(6)             /* IRQ Software Level 6       */
        TRAP_ENTRY_INTERRUPT(7)             /* IRQ Video/SBUS Level 5     */
        TRAP_ENTRY_INTERRUPT(8)             /* IRQ SBUS Level 6           */
        TRAP_ENTRY_INTERRUPT(9)             /* IRQ SBUS Level 7           */
        TRAP_ENTRY_TIMER                    /* IRQ Timer #1 (one we use)  */
        TRAP_ENTRY_INTERRUPT(11)            /* IRQ Floppy Intr.           */
        TRAP_ENTRY_INTERRUPT(12)            /* IRQ Zilog serial chip      */
        TRAP_ENTRY_INTERRUPT(13)            /* IRQ Audio Intr.            */
prmclk:	TRAP_ENTRY_INTERRUPT(14)            /* IRQ Timer #2               */
        TRAP_ENTRY_INTERRUPT_NMI(15, linux_trap_nmi) /* Level 15 (nmi) */

	TRAP_ENTRY(0x20, my_trap_handler)   /* General Register Access Error */
	TRAP_ENTRY(0x21, my_trap_handler)   /* Instruction Access Error      */
	TRAP_ENTRY(0x22, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x23, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x24, my_trap_handler)   /* Co-Processor Disabled         */
	TRAP_ENTRY(0x25, my_trap_handler)   /* Unimplemented FLUSH inst.     */
	TRAP_ENTRY(0x26, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x27, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x28, my_trap_handler)   /* Co-Processor Exception        */
	TRAP_ENTRY(0x29, my_trap_handler)   /* Data Access Error             */
	TRAP_ENTRY(0x2a, my_trap_handler)   /* Division by zero, you lose... */
	TRAP_ENTRY(0x2b, my_trap_handler)   /* Data Store Error              */
	TRAP_ENTRY(0x2c, my_trap_handler)   /* Data Access MMU-Miss          */
	TRAP_ENTRY(0x2d, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x2e, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x2f, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x30, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x31, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x32, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x33, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x34, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x35, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x36, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x37, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x38, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x39, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x3a, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x3b, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x3c, my_trap_handler)   /* Instruction Access MMU-Miss   */
	TRAP_ENTRY(0x3d, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x3e, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x3f, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x40, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x41, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x42, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x43, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x44, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x45, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x46, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x47, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x48, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x49, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4a, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4b, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4c, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4d, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4e, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x4f, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x50, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x51, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x52, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x53, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x54, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x55, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x56, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x57, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x58, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x59, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5a, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5b, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5c, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5d, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5e, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x5f, my_trap_handler)   /* Undefined...                  */
	TRAP_ENTRY(0x60, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x61, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x62, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x63, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x64, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x65, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x66, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x67, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x68, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x69, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6a, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6b, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6c, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6d, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6e, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x6f, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x70, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x71, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x72, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x73, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x74, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x75, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x76, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x77, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x78, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x79, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7a, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7b, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7c, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7d, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7e, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x7f, my_trap_handler)   /* Impl-Dep Exception            */
	TRAP_ENTRY(0x80, my_trap_handler)   /* SunOS System Call             */
	TRAP_ENTRY(0x81, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x82, my_trap_handler)   /* Divide by zero trap XXX       */
	TRAP_ENTRY(0x83, my_trap_handler)   /* Flush Windows Trap XXX        */
	TRAP_ENTRY(0x84, my_trap_handler)   /* Clean Windows Trap XXX        */
	TRAP_ENTRY(0x85, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x86, my_trap_handler)   /* Fix Unaligned Access Trap XXX */
	TRAP_ENTRY(0x87, my_trap_handler)   /* Integer Overflow Trap XXX     */
	TRAP_ENTRY(0x88, my_trap_handler)   /* Slowaris System Call          */
	TRAP_ENTRY(0x89, my_trap_handler)   /* NetBSD System Call            */
	TRAP_ENTRY(0x8a, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x8b, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x8c, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x8d, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x8e, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x8f, my_trap_handler)   /* Software Trap                 */
	/* SparcLinux System Call        */
	b linux_sparc_syscall; mov %psr, %l0; nop; nop
	TRAP_ENTRY(0x91, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x92, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x93, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x94, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x95, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x96, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x97, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x98, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x99, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9a, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9b, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9c, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9d, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9e, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0x9f, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xa9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xaa, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xab, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xac, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xad, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xae, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xaf, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xb9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xba, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xbb, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xbc, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xbd, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xbe, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xbf, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xc9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xca, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xcb, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xcc, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xcd, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xce, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xcf, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xd9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xda, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xdb, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xdc, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xdd, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xde, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xdf, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xe9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xea, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xeb, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xec, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xed, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xee, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xef, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf0, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf1, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf2, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf3, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf4, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf5, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf6, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf7, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf8, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xf9, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xfa, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xfb, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xfc, my_trap_handler)   /* Software Trap                 */
	TRAP_ENTRY(0xfd, my_trap_handler)   /* Software Trap                 */
dbtrap:	TRAP_ENTRY(0xfe, my_trap_handler)   /* Debugger/PROM breakpoint #1   */
	TRAP_ENTRY(0xff, my_trap_handler)   /* Debugger/PROM breakpoint #2   */	

	.skip 4096

/* This was the only reasonable way I could think of to properly align
 * these page-table data structures.
 *
 * XXX swapper_pg_dir is going to have to be 'per-CPU' for SMP support
 */
	.globl C_LABEL(pg0)
	.globl C_LABEL(empty_bad_page)
	.globl C_LABEL(empty_bad_page_table)
	.globl C_LABEL(empty_zero_page)
	.globl C_LABEL(swapper_pg_dir)
C_LABEL(swapper_pg_dir):		.skip 0x10000
C_LABEL(pg0):				.skip 0x4000
C_LABEL(empty_bad_page):		.skip 0x1000
C_LABEL(empty_bad_page_table):		.skip 0x1000
C_LABEL(empty_zero_page):		.skip 0x1000


/* Cool, here we go. Pick up the romvec pointer in %o0 and stash it in
 * %g7 and at prom_vector_p. And also quickly check whether we are on
 * a v0, v2, or v3 prom.  We also get a debug structure of some sort from
 * the boot loader (or is it the prom?) in %o1.  Finally a call back vector
 * is passed in %o2.  I think this is how you register yourself with a
 * debugger.  I do know that it wants my %o7 (return PC - 8) as it's
 * first argument.  I will poke around and figure out what the debug
 * vector is, it could contain useful stuff.
 */

/* Grrr, in order to be Sparc ABI complient, the kernel has to live in
 * an address space above 0xe0000000  ;(  Must remain position independant
 * until we 'remap' ourselves from low to high addresses.  We only map the
 * first 3MB of addresses into upper ram as that is how much the PROM
 * promises to set up for us.
 */
gokernel:
		or	%g0, %o0, %l0		! stash away romvec
		or	%g0, %o0, %g7		! put it here too
		or	%g0, %o1, %l1		! stash away debug_vec too
		rd	%psr, %l2		! Save psr
		rd	%wim, %l3		! wim
		rd	%tbr, %l4		! tbr
		or	%g0, %o2, %l5		! and the possible magic func

		/* Ok, it's nice to know, as early as possible, if we
		 * are already mapped where we expect to be in virtual
		 * memory.  The Solaris /boot elf format bootloader
		 * will peek into our elf header and load us where
		 * we want to be, otherwise we have to relocate.
		 *
		 * Interesting problem, we don't know what address we
		 * are executing at.  We can't determine the PC right
		 * now without trying to jump to address we can't
		 * guarentee is even there.  There is only one thing
		 * which knows for certain where we are, and that is
		 * whoever called us ;).  So we take a look at %o7
		 * which contains the address of the instruction that
		 * transfered control over to us.  If the address
		 * encoded in the jmp instruction does not match
		 * the base of our trap table, we have to relocate.
		 * If it does match, we can skip all that hairy code.
		 *
		 * Ahh, turns out that out address sits in %i0 from
		 * the tests I have done...
		 */
		set	C_LABEL(trapbase), %g1
		subcc	%g1, %i0, %g0
		bz	already_mapped
		nop

		/* %l6 will hold the offset we have to subtract
		 * from absolute symbols in order to access areas
		 * in our own image.  If already mapped this is
		 * just plain zero.
		 */
		set	PAGE_OFFSET, %l6
		b	copy_vectors
		nop

already_mapped:
		or	%g0, %g0, %l6

		/* Copy over the Prom's level 14 clock handler. */
copy_vectors:
		rd	%tbr, %g1
		andn	%g1, 0xfff, %g1		! proms trap table base
		or	%g0, (0x1e<<4), %g2	! offset to lvl14 intr
		or	%g1, %g2, %g2
		set	prmclk, %g3
		sub	%g3, %l6, %g3
		ldd	[%g2], %g4
		std	%g4, [%g3]
		ldd	[%g2 + 0x8], %g4
		std	%g4, [%g3 + 0x8]	! Copy proms handler

		/* Copy over the Prom/debugger's breakpoint trap entry. But
		 * we only do this if the debug vector is valid.
		 */
		subcc	%l1, 0x0, %g0
		bz	no_debug
		nop
		ldsh	[%l1], %g2
		subcc	%g2, -1, %g0
		be	no_debug
		nop
		/* Ok, we can safely copy things over. */
		or	%g0, (0xfe<<4), %g2
		or	%g1, %g2, %g2
		set	dbtrap, %g3
		sub	%g3, %l6, %g3
		ldd	[%g2], %g4
		std	%g4, [%g3]
		ldd	[%g2 + 0x8], %g4
		std	%g4, [%g3 + 0x8]
		ldd	[%g2 + 0x10], %g4
		std	%g4, [%g3 + 0x10]
		ldd	[%g2 + 0x18], %g4
		std	%g4, [%g3 + 0x18]

no_debug:
		ld	[%o0 + 0x4], %g1
		and	%g1, 0x3, %g1
		subcc	%g1, 0x0, %g0
		be	1f			! Not on v0 proms
		nop

		subcc	%o2, 0x0, %g0		! check for boot routine pointer
		be	1f
		nop
		jmpl    %o2, %o7		! call boot setup func
		add	%o7, 0x8, %o0

		/* We need traps on to do debugging, but must preserve CWP. */
		rd	%psr, %g2
		and	%g2, 0x1f, %g2
		set	(PSR_S|PSR_PIL), %g1
		or	%g1, %g2, %g1
		wr	%g1, 0x0, %psr
		wr	%g1, PSR_ET, %psr		

		/* Now check whether we are already mapped, if we
		 * are we can skip all this garbage coming up.
		 */
		subcc	%l6, 0x0, %g0
		bz	go_to_highmem		! this will be a nop then
		nop
1:
/* Must determine whether we are on a sun4c MMU, SRMMU, or SUN4/400 MUTANT
 * MMU so we can remap ourselves properly.  DONT TOUCH %l0 thru %l5 in these
 * remapping routines, we need their values afterwards!
 */

		sethi	%hi(LOAD_ADDR), %g6
		subcc	%g7, %g6, %g0
		bne	no_sun4_remap		! Not a SUN4
		nop

		or	%g0, 0x1, %g1
		lduba	[%g1] ASI_CONTROL, %g1	! Only safe to try on Sun4
		subcc	%g1, 0x24, %g0		! A mutant sun4/400???
		be	sun4_mutant_remap
		nop

no_sun4_remap:
		lda	[%g0] ASI_M_MMUREGS, %g1 ! same as ASI_PTE on sun4c
		and	%g1, 0x1, %g1		! Test SRMMU Enable bit ;-)
		subcc	%g1, 0x0, %g0
		bz	sun4c_remap		! A sun4c MMU or normal Sun4
		nop
srmmu_remap:
		/* First, check for a viking (TI) module. */
		set	0x40000000, %g2
		rd	%psr, %g3
		and	%g2, %g3, %g3
		subcc	%g3, 0x0, %g0
		bz	srmmu_nviking
		nop

		/* The PROM gives (guarentees) us a 16MB virtual
		 * linear mapping of ram starting at 0x0 using
		 * a level 1 pte.  We want to be up in
		 * the KERNBASE area, so we take the 0x0 slot
		 * in the level 1 table and poke it into the
		 * upper slot (using magic imperical shift constant
		 * in head.h) so we have a dual mapping.  paging_init()
		 * will set up a real Linux page table later on.
		 */

#if 0		/* MMU CREG on TI,TMS390Z55 module 0x03015701 */
		/* Grrr, is this a V3 viking module just that they fucked up
		 * the impl field to throw us off?  Looks like a fujitsu,
		 * has bugs like a TI chip.
		 */
		lda	[%g0] ASI_M_MMUREGS, %g5

		ld	[%g7 + 0x74], %o1
		call	%o1
		nop
#endif

		/* Figure out what kind of viking we are on.
		 * We need to know if we have to play with the
		 * AC bit and disable traps or not.
		 */
		/* I've only seen microSparc's on SparcClassics with this
		 * bit set.
		 */
		set	0x800, %g2
		lda	[%g0] ASI_M_MMUREGS, %g3	! peek in the control reg
		and	%g2, %g3, %g3
		subcc	%g3, 0x0, %g0
		bnz	srmmu_nviking			! not in mbus mode
		nop
		
		rd	%psr, %g3			! DONT TOUCH %g3
		andn	%g3, PSR_ET, %g2
		wr	%g2, 0x0, %psr
		WRITE_PAUSE
		
		/* Get context table pointer, then convert to
		 * a physical address, which is 36 bits.
		 */
		set	AC_M_CTPR, %g4
		lda	[%g4] ASI_M_MMUREGS, %g4
		sll	%g4, 0x4, %g4			! We use this below
							! DONT TOUCH %g4

		/* Set the AC bit in the Viking's MMU control reg. */
		lda	[%g0] ASI_M_MMUREGS, %g5	! DONT TOUCH %g5
		set	0x8000, %g6			! We reset mmu creg with it
		or	%g5, %g6, %g6			! Turn on the AC bit
		sta	%g6, [%g0] ASI_M_MMUREGS	! Close your eyes...

		/* Grrr, why does it seem like every other load/store
		 * on the sun4m is in some ASI space...
		 * Fine with me, let's get the pointer to the level 1
		 * page table directory and fetch it's entry.
		 */
		lda	[%g4] ASI_M_BYPASS, %o1		! This is a level 1 ptr
		srl	%o1, 0x4, %o1			! Clear low 4 bits
		sll	%o1, 0x8, %o1			! Make physical
		
		/* Ok, pull in the PTD. */
		lda	[%o1] ASI_M_BYPASS, %o2		! This is the 0x0 16MB pte

		/* Calculate to KERNBASE entry.  XXX */
		add	%o1, 0x3c0, %o3		

		/* Poke the entry into the calculated address. */
		sta	%o2, [%o3] ASI_M_BYPASS

		/* I don't get it Sun, if you engineered all these
		 * PROM's (thank you for the debugging features btw)
		 * why did you not have it load kernel images up in high
		 * address space, since this is necessary for ABI
		 * compliance anyways?  Does this low-mapping provide
		 * enhanced interoperability?
		 *
		 * "The PROM is the computer."
		 */
		/* Ok, restore the MMU control register we saved in %g5 */
		sta	%g5, [%g0] ASI_M_MMUREGS	! POW... ouch

		/* Turn traps back on.  We saved it in %g3 earlier. */
		wr	%g3, 0x0, %psr			! tick tock, tick tock
		/* Now we burn precious CPU cycles due to bad engineering. */
		WRITE_PAUSE
		/* Wow, all that just to move a 32-bit value from one
		 * place to another...  Jump to high memory.
		 */
		b	go_to_highmem
		nop

		/* This works on viking's not in Mbus mode and all
		 * other MBUS modules.  It is virtually the same as
		 * the above madness sans turning traps off and flipping
		 * the AC bit.
		 */
srmmu_nviking:
		set	AC_M_CTPR, %g1
		lda	[%g1] ASI_M_MMUREGS, %g1	! get ctx table ptr
		sll	%g1, 0x4, %g1			! make physical addr
		lda	[%g1] ASI_M_BYPASS, %g1		! ptr to level 1 pg_table
		srl	%g1, 0x4, %g1
		sll	%g1, 0x8, %g1			! make phys addr for l1 tbl

		lda	[%g1] ASI_M_BYPASS, %g2		! get level1 entry for 0x0
		add	%g1, 0x3c0, %g3			! XXX
		sta	%g2, [%g3] ASI_M_BYPASS		! place at KERNBASE entry
		b	go_to_highmem
		nop					! wheee....

		/* This remaps the kernel on Sun4/4xx machines
		 * that have the Sun Mutant Three Level MMU.
		 * It's like a platypus, Sun didn't have the
		 * SRMMU in conception so they kludged a three
		 * level logic in the regular Sun4 MMU probably.
		 *
		 * Basically, you take each entry in the top level
		 * directory that maps the low 3MB starting at
		 * address zero and put the mapping in the KERNBASE
		 * slots.  These top level pgd's are called regmaps.
		 */
sun4_mutant_remap:
		or	%g0, %g0, %g3		! source base
		sethi	%hi(KERNBASE), %g4	! destination base
		or	%g4, %lo(KERNBASE), %g4
		sethi	%hi(0x300000), %g5
		or	%g5, %lo(0x300000), %g5	! upper bound 3MB
		or	%g0, 0x1, %l6
		sll	%l6, 24, %l6
		add	%g3, 0x2, %g3
		add	%g4, 0x2, %g4

		/* Main remapping loop on Sun4-Mutant-MMU.
		 * "I am not an animal..." -Famous Mutant Person
		 */
sun4_mutant_loop:
		lduha	[%g3] ASI_REGMAP, %g2	! Get lower entry
		stha	%g2, [%g4] ASI_REGMAP	! Store in high entry
		add	%g4, %l6, %g4		! Move up high memory ptr
		subcc	%g3, %g5, %g0		! Reached our limit?
		blu	sun4_mutant_loop	! Nope, loop again
		add	%g3, %l6, %g3		! delay, Move up low ptr
		b	go_to_highmem		! Jump to high memory.
		nop

/* The following works for normal (ie. non Sun4/400) Sun4 MMU's */
sun4c_remap:
		or	%g0, %g0, %g3		! source base
		sethi	%hi(KERNBASE), %g4	! destination base
		or	%g4, %lo(KERNBASE), %g4
		sethi	%hi(0x300000), %g5
		or	%g5, %lo(0x300000), %g5	! upper bound 3MB
		or	%g0, 0x1, %l6
		sll	%l6, 18, %l6		! sun4c mmu segmap size
sun4c_remap_loop:
		lda	[%g3] ASI_SEGMAP, %g6	! load phys_seg
		sta	%g6, [%g4] ASI_SEGMAP   ! store new virt mapping
		add	%g3, %l6, %g3		! Increment source ptr
		subcc	%g3, %g5, %g0		! Reached limit?
		bl	sun4c_remap_loop	! Nope, loop again
		add	%g4, %l6, %g4		! delay, Increment dest ptr

/* Now do a non-relative jump so that PC is in high-memory */
go_to_highmem:
		set	execute_in_high_mem, %g1
		jmp	%g1
		nop

/* Acquire boot time privileged register values, this will help debugging.
 * I figure out and store nwindows and nwindowsm1 later on.
 */
execute_in_high_mem:
		or	%g0, %l0, %o0		! put back romvec
		or	%g0, %l1, %o1		! and debug_vec

		sethi	%hi( C_LABEL(prom_vector_p) ), %g1
		st	%o0, [%g1 + %lo( C_LABEL(prom_vector_p) )]

		sethi	%hi( C_LABEL(linux_dbvec) ), %g1
		st	%o1, [%g1 + %lo( C_LABEL(linux_dbvec) )]

		sethi	%hi( C_LABEL(boot_psr) ), %l1
		st	%l2, [%l1 + %lo( C_LABEL(boot_psr) )]

		sethi	%hi( C_LABEL(boot_wim) ), %l1
		st	%l3, [%l1 + %lo( C_LABEL(boot_wim) )]

		sethi	%hi( C_LABEL(boot_tbr) ), %l1
		st	%l4, [%l1 + %lo( C_LABEL(boot_tbr) )]
		sethi	%hi( C_LABEL(boot_smp_ptr) ), %l1
		st	%l5, [%l1 + %lo( C_LABEL(boot_smp_ptr) )]

		ld	[%o0 + 0x4], %o3
		and	%o3, 0x3, %o5			! store the version
		sethi	%hi(C_LABEL(prom_iface_vers) ), %g1
		st	%o5, [%g1 + %lo( C_LABEL(prom_iface_vers) )]

		subcc	%o3, 0x2, %g0			! a v2 prom?
		be	found_version
		nop

		/* paul@sfe.com.au */
		subcc	%o3, 0x3, %g0			! a v3 prom?
		be	found_version
		nop

/* Old sun4's pass our load address into %o0 instead of the prom
 * pointer. On sun4's you have to hard code the romvec pointer into
 * your code. Sun probably still does that because they don't even
 * trust their own "OpenBoot" specifications.
 */

		sethi	%hi(LOAD_ADDR), %g6
		subcc	%o0, %g6, %g0		! an old sun4?
		be	no_sun4_here
		nop

found_version:

/* Get the machine type via the mysterious romvec node operations.
 * Here we can find out whether we are on a sun4, sun4c, sun4m, 
 * sun4d, or a sun4e. The "nodes" are set up as a bunch of n-ary trees 
 * which you can traverse to get information about devices and such.
 * The information acquisition happens via the node-ops which are
 * defined in the openprom.h header file. Of particular interest
 * is the 'nextnode(int node)' function as it does the smart thing when
 * presented with a value of '0', it gives you the root node in the
 * tree. These node integers probably offset into some internal prom
 * pointer table the openboot has. It's completely undocumented, so
 * I'm not about to go sifting through the prom address space, but may
 * do so if I get suspicious enough. :-)
 */

		or	%g0, %g7, %l1
		add	%l1, 0x1c, %l1		
		ld	[%l1], %l0
		ld	[%l0], %l0
		call 	%l0
		or	%g0, %g0, %o0		! next_node(0) = first_node
		or	%o0, %g0, %g6

		sethi	%hi( C_LABEL(cputypvar) ), %o1	! First node has cpu-arch
		or	%o1, %lo( C_LABEL(cputypvar) ), %o1
		sethi	%hi( C_LABEL(cputypval) ), %o2	! information, the string
		or	%o2, %lo( C_LABEL(cputypval) ), %o2
		ld	[%l1], %l0		! 'compatibility' tells
		ld	[%l0 + 0xc], %l0	! that we want 'sun4x' where
		call	%l0			! x is one of '', 'c', 'm',
		nop				! 'd' or 'e'. %o2 holds pointer
						! to a buf where above string
						! will get stored by the prom.

		subcc	%o0, %g0, %g0
		bpos	got_prop		! Got the property
		nop

		or	%g6, %g0, %o0
		sethi	%hi( C_LABEL(cputypvar_sun4m) ), %o1
		or	%o1, %lo( C_LABEL(cputypvar_sun4m) ), %o1
		sethi	%hi( C_LABEL(cputypval) ), %o2
		or	%o2, %lo( C_LABEL(cputypval) ), %o2
		ld	[%l1], %l0
		ld	[%l0 + 0xc], %l0
		call	%l0
		nop

got_prop:
		sethi	%hi( C_LABEL(cputypval) ), %o2
		or	%o2, %lo( C_LABEL(cputypval) ), %o2

		ldub	[%o2 + 0x4], %l1
		subcc	%l1, 'c', %g0		! We already know we are not
		be	1f			! on a plain sun4 because of
		nop				! the check for 0x4000 in %o0
		subcc	%l1, 'm', %g0		! at start
		be	1f
		nop

		subcc	%l1, 'd', %g0
		be	no_sun4d_here		! God bless the person who
		nop				! tried to run this on sun4d.
	
		b	no_sun4e_here		! Must be a sun4e.
		nop

1:						! OK, this is either a sun4c
		or 	%g0, %g7, %g6		! or a sun4m with OpenBoot.
		sethi	%hi(prom_magic), %g5   	! magic mushroom
		st	%g6, [%g5 + %lo(prom_magic)]
		add	%g7, 0x68, %g6
		sethi	%hi(prom_printf), %g5
		st	%g6, [%g5 + %lo(prom_printf)]

/* That was easy, now lets try to print some message on the screen.
 * We don't have to worry about bad address translations when the prom
 * addresses our pointers because our pointers are at 0x0-kern_size
 * as the prom expects.
 */

/* paul@sfe.com.au */
/* V3 doesn't have printf.. And I don't really feel like doing the formatting
 * myself.. So we miss out on some messages (for now).
 */
		ld	[%g7 + 0x4], %o3
		subcc	%o3, 0x3, %g0
		be	v3_bootmsg
		nop

		sethi	%hi(boot_msg), %o0	
		or	%o0, %lo(boot_msg), %o0
		sethi	%hi(prom_printf), %o1
		ld	[%o1 + %lo(prom_printf)], %o1
		ld	[%o1], %o1
		call	%o1  			! print boot message #1
		nop

		sethi	%hi(pstring1), %o0
		or	%o0, %lo(pstring1), %o0
		sethi	%hi(prom_printf), %o2
		ld	[%o2 + %lo(prom_printf)], %o2
		ld	[%o2], %o2
		sethi	%hi(prom_magic), %o1
		ld	[%o1 + %lo(prom_magic)], %o1
		ld	[%o1], %o1
		call	%o2
		nop

		sethi	%hi(pstring2), %o0
		or	%o0, %lo(pstring2), %o0
		sethi	%hi(prom_printf), %o2
		ld	[%o2 + %lo(prom_printf)], %o2
		ld	[%o2], %o2
		sethi	%hi( C_LABEL(prom_iface_vers) ), %o1
		ld	[%o1 + %lo( C_LABEL(prom_iface_vers) )], %o1
		call 	%o2
		nop

		b	rest_of_boot
		nop

v3_bootmsg:
		ld	[%g7 + 0x94], %o0
		ld	[%o0], %o0
		sethi	%hi(boot_msg), %o1
		or	%o1, %lo(boot_msg), %o1
		mov	BOOT_MSG_LEN, %o2
		ld	[%g7 + 0xb8], %o4
		call	%o4
		nop
 
		b	rest_of_boot
		nop


no_sun4_here:
		sethi	%hi(SUN4_PROM_VECTOR+SUN4_PRINTF), %o1
		ld	[%o1 + %lo(SUN4_PROM_VECTOR+SUN4_PRINTF)], %o1
		set	sun4_notsup, %o0
		call	%o1
		nop
1:
		ba	1b			! Cannot exit into KMON
		nop

rest_of_boot:
		or	%g0, PAGE_SHIFT, %g5

		sethi	%hi( C_LABEL(cputypval) ), %l1
		or	%l1, %lo( C_LABEL(cputypval) ), %l1
		ldub	[%l1 + 0x4], %l1
		subcc	%l1, 'm', %g0           ! Test for sun4d, sun4e ?
		be	sun4m_init
		nop

		sethi	%hi(AC_CONTEXT), %g1	! kernel context, safe now
						! the only valid context
						! until we call paging_init()
		stba	%g0, [%g1] ASI_CONTROL


/* I make the kernel image sit in memory relative to 0x0 with the text 
 * starting at 0x4000. Now it looks like the way memory is set in Linux
 * on an ix86.
 */

		b	sun4c_continue_boot
		nop

sun4m_init:
/* P3: I just do not know what to do here. But I do know that ASI_CONTROL
 * will not serve on sun4m. Also I do not want to smash the current MMU
 * setup until we call paging_init().
 */
		nop

sun4c_continue_boot:



/* Aieee, now set PC and nPC, enable traps, give ourselves a stack and it's
 * show-time!
 */

/* I think this song and dance is only necessary on Sparc V8's and above. */

		sethi	%hi(1f), %g1
		or	%g1, %lo(1f), %g1
		jmp	%g1
		nop

		.align 4
1:
		sethi	%hi( C_LABEL(cputyp) ), %o0
		st	%g4, [%o0 + %lo( C_LABEL(cputyp) )]

		sethi	%hi( C_LABEL(pgshift) ), %o0
		st	%g5, [%o0 + %lo( C_LABEL(pgshift) )]

		mov	1, %o0
		sll	%o0, %g5, %g5
		sethi	%hi( C_LABEL(nbpg) ), %o0
		st	%g5, [%o0 + %lo( C_LABEL(nbpg) )]

		sub	%g5, 1, %g5
		sethi	%hi( C_LABEL(pgofset) ), %o0
		st	%g5, [%o0 + %lo( C_LABEL(pgofset) )]

		rd	%psr, %g3
		andn	%g3, PSR_ET, %g3
		wr	%g3, 0x0, %psr		! Make sure traps are off
						! before we play around.
		WRITE_PAUSE			! No guarantees until 3 insns.


		wr	%g0, 0x0, %wim		! magical invalid window reg
		WRITE_PAUSE			! see above

		sethi	%hi(PSR_PS | PSR_S | PSR_PIL | PSR_EF), %g2
		or	%g2, %lo(PSR_PS | PSR_S | PSR_PIL | PSR_EF), %g2
		wr	%g2, 0x0, %psr
		WRITE_PAUSE

		wr	%g0, 0x2, %wim		! Make window 1 invalid.
		WRITE_PAUSE

		or	%g0, 0x1, %g1
		sethi	%hi( C_LABEL(current) + THREAD_WIM), %g2
		st	%g1, [%g2 + %lo( C_LABEL(current) + THREAD_WIM)]

/* I want a kernel stack NOW! */
/* Grrr, gotta be real careful about alignment here */

		set	( C_LABEL(init_user_stack) + PAGE_SIZE - 96 - 96 - 80), %g1
		andn	%g1, 0x7, %g1
		or	%g1, 0x0, %fp
		add	%fp, (96+80), %sp

/* Now our stack is set up similarly to the way it is on the i386. */

		rd	%psr, %l0
		wr	%l0, PSR_ET, %psr
		WRITE_PAUSE

/*
 * Maybe the prom zeroes out our BSS section, maybe it doesn't. I certainly 
 * don't know, do you?
 */

		set	C_LABEL(edata) , %o0
		set	C_LABEL(end) , %o1
		sub	%o1, %o0, %g2
		sethi	%hi( C_LABEL(kernel_bss_len) ), %g3
		st	%g2, [%g3 + %lo( C_LABEL(kernel_bss_len) )]
		sethi	%hi( C_LABEL(trapbase) ), %g3
		or	%g3, %lo( C_LABEL(trapbase) ), %g3
		sethi	%hi( C_LABEL(etext) ), %g4
		or	%g4, %lo( C_LABEL(etext) ), %g4			
		sub	%g4, %g3, %g2
		sethi	%hi( C_LABEL(kernel_text_len) ), %g3
		st	%g2, [%g3 + %lo( C_LABEL(kernel_text_len) )]
		sethi	%hi( C_LABEL(etext) ), %g4
		or	%g4, %lo( C_LABEL(etext) ), %g4
		sethi	%hi( C_LABEL(edata) ), %g3
		or	%g3, %lo( C_LABEL(edata) ), %g3
		sub	%g3, %g4, %g2
		sethi	%hi( C_LABEL(kernel_data_len) ), %g3
		st	%g2, [%g3 + %lo( C_LABEL(kernel_data_len) )]
		or	%g0, %g0, %g1

/* Friggin' bzero() kludge. */

		sethi	%hi(524288), %g1
		or	%g1, %lo(524288), %g1
		add	%o1, %g1, %o1
		or	%g0, %g0, %g1
1:	
		st	%g0, [%o0]
		add	%o0, 0x4, %o0
		subcc	%o0, %o1, %g0
		bl	1b
		nop

/* Compute NWINDOWS and stash it away. Now uses %wim trick explained
 * in the V8 manual. Ok, this method seems to work, Sparc is cool...
 */

		sethi	%hi(0xffffffff), %g1
		rd	%wim, %g2			! save current value
		or	%g1, %lo(0xffffffff), %g1
		wr	%g1, 0x0, %wim
		rd	%wim, %g1			! get remaining mask
		wr	%g2, 0x0, %wim			! restore old value
		WRITE_PAUSE

		or	%g0, 0x0, %g3

1:
		srl	%g1, 0x1, %g1			! shift until highest
		subcc	%g1, 0x0, %g0			! bit set
		bne	1b
		add	%g3, 0x1, %g3

		cmp	%g3, 0x7
		bne,a	2f
		sethi	%hi( C_LABEL(nwindows) ), %g4

		/* Nop out one save and one restore in the save state code */
		sethi	%hi(nop7), %g5
		or	%g5, %lo(nop7), %g5
		sethi	%hi(NOP_INSN), %g6
		or	%g6, %lo(NOP_INSN), %g6
		/* patch 1 */
		st	%g6, [%g5]
		st	%g6, [%g5 + 0x4]
		sethi	%hi(rnop7), %g5
		or	%g5, %lo(rnop7), %g5
		/* patch 2 */
		st	%g6, [%g5]
		st	%g6, [%g5 + 0x4]

		sethi	%hi( C_LABEL(nwindows) ), %g4
2:		st	%g3, [%g4 + %lo( C_LABEL(nwindows) )]	! store final value
		sub	%g3, 0x1, %g3
		sethi	%hi( C_LABEL(nwindowsm1) ), %g4
		st	%g3, [%g4 + %lo( C_LABEL(nwindowsm1) )]


/* Here we go */

		set	C_LABEL(trapbase), %g3
		wr	%g3, 0x0, %tbr
		WRITE_PAUSE


/* First we call init_prom() to set up romvec, then off to start_kernel() */
/* XXX put this in arch_init() */

		sethi	%hi( C_LABEL(prom_vector_p) ), %g5
		call	C_LABEL(init_prom)
		ld	[%g5 + %lo( C_LABEL(prom_vector_p) )], %o0

		call 	C_LABEL(start_kernel)
		nop
	
/* We should not get here. */

		call	halt_me
		nop

/* There, happy now Adrian? */

no_sun4d_here:
		ld	[%g7 + 0x68], %o1
		set	sun4d_notsup, %o0
		call	%o1
		nop
		b	halt_me
		nop

no_sun4e_here:
		ld	[%g7 + 0x68], %o1
		set	sun4e_notsup, %o0
		call	%o1
		nop
		b	halt_me
		nop

halt_me:
		ld	[%g7 + 0x74], %o0
		call	%o0			! Get us out of here...
		nop				! Apparently Solaris is better.

	.data
	.align 4

/*
 * Fill up the prom vector, note in particular the kind first element,
 * no joke. I don't need all of them in here as the entire prom vector
 * gets initialized in c-code so all routines can use it.
 */

			.globl C_LABEL(prom_vector_p)
			.globl prom_printf
C_LABEL(prom_vector_p):	.skip 4
prom_magic:  		.skip 4			! magic mushroom, beware...
prom_printf:		.skip 4			! minimal printf()

	.align 4

/* We calculate the following at boot time, window fills/spills and trap entry
 * code uses these to keep track of the register windows.
 */

	.globl C_LABEL(nwindows)
	.globl C_LABEL(nwindowsm1)
C_LABEL(nwindows):	.skip 4
C_LABEL(nwindowsm1):	.skip 4

	.align 4
/* Boot time privileged register values, plus magic %o2 value and
 * debug vector.
 */

	.globl C_LABEL(boot_wim)
	.globl C_LABEL(boot_psr)
	.globl C_LABEL(boot_tbr)
	.globl C_LABEL(boot_smp_ptr)
	.globl C_LABEL(linux_dbvec)
C_LABEL(boot_wim):		.skip 4
C_LABEL(boot_psr):		.skip 4
C_LABEL(boot_tbr):		.skip 4
C_LABEL(boot_smp_ptr):		.skip 4
C_LABEL(linux_dbvec):		.skip 4

	.align 4
/* Miscellaneous pieces of information saved at kernel startup. */
	.globl C_LABEL(kernel_text_len)
	.globl C_LABEL(kernel_data_len)
	.globl C_LABEL(kernel_bss_len)
C_LABEL(kernel_text_len):	.word 0
C_LABEL(kernel_data_len):	.word 0
C_LABEL(kernel_bss_len):	.word 0

/* These are for page alignment/offset information as they change from
 * machine to machine.
 */

        .globl  C_LABEL(pgshift)
	.globl 	C_LABEL(nbpg)
	.globl	C_LABEL(pgofset)

	.align 4
C_LABEL(pgshift):
        .word   1
C_LABEL(nbpg):
        .word   1
C_LABEL(pgofset):
        .word   1

/* Just to get the kernel through the compiler for now */
	.globl C_LABEL(floppy_track_buffer)
C_LABEL(floppy_track_buffer):
	.fill 512*2*36,1,0

		.align 4
diagstr:	
		.asciz	"DIAG\n"
		.align 4
