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
 * $Id: pnp-boot.h,v 1.2 1998-03-29 16:17:12 alan Exp $
 */

#ifndef _LINUX_PNP_BOOT_H_
#define _LINUX_PNP_BOOT_H_

#include <linux/pnp.h>

extern unsigned long pnpinfo_start;
extern unsigned long pnpinfo_end;

enum pnp_boot_token
{
	PNP_BTOK_VERSION = 0,
	PNP_BTOK_SLCT_DEV,
	PNP_BTOK_SLCT_SPECDEV,	/* compares serial ID as well */
	PNP_BTOK_CNUM,
	PNP_BTOK_CONFIG,
	PNP_BTOK_NO_CONFIG,	/* No data */
	PNP_BTOK_FALLBACK,
	PNP_BTOK_END,		/* No data */
};

#define PNP_BOOT_VERSION 1

union pnp_btok
{
	struct
	{
		char signature[3];	/* 'PnP' */
		unsigned char ver;
	} version;
	pnp_dev_t slct_dev;
	int cnum;
	struct
	{
		int conf_type : 2;
#define CT_IO 0
#define CT_IRQ 1
#define CT_DMA 2
#define CT_MEM 3
		int conf_num : 6;
		__u32 config;
	} config;
	int fallback_priority;
};

struct pnp_bootinfo_data
{
	struct pnp_bootinfo_data *next;
	
	int io[PNPRES_NUM_IO];
	int irq[PNPRES_NUM_IRQ];
	int dma[PNPRES_NUM_DMA];
	int mem[PNPRES_NUM_MEM];
	int config_num;
	int priority;
};

#endif /* _LINUX_PNP_BOOT_H_ */

/* End of file. */
