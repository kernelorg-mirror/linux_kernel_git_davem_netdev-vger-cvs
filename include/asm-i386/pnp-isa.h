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
 * $Id: pnp-isa.h,v 1.2 1998-04-03 20:47:10 alan Exp $
 */

#ifndef _ASMI386_PNP_ISA_H_
#define _ASMI386_PNP_ISA_H_

#include <linux/pnp.h>
#include <linux/delay.h>

enum pnp_isa_event
{
	PNP_EVNT_RECONFIG = 0,
};

/* Structures */
struct pnp_isa_card
{
	int struct_serial_pnpdev;	/* pnp_device->struct_serial */
	unsigned char csn;
	/* Internally used to verify read ports - the first byte of resource
	   data read from the card */
	unsigned char res1;
	
	__u32 id, serial;
	
	unsigned char mem32;
	
	struct pnp_isa_device *devices;
	
	struct pnp_isa_card *next;
};

struct pnp_isa_device
{
	struct pnp_isa_card *parent;
	struct pnp_device pnp;
	
	unsigned char ldn;
	struct pnp_isa_config *config_map;
	struct pnp_res_config *config_l;
	
	/* The actual configuration */
	unsigned short iobase[8];
	unsigned long mem[4];
	unsigned char irq[2], dma[2];
	
	/* Compatbility */
	void (*driverproc)(enum pnp_isa_event e, unsigned long data,
		struct pnp_isa_device *dev);
	void *driverinfo;
	
	unsigned short flags;
#define PNP_ISA_LDFLAGS_IORANGE 0x8000
	
	struct pnp_isa_device *next;
};

enum pnp_isa_config_priority
{
	PNP_ISA_PRI_PREFERRED = 0,
	PNP_ISA_PRI_ACCEPTABLE = 1,
	PNP_ISA_PRI_FUNCTIONAL = 2,
	PNP_ISA_PRI_NONE = 3,
};

#define PNP_ISA_MAX_FIXED 4
struct pnp_isa_config
{
	int num_io, num_fio, num_mem, num_fmem, num_irq, num_dma;
	enum pnp_isa_config_priority priority;
	/* Up to 8 I/O configurations */
	unsigned char iomap[8];
	unsigned char ioinfo[8];
#define IOTYPE_16BIT 1	/* Otherwise 9-bit decode */
	/* Up to MAX_FIXED fixed I/O slots */
	unsigned char fiomap[PNP_ISA_MAX_FIXED];
	/* Up to 4 memory map configurations - but either all are 16-bit or
	 * all are 32-bit */
	unsigned char memmap[4];
	unsigned char meminfo[4];
#define MEMTYPE_WRITEABLE 0x1
#define MEMTYPE_CACHEABLE 0x2
#define MEMTYPE_LEN_HIGHADDR 0x4
#define MEMTYPE_CTL_MASK 0x18
#define MEMTYPE_CTL_8BIT (0 << 3)
#define MEMTYPE_CTL_16BIT (1 << 3)
#define MEMTYPE_CTL_8BIT16BIT (2 << 3)
#define MEMTYPE_CTL_32BIT (3 << 3)
#define MEMTYPE_SHADOWABLE 0x20
#define MEMTYPE_EXPANSION_ROM 0x40
	/* Up to MAX_FIXED fixed memory slots */
	unsigned char fmemmap[PNP_ISA_MAX_FIXED];
	unsigned char fmeminfo[PNP_ISA_MAX_FIXED];
	/* Up to 2 IRQ configurations */
	unsigned char irqtype[2];
#define IRQTYPE_HIGH_EDGE 0x1
#define IRQTYPE_LOW_EDGE 0x2
#define IRQTYPE_HIGH_LEVEL 0x4
#define IRQTYPE_LOW_LEVEL 0x8
	/* Up to 2 DMA configurations */
	unsigned char dmatype[2];
#define DMA_TTYPE_MASK 0x3
#define DMA_TTYPE_8BIT 0
#define DMA_TTYPE_8BIT16BIT 1
#define DMA_TTYPE_16BIT 2
#define DMA_BUSMASTER_LD 0x4
#define DMA_COUNTBYTE 0x8
#define DMA_COUNTWORD 0x10
#define DMA_CSPEED_MASK 0x60
#define DMA_CSPEED_COMPAT (0 << 5)
#define DMA_CSPEED_TYPEA (1 << 5)
#define DMA_CSPEED_TYPEB (2 << 5)
#define DMA_CSPEED_TYPEF (3 << 5)
	
	struct pnp_isa_config *next;
};

/* Functions */
/* isa_config.c */
extern int pnp_isa_write_config (struct pnp_isa_device *dev, struct pnp_resource *res);
extern void pnp_isa_activate (struct pnp_isa_device *dev, int active, struct pnp_resource *res);
/* isa_hdl.c */
extern void pnp_isa_init (void);
extern void pnp_isa_uninit (void);
extern int pnp_isa_config(struct pnp_device *, struct pnp_res_config *);
extern int pnp_isa_set_config(struct pnp_device *, int, struct pnp_resource *);
extern int pnp_isa_deconfigure(struct pnp_device *, int, struct pnp_resource *);
/* isa_isolate.c */
extern int pnp_isa_isolate_card (void);
/* isa_misc.c */
extern unsigned short pnp_isa_find_readport (void);
extern void pnp_isa_initkey (void);
extern void pnp_isa_setup (char *str, int *ints);
extern void pnp_isa_freechunk (struct pnp_isa_card *c);
/* compat.c */
extern struct pnp_isa_device *pnp_isa_getdevice (__u32 eisa_id,
	void (*driverproc)(enum pnp_isa_event e, unsigned long data,
		struct pnp_isa_device *d));
extern void pnp_isa_freedevice (struct pnp_isa_device *d);

/* Variables */
/* isa_config.c */
/* isa_hdl.c */
extern struct pnp_handler pnp_isa_hdl;
/* isa_isolate.c */
/* isa_misc.c */
extern unsigned char pnp_isa_csn;
extern struct pnp_isa_card *pnp_isa_cardlist;
extern unsigned short pnp_isa_readport;
extern unsigned short pnp_isa_readport_fixed;
extern unsigned char pnp_isa_disable;
extern unsigned char pnp_isa_lfsr;

/* Defines */
#define PNP_ISA_MEMMASK24 0xffffff
#define PNP_ISA_MEMMASK32 0xffffffff

/* Defines for input/output/select port */
#define ISA_ADDRPORT 0x279
#define ISA_WRITEPORT 0xa79

#include <asm/io.h>
#define ISAIN() inb (pnp_isa_readport)
#define ISAOUT(val) outb (val, ISA_WRITEPORT)
#define ISASEL(reg) outb (reg, ISA_ADDRPORT)

#define ISA_RDPORT if ((pnp_isa_readport = pnp_isa_find_readport ()) == 0) return

/* PnP card registers */
enum pnp_reg_card
{
	ISA_REG_RDPORT = 0,		/* Set RD_DATA Port */
	ISA_REG_ISOLATE = 1,		/* Serial Isolation */
	ISA_REG_CC = 2,			/* Config Control */
#define ISA_REG_CC_RESET_CSN 4		/* Reset all CSNs to 0 */
#define ISA_REG_CC_WAIT_KEY 2		/* Return to the wait for key state */
#define ISA_REG_CC_RESET 1		/* Reset */
	ISA_REG_WAKE = 3,		/* Wake[CSN] */
	ISA_REG_DATA = 4,		/* Resource Data */
	ISA_REG_STATUS = 5,		/* Status */
#define ISA_REG_STATUS_DATA_AVAIL 1	/* OK to read next byte of resource data */
	ISA_REG_CSN = 6,		/* Card Select Number */
	ISA_REG_LDN = 7,		/* Logical Device Number */
};

/* PnP logical device registers */
enum pnp_reg_ld
{
	ISA_REG_ACTIVATE = 0x30,	/* Activate */
	ISA_REG_IORANGE = 0x31,		/* IO Range Check */
#define ISA_REG_IORANGE_ENABLE 2	/* Enable IO Range Check */
#define ISA_REG_IORANGE_RESPOND_55 1	/* Set: responds with 0x55, otherwise 0xaa */
};

/* PnP logical device configuration registers */
#ifdef _PNP_ISA_MAIN_

/* Memory configuration registers */
const unsigned char ISA_REG_C_MEM[4] = { 0x40, 0x48, 0x50, 0x58 };
const unsigned char ISA_REG_C_MEM32[4] = { 0x76, 0x80, 0x90, 0xa0 };
/* IO configuration registers */
const unsigned char ISA_REG_C_IO[8] = { 0x60, 0x62, 0x64, 0x66, 0x68, 0x6a, 0x6c, 0x6e };
/* Interrupt configuration registers */
const unsigned char ISA_REG_C_INT[2] = { 0x70, 0x72 };
/* DMA configuration registers */
const unsigned char ISA_REG_C_DMA[2] = { 0x74, 0x75 };

#else /* _PNP_ISA_MAIN_ */

extern const unsigned char ISA_REG_C_MEM[], ISA_REG_C_MEM32[], ISA_REG_C_IO[],
	ISA_REG_C_INT[], ISA_REG_C_DMA[];

#endif /* _PNP_ISA_MAIN_ */

/* PnP resource data tags */
enum isa_resdata
{
	/* Small tags */
	PNP_ISA_TAG_VERSION = 0x1,		/* PnP version number */
	PNP_ISA_TAG_LDID = 0x2,			/* Logical device ID */
	PNP_ISA_TAG_CDID = 0x3,			/* Compatible device ID */
	PNP_ISA_TAG_IRQ = 0x4,			/* IRQ format */
	PNP_ISA_TAG_DMA = 0x5,			/* DMA format */
	PNP_ISA_TAG_DEP_START = 0x6,		/* Start dependent function */
	PNP_ISA_TAG_DEP_END = 0x7,		/* End dependent function */
	PNP_ISA_TAG_IO = 0x8,			/* IO port descriptor */
	PNP_ISA_TAG_IO_FIXED = 0x9,		/* Fixed-location IO port descriptor */
	PNP_ISA_TAG_END = 0xf,			/* End tag */
	
	/* Large tags */
	PNP_ISA_TAG_MEM = 0x1 + 0x80,		/* Memory range descriptor */
	PNP_ISA_TAG_ID_ANSI = 0x2 + 0x80,	/* ID string (ANSI) */
	PNP_ISA_TAG_ID_UNICODE = 0x3 + 0x80,	/* ID string (Unicode) */
	PNP_ISA_TAG_MEM32 = 0x5 + 0x80,		/* 32-bit memory range descriptor */
	PNP_ISA_TAG_MEM32_FIXED = 0x6 + 0x80,	/* 32-bit fixed location memory range */
};

extern inline unsigned char resread (void)
{
	int i;
	
	ISASEL (ISA_REG_STATUS);
	for (i = 0; i < 100; i++)
	{
		if (ISAIN () & ISA_REG_STATUS_DATA_AVAIL)
			break;
		udelay (50);
	}
	if (i >= 100)
		return 0xff;
	ISASEL (ISA_REG_DATA);
	return ISAIN ();
}

#endif /* _ASMI386_PNP_ISA_H_ */

/* End of file. */
