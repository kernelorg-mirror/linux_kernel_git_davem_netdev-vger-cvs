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
 * $Id: isa_hdl.c,v 1.3 1998-04-03 20:42:24 alan Exp $
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/pnp.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <asm/pnp-isa.h>


void pnp_isa_init (void)
{
	int i = 0;
	struct pnp_isa_card *c;
	struct pnp_isa_device *dev;
	
	if (check_region(ISA_ADDRPORT, 1))
		i = 1;
	if (check_region(ISA_WRITEPORT, 1))
		i = 1;
	if (i != 0)
	{
		printk (KERN_WARNING "isapnp: writeport or addressport in use.\n");
		return;
	}
	
	request_region(ISA_ADDRPORT,1,"isapnp");
	request_region(ISA_WRITEPORT,1,"isapnp");

	/* Perform ISAPnP initialisation Cycles */	
	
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
}

static struct pnp_isa_device *pnp_isa_find(struct pnp_device *d)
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
		printk (KERN_ERR "Warning: no such device in isa_hdl\n");
		return NULL;
	}
	return dev;
}

int pnp_isa_config(struct pnp_device *d, struct pnp_res_config *c)
{
	struct pnp_isa_device *dev = pnp_isa_find(d);
	
	if(dev==NULL)
		return -ENODEV;

	*c=*dev->config_l;
	return 0;
}

EXPORT_SYMBOL(pnp_isa_config);

int pnp_isa_set_config(struct pnp_device *d , int i, struct pnp_resource *rk)
{
	struct pnp_isa_device *dev = pnp_isa_find(d);
	
	if(dev==NULL)
		return -ENODEV;

	pnp_isa_write_config (dev, rk);
	pnp_isa_activate (dev, 1, rk);
	return 0;
}

EXPORT_SYMBOL(pnp_isa_set_config);

int pnp_isa_deconfigure(struct pnp_device *d , int i, struct pnp_resource *rk)
{
	return -EINVAL;
}

EXPORT_SYMBOL(pnp_isa_deconfigure);

#ifdef MODULE
void pnp_isa_uninit (void)
{
	struct pnp_isa_card *c, *q;
	struct pnp_isa_device *d;
	
	release_region(ISA_ADDRPORT,1);
	release_region(ISA_WRITEPORT,1);
	
	for (c = pnp_isa_cardlist; c != NULL; c = q)
	{
		q = c->next;
		for (d = c->devices; d != NULL; d = d->next)
		{
			pnp_unregister_device (&d->pnp);
		}
		pnp_isa_freechunk (c);
	}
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
