/*
 * arch/sparc/kernel/traps.c
 *
 * Copyright 1994 David S. Miller (davem@caip.rutgers.edu)
 */

/*
 * I hate traps on the sparc, grrr...
 */

#include <linux/sched.h>  /* for jiffies */
#include <linux/kernel.h>

#include <asm/ptrace.h>

void do_hw_interrupt(unsigned long type, unsigned long vector)
{
  if (vector == 14) {
    jiffies++;
    return;
  }

  /* Just print garbage for everything else for now. */

  printk("Unimplemented Sparc TRAP, vector = %lx type = %lx\n", vector, type);

  return;
}

extern int sys_fork(struct pt_regs *);
extern int sys_idle(void);

asmlinkage void do_sparc_syscall(struct pt_regs *regs)
{
  int i;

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

  /* Update current struct with state information in regs.
   * This is SLOW and INEFFICIENT, but works for now.
   */
  current->tss.pc = regs->pc;
  current->tss.npc = regs->npc;
  current->tss.psr = regs->psr;
  current->tss.usp = regs->u_regs[14];  /* %i6 = %fp */
  current->tss.yreg = regs->y;
  /* Everything else is on the per-process stack, just need the current
   * window saved at this point.
   */
  for(i = 0; i<16; i++) current->tss.reg_window[i] = regs->u_regs[i];

  if(regs->u_regs[8] == 2) {
    regs->u_regs[8] = sys_fork(regs);
    printk("Returning from fork: regs->u_regs[8] = 0x%x\n",
	   (unsigned int) regs->u_regs[8]);
    return;
  }
  if(regs->u_regs[8] == 112) {
    regs->u_regs[8] = sys_idle();
    return;
  }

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
