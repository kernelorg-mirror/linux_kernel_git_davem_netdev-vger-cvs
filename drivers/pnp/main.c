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
 * $Id: main.c,v 1.3 1998-04-03 20:42:16 alan Exp $
 */

#include <linux/config.h>
#undef __NO_VERSION__
#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/malloc.h>

#include <linux/pnp.h>
#include <asm/pnp-isa.h>

#include <linux/init.h>

void pnp_isa_init (void);
void pnp_isa_uninit (void);

EXPORT_SYMBOL(pnp_register_device);
EXPORT_SYMBOL(pnp_unregister_device);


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
	for (d = pnp_devices; d != NULL; d = d->l.k.next, i++)
		;
	printk (KERN_INFO "%d PnP devices registered.\n", i);
	return 0;
}

#ifdef MODULE

void pnp_uninit (void)
{
#ifdef CONFIG_PNP_ISA
	pnp_isa_uninit ();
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
