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
#include <asm/clock.h>
#include <asm/openprom.h>
#include <asm/irq.h>

#define DEBUG_IRQ

/* Pointer to the interrupt enable byte */
unsigned char *interrupt_enable = 0;

void disable_irq(unsigned int irq_nr)
{
	unsigned long flags;
	unsigned char current_mask, new_mask;

	save_flags(flags);
	cli();

	current_mask = *interrupt_enable;

	switch(irq_nr) {
	case 1:
		new_mask = ((current_mask) & (~(0x02)));
		break;
	case 4:
		new_mask = ((current_mask) & (~(0x04)));
		break;
	case 6:
		new_mask = ((current_mask) & (~(0x08)));
		break;
	case 8:
		new_mask = ((current_mask) & (~(0x10)));
		break;
	case 10:
		new_mask = ((current_mask) & (~(0x20)));
		break;
	case 14:
		new_mask = ((current_mask) & (~(0x80)));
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

void enable_irq(unsigned int irq_nr)
{
	unsigned long flags;
	unsigned char current_mask, new_mask;

	save_flags(flags);
	cli();

	current_mask = *interrupt_enable;

#ifdef DEBUG_IRQ
	printk(" --- Enabling IRQ level %d ---\n", irq_nr);
#endif

	switch(irq_nr) {
	case 1:
		new_mask = ((current_mask) | 0x02);
		break;
	case 4:
		new_mask = ((current_mask) | 0x04);
		break;
	case 6:
		new_mask = ((current_mask) | 0x08);
		break;
	case 8:
		new_mask = ((current_mask) | 0x10);
		break;
	case 10:
		new_mask = ((current_mask) | 0x20);
		break;
	case 14:
		new_mask = ((current_mask) | 0x80);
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

/* Exported for entry.S */
struct irqaction irq_action[16] = {
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL },
  { NULL, 0, 0, NULL }, { NULL, 0, 0, NULL }
};


int get_irq_list(char *buf)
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

void free_irq(unsigned int irq)
{
        struct irqaction * action = irq + irq_action;
        unsigned long flags;

        if (irq > 14) {  /* 14 irq levels on the sparc */
                printk("Trying to free IRQ %d\n", irq);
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

#if 0
void handle_nmi(struct pt_regs * regs)
{
	printk("NMI, probably due to bus-parity error.\n");
	printk("PC=%08lx, NPC=%08lx\n", regs->pc, regs->npc);
	printk("PSR=%08lx, regs at %08lx\n", regs->psr,
	       (unsigned long) regs);

	printk("halting\n");
	halt();
}
#endif

void unexpected_irq(int irq, struct pt_regs * regs)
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

void handler_irq(int irq, struct pt_regs * regs)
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
asmlinkage void do_IRQ(int irq, struct pt_regs * regs)
{
	struct irqaction *action = irq + irq_action;

	kstat.interrupts[irq]++;
	action->handler(irq, regs);
	return;
}

/*
 * Since we need to special things to clear up the clock chip around
 * the do_timer() call we have a special version of do_IRQ for the
 * level 10 interrupt which does these things.
 */
unsigned long tick_sp;

asmlinkage void do_sparc_timer(int irq, struct pt_regs * regs)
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
asmlinkage void do_fast_IRQ(int irq)
{
	kstat.interrupts[irq]++;
	printk("Got FAST_IRQ number %04lx\n", (long unsigned int) irq);
	return;
}

extern int first_descent;
extern void probe_clock(int);
		
int request_irq(unsigned int irq, void (*handler)(int, struct pt_regs *),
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
		probe_clock(first_descent);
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

unsigned int probe_irq_on (void)
{
	unsigned int irqs = 0;

	return irqs;
}

int probe_irq_off (unsigned int irqs)
{
	unsigned int i = 0;

	return i;
}

void init_IRQ(void)
{
	int ie_node;		/* Interrupt enable node */

	if(sparc_cpu_model != sun4m) {
		ie_node = find_node (first_descent, "interrupt-enable");
		if(ie_node == 0) {
			printk("Cannot find /interrupt-enable node\n");
			prom_halt();
		}
		printk ("Interrupt enable node: 0x%x\n", ie_node);

		interrupt_enable = (char *) prom_getint (ie_node, "address");

		/* Default value, accept interrupts, but no one is actually active */
		/* We also turn on level14 interrupts so PROM can run the console. */
		*interrupt_enable = (SPARC_INTERRUPT_ENABLE | 0x80);
		sti();
	} else {
		if((ie_node = find_node (first_descent, "obio")) == 0 ||
		   (ie_node = prom_nextchild (ie_node)) == 0 ||
		   (ie_node = find_node (ie_node, "interrupt")) == 0)
		{
			printk("Cannot find /obio/interrupt node\n");
			prom_halt();
		}

		/* P3: Hitchhiker's Guide prohibits the use of "address" outside */
                /* of the { rom->open(); .... rom->close(); } context. We must   */
                /* map it explicitly.                                            */
		/* interrupt_enable = (char *) prom_getint (ie_node, "address"); */

		/* P3: I do not enable interrupts because my documentation  */
		/* (L64851) does not match my hardware (Aurora).            */
	}


	return;
}
