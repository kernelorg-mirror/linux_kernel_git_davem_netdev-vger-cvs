/*  arch/sparc/kernel/irq.c:  Interrupt request handling routines. On the
 *                            Sparc the IRQ's are basically 'cast in stone'
 *                            and you are supposed to probe the prom's device
 *                            node trees to find out who's got which IRQ.
 *
 *  Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 *  Copyright (C) 1995 Miguel de Icaza (miguel@nuclecu.unam.mx)
 *  Copyright (C) 1995 Pete A. Zaitcev (zaitcev@jamica.lab.ipmce.su)
 */

/*
 * IRQ's are in fact implemented a bit like signal handlers for the kernel.
 * The same sigaction struct is used, and with similar semantics (ie there
 * is a SA_INTERRUPT flag etc). Naturally it's not a 1:1 relation, but there
 * are similarities.
 *
 * sa_handler(int irq_NR) is the default function called (0 if no).
 * sa_mask is horribly ugly (I won't even mention it)
 * sa_flags contains various info: SA_INTERRUPT etc
 * sa_restorer is the unused
 */

#include <linux/config.h>
#include <linux/ptrace.h>
#include <linux/errno.h>
#include <linux/linkage.h>
#include <linux/kernel_stat.h>
#include <linux/signal.h>
#include <linux/sched.h>
#include <linux/interrupt.h>

#include <asm/ptrace.h>
#include <asm/processor.h>
#include <asm/system.h>
#include <asm/psr.h>
#include <asm/vaddrs.h>
#include <asm/timer.h>
#include <asm/openprom.h>
#include <asm/oplib.h>
#include <asm/irq.h>

/* Pointer to the interrupt enable byte */
/* XXX Ugh, this is so sun4c specific it's driving me nuts. XXX */
unsigned char *interrupt_enable = 0;
struct sun4m_intregs *sun4m_interrupts;

/* XXX Needs to handle Sun4m semantics XXX */
void
disable_irq(unsigned int irq_nr)
{
	unsigned long flags;
	unsigned char current_mask, new_mask;

	save_flags(flags);
	cli();

	current_mask = *interrupt_enable;

	switch(irq_nr) {
	case 1:
		new_mask = ((current_mask) & (~(SUN4C_INT_E1)));
		break;
	case 4:
		new_mask = ((current_mask) & (~(SUN4C_INT_E4)));
		break;
	case 6:
		new_mask = ((current_mask) & (~(SUN4C_INT_E6)));
		break;
	case 8:
		new_mask = ((current_mask) & (~(SUN4C_INT_E8)));
		break;
	case 10:
		new_mask = ((current_mask) & (~(SUN4C_INT_E10)));
		break;
	case 14:
		new_mask = ((current_mask) & (~(SUN4C_INT_E14)));
		break;
	default:
		printk("AIEEE, Illegal interrupt disable requested irq=%d\n", 
		       (int) irq_nr);
		prom_halt();
		return;
	};
  
	restore_flags(flags);
	return;
}

/* XXX Needs to handle sun4m semantics XXX */
void
enable_irq(unsigned int irq_nr)
{
	unsigned long flags;
	unsigned char current_mask, new_mask;

	save_flags(flags);
	cli();

	current_mask = *interrupt_enable;

	switch(irq_nr) {
	case 1:
		new_mask = ((current_mask) | SUN4C_INT_E1);
		break;
	case 4:
		new_mask = ((current_mask) | SUN4C_INT_E4);
		break;
	case 6:
		new_mask = ((current_mask) | SUN4C_INT_E6);
		break;
	case 8:
		new_mask = ((current_mask) | SUN4C_INT_E8);
		break;
	case 10:
		new_mask = ((current_mask) | SUN4C_INT_E10);
		break;
	case 14:
		new_mask = ((current_mask) | SUN4C_INT_E14);
		break;
	default:
		printk ("Interrupt does not need to enable IE\n");
		return;
	};

	*interrupt_enable = new_mask;

	restore_flags(flags);

	return;
}

/*
 * Initial irq handlers.
 */
struct irqaction {
	void (*handler)(int, struct pt_regs *);
	unsigned long flags;
	unsigned long mask;
	const char *name;
};

static struct irqaction irq_action[16] = {
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL }
};


int
get_irq_list(char *buf)
{
	int i, len = 0;
	struct irqaction * action = irq_action;

	for (i = 0 ; i < 16 ; i++, action++) {
		if (!action->handler)
			continue;
		len += sprintf(buf+len, "%2d: %8d %c %s\n",
			       i, kstat.interrupts[i],
			       (action->flags & SA_INTERRUPT) ? '+' : ' ',
			       action->name);
	}
	return len;
}

void
free_irq(unsigned int irq)
{
        struct irqaction * action = irq + irq_action;
        unsigned long flags;

        if (irq > 14) {  /* 14 irq levels on the sparc */
                printk("Trying to free bogus IRQ %d\n", irq);
                return;
        }
        if (!action->handler) {
                printk("Trying to free free IRQ%d\n", irq);
                return;
        }
        save_flags(flags);
        cli();
        disable_irq(irq);
        action->handler = NULL;
        action->flags = 0;
        action->mask = 0;
        action->name = NULL;
        restore_flags(flags);
}

void
unexpected_irq(int irq, struct pt_regs * regs)
{
        int i;

        printk("IO device interrupt, irq = %d\n", irq);
        printk("PC = %08lx NPC = %08lx FP=%08lx\n", regs->pc, 
	       regs->npc, regs->u_regs[14]);
        printk("Expecting: ");
        for (i = 0; i < 16; i++)
                if (irq_action[i].handler)
                        printk("[%s:%d:0x%x] ", irq_action[i].name, (int) i,
			       (unsigned int) irq_action[i].handler);
        printk("AIEEE\n");
	prom_halt();
}

void
handler_irq(int irq, struct pt_regs * regs)
{
	struct irqaction * action = irq_action + irq;

	if (!action->handler) {
		unexpected_irq(irq, regs);
		return;
	}
	action->handler(irq, regs);
}

/*
 * do_IRQ handles IRQ's that have been installed without the
 * SA_INTERRUPT flag: it uses the full signal-handling return
 * and runs with other interrupts enabled. All relatively slow
 * IRQ's should use this format: notably the keyboard/timer
 * routines.
 */
asmlinkage void
do_IRQ(int irq, struct pt_regs * regs)
{
	struct irqaction *action = irq + irq_action;

	kstat.interrupts[irq]++;
	action->handler(irq, regs);
	return;
}

/*
 * do_fast_IRQ handles IRQ's that don't need the fancy interrupt return
 * stuff - the handler is also running with interrupts disabled unless
 * it explicitly enables them later.
 */
asmlinkage void
do_fast_IRQ(int irq)
{
	kstat.interrupts[irq]++;
	printk("Got FAST_IRQ number %04lx\n", (long unsigned int) irq);
	return;
}

extern void probe_clock(void);
		
int
request_irq(unsigned int irq, void (*handler)(int, struct pt_regs *),
	    unsigned long irqflags, const char * devname)
{
	struct irqaction *action;
	unsigned long flags;

	if(irq > 14)  /* Only levels 1-14 are valid on the Sparc. */
		return -EINVAL;

	/* i386 keyboard interrupt request, just return */
	if(irq == 1) return 0;

	/* sched_init() requesting the timer IRQ */
	if(irq == 0) {
		irq = 10;
		probe_clock();
	}

	action = irq + irq_action;

	if(action->handler)
		return -EBUSY;

	if(!handler)
		return -EINVAL;

	save_flags(flags);

	cli();

	action->handler = handler;
	action->flags = irqflags;
	action->mask = 0;
	action->name = devname;

	enable_irq(irq);

	restore_flags(flags);

	return 0;
}

void
sun4c_init_IRQ(void)
{
	int ie_node;

	ie_node = prom_searchsiblings (prom_getchild(prom_root_node), "interrupt-enable");
	if(ie_node == 0) {
		printk("Cannot find /interrupt-enable node\n");
		prom_halt();
	}
	interrupt_enable = (char *) prom_getint (ie_node, "address");

	/* Default value, accept interrupts, but no one is actually active */
	/* We also turn on level14 interrupts so PROM can run the console. */
	*interrupt_enable = (SUN4C_INT_ENABLE | SUN4C_INT_E14);
	sti(); /* As of NOW, L1-A works.  Turn irq's on full-blast. */
	return;
}

/* SUN4M:  I have to learn how this crap works ;-( */
void
sun4m_init_IRQ(void)
{
	int ie_node;

	struct linux_prom_registers int_regs[5];
	int num_regs;

	if((ie_node = prom_searchsiblings(prom_getchild(prom_root_node), "obio")) == 0 ||
	   (ie_node = prom_getchild (ie_node)) == 0 ||
	   (ie_node = prom_searchsiblings (ie_node, "interrupt")) == 0)
	{
		printk("Cannot find /obio/interrupt node\n");
		prom_halt();
	}

	num_regs = prom_getproperty(ie_node, "reg", (char *) int_regs,
				    sizeof(int_regs));
	num_regs = (num_regs/sizeof(struct linux_prom_registers));
	prom_apply_obio_ranges(int_regs, num_regs);

	/* Here is how it works on the sun4m as far as I can tell.
	 * The interrupts are of two classes, per-cpu and master.  Per-cpu
	 * interrupt registers control the interrupts that will only hit
	 * one processor.  The master interrupt register controls what
	 * interrupts all cpu's will see and receive.  The idea is that
	 * you can send software interrupts to other processors on MP
	 * based systems.  On a UP only two interrupt registers will
	 * be seen, the one per-cpu and the master one.
	 */

	/* XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
	 * But I don't completely understand the bits in the registers
	 * nor the relationship between the different master registers
	 * so I bypass all this crap until I can figure it out by poking
	 * around a bit with them.
	 * XXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXXX
	 */

#if 0  /* XXX */
	sparc_alloc_io(int_regs[0].phys_addr, (void *) INTREG_VADDR,
		       (PAGE_SIZE*5), "interrupt0", int_regs[0].which_io);

	for(ie_node = 0; ie_node < NCPUS; ie_node++)
		printk("cpu%d: tbt %08lx tbt_clear %08lx tbt_set %08lx\n",
		       ie_node,
		       (unsigned long) sun4m_interrupts->cpu_intregs[ie_node].tbt,
		       (unsigned long) sun4m_interrupts->cpu_intregs[ie_node].tbt_clear,
		       (unsigned long) sun4m_interrupts->cpu_intregs[ie_node].tbt_set);

	halt();

	printk("System: master_tbt %08lx huh %08lx master_tbt_clear %08lx master_tbt_set %08lx huh2 %08lx\n",
	       (unsigned long) sun4m_interrupts->master_tbt,
	       (unsigned long) sun4m_interrupts->huh,
	       (unsigned long) sun4m_interrupts->master_tbt_clear,
	       (unsigned long) sun4m_interrupts->master_tbt_set,
	       (unsigned long) sun4m_interrupts->huh2);

	/* Enable level10/level14 timers. */
	sun4m_interrupts->master_tbt_set =
		(0x80000000 | 0x80000 | 0x80);

	printk("ie register initialized...\n");
#endif /* XXX */

	return;
}

void
init_IRQ(void)
{
	switch(sparc_cpu_model) {
	case sun4c:
		sun4c_init_IRQ();
		break;
	case sun4m:
		printk("No Sun4m IRQ support yet, halting...\n");
		prom_halt();
		sun4m_init_IRQ();
	default:
		printk("Cannot initialize IRQ's on this Sun machine...\n");
		halt();
		break;
	};

	return;
}
