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
	extern sun4c_exit_hook(struct task_struct *);

	if(sparc_cpu_model == sun4c)
		sun4c_exit_hook(current);
}

void flush_thread(void)
{
}

extern void ret_sys_call(void);

/*
 * Copy a Sparc thread.
 *
 */

void copy_thread(int nr, unsigned long clone_flags, unsigned long sp,
		 struct task_struct *p, struct pt_regs *regs)
{
	extern void sun4c_fork_hook(struct task_struct *);

	struct pt_regs *childregs;
	struct sparc_stackf *old_stack;
	struct sparc_stackf *new_stack;
	struct switch_stack *old_swstack;
	struct switch_stack *new_swstack;
	unsigned long stack_offset;

	/* This process has no context yet. */
	p->tss.context = -1;

	/* Calculate offset to stack_frame & pt_regs */
	stack_offset = (PAGE_SIZE - TRACEREG_SZ);

	/* Grrr, Sparc stack alignment restrictions make things difficult. */
	childregs = ((struct pt_regs *) (p->kernel_stack_page + stack_offset));

	*childregs = *regs;

	/* See entry.S */

	/* Allocate new processes kernel stack right under pt_regs.
	 * Hopefully this should align things the right way.
	 */
	new_stack = (((struct sparc_stackf *) childregs) - 1);
	old_stack = (((struct sparc_stackf *) regs) - 1);

	/* Copy c-stack. */
	*new_stack = *old_stack;

	/* Finally, the switch stack.  Then set tss.ksp */
	new_swstack = (((struct switch_stack *) new_stack) - 1);
	old_swstack = (((struct switch_stack *) old_stack) - 1);
	*new_swstack = *old_swstack;

	p->tss.ksp = (unsigned long) new_swstack;
	/* These pc values are only used when we switch to the child for
	 * the first time, it jumps the child to ret_sys_call in entry.S
	 * so that the child returns from the sys_call just like parent.
	 */
	new_swstack->pc = (((unsigned long) ret_sys_call) - 0x8);

	/* Set the return values for both the parent and the child */
	regs->u_regs[UREG_I0] = p->pid;
	childregs->u_regs[UREG_I0] = 0;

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
	if(sparc_cpu_model == sun4c)
		sun4c_fork_hook(p);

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

	error = getname((char *) regs->u_regs[UREG_I0], &filename);
	if(error)
		return error;
	error = do_execve(filename, (char **) regs->u_regs[UREG_I1],
			  (char **) regs->u_regs[UREG_I2], regs);
	putname(filename);
	/* If successful then there are no live user windows
	 * in the set, thus update current.
	 */
	if(!error)
		current->tss.uwinmask = 0;

	return error;
}

