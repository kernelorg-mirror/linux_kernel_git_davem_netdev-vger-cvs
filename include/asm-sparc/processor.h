/* include/asm-sparc/processor.h
 *
 * Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef __ASM_SPARC_PROCESSOR_H
#define __ASM_SPARC_PROCESSOR_H

#include <linux/string.h>

#include <asm/psr.h>
#include <asm/ptrace.h>
#include <asm/head.h>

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

/* The Sparc processor specific thread struct. */
struct thread_struct {
	unsigned long uwinmask;
	unsigned long w_saved;
	unsigned long ksp;

	unsigned long testing_windows;

	/* For signal handling */
	unsigned long sig_address;
	unsigned long sig_desc;

	unsigned long tss_flags;

	/* Find me a Sparc in production with > 8 windows and
	 * I'll change the following to something more appropriate.
	 */
#define NUM_SPARCWINS 8
	struct reg_window reg_window[NUM_SPARCWINS];
	unsigned long rwbuf_stkptrs[NUM_SPARCWINS];
	unsigned long pgd_ptr;
	int context;

	/* Floating point regs */
	unsigned long float_regs[64];
	unsigned long fsr;
	int window_test_success;
};

#define INIT_MMAP { &init_task, (0xf0000000UL), (0xffffffffUL), \
		    __pgprot(0x0) , VM_READ | VM_WRITE | VM_EXEC }

#define INIT_TSS  { \
/* uwinmask, w_saved, ksp, testing_windows, sig_address, sig_desc, tss_flags, */  \
   0,        0,       0,   0,               0,           0,        0, \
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
/* float status reg, window_test_success */ \
   0, 0, \
}

/* Return saved PC of a blocked thread. */
extern inline unsigned long thread_saved_pc(struct thread_struct *t)
{
	return ((struct pt_regs *)
		((t->ksp&(~0xfff))+(0x1000-TRACEREG_SZ)))->pc;
}

/*
 * Do necessary setup to start up a newly executed thread.
 */
extern void start_thread(struct pt_regs * regs, unsigned long pc, unsigned long sp);

#endif /* __ASM_SPARC_PROCESSOR_H */

