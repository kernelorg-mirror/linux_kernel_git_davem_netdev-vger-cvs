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
 * $Id: resource.c,v 1.3 1998-03-29 16:26:55 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>
#include <linux/pnp-resource.h>

#include <linux/errno.h>
#include <linux/types.h>

#include <linux/ioport.h>
#include <linux/sched.h>
#include <linux/interrupt.h>
#include <asm/dma.h>

#include <linux/malloc.h>

#ifdef HAVE_INITFUNC
#include <linux/init.h>
#else
#define __initfunc(x) x
#endif

struct pnp_resource *kernel_resources = NULL;
static struct pnp_resource *kernel_res_last;

extern int check_irq (unsigned int irqnum);
extern int check_dma (unsigned int dmanum);

#ifdef CONFIG_KERNEL_PNP_RESOURCE
#define MAX_INITRES 64
static struct pnp_resource bootres[MAX_INITRES] __initdata;
static int bootres_offset __initdata = 0;
#endif

/* FIXME Kernel-PnP resources - particularly unregister */

inline int pnp_check_res (struct pnp_resource *r, struct pnp_resource *res, int is_pnp)
{
	if ((r->start & r->mask & res->mask) <=
			(res->end & res->mask & r->mask) &&
		(r->end & r->mask & res->mask) >=
			(res->start & res->mask & r->mask) &&
		!(r->flags & res->flags & PNP_FLG_SHARED) && r->type == res->type)
	{
		if ((r->flags | res->flags) & PNP_FLG_PNPRESERVE && is_pnp != 1)
			return 0;
		else
			return -EBUSY;
	}
	return 0;
}

int pnp_check_resource (struct pnp_resource *r, int is_pnp)
{
	struct pnp_device *dev;
	struct pnp_resource *res;
#ifndef CONFIG_KERNEL_PNP_RESOURCE
	int i;
#endif
	
	for (res = kernel_resources; res != NULL; res = res->next)
		if (pnp_check_res (res, r, is_pnp))
			return -EBUSY;
#ifndef CONFIG_KERNEL_PNP_RESOURCE
	switch (r->type)
	{
		case PNP_RES_IO:
		if (check_region (r->start, (r->end - r->start) + 1))
			return -EBUSY;
		break;
		
		case PNP_RES_IRQ:
		for (i = (r->start & r->mask); i <= (r->end & r->mask); i++)
			if (check_irq (i))
				return -EBUSY;
		break;
		
		case PNP_RES_DMA:
		for (i = (r->start & r->mask); i <= (r->end & r->mask); i++)
			if (check_dma (i))
				return -EBUSY;
		break;
		
		default:
		break;
	}
#endif
	if (is_pnp != 2)
		for (dev = pnp_devices; dev != NULL; dev = dev->l.k.next)
			for (res = dev->res; res != NULL; res = res->next)
				if (pnp_check_res (r, res, 0))
					return -EBUSY;
	return 0;
}

int register_resource (struct pnp_resource *res)
{
	struct pnp_resource *r, *q;
	char *p;
	
#ifdef CONFIG_KERNEL_PNP_RESOURCE
	if (bootres_offset != -1)
	{
		if (bootres_offset >= MAX_INITRES)
		{
			printk (KERN_WARNING "Warning: exceeded maximum pre-kmalloc'd resources\n");
		}
		else
		{
			if (kernel_resources == NULL)
			{
				kernel_resources = kernel_res_last = q =
					&bootres[bootres_offset];
				memcpy (q, res, sizeof (struct pnp_resource));
				q->next = NULL;
				bootres_offset++;
			}
			else
			{
				for (r = kernel_resources; r != NULL; r = r->next)
					if (r->type == res->type && r->end >= res->start &&
				 	r->start <= res->end)
				{
					if (r->owner == res->owner ||
						!strcmp (r->owner, res->owner))
					{
						if (res->start < r->start)
							r->start = res->start;
						if (res->end > r->end)
							r->end = res->end;
						return 0;
					}
					else
						return -EBUSY;
				}
				if (bootres_offset >= MAX_INITRES)
					return -ENOMEM;
				q = &bootres[bootres_offset];
				memcpy (q, res, sizeof (struct pnp_resource));
				q->next = NULL;
				kernel_res_last = kernel_res_last->next = q;
				bootres_offset++;
			}
		}
	}
	else
	{
#endif
	res->next = NULL;
	if (kernel_resources == NULL)
	{
		if ((q = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL)) == NULL)
			return -ENOMEM;
		memcpy (q, res, sizeof (struct pnp_resource));
		if ((p = kmalloc (strlen (q->owner) + 1, GFP_KERNEL)) == NULL)
		{
			kfree (q);
			return -ENOMEM;
		}
		strcpy (p, q->owner);
		q->owner = p;
		
		kernel_resources = kernel_res_last = q;
	}
	else
	{
		for (r = kernel_resources; r != NULL; r = r->next)
			if (r->type == res->type && r->end >= res->start &&
			 	r->start <= res->end)
			{
				if (r->owner == res->owner ||
					!strcmp (r->owner, res->owner))
				{
					if (res->start < r->start)
						r->start = res->start;
					if (res->end > r->end)
						r->end = res->end;
					return 0;
				}
				else
					return -EBUSY;
			}
		if ((q = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL)) == NULL)
			return -ENOMEM;
		memcpy (q, res, sizeof (struct pnp_resource));
		if ((p = kmalloc (strlen (q->owner) + 1, GFP_KERNEL)) == NULL)
		{
			kfree (q);
			return -ENOMEM;
		}
		strcpy (p, q->owner);
		q->owner = p;
		kernel_res_last = kernel_res_last->next = q;
	}
	return 0;
#ifdef CONFIG_KERNEL_PNP_RESOURCE
	}
#endif
}

void unregister_resource (struct pnp_resource *res)
{
	struct pnp_resource *r, *q, *s;
	
	if (kernel_resources == NULL)
		return;
	if ((r = kernel_resources)->start == res->start &&
		r->end == res->end && r->mask == res->mask &&
		r->type == res->type)
	{
		r = kernel_resources->next;
		kfree (kernel_resources);
		kernel_resources = r;
		return;
	}
	else
	{
		q = NULL;
		for (r = kernel_resources; r != NULL; r = r->next)
		{
			if (r->start == res->start && r->end == res->end &&
				r->mask == res->mask)
			{
				if (res == kernel_res_last)
					kernel_res_last = q;
				q->next = r->next;
				kfree (res);
				return;
			}
			else if (pnp_check_res (r, res, 1))
			{
				/* Check if we can split */
				if (r->mask != res->mask || (((res->flags | r->flags) & PNP_FLG_MATCHDEVID) &&
					r->dev_id != res->dev_id) ||
					(!((res->flags | r->flags) & PNP_FLG_NOMATCHOWNER) &&
					r->owner != res->owner && strcmp (r->owner, res->owner)))
				{
					printk (KERN_WARNING "Resource manager: attempting to free hole with different params.");
					return;
				}
				if (r->start < res->start && r->end > res->end
					&& r->mask == res->mask)
				{
					/* r wholly contains res */
					/* Split to create s after res, r before res */
					if ((s = kmalloc (sizeof (struct pnp_resource),
						GFP_KERNEL)) == NULL)
					{
						/* Fallback: remove all */
						if (res == kernel_res_last)
							kernel_res_last = q;
						q->next = r->next;
						kfree (res);
						printk (KERN_ERR "Resource manager: Out of memory!");
						return;
					}
					s->mask = r->mask;
					s->owner = r->owner;
					s->dev_id = r->dev_id;
					s->type = r->type;
					s->start = res->end;
					s->end = r->end;
					
					r->end = res->start;
					r->next = s;
					
					s->next = r->next;
					r->next = s;
					return;
				}
				else if (res->start <= r->start && res->end < r->end)
				{
					/* res is (partially) at the beginning of r */
					r->start = res->end;
					if (res->start == r->start)
						return;
				}
				else if (res->start > r->start && res->end >= r->end)
				{
					/* res is (partially) at the end of r */
					r->end = res->start;
					if (res->end == r->end)
						return;
				}
				else if (res->start <= r->start && res->end >= r->end)
				{
					q->next = r->next;
					kfree (r);
				}
			}
			q = r;
		}
		printk (KERN_WARNING "Resource manager: resource not completely freed.");
	}
}

#ifdef CONFIG_KERNEL_PNP_RESOURCE

/* For compatibility */
int check_region (unsigned long from, unsigned long extent)
{
	struct pnp_resource t;
	
	t.type = PNP_RES_IO;
	t.start = from;
	t.end = from + extent;
	t.mask = 0xffff;
	return pnp_check_resource (&t, 0);
}

void request_region (unsigned long from, unsigned long extent, const char *name)
{
	struct pnp_resource t;
	
	t.owner = name;
	t.type = PNP_RES_IO;
	t.start = from;
	t.mask = 0xffff;
	t.end = from + extent;
	t.flags = 0;
	if (register_resource (&t))
		printk (KERN_WARNING "Resource manager: register_resource failed.");
}

void release_region (unsigned long from, unsigned long extent)
{
	struct pnp_resource t;
	
	t.type = PNP_RES_IO;
	t.start = from;
	t.end = from + extent;
	t.flags = PNP_FLG_NOMATCHOWNER;
	unregister_resource (&t);
}

/* FIXME reserve_setup*/
void pnp_reserve_setup (char *str, int *ints)
{
	
}

int request_irq (unsigned int irq, void (*handler)(int, void *, struct pt_regs *),
	unsigned long flags, const char *device, void *dev_id)
{
	struct pnp_resource t;
	int retval;
	
	t.owner = device;
	t.dev_id = dev_id;
	t.type = PNP_RES_IRQ;
	t.start = t.end = irq;
	t.mask = PNP_MASK_IRQ;
	t.flags = 0;
	if (flags & SA_SHIRQ)
		t.flags |= PNP_FLG_SHARED;
	
	if ((retval = register_resource (&t)))
		return retval;
	
	retval = set_irq_handler (irq, handler, flags, device, dev_id);
	
	if (retval)
		unregister_resource (&t);
	
	return retval;
}

void free_irq (unsigned int irq, void *dev_id)
{
	struct pnp_resource t;
	
	t.dev_id = dev_id;
	t.type = PNP_RES_IRQ;
	t.start = t.end = irq;
	t.flags = PNP_FLG_MATCHDEVID | PNP_FLG_NOMATCHOWNER;
	t.mask = PNP_MASK_IRQ;
	set_irq_handler (irq, NULL, 0, NULL, dev_id);
	unregister_resource (&t);
}

int request_dma (unsigned int dmanr, const char *device_id)
{
	struct pnp_resource t;
	
	t.owner = device_id;
	t.type = PNP_RES_DMA;
	t.start = t.end = dmanr;
	t.mask = PNP_MASK_DMA;
	t.flags = 0;
	return register_resource (&t);
}

void free_dma (unsigned int dmanr)
{
	struct pnp_resource t;
	
	t.type = PNP_RES_DMA;
	t.start = t.end = dmanr;
	t.mask = PNP_MASK_DMA;
	t.flags = PNP_FLG_NOMATCHOWNER;
	unregister_resource (&t);
}

#else

#ifndef KERNEL_HAVE_CHECK_IRQ
static void irq_tmp_handler (int irq, void *dev_id, struct pt_regs *r)
{
	return;	
}

int check_irq (unsigned int irq)
{
	if (!request_irq (irq, irq_tmp_handler, 0, "IRQ availability check",
		&irq_tmp_handler))
	{
		free_irq (irq, &irq_tmp_handler);
		return 0;
	}
	else
		return -EBUSY;
}
#endif

#ifndef KERNEL_HAVE_CHECK_DMA
int check_dma (unsigned int dmanr)
{
	if (!request_dma (dmanr, "DMA availability check"))
	{
		free_dma (dmanr);
		return 0;
	}
	return -EBUSY;
}
#endif

#endif /* CONFIG_KERNEL_PNP_RESOURCE */

/* End of file. */
