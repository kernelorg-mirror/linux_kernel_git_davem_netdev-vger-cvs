/*
 * arch/sparc/kernel/traps.c
 *
 * Copyright 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/*
 * I hate traps on the sparc, grrr...
 */

#include <linux/sched.h>  /* for jiffies */
#include <linux/kernel.h>

#include <asm/ptrace.h>

void do_hw_interrupt(unsigned long type, unsigned long vector)
{

  /* Just print diagnostic for now. */

  printk("Unimplemented Sparc TRAP, vector = %lx type = %lx\n", vector, type);

  return;
}

extern int sys_fork(struct pt_regs *);
extern int sys_idle(void);

/* #define DEBUG_SPARC_SYSCALLS */

asmlinkage void do_sparc_syscall(struct pt_regs *regs)
{

#ifdef DEBUG_SPARC_SYSCALLS
  printk("System call: code %d\n", (int) regs->u_regs[8]);
  printk("Registers:  FP = %lx  PC = %lx NPC = %lx\n",
	 regs->u_regs[17], regs->pc, regs->npc);

  printk("GLOBALS: %lx %lx %lx %lx\n", regs->u_regs[0], regs->u_regs[1],
	 regs->u_regs[2], regs->u_regs[3]);
  printk("         %lx %lx %lx %lx\n", regs->u_regs[4], regs->u_regs[5],
	 regs->u_regs[6], regs->u_regs[7]);
  printk("    INS: %lx %lx %lx %lx\n", regs->u_regs[8], regs->u_regs[9],
	 regs->u_regs[10], regs->u_regs[11]);
  printk("         %lx %lx %lx %lx\n", regs->u_regs[12], regs->u_regs[13],
	 regs->u_regs[14], regs->u_regs[15]);
#endif

  if(regs->u_regs[8] == 2) {
    regs->u_regs[8] = sys_fork(regs);
#ifdef DEBUG_SPARC_SYSCALLS
    printk("Returning from fork: regs->u_regs[8] = 0x%x\n",
	   (unsigned int) regs->u_regs[8]);
#endif
    return;
  }
  if(regs->u_regs[8] == 112) {
    regs->u_regs[8] = sys_idle();
    return;
  }

  halt();
  return;
}

void
do_illegal_instruction(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Illegal instruction at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
do_priv_instruction(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Privileged instruction at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
do_memaccess_unaligned(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Unaligned memory access at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void trap_init(void)
{
  return;
}

void die_if_kernel(char * str, struct pt_regs * regs, long err)
{
  return;
}
