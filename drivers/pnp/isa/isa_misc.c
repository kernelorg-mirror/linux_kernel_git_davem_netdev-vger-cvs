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
 * $Id: isa_misc.c,v 1.3 1998-03-29 16:27:09 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>

#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/delay.h>
#include <linux/ioport.h>
#include <linux/malloc.h>

#define _PNP_ISA_MAIN_
#include <asm/pnp-isa.h>

/* Last CSN assigned. Also used to check if any cards have been isolated yet
 * in the readport routine to select the check method. */
unsigned char pnp_isa_csn = 0;

/* Linked list of PnP card structures. */
struct pnp_isa_card *pnp_isa_cardlist = NULL;

/* The current readport */
unsigned short pnp_isa_readport = 0;
unsigned short pnp_isa_readport_fixed = 0;
unsigned char pnp_isa_disable = 0;

/* The current value of the LFSR */
unsigned char pnp_isa_lfsr;

/*extern inline unsigned char resread (void)
{
	ISASEL (ISA_REG_STATUS);
	while (!(ISAIN () & ISA_REG_STATUS_DATA_AVAIL))
		;
	ISASEL (ISA_REG_DATA);
	return ISAIN ();
}*/

/* This function finds a valid read port. It returns the readport it found,
 * or 0 if none could be found. */
unsigned short pnp_isa_find_readport (void)
{
	int i;
	struct pnp_resource r;
	
	if (pnp_isa_disable)
		return 0;
	r.type = PNP_RES_IO;
	r.mask = 0xffff;
	r.flags = 0;
	if (pnp_isa_readport_fixed)
	{
		r.start = r.end = pnp_isa_readport_fixed;
		if (pnp_check_resource (&r, 1))
			return 0;
		
		/* Now, let's test this port. */
		pnp_isa_readport = pnp_isa_readport_fixed;
		ISASEL (ISA_REG_WAKE);
		ISAOUT (0);
		ISASEL (ISA_REG_RDPORT);
		ISAOUT (pnp_isa_readport_fixed >> 2);
		udelay (1000);
		if (pnp_isa_csn > 0 && pnp_isa_cardlist != NULL)	/* We have assigned at least CSN #1 */
		{
			ISASEL (ISA_REG_WAKE);
			ISAOUT (1);
			if (resread () == pnp_isa_cardlist->res1)
				return pnp_isa_readport_fixed;
		}
		else
		{
			if (pnp_isa_isolate_card () == 0)
				return pnp_isa_readport_fixed;
		}
		printk (KERN_WARNING "PnP-ISA: WARNING: unable to use specified readport %d.\n",
			pnp_isa_readport_fixed);
		return 0;
	}
	
	for (i = 0x203; i <= 0x3ff; i += 4)
	{
		r.start = r.end = i;
		if (pnp_check_resource (&r, 1))
			continue;
		
		/* Now, let's test this port. */
		pnp_isa_readport = i;
		ISASEL (ISA_REG_WAKE);
		ISAOUT (0);
		ISASEL (ISA_REG_RDPORT);
		ISAOUT (i >> 2);
		if (pnp_isa_csn > 0 && pnp_isa_cardlist != NULL)	/* We have assigned at least CSN #1 */
		{
			ISASEL (ISA_REG_WAKE);
			ISAOUT (1);
			if (resread () == pnp_isa_cardlist->res1)
				break;
		}
		else
		{
			if (pnp_isa_isolate_card () == 0)
				break;
		}
	}
	if (i <= 0x3ff)
		return i;
	else
		return 0;
}

/* Send the initiation key to the PnP card */
void pnp_isa_initkey (void)
{
	int i;
	
	/* First, write two 0's to ensure the LFSR starts at 0x6a */
	ISASEL (0);
	ISASEL (0);
	pnp_isa_lfsr = 0x6a;
	
	/* Now output 32 of them */
	for (i = 0; i < 32; i++)
	{
		ISASEL (pnp_isa_lfsr);
		pnp_isa_lfsr = (((pnp_isa_lfsr & 1) ^ ((pnp_isa_lfsr >> 1) & 1)) << 7) + (pnp_isa_lfsr >> 1);
	}
}

/* Handle the "pnpisa=" kernel parameter */
void pnp_isa_setup (char *str, int *ints)
{
	if (ints[0] > 0 && ints[1] == 0)
		pnp_isa_disable = 1;
	else if (ints[0] > 0 && ints[1] >= 0x203 && ints[1] <= 0x3ff)
		pnp_isa_readport_fixed = (ints[1] & 0x3fc) | 0x3;
}

void pnp_isa_freechunk (struct pnp_isa_card *c)
{
	struct pnp_isa_device *d, *r;
	struct pnp_res_config *rc, *rcn;
	struct pnp_isa_config *cm, *cmn;
	struct pnp_dev_id *di, *din;
	
	if (c->devices->pnp.name_up != NULL)
		kfree (c->devices->pnp.name_up);
	for (d = c->devices; d != NULL; d = r)
	{
		r = d->next;
		if (d->pnp.name != NULL)
			kfree (d->pnp.name);
		for (cm = d->config_map; cm != NULL; cm = cmn)
		{
			cmn = cm->next;
			kfree (cm);
		}
		for (rc = d->config_l; rc != NULL; rc = rcn)
		{
			rcn = rc->next;
			kfree (rc);
		}
		for (di = d->pnp.id.next; di != NULL; di = din)
		{
			din = di->next;
			kfree (di);
		}
		kfree (d);
	}
	kfree (c);
}

/* End of file. */
