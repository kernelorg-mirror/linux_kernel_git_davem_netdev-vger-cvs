/* $Id: starfire.c,v 1.1 1998-12-08 10:16:28 davem Exp $
 * starfire.c: Starfire/E10000 support.
 *
 * Copyright (C) 1998 David S. Miller (davem@dm.cobaltmicro.com)
 */

#include <linux/kernel.h>
#include <linux/malloc.h>

#include <asm/page.h>

/* A few places around the kernel check this to see if
 * they need to call us to do things in a Starfire specific
 * way.
 */
int this_is_starfire = 0;

unsigned int starfire_hard_smp_processor_id(void)
{
	return *((unsigned int *) __va(0x1fff40000d0));
}

/* Each Starfire board has 32 registers which perform translation
 * and delivery of traditional interrupt packets into the extended
 * Starfire hardware format.  Essentially UPAID's now have 2 more
 * bits than in all previous Sun5 systems.
 */
struct starfire_irqinfo {
	unsigned int *imap_slots[32];
	unsigned int *tregs[32];
};

/* Beam me up Scott(McNeil)y... */
void *starfire_hookup(int upaid)
{
	struct starfire_irqinfo *p;
	unsigned long treg_base, hwmid, i;

	p = kmalloc(sizeof(*p), GFP_KERNEL);
	if(!p) {
		prom_printf("starfire_hookup: No memory, this is insane.\n");
		prom_halt();
	}
	treg_base = 0x100fc000000UL;
	hwmid = ((upaid & 0x3c) << 1) |
		((upaid & 0x40) >> 4) |
		(upaid & 0x3);
	treg_base += (hwmid << 33UL);
	treg_base += 0x200UL;
	for(i = 0; i < 32; i++) {
		p->imap_slots[i] = NULL;
		p->tregs[i] = __va(treg_base + (i * 0x10));
	}

	return (void *) p;
}

unsigned int starfire_translate(void *cookie,
				unsigned int *imap,
				unsigned int upaid)
{
	struct starfire_irqinfo *p = cookie;
	unsigned int hwmid;
	int i;

	for(i = 0; i < 32; i++) {
		if(p->imap_slots[i] == imap ||
		   p->imap_slots[i] == NULL)
			break;
	}
	if(i == 32) {
		printk("starfire_translate: Are you kidding me?\n");
		panic("Lucy in the sky....");
	}
	hwmid = ((upaid & 0x3c) << 1) |
		((upaid & 0x40) >> 4) |
		(upaid & 0x3);
	p->imap_slots[i] = imap;
	*(p->tregs[i]) = hwmid;

	return i;
}
