/* include/asm-sparc/processor.h
 *
 * Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __ASM_SPARC_PROCESSOR_H
#define __ASM_SPARC_PROCESSOR_H

#include <linux/sched.h>  /* For intr_count */

#include <asm/ptrace.h>   /* For pt_regs declaration */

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

/*
 * User space process size: 3GB. This is hardcoded into a few places,
 * so don't change it unless you know what you are doing.
 *
 * With the way identity mapping works on the sun4c, this is the best
 * value to use.
 *
 * This has to be looked into for a unified sun4c/sun4m task size.
 */
#define TASK_SIZE	(0xC000000UL)

/*
 * Size of io_bitmap in longwords: 32 is ports 0-0x3ff.
 */
#define IO_BITMAP_SIZE	32

/* The first four entries here MUST be the first four. This allows me to
 * do %lo(offset) loads and stores in entry.S. See TRAP_WIN_CLEAN to see
 * why.
 */

struct thread_struct {
	unsigned long uwindows;       /* how many user windows are in the set */
	unsigned long wim;            /* user's window invalid mask */
	unsigned long w_saved;        /* how many windows saved in reg_window[] */
	unsigned long ksp;            /* kernel stack pointer */

	/* XXX Can get rid of usp since it is implicit on the Sparc XXX */
	unsigned long usp;            /* user's sp, throw reg windows here */

	unsigned long psr;            /* save for condition codes */
	unsigned long pc;             /* program counter */
	unsigned long npc;            /* next program counter */
	unsigned long yreg;
	unsigned long align;          /* to get 8-byte alignment  XXX  */

	/* Find me a Sparc in production with > 8 windows and I'll change
	 * the following to something more appropriate.
	 */
	struct reg_window reg_window[8];
	unsigned long pgd_ptr;
	int context;                  /* The context allocated to this thread */

	/* Place to hang pt_regs */
	struct pt_regs *user_ptreg;

	/* Floating point regs */
	unsigned long float_regs[64]; /* V8 and below have 32, V9 has 64 */
	unsigned long fsr;            /* FPU status register */
};

#define INIT_MMAP { &init_task, (PAGE_OFFSET), (0xff000000UL), \
		    __pgprot(0x0) , VM_READ | VM_WRITE | VM_EXEC }

#define INIT_TSS  { \
/* uwindows, wim, w_saved, ksp, usp, psr */  \
   0,        0,   0,       0,   0,   0, \
/* pc, npc, yreg, align */  \
   0,  0,   0,    0, \
/* reg_window */  \
{ { { 0, }, { 0, }, }, }, \
/* pgd_ptr, context, user_ptreg */  \
(long) &swapper_pg_dir, -1, 0,  \
/* float regs */ { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, \
                   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, }, \
/* float status reg */ 0, \
}

/*
 * Return saved PC of a blocked thread.
 */
extern inline unsigned long thread_saved_pc(struct thread_struct *t)
{
	return t->pc;
}

/*
 * Do necessary setup to start up a newly executed thread.
 */
static inline void start_thread(struct pt_regs * regs, unsigned long pc,
				unsigned long sp)
{
	/* Set both program counters. */
	regs->pc = pc;
	regs->npc = pc + 4;

	regs->psr &= (~PSR_PS); /* This will cause the trap to return
				 * to user mode.
				 */

	regs->u_regs[15] = sp;  /* User stack */
	regs->y = 0;
}

#endif /* __ASM_SPARC_PROCESSOR_H */

