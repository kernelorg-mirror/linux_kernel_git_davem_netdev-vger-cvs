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
 * $Id: pnp_legacy.c,v 1.2 1998-03-29 16:26:52 alan Exp $
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/pnp.h>
#include <linux/pnp-legacy.h>
#include <linux/pnp-resource.h>

#include <linux/types.h>
#include <linux/malloc.h>

/* PnP legacy support functions */

int legacy_event (struct pnp_device *d, struct pnp_hdl_event *e);

static struct pnp_handler legacy_hdl = { 0, NULL, PNP_HDL_LEGACY, &legacy_event,
	sizeof (void *), sizeof (void *), "Legacy PnP" };

static struct pnp_legacy_dev *first = NULL, *last;

struct pnp_legacy_dev *pnp_register_legacy (struct pnp_legacy_dev *devr, int alloc)
{
	struct pnp_legacy_dev *d;
	struct pnp_device dev;
	struct pnp_driver drv;
	
	if (!alloc)
	{
		d = kmalloc (sizeof (struct pnp_legacy_dev), GFP_KERNEL);
		if (d == NULL)
			return NULL;
		memcpy (d, devr, sizeof (struct pnp_legacy_dev));
	}
	else
		d = devr;
	
	d->next = NULL;
	
	if (first == NULL)
		last = first = d;
	else
		last = last->next = d;
	
	/* Register a PnP device structure */
	dev.flags = dev.in_use = 0;
	dev.id.type = PNP_HDL_LEGACY;
	dev.id.t.legacy = d;
	d->dev = pnp_register_device (&dev, 0);
	
	/* Register a PnP driver structure */
	drv.flags = 0;
	drv.id.type = PNP_HDL_LEGACY;
	drv.id.t.legacy = d;
	d->drv = pnp_register_driver (&drv, 0);
	
	pnp_check_devices ();
	
	return d;
}

void pnp_unregister_legacy (struct pnp_legacy_dev *devr)
{
	struct pnp_legacy_dev *d;
	
	for (d = first; d != NULL && d->next != devr; d = d->next)
		;
	if (d != NULL)
		d->next = devr->next;
	
	if (first == devr)
		first = devr->next;
	if (last == devr)
		last = d;
	
	if (!devr->alloc)
		kfree (devr);
}

int pnp_legacy_init (void)
{
	return (pnp_register_handler (&legacy_hdl, 1) == NULL);
}

int legacy_event (struct pnp_device *d, struct pnp_hdl_event *e)
{
	return 0;
}

#ifdef MODULE
void pnp_legacy_uninit (void)
{
	pnp_unregister_handler (&legacy_hdl);
}
#endif

#if defined(MODULE) && defined(CONFIG_PNP_LEGACY_MODULE)

int init_module (void)
{
	return pnp_legacy_init ();
}

void cleanup_module (void)
{
	pnp_legacy_uninit ();
}

#endif /* MODULE */

/* End of file. */
