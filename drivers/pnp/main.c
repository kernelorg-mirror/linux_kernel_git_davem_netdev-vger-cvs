/*
 * PnP driver for Linux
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
 * $Id: main.c,v 1.2 1998-03-29 16:26:49 alan Exp $
 */

#include <linux/config.h>
#undef __NO_VERSION__
#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/malloc.h>

#include <linux/pnp.h>
#include <linux/pnp-boot.h>
#include <asm/pnp-isa.h>

#include <linux/init.h>

#include <linux/version.h>
#if LINUX_VERSION_CODE >= 0x20112
#define HAS_EXPORT_SYMBOL
#endif

void pnp_isa_init (void);
void pnp_isa_uninit (void);

#ifdef CONFIG_PNP_BLDCONFIG
static char pnp_bldconfig_sign[] = {PNP_BTOK_VERSION, 'P', 'n', 'P',
	PNP_BOOT_VERSION};
static void pnp_bldconfig (void);
#endif

#ifdef HAS_EXPORT_SYMBOL
EXPORT_SYMBOL(pnp_register_device);
EXPORT_SYMBOL(pnp_unregister_device);
EXPORT_SYMBOL(pnp_register_handler);
EXPORT_SYMBOL(pnp_unregister_handler);
EXPORT_SYMBOL(pnp_register_driver);
EXPORT_SYMBOL(pnp_unregister_driver);
#else
static struct symbol_table pnp_syms = {
#include <linux/symtab_begin.h>
	X(pnp_register_device),
	X(pnp_unregister_device),
	X(pnp_register_handler),
	X(pnp_unregister_handler),
	X(pnp_register_driver),
	X(pnp_unregister_driver),
#include <linux/symtab_end.h>
};
#endif

#ifdef CONFIG_PNP_BOOTINIT
static int bootinit __initdata = 1;
#else
static int bootinit __initdata = 0;
#endif

__initfunc(int pnp_init (void))
{
	struct pnp_device *d;
	int i = 0;

	printk (KERN_INFO "PnP-Linux support version 0.3 by Tom Lees <tom@lpsg.demon.co.uk>.\n");
#ifdef CONFIG_PNP_SYSCTL
	pnp_sysctl_init ();
#endif
#ifdef CONFIG_PNP_ISA
	pnp_isa_init ();
#endif
#ifdef CONFIG_PNP_LEGACY
	pnp_legacy_init ();
#endif
	for (d = pnp_devices; d != NULL; d = d->l.k.next, i++)
		;
	printk (KERN_INFO "%d PnP devices registered.\n", i);
#ifdef CONFIG_PNP_BLDCONFIG
	if (pnpinfo_start)
	{
		printk (KERN_INFO "Processing PnP boot-loaded configuration data.\n");
		pnp_bldconfig ();
	}
#endif
	if (bootinit)
		for (d = pnp_devices; d != NULL; d = d->l.k.next)
			pnp_device_config (d);
#ifndef HAS_EXPORT_SYMBOL
	register_symtab(&pnp_syms);
#endif
	return 0;
}

__initfunc(void pnp_setup (char *str, int *ints))
{
	if (!strcmp (str, "bootinit"))
		bootinit = 1;
	else if (!strcmp (str, "nobootinit"))
		bootinit = 0;
}

#ifdef CONFIG_PNP_BLDCONFIG

unsigned long pnpinfo_start, pnpinfo_end;

static void pnp_bldconfig (void)
{
	unsigned char *c;
	struct pnp_device *dev = NULL;
	struct pnp_bootinfo_data *bid = NULL;
	enum pnp_boot_token btok;
	union pnp_btok *bt_data;
	int i;
	
	if (memcmp ((void *)pnpinfo_start, pnp_bldconfig_sign,
		sizeof (pnp_bldconfig_sign)))
	{
		printk (KERN_WARNING "PnP bootinfo data is invalid\n");
		return;
	}
	
	c = ((unsigned char *)pnpinfo_start) + sizeof (pnp_bldconfig_sign);
	do
	{
		btok = *c++;
		bt_data = (union pnp_btok *)c;
		switch (btok)
		{
			case PNP_BTOK_SLCT_DEV:
			bid = NULL;
			for (dev = pnp_devices; dev != NULL; dev = dev->l.k.next)
				if (!pnp_cmp_devt (&bt_data->slct_dev, &dev->id))
					break;
			c += sizeof (pnp_dev_t);
			break;
			
			case PNP_BTOK_SLCT_SPECDEV:
			bid = NULL;
			for (dev = pnp_devices; dev != NULL; dev = dev->l.k.next)
				if (!pnp_cmp_devi (&bt_data->slct_dev, &dev->id))
					break;
			c += sizeof (pnp_dev_t);
			break;
			
			case PNP_BTOK_CNUM:
			if (bid == NULL)
			{
				if ((dev->bid = bid = kmalloc (sizeof (struct pnp_bootinfo_data), GFP_KERNEL)) == NULL)
					break;
				bid->priority = 0;
				for (i = 0; i < PNPRES_NUM_IO; i++)
					bid->io[i] = -1;
				for (i = 0; i < PNPRES_NUM_IRQ; i++)
					bid->irq[i] = -1;
				for (i = 0; i < PNPRES_NUM_DMA; i++)
					bid->dma[i] = -1;
				for (i = 0; i < PNPRES_NUM_MEM; i++)
					bid->mem[i] = -1;
			}
			bid->config_num = bt_data->cnum;
			c += sizeof (int);
			break;
			
			case PNP_BTOK_CONFIG:
			switch (bt_data->config.conf_type)
			{
				case CT_IO:
				bid->io[bt_data->config.conf_num] = bt_data->config.config;
				break;
				
				case CT_IRQ:
				bid->irq[bt_data->config.conf_num] = bt_data->config.config;
				break;
				
				case CT_DMA:
				bid->dma[bt_data->config.conf_num] = bt_data->config.config;
				break;
				
				case CT_MEM:
				bid->mem[bt_data->config.conf_num] = bt_data->config.config;
				break;
			}
 			c += sizeof (bt_data->config);
			break;
			
			case PNP_BTOK_NO_CONFIG:
			if (bid == NULL)
			{
				if ((dev->bid = bid = kmalloc (sizeof (struct pnp_bootinfo_data), GFP_KERNEL)) == NULL)
					break;
				bid->priority = 0;
			}
			bid->config_num = -1;
			break;
			
			case PNP_BTOK_FALLBACK:
			if (bid == NULL)
			{
				if ((dev->bid = bid = kmalloc (sizeof (struct pnp_bootinfo_data), GFP_KERNEL)) == NULL)
					break;
				for (i = 0; i < PNPRES_NUM_IO; i++)
					bid->io[i] = -1;
				for (i = 0; i < PNPRES_NUM_IRQ; i++)
					bid->irq[i] = -1;
				for (i = 0; i < PNPRES_NUM_DMA; i++)
					bid->dma[i] = -1;
				for (i = 0; i < PNPRES_NUM_MEM; i++)
					bid->mem[i] = -1;
			}
			else
			{
				if ((bid->next = kmalloc (sizeof (struct pnp_bootinfo_data), GFP_KERNEL)) == NULL)
					break;
				bid = bid->next;
				for (i = 0; i < PNPRES_NUM_IO; i++)
					bid->io[i] = -1;
				for (i = 0; i < PNPRES_NUM_IRQ; i++)
					bid->irq[i] = -1;
				for (i = 0; i < PNPRES_NUM_DMA; i++)
					bid->dma[i] = -1;
				for (i = 0; i < PNPRES_NUM_MEM; i++)
					bid->mem[i] = -1;
			}
			bid->priority = bt_data->fallback_priority;
			c += sizeof (bt_data->fallback_priority);
			break;
			
			case PNP_BTOK_END:
			break;
			
			default:
			printk (KERN_ERR "Unknown token!");
			btok = PNP_BTOK_END;
			break;
		}
	} while (btok != PNP_BTOK_END && c < ((unsigned char *)pnpinfo_end));
}
#endif

#ifdef MODULE

void pnp_uninit (void)
{
#ifdef CONFIG_PNP_ISA
	pnp_isa_uninit ();
#endif
#ifdef CONFIG_PNP_LEGACY
	pnp_legacy_uninit ();
#endif
#ifdef CONFIG_PNP_SYSCTL
	pnp_sysctl_uninit ();
#endif
}

int init_module (void)
{
	return pnp_init ();
}

void cleanup_module (void)
{
	pnp_uninit ();
}

#endif /* MODULE */

/* End of file. */
