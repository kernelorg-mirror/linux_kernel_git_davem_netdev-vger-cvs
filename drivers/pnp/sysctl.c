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
 * $Id: sysctl.c,v 1.3 1998-03-29 16:26:57 alan Exp $
 */

#include <stdarg.h>
#include <linux/config.h>
#include <linux/pnp.h>
#include <linux/pnp-sysctl.h>

#include <linux/types.h>
#include <linux/linkage.h>
#include <linux/fs.h>
#include <linux/sysctl.h>
#include <linux/string.h>
#include <linux/malloc.h>

#ifdef OLD_KERNEL
#include <asm/segment.h>
#define userget(x,ptr) x = get_user (ptr)
#define userput(x,ptr) put_user (x, ptr)
#define usercpfrom(to,from,n) memcpy_fromfs (to, from, n)
#define usercpto(to,from,n) memcpy_tofs (to, from, n)
#else
#include <asm/uaccess.h>
#define userget(x,ptr) get_user (x, ptr)
#define userput(x,ptr) put_user (x, ptr)
#define usercpfrom(to,from,n) copy_from_user (to, from, n)
#define usercpto(to,from,n) copy_to_user (to, from, n)
#endif

#ifdef EXTERNAL_COMPILE
#include "pnp-config.h"
#else
#define PNP_KERN_PNP CTL_PNP
#endif

ctl_handler pnp_sysctl_strategy;
proc_handler pnp_sysctl_prochandler;

static struct ctl_table ctl_pnp[] =
{
	{ PNP_KERN_PNP, "pnp", &pnp_devices, 0, 0644, NULL,
	  &pnp_sysctl_prochandler, &pnp_sysctl_strategy},
	{0}
};

static struct ctl_table_header *ctl_hdr;

void pnp_sysctl_init (void)
{
	ctl_hdr = register_sysctl_table (ctl_pnp, CTL_KERN);
}

void pnp_sysctl_uninit (void)
{
	if (ctl_hdr != NULL)
		unregister_sysctl_table (ctl_hdr);
}

#define NEW ((struct pnp_sysctl_info *)newval)

int pnp_sysctl_strategy (ctl_table *table, int *name, int nlen,
	void *oldval, size_t *oldlenp, void *newval, size_t newlen,
	void **context)
{
	int len, max, i, j;
	static struct pnp_sysctl_info in;
	struct pnp_device *d;
	struct pnp_driver *dr;
	struct pnp_handler *h;
	struct pnp_drv_event de;
	struct pnp_resource *r, *q, *r_tmp, *rk = NULL;
	pnp_dev_t *dt;
	struct pnp_hdl_event hdl_e;
	struct pnp_res_config *rc;
	
	pnp_check_devices ();
	
	/*if (!newval || !newlen || !oldval || !oldlenp)
		return -EINVAL;*/
	
	/* Read operations */
	if (oldval && oldlenp)
	{
		userget (len, oldlenp);
		
		if (len > sizeof (struct pnp_sysctl_info))
			len = sizeof (struct pnp_sysctl_info);
		
		usercpfrom (&in, oldval, len);
		
		switch (in.comm)
		{
			case PNP_SYSCTL_GETSTATUS:
			for (d = pnp_devices, i = 0; d != NULL; d = d->l.k.next, i++) ;
			in.d.stat.num_devices = i;
			for (dr = pnp_drivers, i = 0; dr != NULL; dr = dr->next, i++) ;
			in.d.stat.num_drivers = i;
			for (h = pnp_handlers, i = 0; h != NULL; h = h->next, i++) ;
			in.d.stat.num_handlers = i;
			break;
			
			case PNP_SYSCTL_GETDEVICES:
			max = in.d.devl.num_devs;
			for (d = pnp_devices, i = 0; d != NULL; d = d->l.k.next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.devl.devs[i], d, sizeof (struct pnp_device));
				if (d->l.k.driver != NULL)
					userput (&d->l.k.driver->struct_serial, &in.d.devl.devs[i].l.u.driver_num);
				else
				{
					j = -1;
					userput (j, &in.d.devl.devs[i].l.u.driver_num);
				}
				if (d->l.k.handler != NULL)
					userput (d->l.k.handler->struct_serial, &in.d.devl.devs[i].l.u.handler_num);
				else
				{
					j = -1;
					userput (j, &in.d.devl.devs[i].l.u.handler_num);
				}
			}
			in.d.devl.num_devs = i;
			break;
	
			case PNP_SYSCTL_GETDRIVERS:
			max = in.d.drvl.num_drvs;
			for (dr = pnp_drivers, i = 0; dr != NULL; dr = dr->next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.drvl.drvs[i], dr, sizeof (struct pnp_driver));
			}
			in.d.drvl.num_drvs = i;
			break;
			
			case PNP_SYSCTL_GETHANDLERS:
			max = in.d.hdll.num_hdls;
			for (h = pnp_handlers, i = 0; h != NULL; h = h->next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.hdll.hdls[i], h, sizeof (struct pnp_handler));
			}
			in.d.hdll.num_hdls = i;
			break;
			
			case PNP_SYSCTL_GETCONFIG:
			hdl_e.type = PNP_HDL_GETCONFIG;
			hdl_e.data.getconfig = NULL;
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.dev_num)
					break;
			if (d == NULL || d->l.k.handler == NULL)
				return PNP_ERR;
			d->l.k.handler->event (d, &hdl_e);
			in.d.getconfig.c = hdl_e.data.getconfig;
			break;
			
			case PNP_SYSCTL_GETCLIST_LEN:
			for (rc = in.d.getconfig.c, i = 0; rc != NULL; rc = rc->next, i++)
				;
			in.d.getconfig.len = i;
			break;
			
			case PNP_SYSCTL_GETCLIST:
			max = in.d.getconfig.len;
			for (rc = in.d.getconfig.c, i = 0; rc != NULL; rc = rc->next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.getconfig.to[i], rc, sizeof (struct pnp_res_config));
			}
			in.d.getconfig.len = i;
			break;
			
			case PNP_SYSCTL_GETSTRLEN:
			in.d.string.len = strlen (in.d.string.s);
			break;
			
			case PNP_SYSCTL_GETSTRING:
			max = in.d.string.len;
			if (strlen (in.d.string.s) < max)
				max = strlen (in.d.string.s);
			usercpto (in.d.string.to, in.d.string.s, max + 1);
			break;
			
			case PNP_SYSCTL_GETRESLIST_LEN:
			for (r = in.d.reslist.r, i = 0; r != NULL; r = r->next, i++)
				;
			in.d.reslist.len = i;
			break;
			
			case PNP_SYSCTL_GETRESLIST:
			max = in.d.reslist.len;
			for (r = in.d.reslist.r, i = 0; r != NULL; r = r->next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.reslist.to[i], r, sizeof (struct pnp_resource));
			}
			in.d.reslist.len = i;
			break;
			
			case PNP_SYSCTL_GETIDLIST_LEN:
			for (dt = in.d.idlist.dt, i = 0; dt != NULL; dt = dt->next, i++)
				;
			in.d.idlist.len = i;
			break;
			
			case PNP_SYSCTL_GETIDLIST:
			max = in.d.idlist.len;
			for (dt = in.d.idlist.dt, i = 0; dt != NULL; dt = dt->next, i++)
			{
				if (i >= max)
				{
					i = max;
					break;
				}
				usercpto (&in.d.idlist.to[i], dt, sizeof (pnp_dev_t));
			}
			in.d.idlist.len = i;
			break;
			
			
			default:
			return -EINVAL;
		}
		usercpto (oldval, &in, len);
		return PNP_OK;
	}
	else if (newlen && newval)
	{
		if (newlen > sizeof (struct pnp_sysctl_info))
			len = sizeof (struct pnp_sysctl_info);
		else
			len = newlen;
		usercpfrom (&in, newval, len);
		
		switch (in.comm)
		{
			case PNP_SYSCTL_STARTCONFIG:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_WAITING)
				return PNP_ERR;
			if (d->l.k.driver != NULL)
			{
				de.type = PNP_DRV_RECONFIG;
				if (d->l.k.driver->event (d, &de))
					return 1;
			}
			d->flags |= PNP_DEV_WAITING;
			return PNP_OK;
			
			case PNP_SYSCTL_DONECONFIG:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_WAITING && d->l.k.driver != NULL)
			{
				de.type = PNP_DRV_CONFIG;
				d->l.k.driver->event (d, &de);
			}
			d->flags &= ~PNP_DEV_WAITING;
			return PNP_OK;
			
			case PNP_SYSCTL_CONFIG:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.config.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_LOCK)
				return PNP_ERR;
			if (d->l.k.driver && d->l.k.driver->flags & PNP_DRV_LOCK)
				return PNP_ERR;
			r_tmp = NULL;
			for (r = in.d.config.r, i = 0; r != NULL; r = q, i++)
			{
				if (r_tmp == NULL)
					r_tmp = rk = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
				else
					r_tmp = r_tmp->next = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
				usercpfrom (r_tmp, r, sizeof (struct pnp_resource));
				q = r_tmp->next;
			}
			r_tmp->next = NULL;
			hdl_e.type = PNP_HDL_CONFIG;
			hdl_e.data.config.num_res = i;
			hdl_e.data.config.res = rk;
			d->l.k.handler->event (d, &hdl_e);
			for (r = d->res; r != NULL; r = q)
			{
				q = r->next;
				kfree (r);
			}
			d->res = rk;
			d->config_num = in.d.config.config_num;
			if (d->l.k.driver != NULL)
			{
				de.type = PNP_DRV_CONFIG;
				d->l.k.driver->event (d, &de);
			}
			break;
			
			case PNP_SYSCTL_DECONFIG:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.config.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_LOCK)
				return PNP_ERR;
			if (d->l.k.driver && d->l.k.driver->flags & PNP_DRV_LOCK)
				return PNP_ERR;
			pnp_device_deconfig (d);
			break;
			
			case PNP_SYSCTL_AUTOCONFIG:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.config.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_LOCK)
				return PNP_ERR;
			if (d->l.k.driver && d->l.k.driver->flags & PNP_DRV_LOCK)
				return PNP_ERR;
			pnp_device_config (d);
			break;
			
			case PNP_SYSCTL_SETDRIVER:
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->struct_serial == in.d.setdriver.dev_num)
					break;
			if (d == NULL)
				return PNP_ERR;
			if (d->flags & PNP_DEV_LOCK)
				return PNP_ERR;
			if (d->l.k.driver && d->l.k.driver->flags & PNP_DRV_LOCK)
				return PNP_ERR;
			
			if (in.d.setdriver.drv_num == -1)
				dr = NULL;
			else if (in.d.setdriver.drv_num == -2)
			{
				d->flags &= ~PNP_DEV_NOAUTO;
				return 0;
			}
			else
			{
				for (dr = pnp_drivers; dr != NULL; dr = dr->next)
					if (dr->struct_serial == in.d.setdriver.drv_num)
						break;
				if (dr == NULL || dr->flags & PNP_DRV_INUSE)
					return PNP_ERR;
			}
			
			if (d->l.k.driver)
			{
				de.type = PNP_DRV_DISABLE;
				if (d->l.k.driver->event (d, &de))
					return PNP_ERR;
			}
			
			pnp_set_driver (d, dr);
			break;
			
			default:
			return -EINVAL;
		}
	}
	
	return -EINVAL;
}
	
static int __do_print (char **tbuf, int *len, char *fmt, ...)
{
	char buf[256];
	va_list v;
	int i;
	
	va_start (v, fmt);
	i = vsprintf (buf, fmt, v);
	va_end (v);
	
	if (i > *len)
	{
		memcpy (*tbuf, buf, *len);
		*len = 0;
		return -ENOMEM;
	}
	memcpy (*tbuf, buf, i);
	*len -= i;
	*tbuf += i;
	return 0;
}

#define do_print(tbuf,len,fmt) {if (__do_print (&tbuf, &len, fmt)) \
	{usercpto (buffer, buff, b-buff); *lenp = b-buff; filp->f_pos += (b-buff); return 0;}}
#define do_print1(tbuf,len,fmt,a1) {if (__do_print (&tbuf, &len, fmt,a1)) \
	{usercpto (buffer, buff, b-buff); *lenp = b-buff; filp->f_pos += (b-buff); return 0;}}
#define do_print2(tbuf,len,fmt,a1,a2) {if (__do_print (&tbuf, &len, fmt,a1,a2)) \
	{usercpto (buffer, buff, b-buff); *lenp = b-buff; filp->f_pos += (b-buff); return 0;}}
#define do_print3(tbuf,len,fmt,a1,a2,a3) {if (__do_print (&tbuf, &len, fmt,a1,a2,a3)) \
	{usercpto (buffer, buff, b-buff); *lenp = b-buff; filp->f_pos += (b-buff); return 0;}}

int pnp_sysctl_prochandler (ctl_table *ctl, int write, struct file *filp,
	void *buffer, size_t *lenp)
{
	int len;
	struct pnp_device *d;
	struct pnp_resource *r;
	char *b;
	char buff[4096];
	
	pnp_check_devices ();
	
	if (write)
		return -EPERM;
	if ((*lenp == 0) || (filp->f_pos != 0))
	{
		*lenp = 0;
		return 0;
	}
	
	len = *lenp;
	if (len > 4096)
		len = 4096;
	b = buff;
	
	for (d = pnp_devices; d != NULL; d = d->l.k.next)
	{
		do_print2 (b, len, "%s/%s:\n", d->name_up, d->name);
		if (d->flags & PNP_DEV_WAITING)
			do_print (b, len, " [waiting]");
		if (d->flags & PNP_DEV_LOCK)
			do_print (b, len, " [locked]");
		if (d->flags & PNP_DEV_INUSE)
			do_print (b, len, " [in use by legacy]");
		if (d->flags & PNP_DEV_NOAUTO)
			do_print (b, len, " [no auto driver-assign]");
		if (d->flags != 0)
			do_print (b, len, "\n");
		if (d->l.k.driver != NULL)
			do_print1 (b, len, " Driver: %s\n", d->l.k.driver->name);
		if (d->res != NULL)
		{
			for (r = d->res; r != NULL; r = r->next)
				if (r->type == PNP_RES_IO)
					do_print3 (b, len, "  IO 0x%x-0x%x, 0x%x\n",
						r->start, r->end, r->mask);
			for (r = d->res; r != NULL; r = r->next)
				if (r->type == PNP_RES_MEM)
					do_print3 (b, len, "  mem 0x%x-0x%x, 0x%x\n",
						r->start, r->end, r->mask);
			for (r = d->res; r != NULL; r = r->next)
				if (r->type == PNP_RES_IRQ)
					do_print1 (b, len, "  IRQ %d\n",
						r->start);
			for (r = d->res; r != NULL; r = r->next)
				if (r->type == PNP_RES_DMA)
					do_print1 (b, len, "  DMA %d\n",
						r->start);
		}
	}
	usercpto (buffer, buff, b-buff);
	*lenp = b-buff;
	filp->f_pos = 1;
	return 0;
}

/* End of file. */
