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
 * $Id: isa_isolate.c,v 1.4 1998-04-03 20:42:25 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>
#include <linux/types.h>
#include <linux/ioport.h>
#include <linux/errno.h>
#include <linux/malloc.h>
#include <asm/pnp-isa.h>
#include <linux/delay.h>


/*
 *	Read all the crap out of the ISAPnP configuration table for
 *	a card and stuff it somewhere hopefully useful.
 */
 
 
static struct id_equiv_tbl
{
	__u32 id;
	__u32 id_equiv;
} id_equiv_tbl[] = {
#include "id_equiv.tbl"
	{0,0},
};

static int i, j, k;

static struct pnp_isa_card *card;
static struct pnp_isa_device *dev = NULL;
static struct pnp_isa_config *cmap = NULL;
static struct pnp_res_config *clist = NULL;

static unsigned short len;
static unsigned char ldn = 0, depend = 0;
static char *card_name = NULL;
static int no_config = 0;
static int i_r, i_r2;

#define DF_WARN KERN_WARNING "PnP-ISA: WARNING: config after dependent functions end, not processing\n"
#define FIXED_WARN KERN_WARNING "PnP-ISA: WARNING: max fixed io/mem of %d reached, not processing further items\n", PNP_ISA_MAX_FIXED
#define MEM_WARN KERN_WARNING "PnP-ISA: WARNING: both 24- and 32-bit memory descriptors for same LD\n"

#define CHKTAG(tag,rlen,func) case PNP_ISA_TAG_##tag: if (len < rlen) break; \
	if ((i_r = func ())) {pnp_isa_freechunk (card); return i_r;} break
#define CHKTAG_CONFIG(tag,rlen,func) case PNP_ISA_TAG_##tag: \
	if (len < rlen) break; if (depend) {printk (DF_WARN); break;} \
	no_config = 1; if ((i_r = find_configdev ())) {pnp_isa_freechunk (card); return i_r;} \
	if ((i_r = func ())) {pnp_isa_freechunk (card); return i_r;} break

#define CALC_MAPIO(t) {if (cmap->num_io > 0) k = cmap->iomap[cmap->num_io - 1] + 1; else k = 0; \
	if (cmap->num_fio > 0 && cmap->fiomap[cmap->num_fio - 1] >= k) k = \
		cmap->fiomap[cmap->num_fio - 1] + 1; cmap->##t##map[cmap->num_##t##] = k;}
#define CALC_MAPMEM(t) {if (cmap->num_mem > 0) k = cmap->memmap[cmap->num_mem - 1] + 1; else k = 0; \
	if (cmap->num_fmem > 0 && cmap->fmemmap[cmap->num_fmem - 1] >= k) k = \
		cmap->fmemmap[cmap->num_fmem - 1] + 1; cmap->##t##map[cmap->num_##t##] = k;}

static inline int isolate_io (void)
{
	cmap->ioinfo[cmap->num_io] = resread ();
	len--;
	
	CALC_MAPIO(io);
	
	clist->io_base_start[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->io_base_start[k] += resread () << (8 * i);
	
	clist->io_base_end[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->io_base_end[k] += resread () << (8 * i);
	
	clist->io_base_align[k] = resread ();
	len--;
	
	clist->io_len[k] = resread ();
	len--;
	
	if (cmap->ioinfo[cmap->num_io] & IOTYPE_16BIT)
	{
		clist->io_mask[k] = 0xffff;
	}
	else
	{
		clist->io_mask[k] = 0x1ff;
	}
	cmap->num_io++;
	
	return 0;
}

static inline int isolate_fio (void)
{
	if (cmap->num_fio == PNP_ISA_MAX_FIXED)
	{
		printk (FIXED_WARN);
		return 0;
	}
	CALC_MAPIO(fio);
	clist->io_base_start[k] = clist->io_base_end[k] = resread () + (resread () << 8);
	clist->io_len[k] = resread ();
	clist->io_mask[k] = 0xffff;
	len -= 3;
	cmap->num_fio++;
	
	return 0;
}

static inline int isolate_irq (void)
{
	clist->irq_mask[cmap->num_irq] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->irq_mask[cmap->num_irq] += resread () << (8 * i);
	if (len >= 1)
	{
		cmap->irqtype[cmap->num_irq] = resread ();
		len--;
	}
	else
		cmap->irqtype[cmap->num_irq] = 1;
	cmap->num_irq++;
	
	return 0;
}

static inline int isolate_dma (void)
{
	clist->dma_mask[cmap->num_dma] = resread ();
	cmap->dmatype[cmap->num_dma] = resread ();
	cmap->num_dma++;
	len -= 2;
	
	return 0;
}

static inline int isolate_mem (void)
{
	if (card->mem32 == 2)
	{
		printk (MEM_WARN);
		return 0;
	}
	card->mem32 = 1;
	CALC_MAPMEM(mem);
	
	cmap->meminfo[cmap->num_mem] = resread ();
	len--;
	
	clist->mem_base_start[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->mem_base_start[k] += resread () << (8 * (i + 1));
	
	clist->mem_base_end[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->mem_base_end[k] += resread () << (8 * (i + 1));
	
	clist->mem_base_align[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->mem_base_align[k] += resread () << (8 * i);
	
	clist->mem_len[k] = 0;
	for (i = 0; i < 2; i++, len--)
		clist->mem_len[k] += resread () << (8 * i);
	
	clist->mem_mask[k] = PNP_ISA_MEMMASK24; 
	cmap->num_mem++;
	
	return 0;
}

static inline int isolate_mem32 (void)
{
	if (card->mem32 == 1)
	{
		printk (MEM_WARN);
		return 0;
	}
	card->mem32 = 2;
	CALC_MAPMEM(mem);
	
	cmap->meminfo[cmap->num_mem] = resread ();
	len--;
	
	clist->mem_base_start[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_base_start[k] += resread () << (8 * i);
	
	clist->mem_base_end[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_base_end[k] += resread () << (8 * i);
	
	clist->mem_base_align[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_base_align[k] += resread () << (8 * i);
	
	clist->mem_len[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_len[k] += resread () << (8 * i);
	
	clist->mem_mask[k] = PNP_ISA_MEMMASK32;
	cmap->num_mem++;
	
	return 0;
}

static inline int isolate_fmem32 (void)
{
	if (cmap->num_fmem == PNP_ISA_MAX_FIXED)
	{
		printk (FIXED_WARN);
		return -ENOMEM;
	}
	len--;
	CALC_MAPMEM(fmem);
	
	cmap->fmeminfo[cmap->num_fmem] = resread ();
	
	clist->mem_base_start[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_base_start[k] += resread () << (8 * i);
	clist->mem_base_end[k] = clist->mem_base_start[k];
	
	clist->mem_len[k] = 0;
	for (i = 0; i < 4; i++, len--)
		clist->mem_len[k] += resread () << (8 * i);
	
	clist->mem_mask[k] = PNP_ISA_MEMMASK32;
	cmap->num_fmem++;
	
	return 0;
}

static inline int setup_dev (void)
{
	dev->next = NULL;
	dev->driverproc = dev->driverinfo = NULL;
	dev->parent = card;
	
	dev->config_map = cmap = kmalloc (sizeof (struct pnp_isa_config), GFP_KERNEL);
	dev->config_l = clist = kmalloc (sizeof (struct pnp_res_config), GFP_KERNEL);
	if (cmap == NULL || clist == NULL)
		return -ENOMEM;
	
	dev->pnp.id.next = NULL;
	dev->pnp.id.type = PNP_HDL_ISA;
	dev->pnp.name = NULL;
	dev->pnp.res = NULL;
	
	cmap->next = NULL;
	cmap->priority = PNP_ISA_PRI_NONE;
	cmap->num_io = cmap->num_mem =
		cmap->num_irq = cmap->num_dma =
		cmap->num_fio = cmap->num_fmem = 0;
	clist->next = NULL;
	
	return 0;
}

static inline int find_configdev (void)
{
	if (card->devices == NULL)
	{
		card->devices = dev = kmalloc (sizeof (struct pnp_isa_device),
			GFP_KERNEL);
		memcpy (&dev->pnp.id.t.isa.id, &card->id, 4);
		memcpy (&dev->pnp.id.t.isa.serial, &card->serial, 4);
		if (dev == NULL)
			return -ENOMEM;
		if ((i_r2 = setup_dev ()))
			return i_r2;
		dev->ldn = 0;
		cmap->priority = PNP_ISA_PRI_NONE;
	}
	return 0;
}

static inline int isolate_ldid (void)
{
	no_config = 0;
	if (card->devices == NULL)
	{
		card->devices = dev = kmalloc (sizeof (struct pnp_isa_device),
			GFP_KERNEL);
	}
	else
	{
		for (dev = card->devices; dev->next != NULL;
			dev = dev->next)
			;
		if (cmap != NULL && clist != NULL)
		{
			CALC_MAPIO(io);
			clist->io_mask[k] = 0;
			CALC_MAPMEM(mem);
			clist->mem_mask[k] = 0;
			clist->irq_mask[cmap->num_irq] = 0;
			clist->dma_mask[cmap->num_dma] = 0;
		}
		dev = dev->next = kmalloc (sizeof (struct pnp_isa_device),
			GFP_KERNEL);
	}
	
	if ((i_r2 = setup_dev ()))
		return i_r2;
	
	dev->pnp.id.t.isa.id = 0;
	for (i = 0; i < 4; i++, len--)
		dev->pnp.id.t.isa.id += resread () << (8 * i);
	memcpy (&dev->pnp.id.t.isa.serial, &card->serial, 4);
	
	if (len > 1)
		dev->flags = (resread () << 8) | resread ();
	else if (len > 0)
		dev->flags = resread () << 8;
	else
		dev->flags = 0;
	dev->ldn = ldn++;
	
	return 0;
}

static inline int isolate_cdid (void)
{
	struct pnp_dev_id *idlist;
	
	for (idlist = &dev->pnp.id; idlist->next != NULL;
		idlist = idlist->next)
		;
	
	idlist = idlist->next = kmalloc (sizeof (struct pnp_dev_id),
		GFP_KERNEL);
	if (idlist == NULL)
		return -ENOMEM;
	
	idlist->next = NULL;
	idlist->t.isa.id = 0;
	idlist->type = PNP_HDL_ISA;
	for (i = 0; i < 4; i++, len--)
		idlist->t.isa.id += resread () << (8 * i);
	memcpy (&idlist->t.isa.serial, &card->serial, 4);
	
	return 0;
}

static inline int isolate_depstart (void)
{
	if (dev->config_map->next == NULL && no_config == 0)
	{
		cmap = dev->config_map;
	}
	else if (no_config != 0)
	{
		for (cmap = dev->config_map, clist = dev->config_l;
			cmap->next != NULL && clist->next != NULL;
			cmap = cmap->next, clist = clist->next)
			;
		if (cmap->next != NULL || clist->next != NULL)
			return -ENOMEM;
		CALC_MAPIO(io);
		clist->io_mask[k] = 0;
		CALC_MAPMEM(mem);
		clist->mem_mask[k] = 0;
		clist->irq_mask[cmap->num_irq] = 0;
		clist->dma_mask[cmap->num_dma] = 0;
		cmap = cmap->next = kmalloc (sizeof (struct pnp_isa_config),
			GFP_KERNEL);
		clist = clist->next = kmalloc (sizeof (struct pnp_res_config),
			GFP_KERNEL);
	}
	if (cmap == NULL || clist == NULL)
		return -ENOMEM;
	if (len > 0)
	{
		cmap->priority = resread ();
		len--;
	}
	else
		cmap->priority = PNP_ISA_PRI_ACCEPTABLE;
	
	if (cmap != dev->config_map && dev->config_map->priority == PNP_ISA_PRI_NONE)
	{
		memcpy (cmap, dev->config_map, sizeof (struct pnp_isa_config));
		memcpy (clist, dev->config_l, sizeof (struct pnp_res_config));
	}
	cmap->next = NULL;
	clist->next = NULL;
	cmap->num_io = cmap->num_mem =
		cmap->num_irq = cmap->num_dma =
		cmap->num_fio = cmap->num_fmem = 0;
	no_config = 0;
	
	return 0;
}

/* Isolate a single card */
int pnp_isa_isolate_card (void)
{
	unsigned char name, c1, c2, cont = 1, id[9], b;
	char *tmp;
	int i;
	struct pnp_dev_id *dev_id, *dev_id2;
	
	pnp_isa_lfsr = 0x6a;
	ISASEL (ISA_REG_WAKE);
	ISAOUT (0);
	/* Read the isolation register */
	ISASEL (ISA_REG_ISOLATE);
	
	udelay (750);		/* +250 = initial 1000. */
	for (i = 0; i < 9; i++)
	{
		id[i] = 0;
		for (j = 0; j < 8; j++)
		{
			b = 0;
			udelay (250);
			c1 = ISAIN ();
			udelay (250);
			c2 = ISAIN ();
			if (c1 == 0x55 && c2 == 0xaa)
				b = 1;
			id[i] += b << j;
			if (i < 8)
				pnp_isa_lfsr = (((pnp_isa_lfsr & 1) ^
					((pnp_isa_lfsr >> 1) & 1) ^ (b)) << 7) +
					(pnp_isa_lfsr >> 1);
		}
	}
	if (id[8] != pnp_isa_lfsr)
		return -ENODEV;
	ISASEL (ISA_REG_CSN);
	ISAOUT (++pnp_isa_csn);
	
	/* Allocate the PnP structures */
	if (pnp_isa_cardlist == NULL)
		card = pnp_isa_cardlist = kmalloc (sizeof (struct pnp_isa_card),
			GFP_KERNEL);
	else
	{
		for (card = pnp_isa_cardlist; card->next != NULL; card = card->next)
			;
		card = card->next = kmalloc (sizeof (struct pnp_isa_card),
			GFP_KERNEL);
	}
	if (card == NULL)
		return -ENOMEM;
	card->next = NULL;
	memcpy (&card->id, &id[0], 4);
	memcpy (&card->serial, &id[4], 4);
	card->csn = pnp_isa_csn;
	card->mem32 = 0;
	card->devices = NULL;
	ldn = 0; 
	
	ISASEL (ISA_REG_WAKE);
	ISAOUT (pnp_isa_csn);
	c1 = resread ();
	card->res1 = c1;
	if (c1 != id[0])
		goto broken_read;
	for (i = 1; i < 9; i++)		/* Skip the card ID */
		resread ();
	
	do
	{
		c1 = resread ();
	broken_read:
		if (!(c1 & 0x80))
		{
			/* Small resource tag */
			len = c1 & 7;
			name = (c1 >> 3) & 15;
		}
		else
		{
			/* Large resource tag */
			name = c1;
			len = resread ();
			len += resread () << 8;
		}
		
		switch (name)
		{
			case PNP_ISA_TAG_LDID:
			if (len < 4)
				break;
			depend = 0;
			isolate_ldid ();
			break;

			CHKTAG(CDID,4,isolate_cdid);

			CHKTAG_CONFIG(IO,7,isolate_io);
			CHKTAG_CONFIG(IO_FIXED,3,isolate_fio);
			CHKTAG_CONFIG(IRQ,2,isolate_irq);
			CHKTAG_CONFIG(DMA,2,isolate_dma);
			CHKTAG_CONFIG(MEM,9,isolate_mem);
			CHKTAG_CONFIG(MEM32,17,isolate_mem32);
			CHKTAG_CONFIG(MEM32_FIXED,9,isolate_fmem32);

			case PNP_ISA_TAG_DEP_START:
			if (depend)
			{
				printk (DF_WARN);
				break;
			}
			isolate_depstart ();
			break;
			
			case PNP_ISA_TAG_DEP_END:
			depend = 1;
			break;
			
			case PNP_ISA_TAG_END:
			cont = 0;
			break;
			
			case PNP_ISA_TAG_ID_ANSI:
			/* Print card names */
			if (ldn == 0)
			{
				tmp = kmalloc (len + 1, GFP_KERNEL);
				if (tmp == NULL)
					break;
				for (i = 0; len > 0; i++, len--)
					tmp[i] = resread ();
				tmp[i] = 0;
				printk (KERN_INFO "  Found card '%s'\n", tmp);
				card_name = tmp;
			}
			else if (dev->pnp.name == NULL)
			{
				tmp = kmalloc (len + 1, GFP_KERNEL);
				if (tmp == NULL)
					break;
				for (i = 0; len > 0; i++, len--)
					tmp[i] = resread ();
				tmp[i] = 0;
				dev->pnp.name = tmp;
			}
			break;
			
			case PNP_ISA_TAG_ID_UNICODE:
			break;
		}
	} while (cont);
	
	if (card->devices == NULL)
		return 0;
	for (dev = card->devices; dev != NULL; dev = dev->next)
	{
		/* Hacks - AWE32 or AWE64 */
		if (dev->pnp.id.t.isa.id == PNP_EISAID('C','T','L',0x0021)
			|| dev->pnp.id.t.isa.id == PNP_EISAID('C','T','L',0x0022)
			|| dev->pnp.id.t.isa.id == PNP_EISAID('C','T','L',0x0023))
		{
			for (cmap = dev->config_map, clist = dev->config_l; cmap != NULL; cmap = cmap->next,
				clist = clist->next)
			{
				cmap->num_io = 3;
				cmap->ioinfo[1] =
					cmap->ioinfo[2] =
					cmap->ioinfo[0];
				cmap->iomap[1] = 1;
				cmap->iomap[2] = 2;
				clist->io_mask[1] = clist->io_mask[2] =
					clist->io_mask[0] = 0xffff;
				clist->io_base_align[1] =
					clist->io_base_align[2] =
					clist->io_base_align[0];
				clist->io_base_start[1] =
					clist->io_base_start[0] + 0x400;
				clist->io_base_start[2] =
					clist->io_base_start[0] + 0x800;
				clist->io_base_end[1] =
					clist->io_base_end[0] + 0x400;
				clist->io_base_end[2] =
					clist->io_base_end[0] + 0x800;
				clist->io_len[1] = clist->io_len[2] =
					clist->io_len[0];
				clist->io_mask[3] = 0;
			}
		}
		
		dev->pnp.name_up = card_name;
		dev->pnp.flags = 0;
		
		/* Check for equivalent IDs */
		for (i = 0; id_equiv_tbl[i].id != 0; i++)
		{
			for (dev_id = &dev->pnp.id; dev_id != NULL; dev_id = dev_id->next)
				if (dev_id->t.isa.id == id_equiv_tbl[i].id)
					break;
			if (dev_id == NULL)
				continue;
			for (dev_id2 = &dev->pnp.id; dev_id2 != NULL; dev_id = dev_id2, dev_id2 = dev_id2->next)
				if (dev_id->t.isa.id == id_equiv_tbl[i].id_equiv)
					break;
			if (dev_id2 == NULL)
			{
				/* Add it */
				dev_id = dev_id->next = kmalloc (sizeof (struct pnp_dev_id), GFP_KERNEL);
				dev_id->next = NULL;
				dev_id->type = PNP_HDL_ISA;
				dev_id->t.isa.id = id_equiv_tbl[i].id_equiv;
				dev_id->t.isa.serial = dev->pnp.id.t.isa.serial;
			}
		}
		
		pnp_register_device (&dev->pnp, 1);
	}
	
	return 0;
}

/* End of file. */
