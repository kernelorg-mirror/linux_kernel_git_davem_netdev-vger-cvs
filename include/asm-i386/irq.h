#ifndef _ASM_IRQ_H
#define _ASM_IRQ_H

/*
 *	linux/include/asm/irq.h
 *
 *	(C) 1992, 1993 Linus Torvalds
 *
 *	IRQ/IPI changes taken from work by Thomas Radke <tomsoft@informatik.tu-chemnitz.de>
 */

#include <linux/linkage.h>
#include <asm/segment.h>

#define NR_IRQS 16

#define TIMER_IRQ 0

extern void disable_irq(unsigned int);
extern void enable_irq(unsigned int);

extern int set_irq_handler(unsigned int irq,
                           void (*handler)(int, void *, struct pt_regs *),
                           unsigned long flags,
                           const char *device,
                           void *dev_id);
#include <linux/pnp-resource.h>

#endif /* _ASM_IRQ_H */
