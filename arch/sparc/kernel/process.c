/*
 *  linux/arch/sparc/kernel/process.c
 *
 *  Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/*
 * This file handles the architecture-dependent parts of process handling..
 */

#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/stddef.h>
#include <linux/unistd.h>
#include <linux/ptrace.h>
#include <linux/malloc.h>
#include <linux/ldt.h>
#include <linux/user.h>
#include <linux/a.out.h>

#include <asm/oplib.h>
#include <asm/segment.h>
#include <asm/system.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/processor.h>
#include <asm/psr.h>

/*
 * The idle loop on a sparc... ;)
 */
asmlinkage int sys_idle(void)
{
	if (current->pid != 0)
		return -EPERM;

	/* endless idle loop with no priority at all */
	current->counter = -100;
	for (;;) {
		schedule();
	}
}

void hard_reset_now(void)
{
	prom_reboot("boot vmlinux");
}

void show_regs(struct pt_regs * regs)
{
        printk("PSR: %08lx PC: %08lx NPC: %08lx Y: %08lx\n", regs->psr,
	       regs->pc, regs->npc, regs->y);
	printk("%%g0: %08lx %%g1: %08lx %%g2: %08lx %%g3: %08lx\n",
	       regs->u_regs[0], regs->u_regs[1], regs->u_regs[2],
	       regs->u_regs[3]);
	printk("%%g4: %08lx %%g5: %08lx %%g6: %08lx %%g7: %08lx\n",
	       regs->u_regs[4], regs->u_regs[5], regs->u_regs[6],
	       regs->u_regs[7]);
	printk("%%o0: %08lx %%o1: %08lx %%o2: %08lx %%o3: %08lx\n",
	       regs->u_regs[8], regs->u_regs[9], regs->u_regs[10],
	       regs->u_regs[11]);
	printk("%%o4: %08lx %%o5: %08lx %%sp: %08lx %%ret_pc: %08lx\n",
	       regs->u_regs[12], regs->u_regs[13], regs->u_regs[14],
	       regs->u_regs[15]);
}

/*
 * Free current thread data structures etc..
 */
void exit_thread(void)
{
	mmu_exit_hook(current);
}

/*
 * Free old dead task when we know it can never be on the cpu again.
 */
void release_thread(struct task_struct *dead_task)
{
	mmu_release_hook(dead_task);
}

void flush_thread(void)
{
	/* Initialize thread state for this new task. */
	current->tss.w_saved = 0;
	current->tss.uwinmask = 0;
	current->tss.sig_address = 0;
	current->tss.sig_desc = 0;
	current->tss.tss_flags = 0;
	return;
}

/*
 * Copy a Sparc thread.
 *
 */
extern void ret_sys_call(void);

void copy_thread(int nr, unsigned long clone_flags, unsigned long sp,
		 struct task_struct *p, struct pt_regs *regs)
{
	struct pt_regs *childregs;
	struct sparc_stackf *old_stack;
	struct sparc_stackf *new_stack;
	struct switch_stack *old_swstack;
	struct switch_stack *new_swstack;
	unsigned long stack_offset;

	/* The user windows have been flushed to the stack
	 * by the fork system call low level entry point, so
	 * only a flush is necessary at this point.
	 */
	mmu_task_cacheflush(current); /* OR ELSE! */
	mmu_fork_hook(p);
	p->tss.context = -1;  /* This process has no context yet. */

	/* Calculate offset to stack_frame & pt_regs */
	stack_offset = (PAGE_SIZE - TRACEREG_SZ);
	childregs = ((struct pt_regs *) (p->kernel_stack_page + stack_offset));
	*childregs = *regs;

	/* Allocate new processes kernel stack right under pt_regs.
	 * Hopefully this should align things the right way.
	 */
	new_stack = (((struct sparc_stackf *) childregs) - 1);
	old_stack = (((struct sparc_stackf *) regs) - 1);
	*new_stack = *old_stack;
	new_swstack = (((struct switch_stack *) new_stack) - 1);
	old_swstack = (((struct switch_stack *) old_stack) - 1);
	*new_swstack = *old_swstack;
	p->tss.ksp = (unsigned long) new_swstack;

	/* These pc values are only used when we switch to the child for
	 * the first time, it jumps the child to ret_sys_call in entry.S
	 * so that the child returns from the sys_call just like parent.
	 */
	new_swstack->pc = (((unsigned long) ret_sys_call) - 0x8);

	/* As a special case, if this is a kernel fork we need
	 * to give the child a new fresh stack for when it returns
	 * from the syscall. (ie. the "user" stack)  This happens
	 * only once and we count on the page acquisition happening
	 * successfully.
	 */
	if(regs->psr & PSR_PS) {
		 unsigned long n_stack = __get_free_page(GFP_KERNEL);
		 childregs->u_regs[UREG_FP] = n_stack + (sp & (~PAGE_MASK));
		 /* Copy it over */
		 memcpy((char *) childregs->u_regs[UREG_FP], (char *) sp,
			(PAGE_SIZE - (sp & (~PAGE_MASK))));
	}

	/* Set the return values for both the parent and the child. */
	regs->u_regs[UREG_I0] = p->pid;
	childregs->u_regs[UREG_I0] = 0;

	return;
}

/*
 * fill in the user structure for a core dump..
 */
void dump_thread(struct pt_regs * regs, struct user * dump)
{
}

/*
 * sparc_execve() executes a new program after the asm stub has set
 * things up for us.  This should basically do what I want it to.
 */
asmlinkage int sparc_execve(struct pt_regs *regs)
{
	int error;
	char *filename;

	flush_user_windows();
	mmu_flush_hook(current);

	error = getname((char *) regs->u_regs[UREG_I0], &filename);
	if(error)
		return error;
	error = do_execve(filename, (char **) regs->u_regs[UREG_I1],
			  (char **) regs->u_regs[UREG_I2], regs);
	putname(filename);

	return error;
}

void start_thread(struct pt_regs * regs, unsigned long pc, unsigned long sp)
{
	unsigned long saved_psr = (regs->psr & (PSR_CWP)) | PSR_S;

	/* Zero out the regs */
	memset(regs, 0x0, sizeof(struct pt_regs));

	/* Set both program counters but recall that the return from
	 * system call will advance the pc one instruction, account
	 * for this here.
	 */
	regs->pc = ((pc & (~3)) - 4); /* whee borken a.out header fields... */
	regs->npc = regs->pc + 4;
	regs->psr = saved_psr;

	/* Wheee.  Some binaries want the nPC value in %g2 and
	 * %g7.  Also, they want a pointer to the arg and environment
	 * data in %g1 in a certain format.
	 */
	regs->u_regs[UREG_G1] = sp; /* Base of arg/env stack area */

	/* XXX More mysterious netbsd garbage... XXX */
	regs->u_regs[UREG_G2] = regs->u_regs[UREG_G7] = regs->npc;

	/* Allocate one reg window because the first jump into
	 * user mode will restore one register window by definition
	 * of the 'rett' instruction.  Also, SunOS crt.o code
	 * depends upon the arg/envp area being _exactly_ one
	 * register window above %sp when the process begins
	 * execution.
	 */
	sp -= REGWIN_SZ;
	regs->u_regs[UREG_FP] = sp;

	/* XXX Someday we will need to deal with the FPU state XXX */

	return;
}
