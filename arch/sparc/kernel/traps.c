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
#include <asm/kdebug.h>

void
do_hw_interrupt(unsigned long type, unsigned long psr, unsigned long pc)
{

  printk("Unimplemented Sparc TRAP, type = %02x psr = %08lx pc = %08lx\n",
	 type, psr, pc);
  halt();

  return;
}

extern int sys_fork(struct pt_regs *);
extern int sys_idle(void);

/* #define DEBUG_SPARC_SYSCALLS */

asmlinkage void
do_sparc_syscall(struct pt_regs *regs)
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

asmlinkage void
do_sunos_syscall(struct pt_regs *regs)
{
	printk("SunOS System Call at PC %08lx\n", regs->pc);
	return;
}

asmlinkage void
do_solaris_syscall(struct pt_regs *regs)
{
	printk("Solaris System Call at PC %08lx\n", regs->pc);
	return;
}

asmlinkage void
do_netbsd_syscall(struct pt_regs *regs)
{
	printk("NetBSD System Call at PC %08lx\n", regs->pc);
	return;
}

void
do_illegal_instruction(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Illegal instruction at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	SP_ENTER_DEBUGGER;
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

void
do_fpd_trap(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Floating Point Disabled trap at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
do_fpe_trap(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Floating Point Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_tag_overflow(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Tag overflow trap at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_watchpoint(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Watchpoint detected at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_reg_access(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Register Access Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_iacc_error(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Instruction Access Error at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_cp_disabled(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Co-Processor disabled trap at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_bad_flush(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Unimplemented FLUSH Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_cp_exception(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Co-Processor Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_dacc_error(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Data Access Error at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_hw_divzero(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Divide By Zero Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_dstore_error(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Data Store Error at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_dacc_mmu_miss(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Data Access MMU-Miss Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
handle_iacc_mmu_miss(struct pt_regs *regs, unsigned long pc, unsigned long npc,
		       unsigned long psr)
{
	printk("Instruction Access MMU-Miss Exception at PC %08lx NPC %08lx PSR %08lx\n",
	       pc, npc, psr);
	halt();
	return;
}

void
trap_init(void)
{
  return;
}

void
die_if_kernel(char * str, struct pt_regs * regs, long err)
{
  return;
}
