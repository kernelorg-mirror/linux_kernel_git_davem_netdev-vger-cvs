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

#include <asm/segment.h>
#include <asm/system.h>
#include <asm/processor.h>

struct magic_sparc_state sparc_mss;

/*
 * The idle loop on a sparc... ;)
 */
asmlinkage int sys_idle(void)
{

	if (current->pid != 0)
		return -EPERM;

	printk("in sys_idle...\n");
	/* Map out the low memory: it's no longer needed */
	/* Sparc version RSN */

	/* endless idle loop with no priority at all */
	current->counter = -100;
	for (;;) {
	  printk("calling schedule() aieee!\n");
	  schedule();
	  printk("schedule() returned, halting...\n");
	  halt();
	}
}

void hard_reset_now(void)
{
	halt();
}

void show_regs(struct pt_regs * regs)
{
        printk("\nFP: %08lx PC: %08lx NPC: %08lx\n", regs->u_regs[14],
	       regs->pc, regs->npc);
}

/*
 * Free current thread data structures etc..
 */
void exit_thread(void)
{
  halt();
}

void flush_thread(void)
{
  halt();
}

/* This function dumps the tss struct onto the screen for
 * debugging purposes.
 */

void dump_sparc_tss(struct task_struct *p)
{
  printk("TASK TSS DUMP:  pid = %d\n", (int) p->pid);
  printk("uwindows=0x%x wim=0x%x w_saved=0x%x\n",
	 (unsigned int) p->tss.uwindows,
	 (unsigned int) p->tss.wim,
	 (unsigned int) p->tss.w_saved);
  printk("ksp=0x%x usp=0x%x psr=0x%x\n",
	 (unsigned int) p->tss.ksp,
	 (unsigned int) p->tss.usp,
	 (unsigned int) p->tss.psr);
  printk("pc=0x%x npc=0x%x yreg=0x%x\n",
	 (unsigned int) p->tss.pc,
	 (unsigned int) p->tss.npc,
	 (unsigned int) p->tss.yreg);
  printk("REGISTER WINDOW:\n");
  printk("GLOBALS: 0x%x 0x%x 0x%x 0x%x\n", (unsigned int) p->tss.reg_window[0],
	 (unsigned int) p->tss.reg_window[1],
	 (unsigned int) p->tss.reg_window[2],
	 (unsigned int) p->tss.reg_window[3]);
  printk("         0x%x 0x%x 0x%x 0x%x\n", (unsigned int) p->tss.reg_window[4],
	 (unsigned int) p->tss.reg_window[5],
	 (unsigned int) p->tss.reg_window[6],
	 (unsigned int) p->tss.reg_window[7]);
  printk("    INS: 0x%x 0x%x 0x%x 0x%x\n", (unsigned int) p->tss.reg_window[8],
	 (unsigned int) p->tss.reg_window[9],
	 (unsigned int) p->tss.reg_window[10],
	 (unsigned int) p->tss.reg_window[11]);
  printk("         0x%x 0x%x 0x%x 0x%x\n", (unsigned int) p->tss.reg_window[12],
	 (unsigned int) p->tss.reg_window[13],
	 (unsigned int) p->tss.reg_window[14],
	 (unsigned int) p->tss.reg_window[15]);
  printk("pgd_ptr=0x%x\n", (unsigned int) p->tss.pgd_ptr);
  return;
}

void dump_sparc_regs(struct pt_regs *regs)
{
  printk("PT_REG DUMP: psr=0x%x pc=0x%x npc=0x%x y=0x%x\n",
	 (unsigned int) regs->psr, (unsigned int) regs->pc,
	 (unsigned int) regs->npc, (unsigned int) regs->y);
  printk("GLOBALS: 0x%x 0x%x 0x%x 0x%x\n",
	 (unsigned int) regs->u_regs[0], (unsigned int) regs->u_regs[1],
	 (unsigned int) regs->u_regs[2], (unsigned int) regs->u_regs[3]);
  printk("         0x%x 0x%x 0x%x 0x%x\n",
	 (unsigned int) regs->u_regs[4], (unsigned int) regs->u_regs[5],
	 (unsigned int) regs->u_regs[6], (unsigned int) regs->u_regs[7]);
  printk("    INS: 0x%x 0x%x 0x%x 0x%x\n",
	 (unsigned int) regs->u_regs[8], (unsigned int) regs->u_regs[9],
	 (unsigned int) regs->u_regs[10], (unsigned int) regs->u_regs[11]);
  printk("         0x%x 0x%x 0x%x 0x%x\n",
	 (unsigned int) regs->u_regs[12], (unsigned int) regs->u_regs[13],
	 (unsigned int) regs->u_regs[14], (unsigned int) regs->u_regs[15]);
  return;
}

extern void sparc_save_state(struct task_struct *this);
extern void ret_sys_call(void);

/*
 * Copy a Sparc thread.  The context of a process on the Sparc is
 * composed of the following:
 *  1) status registers  %psr (for condition codes + CWP) and %wim
 *  2) current register window (in's and global registers)
 *  3) the current live stack frame, it contains the register
 *     windows the child may 'restore' into, this is important
 *  4) kernel stack pointer, user stack pointer (which is %i6)
 *  5) The pc and npc the child returns to during a switch
 */

void copy_thread(int nr, unsigned long clone_flags, unsigned long sp,
		 struct task_struct * p, struct pt_regs * regs)
{
	struct pt_regs *childregs;
	unsigned char *old_stack;
	unsigned char *new_stack;
	int i;

	/* Grrr, Sparc stack alignment restrictions make things difficult. */
	childregs = ((struct pt_regs *) 
		     ((p->kernel_stack_page + PAGE_SIZE - 80)&(~7)));

	*childregs = *regs;

	p->tss.usp = sp;    /* both processes have the same user stack */
	/* See entry.S */

	/* Allocate new processes kernel stack right under pt_regs.
	 * Hopefully this should align things the right way.
	 */
	p->tss.ksp = (unsigned long) ((p->kernel_stack_page + PAGE_SIZE - 80 - 96)&(~7));
	new_stack = (unsigned char *) (p->tss.ksp);
	old_stack = (unsigned char *) (((unsigned long) regs) - 96);

	/* Copy c-stack. */
	for(i=0; i<96; i++) *new_stack++ = *old_stack++;

	/* These pc values are only used when we switch to the child for
	 * the first time, it jumps the child to ret_sys_call in entry.S
	 * so that the child returns from the sys_call just like parent.
	 */
	p->tss.pc = (((unsigned long) ret_sys_call) - 8);
	p->tss.npc = p->tss.pc+4;

	/* Set the return values for both the parent and the child */
	regs->u_regs[8] = p->pid;
	childregs->u_regs[8] = 0;

#if 0  /* debugging code */
	printk("CURRENT\n");
	dump_sparc_tss(current);
	dump_sparc_regs(regs);
	printk("NEW PROCESS\n");
	dump_sparc_tss(p);
	dump_sparc_regs(childregs);
#endif /* debugging code */

	return;
}

/*
 * fill in the user structure for a core dump..
 */
void dump_thread(struct pt_regs * regs, struct user * dump)
{
  return; /* solaris does this enough */
}

/* #define DEBUG_SYS_FORK */

asmlinkage int sys_fork(struct pt_regs *regs)
{
#ifdef DEBUG_SYS_FORK
  printk("calling do_fork()\n");
#endif
  return do_fork(COPYVM | SIGCHLD, regs->u_regs[14], regs);
#ifdef DEBUG_SYS_FORK
  printk("returning from do_fork()\n");
#endif
}

/*
 * sys_execve() executes a new program.
 */
asmlinkage int sys_execve(struct pt_regs regs)
{
  printk("sys_execve()... halting\n");
  halt();
  return 0;
}

