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
 * $Id: config.c,v 1.2 1998-03-29 16:26:46 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>
#include <linux/pnp-boot.h>

#include <linux/stddef.h>
#include <linux/errno.h>

#include <linux/kernel.h>
#include <linux/malloc.h>

static int add_device (struct pnp_device *d, struct pnp_driver *dr);

static int can_config = 0;

/* PnP configuration stuff */

/* Check if we can add any devices. */
void pnp_check_devices (void)
{
	struct pnp_device *d;
	struct pnp_driver *dr;
	struct pnp_resource *r;
	
	/* First, check if any devices have been snatched up by a legacy
	 * driver. */
	for (d = pnp_devices; d != NULL; d = d->l.k.next)
	{
		d->flags &= ~PNP_DEV_INUSE;
		if (d->res != NULL && d->l.k.driver == NULL)
		{
			for (r = d->res; r != NULL; r = r->next)
				if (pnp_check_resource (r, 2))
				{
					d->flags |= PNP_DEV_INUSE;
					break;
				}
		}
	}
	
	/* Check first for "vital" devices */
	for (dr = pnp_drivers; dr != NULL; dr = dr->next)
	{
		if (!(dr->flags & PNP_DRV_INUSE) && dr->flags & PNP_DRV_VITAL)
		{
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->l.k.driver == NULL && !pnp_cmp_devt (&dr->id, &d->id) &&
					!(d->flags & PNP_DEV_INUSE) && !(d->flags & PNP_DEV_NOAUTO))
				{
					pnp_device_deconfig (d);
					add_device (d, dr);
				}
		}
	}
	/* Now normal devices */
	for (dr = pnp_drivers; dr != NULL; dr = dr->next)
	{
		if (!(dr->flags & PNP_DRV_INUSE))
		{
			for (d = pnp_devices; d != NULL; d = d->l.k.next)
				if (d->l.k.driver == NULL && !pnp_cmp_devt (&dr->id, &d->id) &&
					!(d->flags & PNP_DEV_INUSE) && !(d->flags & PNP_DEV_NOAUTO))
				{
					pnp_device_deconfig (d);
					add_device (d, dr);
				}
		}
	}
}

int pnp_set_driver (struct pnp_device *d, struct pnp_driver *dr)
{
	pnp_device_deconfig (d);
	d->l.k.driver = dr;
	
	d->flags |= PNP_DEV_NOAUTO;
	if (dr != NULL)
		return add_device (d, dr);
	else
		return 0;
}

static int add_device (struct pnp_device *d, struct pnp_driver *dr)
{
	struct pnp_drv_event e;
	int retval;
	
	if (!can_config)
		return -EAGAIN;
	
	if (d->flags & PNP_DEV_WAITING)
		return -EBUSY;
	
	if (dr == NULL)
		return 0;
	
	if ((retval = pnp_device_config (d)))
		return retval;
	
	e.type = PNP_DRV_ALLOC;
	if (dr->event (d, &e))
		return -EBUSY;
	d->l.k.driver = dr;
	
	return 0;
}

int pnp_device_config (struct pnp_device *d)
{
	struct pnp_hdl_event e;
	int i, j, k = 0;
	struct pnp_resource r, *r_first, *r_last, *r_old, *r_t, *r_q;
	int num_res = 0;
	struct pnp_res_config *c = NULL, conf;
	int fail = 0;
	struct pnp_bootinfo_data *bid;
	
	if (d->flags & PNP_DEV_INUSE || d->flags & PNP_DEV_LOCK)
		return -EBUSY;
	if (d->l.k.driver != NULL && d->l.k.driver->flags & PNP_DRV_LOCK)
		return -EBUSY;
	
	if (d->l.k.handler == NULL)
		return -EIO;
	
#if defined(CONFIG_KERNELD) && defined(CONFIG_PNP_SYSCTL)
	/* Check if we can configure it using the kerneld user-space daemon */
	if (pnp_kdconfig (d) == 0)
		return 0;
#endif
	
	/* Stop the pnp_check_resource from detecting possible conflicting
	 * configurations with our current configuration */
	r_old = d->res;
	d->res = NULL;
	
	/* Get the possible configurations for the device */
	/* NOTE: Higher priority configurations are assumed to be returned
	 * first. */
	e.type = PNP_HDL_GETCONFIG;
	e.data.getconfig = NULL;
	d->l.k.handler->event (d, &e);
	if (e.data.getconfig == NULL)
	{
		printk (KERN_WARNING "Warning: getconfig returns NULL\n");
		return -EIO;
	}
	
#ifdef CONFIG_PNP_BLDCONFIG
	/* We have bootinfo data to contend with */
	if (d->bid != NULL)
	{
		for (bid = d->bid; bid != NULL; bid = bid->next)
		{
			num_res = 0;
			/* Find the config */
			if (bid->config_num == -1)
			{
				fail = 2;
				break;
			}
			for (c = e.data.getconfig, k = 0; c != NULL && k != bid->config_num;
				c = c->next, k++)
				;
			if (c == NULL)
				continue;
			fail = 0;
			/* Check the IOs */
			r.type = PNP_RES_IO;
			for (i = 0; i < PNPRES_NUM_IO; i++)
			{
				if (c->io_mask[i] == 0)
					break;
				if (bid->io[i] != -1)
				{
					r.start = j = bid->io[i];
					r.end = j + (c->io_len[i] - 1);
					r.mask = c->io_mask[i];
					if (pnp_check_resource (&r, 1))
					{
						/* Failure */
						fail = 1;
						break;
					}
				}
				else
				{
					for (j = c->io_base_start[i]; j <= c->io_base_end[i];
						j += c->io_base_align[i])
					{
						r.start = j;
						r.end = j + (c->io_len[i] - 1);
						r.mask = c->io_mask[i];
						if (!pnp_check_resource (&r, 1))
							break;
					}
					if (j > c->io_base_end[i])
					{	
						/* Failure */
						fail = 1;
						break;
					}
				}
				/* Success */
				conf.io_base_start[i] = j;
				num_res++;
			}
			if (fail)
				continue;
			/* Check the Mems */
			r.type = PNP_RES_MEM;
			for (i = 0; i < PNPRES_NUM_MEM; i++)
			{
				if (c->mem_mask[i] == 0)
					break;
				if (bid->mem[i] != -1)
				{
					r.start = j = bid->mem[i];
					r.end = j + (c->mem_len[i] - 1);
					r.mask = c->mem_mask[i];
					if (pnp_check_resource (&r, 1))
					{
						/* Failure */
						fail = 1;
						break;
					}
				}
				else
				{
					for (j = c->mem_base_start[i]; j <= c->mem_base_end[i];
						j += c->mem_base_align[i])
					{
						r.start = j;
						r.end = j + (c->mem_len[i] - 1);
						r.mask = c->mem_mask[i];
						if (!pnp_check_resource (&r, 1))
							break;
					}
					if (j > c->mem_base_end[i])
					{	
						/* Failure */
						fail = 1;
						break;
					}
				}
				/* Success */
				conf.mem_base_start[i] = j;
				num_res++;
			}
			if (fail)
				continue;
			/* Check the IRQs */
			r.type = PNP_RES_IRQ;
			for (i = 0; i < PNPRES_NUM_IRQ; i++)
			{
				if (c->irq_mask[i] == 0)
					break;
				if (bid->irq[i] != -1)
				{
					r.start = r.end = j = bid->irq[i];
					r.mask = ~0;
					if (pnp_check_resource (&r, 1))
					{
						/* Failure */
						fail = 1;
						break;
					}
				}
				else
				{
					for (j = 0; j < PNPSYS_NUM_IRQ; j++)
					{
						if (c->irq_mask[i] & (1 << j))
						{
							r.start = r.end = j;
							r.mask = ~0;
							if (!pnp_check_resource (&r, 1))
								break;
						}
					}
					if (j >= PNPSYS_NUM_IRQ)
					{	
						/* Failure */
						fail = 1;
						break;
					}
				}
				/* Success */
				conf.irq_mask[i] = j;
				num_res++;
			}
			if (fail)
				continue;
			/* Check the DMAs */
			r.type = PNP_RES_DMA;
			for (i = 0; i < PNPRES_NUM_DMA; i++)
			{
				if (c->dma_mask[i] == 0)
					break;
				if (bid->dma[i] != -1)
				{
					r.start = r.end = j = bid->dma[i];
					r.mask = ~0;
					if (pnp_check_resource (&r, 1))
					{
						/* Failure */
						fail = 1;
						break;
					}
				}
				else
				{
					for (j = 0; j < PNPSYS_NUM_DMA; j++)
					{
						if (c->dma_mask[i] & (1 << j))
						{
							r.start = r.end = j;
							r.mask = ~0;
							if (!pnp_check_resource (&r, 1))
								break;
						}
					}
					if (j >= PNPSYS_NUM_DMA)
					{	
						/* Failure */
						fail = 1;
						break;
					}
				}
				/* Success */
				conf.dma_mask[i] = j;
				num_res++;
			}
			if (!fail)
				break;
		}
	}
	else
		fail = 1;
	if (fail == 1)
	{	/* bad indentation here, but it keeps it readable */
#endif /* CONFIG_PNP_BLDCONFIG */

	/* Use the first one that works */
	for (c = e.data.getconfig, k = 0; c != NULL; c = c->next, k++)
	{
		fail = 0;
		num_res = 0;
		r.type = PNP_RES_IO;
		for (i = 0; i < PNPRES_NUM_IO; i++)
		{
			if (c->io_mask[i] == 0)
				break;
			for (j = c->io_base_start[i]; j <= c->io_base_end[i]; j += c->io_base_align[i])
			{
				r.start = j;
				r.end = j + (c->io_len[i] - 1);
				r.mask = c->io_mask[i];
				if (!pnp_check_resource (&r, 1))
					break;
			}
			if (j > c->io_base_end[i])
			{
				/* Failure */
				fail = 1;
				break;
			}
			/* Success */
			conf.io_base_start[i] = j;
			num_res++;
		}
		if (fail)
			continue;
		r.type = PNP_RES_MEM;
		for (i = 0; i < PNPRES_NUM_MEM; i++)
		{
			if (c->mem_mask[i] == 0)
				break;
			for (j = c->mem_base_start[i]; j <= c->mem_base_end[i];
				j += c->mem_base_align[i])
			{
				r.start = j;
				r.end = j + c->mem_len[i];
				r.mask = c->mem_mask[i];
				if (!pnp_check_resource (&r, 1))
					break;
			}
			if (j > c->mem_base_end[i])
			{
				/* Failure */
				fail = 1;
				break;
			}
			/* Success */
			conf.mem_base_start[i] = j;
			num_res++;
		}
		if (fail)
			continue;
		r.type = PNP_RES_IRQ;
		for (i = 0; i < PNPRES_NUM_IRQ; i++)
		{
			if (c->irq_mask[i] == 0)
				break;
			for (j = 0; j < PNPSYS_NUM_IRQ; j++)
			{
				if (c->irq_mask[i] & (1 << j))
				{
					r.start = r.end = j;
					r.mask = ~0;
					if (!pnp_check_resource (&r, 1))
						break;
				}
			}
			if (j >= PNPSYS_NUM_IRQ)
			{
				/* Failure */
				fail = 1;
				break;
			}
			/* Success */
			conf.irq_mask[i] = j;
			num_res++;
		}
		if (fail)
			continue;
		r.type = PNP_RES_DMA;
		for (i = 0; i < PNPRES_NUM_DMA; i++)
		{
			if (c->dma_mask[i] == 0)
				break;
			for (j = 0; j < PNPSYS_NUM_DMA; j++)
			{
				if (c->dma_mask[i] & (1 << j))
				{
					r.start = r.end = j;
					r.mask = ~0;
					if (!pnp_check_resource (&r, 1))
						break;
				}
			}
			if (j >= PNPSYS_NUM_DMA)
			{
				/* Failure */
				fail = 1;
				break;
			}
			/* Success */
			conf.dma_mask[i] = j;
			num_res++;
		}
		if (fail)
			continue;
		/* Success! */
		break;
	}
#ifdef CONFIG_PNP_BLDCONFIG
	}
#endif
	
	/* Did we find a configuration? */
	if (fail)
	{
		if (fail != 2)
			printk (KERN_INFO "PnP [config.c]: unable to configure device '%s' (%d)\n",
				d->name == NULL ? "<unknown>" : d->name, d->struct_serial);
		d->res = r_old;
		return -EIO;
	}
	
	/* Build a linked list of pnp_resource for the device */
	r_first = r_last = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
	if (r_first == NULL)
	{
		d->res = r_old;
		return -ENOMEM;
	}
	for (i = 0; i < PNPRES_NUM_IO; i++)
	{
		if (c->io_mask[i] == 0)
			break;
		
		r_last->type = PNP_RES_IO;
		r_last->start = conf.io_base_start[i];
		r_last->end = (r_last->start + c->io_len[i]) - 1;
		r_last->mask = c->io_mask[i];
		r_last = r_last->next = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
	}

	for (i = 0; i < PNPRES_NUM_MEM; i++)
	{
		if (c->mem_mask[i] == 0)
			break;
		
		r_last->type = PNP_RES_MEM;
		r_last->start = conf.mem_base_start[i];
		r_last->end = r_last->start + c->mem_len[i];
		r_last->mask = c->mem_mask[i];
		r_last = r_last->next = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
	}

	for (i = 0; i < PNPRES_NUM_IRQ; i++)
	{
		if (c->irq_mask[i] == 0)
			break;
		
		r_last->type = PNP_RES_IRQ;
		r_last->start = r_last->end = conf.irq_mask[i];
		r_last->mask = PNP_MASK_IRQ;
		r_last = r_last->next = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
	}

	for (i = 0; i < PNPRES_NUM_DMA; i++)
	{
		if (c->dma_mask[i] == 0)
			break;
		
		r_last->type = PNP_RES_DMA;
		r_last->start = r_last->end = conf.dma_mask[i];
		r_last->mask = PNP_MASK_DMA;
		r_last = r_last->next = kmalloc (sizeof (struct pnp_resource), GFP_KERNEL);
	}
	r_last->next = NULL;
	
	/* Now we have a linked list of the resources */
	e.type = PNP_HDL_CONFIG;
	e.data.config.num_res = num_res;
	e.data.config.res = r_first;
	if (d->l.k.handler->event (d, &e))
	{
		for (r_t = r_first; r_t != NULL; r_t = r_q)
		{
			r_q = r_t->next;
			kfree (r_t);
		}
		d->res = r_old;
		return -EIO;
	}
	
	d->res = r_first;
	d->config_num = k;
	
	for (r_t = r_old; r_t != NULL; r_t = r_q)
	{
		r_q = r_t->next;
		kfree (r_t);
	}
	for (r_t = r_first; r_t != NULL; r_t = r_t->next)
	{
		r_t->flags = 0;
	}
	
	return 0;
}

void pnp_device_deconfig (struct pnp_device *d)
{
	struct pnp_hdl_event e;
	struct pnp_drv_event de;
	struct pnp_resource *r, *r_q;
	
	if (d->l.k.driver != NULL)
	{
		de.type = PNP_DRV_DISABLE;
		d->l.k.driver->event (d, &de);
	}
	e.type = PNP_HDL_DISABLE;
	if (!d->l.k.handler->event (d, &e))
	{
		for (r = d->res; r != NULL; r = r_q)
		{
			r_q = r->next;
			kfree (r);
		}
		d->res = NULL;
	}
}

void pnp_initdevices (void)
{
	can_config = 1;
	pnp_check_devices ();
}

/* End of file. */
