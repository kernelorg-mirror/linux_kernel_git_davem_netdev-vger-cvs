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
 * $Id: registry.c,v 1.5 1998-04-03 20:42:18 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>

#include <linux/malloc.h>

struct pnp_device *pnp_devices = NULL;
static struct pnp_device *last_dev;
static int device_serial = 0;

struct pnp_device *pnp_register_device (struct pnp_device *devr, int alloc)
{
	struct pnp_device *d;
	
	if (!alloc)
	{
		d = kmalloc (sizeof (struct pnp_device), GFP_KERNEL);
		if (d == NULL)
			return NULL;	
		memcpy (d, devr, sizeof (struct pnp_device));
	}
	else
		d = devr;
	
	d->alloc = alloc;
	d->l.k.next = NULL;
	d->struct_serial = device_serial++;
/*	d->bid = NULL;*/
	d->res = NULL;
	
	if (pnp_devices == NULL)
		last_dev = pnp_devices = d;
	else
		last_dev = last_dev->l.k.next = d;
	return d;
}

int pnp_unregister_device (struct pnp_device *devr)
{
	struct pnp_device *d;
	
	if (devr->in_use)
		return -EBUSY;
	
	for (d = pnp_devices; d != NULL && d->l.k.next != devr; d = d->l.k.next)
		;
	if (d != NULL)
		d->l.k.next = devr->l.k.next;
	
	if (pnp_devices == devr)
		pnp_devices = devr->l.k.next;
	if (last_dev == devr)
		last_dev = d;
	
	if (!devr->alloc)
	{
		kfree (devr);
	}
	
	return 0;
}

/* End of file. */
