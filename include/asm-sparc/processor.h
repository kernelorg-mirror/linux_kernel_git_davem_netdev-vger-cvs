/* include/asm-sparc/processor.h
 *
 * Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __ASM_SPARC_PROCESSOR_H
#define __ASM_SPARC_PROCESSOR_H

#include <linux/string.h>

#include <asm/psr.h>
#include <asm/ptrace.h>   /* For pt_regs declaration */
#include <asm/head.h>     /* For KERNBASE */

/*
 * Bus types
 */
#define EISA_bus 0
#define EISA_bus__is_a_macro /* for versions in ksyms.c */
#define MCA_bus 0
#define MCA_bus__is_a_macro /* for versions in ksyms.c */

/*
 * Write Protection works right in supervisor mode on the Sparc...
 * And then there came the Swift module, which isn't so swift...
 */
extern char wp_works_ok;

/* Whee, this is STACK_TOP and the lowest kernel address too... */
#define TASK_SIZE	(KERNBASE)

/*
 * Size of io_bitmap in longwords: 32 is ports 0-0x3ff.
 */
#define IO_BITMAP_SIZE	32

/* The first four entries here MUST be the first four. This allows me to
 * do %lo(offset) loads and stores in entry.S. See TRAP_WIN_CLEAN to see
 * why.
 */

struct thread_struct {
	unsigned long uwinmask;       /* Mask of which windows belong to this task */
	unsigned long w_saved;        /* how many windows saved in reg_window[] */
	unsigned long ksp;            /* kernel stack pointer */

	unsigned long fault_jmp;      /* For user window copies */

	/* For signal handling */
	unsigned long sig_address;    /* Where it happened */
	unsigned long sig_desc;       /* Precisely what happened */

	unsigned long tss_flags;      /* Sparc specific per-task flags.. */

	/* Find me a Sparc in production with > 8 windows and I'll change
	 * the following to something more appropriate.
	 */
#define NUM_SPARCWINS 8
	/* When user %sp is bogus, win goes here */
	struct reg_window reg_window[NUM_SPARCWINS];
	/* one %sp for each rw buf entry */
	unsigned long rwbuf_stkptrs[NUM_SPARCWINS];
	unsigned long pgd_ptr;
	int context;                  /* The context allocated to this thread */

	/* Floating point regs */
	unsigned long float_regs[64]; /* V8 and below have 32, V9 has 64 */
	unsigned long fsr;            /* FPU status register */
};

#define INIT_MMAP { &init_task, (PAGE_OFFSET), (0xff000000UL), \
		    __pgprot(0x0) , VM_READ | VM_WRITE | VM_EXEC }

#define INIT_TSS  { \
/* uwinmask, w_saved, ksp, fault_jmp, sig_address, sig_desc, tss_flags, */  \
   0,        0,       0,   0,         0,           0,        0, \
/* reg_window */  \
{ { { 0, }, { 0, } }, }, \
/* rwbuf_stkptrs */  \
{ 0, 0, 0, 0, 0, 0, 0, 0, }, \
/* pgd_ptr,             context */  \
(long) &swapper_pg_dir, -1, \
/* FPU regs */   { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, }, \
/* float status reg */ \
   0, \
}

/*
 * Return saved PC of a blocked thread.
 */
extern inline unsigned long thread_saved_pc(struct thread_struct *t)
{
	return ((struct pt_regs *) ((t->ksp&(~0xfff))+(0x1000-TRACEREG_SZ)))->pc;
}

/*
 * Do necessary setup to start up a newly executed thread.
 */
static inline void start_thread(struct pt_regs * regs, unsigned long pc,
				unsigned long sp)
{
	unsigned long saved_psr = (regs->psr & (PSR_S | PSR_CWP));

	/* Zero out the regs */
	memset(regs, 0x0, sizeof(struct pt_regs));

	/* XXX Someday we will need to deal with the FPU state XXX */

	/* Set both program counters but recall that the return from
	 * system call will advance the pc one instruction, account
	 * for this here.
	 */
	regs->pc = (pc & (~3)); /* whee borken a.out header fields... */
	regs->pc -= 4;
	regs->npc = regs->pc + 4;
	regs->psr = saved_psr;

	/* Wheee.  SunOS binaries want the nPC value in %g2 and
	 * %g7.  Also, they want a pointer to the arg and environment
	 * data in %g1 in a certain format.
	 */

	regs->u_regs[UREG_G1] = sp;
	regs->u_regs[UREG_G2] = regs->u_regs[UREG_G7] = regs->npc;

	/* Allocate one reg window because the first jump into
	 * user mode will restore one register window by definition
	 * of the 'rett' instruction.
	 */
	sp -= REGWIN_SZ;
#if 0 /* XXX SHould work now, says SImon XXX */
	regs->u_regs[UREG_FP] = (sp & (~7));  /* Aligned user stack */
#else
	regs->u_regs[UREG_FP] = sp;
#endif
}

#endif /* __ASM_SPARC_PROCESSOR_H */

