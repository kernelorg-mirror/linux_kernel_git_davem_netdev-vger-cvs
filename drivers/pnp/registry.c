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
 * $Id: registry.c,v 1.4 1998-03-29 16:26:54 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>

#include <linux/malloc.h>

struct pnp_device *pnp_devices = NULL;
static struct pnp_device *last_dev;
static int device_serial = 0;

struct pnp_driver *pnp_drivers = NULL;
static struct pnp_driver *last_drv;
static int driver_serial = 0;

struct pnp_handler *pnp_handlers = NULL;
static struct pnp_handler *last_hdl;
static int handler_serial = 0;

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
	d->l.k.driver = NULL;
	d->struct_serial = device_serial++;
	d->bid = NULL;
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

struct pnp_driver *pnp_register_driver (struct pnp_driver *drvr, int alloc)
{
	struct pnp_driver *d;
	
	if (!alloc)
	{
		d = kmalloc (sizeof (struct pnp_driver), GFP_KERNEL);
		if (d == NULL)
			return NULL;
		memcpy (d, drvr, sizeof (struct pnp_driver));
	}
	else
		d = drvr;
	
	d->alloc = alloc;
	d->next = NULL;
	d->struct_serial = driver_serial++;
	
	if (pnp_drivers == NULL)
		last_drv = pnp_drivers = d;
	else
		last_drv = last_drv->next = d;
	
	pnp_check_devices ();
	
	return d;
}

int pnp_unregister_driver (struct pnp_driver *drvr)
{
	struct pnp_driver *d;
	struct pnp_device *t;
	struct pnp_drv_event de;
	
	for (t = pnp_devices; t != NULL; t = t->l.k.next)
		if (t->l.k.driver == drvr && (t->in_use))
			return -EBUSY;
		else if (t->l.k.driver == drvr)
		{
			de.type = PNP_DRV_DISABLE;
			drvr->event (t, &de);
			pnp_device_deconfig (t);
			t->l.k.driver = NULL;
		}
	
	for (d = pnp_drivers; d != NULL && d->next != drvr; d = d->next)
		;
	if (d != NULL)
		d->next = drvr->next;
	
	if (pnp_drivers == drvr)
		pnp_drivers = drvr->next;
	if (last_drv == drvr)
		last_drv = d;
	
	if (!drvr->alloc)
	{
		kfree (drvr);
	}
	
	return 0;
}

struct pnp_handler *pnp_register_handler (struct pnp_handler *hdlr, int alloc)
{
	struct pnp_handler *h;
	
	if (!alloc)
	{
		h = kmalloc (sizeof (struct pnp_handler), GFP_KERNEL);
		if (h == NULL)
			return NULL;	
		memcpy (h, hdlr, sizeof (struct pnp_handler));
	}
	else
		h = hdlr;
	
	h->alloc = alloc;
	h->next = NULL;
	h->struct_serial = handler_serial++;
	
	if (pnp_handlers == NULL)
		last_hdl = pnp_handlers = h;
	else
		last_hdl = last_hdl->next = h;
	return h;
}

int pnp_unregister_handler (struct pnp_handler *hdlr)
{
	struct pnp_handler *h;
	struct pnp_device *t, *q;
	int i;
	
	for (t = pnp_devices; t != NULL; t = q)
	{
		q = t->l.k.next;
		if (t->l.k.handler == hdlr)
		{
			if (t->l.k.driver != NULL)
				return -EBUSY;
			if ((i = pnp_unregister_device (t)) != 0)
				return i;
		}
	}
	
	for (h = pnp_handlers; h != NULL && h->next != hdlr; h = h->next)
		;
	if (h != NULL)
		h->next = hdlr->next;
	
	if (pnp_handlers == hdlr)
		pnp_handlers = hdlr->next;
	if (last_hdl == hdlr)
		last_hdl = h;
	
	if (!hdlr->alloc)
	{
		kfree (hdlr);
	}
	
	return 0;
}

/* End of file. */
