/*
 * PnP driver for Linux - ISA driver
 * Copyright (c) 1996-1997, Tom Lees.
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * $Id: isa_hdl.c,v 1.2 1998-03-29 16:27:05 alan Exp $
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/pnp.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <asm/pnp-isa.h>

#include <linux/version.h>
#if LINUX_VERSION_CODE >= 0x20112
#define HAS_EXPORT_SYMBOL
#endif

#ifdef CONFIG_PNP_ISA_COMPAT
#ifdef HAS_EXPORT_SYMBOL
EXPORT_SYMBOL(pnp_isa_getdevice);
EXPORT_SYMBOL(pnp_isa_freedevice);
#else
static struct symbol_table pnp_isa_syms = {
#include <linux/symtab_begin.h>
	X(pnp_isa_getdevice),
	X(pnp_isa_freedevice),
#include <linux/symtab_end.h>
};
#endif
#endif

static struct pnp_resource r1, r2;

int isa_event (struct pnp_device *d, struct pnp_hdl_event *e);

struct pnp_handler pnp_isa_hdl =
{
	0, NULL,
	PNP_HDL_ISA, &isa_event, 4, 8,
	"PnP ISA"
};

void pnp_isa_init (void)
{
	int i = 0;
	struct pnp_isa_card *c;
	struct pnp_isa_device *dev;
	
	r1.start = r1.end = ISA_ADDRPORT;
	r2.start = r2.end = ISA_WRITEPORT;
	r1.type = r2.type = PNP_RES_IO;
	r1.mask = r2.mask = 0xffff;
	if (pnp_check_resource (&r1, 1))
		i = 1;
	else
	{
		if (pnp_check_resource (&r2, 1))
			i = 1;
	}
	if (i != 0)
	{
		printk ("PnP ISA: writeport or addressport in use.\n");
		return;
	}
	
	r1.owner = r2.owner = "PnP ISA";
	
	register_resource (&r1);
	register_resource (&r2);
	
	pnp_register_handler (&pnp_isa_hdl, 1);
	
	pnp_isa_initkey ();
	ISASEL (ISA_REG_CC);
	
	ISAOUT (ISA_REG_CC_RESET_CSN | ISA_REG_CC_RESET | ISA_REG_CC_WAIT_KEY);
	
	udelay (2000);
	
	pnp_isa_initkey ();
	
	udelay (2000);
	
	printk (KERN_INFO "Searching for PnP-ISA devices...\n");
	
	pnp_isa_readport = pnp_isa_find_readport ();
	if (!pnp_isa_readport)
		printk ("  no PnP ISA cards found.\n");
	else
	{
		while (!pnp_isa_isolate_card ())
			;
	}
	
	/* De-configure all the devices */
	for (c = pnp_isa_cardlist; c != NULL; c = c->next)
		for (dev = c->devices; dev != NULL; dev = dev->next)
			pnp_isa_activate (dev, 0, NULL);

#ifdef CONFIG_PNP_ISA_COMPAT
#ifndef HAS_EXPORT_SYMBOL
	register_symtab(&pnp_isa_syms);
#endif
#endif
}

int isa_event (struct pnp_device *d, struct pnp_hdl_event *e)
{
	struct pnp_isa_card *card;
	struct pnp_isa_device *dev = NULL;
	
	for (card = pnp_isa_cardlist; card != NULL; card = card->next)
	{
		if (card == NULL || card->devices == NULL)
			continue;
		for (dev = card->devices; dev != NULL; dev = dev->next)
			if (&dev->pnp == d)
				break;
		if (dev != NULL)
			break;
	}
	if (dev == NULL)
	{
		printk ("Warning: no such device in isa_hdl\n");
		return -ENODEV;
	}
	
	switch (e->type)
	{
		case PNP_HDL_DISABLE:
		pnp_isa_activate (dev, 0, NULL);
		break;
		
		case PNP_HDL_CONFIG:
		pnp_isa_write_config (dev, e->data.config.res);
		pnp_isa_activate (dev, 1, e->data.config.res);
		break;
		
		case PNP_HDL_GETCONFIG:
		e->data.getconfig = dev->config_l;
		break;
	}
	return 0;
}

/* Module stuff */
#ifdef MODULE
void pnp_isa_uninit (void)
{
	struct pnp_isa_card *c, *q;
	struct pnp_isa_device *d;
	
	unregister_resource (&r1);
	unregister_resource (&r2);
	
	for (c = pnp_isa_cardlist; c != NULL; c = q)
	{
		q = c->next;
		for (d = c->devices; d != NULL; d = d->next)
		{
			pnp_unregister_device (&d->pnp);
		}
		pnp_isa_freechunk (c);
	}
	pnp_unregister_handler (&pnp_isa_hdl);
}
#endif

#if defined(MODULE) && defined(CONFIG_PNP_ISA_MODULE)

int init_module (void)
{
	pnp_isa_init ();
	return 0;
}

void cleanup_module (void)
{
	pnp_isa_uninit ();
}

#endif

/* End of file. */
