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
 * $Id: isa_config.c,v 1.4 1998-04-03 20:42:23 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <asm/pnp-isa.h>
#include <asm/io.h>

/*
 *	Set the ISA bus configuration for a PnP card. We know nothing
 *	about drivers, we just program the board up.
 */
 
int pnp_isa_write_config (struct pnp_isa_device *dev, struct pnp_resource *res)
{
	int i, j, k;
	struct pnp_resource *c;
	struct pnp_res_config conf;
	int nmem = 0, nio = 0, nirq = 0, ndma = 0;
	
	for (c = res; c != NULL; c = c->next)
	{
		switch (c->type)
		{
			case PNP_RES_IO:
			conf.io_base_start[nio++] = c->start;
			break;
			
			case PNP_RES_IRQ:
			conf.irq_mask[nirq++] = c->start;
			break;
			
			case PNP_RES_DMA:
			conf.dma_mask[ndma++] = c->start;
			break;
			
			case PNP_RES_MEM:
			conf.mem_base_start[nmem] = c->start;
			conf.mem_base_end[nmem] = c->end;
			
			default:
			break;
		}
	}
	
	pnp_isa_initkey ();
	/* Or should this be -EAGAIN? */
	ISA_RDPORT -ENODEV;
	
	ISASEL (ISA_REG_WAKE);
	ISAOUT (dev->parent->csn);
	ISASEL (ISA_REG_LDN);
	ISAOUT (dev->ldn);
	
	/* Write mem/mem32 */
	for (i = 0; i < 4; i++)
	{
		k = dev->config_map->memmap[i];
		if (!dev->parent->mem32)
		{
			ISASEL (ISA_REG_C_MEM[i]);
			ISAOUT ((conf.mem_base_start[k] >> 16) & 0xff);
			ISASEL (ISA_REG_C_MEM[i] + 1);
			ISAOUT ((conf.mem_base_start[k] >> 8) & 0xff);
			ISASEL (ISA_REG_C_MEM[i] + 2);
			if (ISAIN () & 1)
			{
				ISASEL (ISA_REG_C_MEM[i] + 3);
				ISAOUT (((conf.mem_base_start[k] + conf.mem_len[k]) >> 16) & 0xff);
				ISASEL (ISA_REG_C_MEM[i] + 4);
				ISAOUT (((conf.mem_base_start[k] + conf.mem_len[k]) >> 8) & 0xff);
			}
			else
			{
				ISASEL (ISA_REG_C_MEM[i] + 3);
				ISAOUT ((conf.mem_len[k] >> 16) & 0xff);
				ISASEL (ISA_REG_C_MEM[i] + 4);
				ISAOUT ((conf.mem_len[k] >> 8) & 0xff);
			}
		}
		else
		{
			for (j = 0; j < 4; j++)
			{
				ISASEL (ISA_REG_C_MEM[i] + j);
				ISAOUT ((conf.mem_base_start[k] >> (8 * (3 - j))) & 0xff);
			}
			ISASEL (ISA_REG_C_MEM[i] + 4);
			if (ISAIN () & 1)
				for (j = 0; j < 4; j++)
				{
					ISASEL (ISA_REG_C_MEM[i] + 5 + j);
					ISAOUT (((conf.mem_base_start[k] + conf.mem_len[k]) >> (8 * (3 - j))) & 0xff);
				}
			else
				for (j = 0; j < 4; j++)
				{
					ISASEL (ISA_REG_C_MEM[i] + 5 + j);
					ISAOUT ((conf.mem_len[k] >> (8 * (3 - j))) & 0xff);
				}
		}
	}
	
	/* Write IO */
	for (i = 0; i < 8; i++)
	{
		k = dev->config_map->iomap[i];
		ISASEL (ISA_REG_C_IO[i]);
		ISAOUT ((conf.io_base_start[k] >> 8) & 0xff);
		ISASEL (ISA_REG_C_IO[i] + 1);
		ISAOUT (conf.io_base_start[k] & 0xff);
	}
	
	/* Write IRQs */
	for (i = 0; i < 2; i++)
	{
		ISASEL (ISA_REG_C_INT[i]);
		ISAOUT (conf.irq_mask[i]);
		ISASEL (ISA_REG_C_INT[i] + 1);
		ISAOUT (2);
	}
	
	/* Write DMAs */
	for (i = 0; i < 2; i++)
	{
		ISASEL (ISA_REG_C_DMA[i]);
		ISAOUT (conf.dma_mask[i]);
	}
	
	return 0;
}

/*
 *	Enable a PnP device
 */

void pnp_isa_activate (struct pnp_isa_device *dev, int active, struct pnp_resource *res)
{
	int i, ok;
	struct pnp_resource *r;
	
	ISASEL (ISA_REG_WAKE);
	ISAOUT (dev->parent->csn);
	ISASEL (ISA_REG_LDN);
	ISAOUT (dev->ldn);

	/* Do IO Range Check first */
	if (res != NULL && dev->flags & PNP_ISA_LDFLAGS_IORANGE && active)
	{
		ISASEL (ISA_REG_ACTIVATE);
		ISAOUT (0);
		ISASEL (ISA_REG_IORANGE);
		ISAOUT (0x3);
		ok = 1;
		for (r = res; r != NULL; r = r->next)
			if (r->type == PNP_RES_IO)
			{
				for (i = r->start; i <= r->end; i++)
				{
					if (inb (i) != 0x55)
						break;
				}
				if (i <= r->end)
				{
					ok = 0;
					break;
				}
			}
		if (ok)
		{
			ISASEL (ISA_REG_IORANGE);
			ISAOUT (0x2);
			for (r = res; r != NULL; r = r->next)
				if (r->type == PNP_RES_IO)
				{
					for (i = r->start; i <= r->end; i++)
					{
						if (inb (i) != 0xaa)
							break;
					}
					if (i <= r->end)
					{
						ok = 0;
						break;
					}
				}
		}
		if (!ok)
			printk (KERN_WARNING "Warning: %s/%s fails IO range check.\n",
				dev->pnp.name_up, dev->pnp.name);
	}

	/* Activate the card */
	ISASEL (ISA_REG_ACTIVATE);
	ISAOUT (active);
}

/* End of file. */
