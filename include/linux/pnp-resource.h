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
 * $Id: pnp-resource.h,v 1.2 1998-03-29 16:17:14 alan Exp $
 */

#ifndef _LINUX_PNP_RESOURCE_H_
#define _LINUX_PNP_RESOURCE_H_

#include <linux/config.h>
#include <asm/ptrace.h>

/* This header file defines the necessary constructs for the PnP resource
   manager. The PnP resource manager can work in one of two modes:-
      1 - Completely replace kernel resource management (compatibility
          functions are available)
      2 - Complement kernel resource management
   Mode 1 is preferable as it takes less total memory (everything PnP is
   allocated twice for mode 2), but it needs a patch to the kernel, and is
   currently not supported for archtectures other than i386 (due to IRQ
   management).
   
   Resource management for devices known to the PnP subsystem is automatic.
   However, for IRQs and for memory, additional steps should be taken to
   actually use the allocated interrupt (IRQs need to allocate the appropriate
   IDT entry, memory needs to tell the memory manager about it). Also DMAs
   will need to allocate appropriate buffers.
 */

enum pnp_resource_type
{
	PNP_RES_NONE = 0,
	PNP_RES_IO,
	PNP_RES_IRQ,
	PNP_RES_DMA,
	PNP_RES_MEM,
};

struct pnp_resource
{
	struct pnp_resource *next;
	enum pnp_resource_type type;
	unsigned long start, end, mask;
	char *owner;
	void *dev_id;
	unsigned char flags;
};

/* List of possible configurations for a device */
/* Returned in a linked list */
/* NOTE: To simplify (and therefore tighten up) the code for this part,
 * we simply have a specific number of IOs, IRQs, etc. to be configured.
 * What is in here pretty much mirrors the PnP ISA spec. */

#define PNPRES_NUM_IO 8
#define PNPRES_NUM_IRQ 2
#define PNPRES_NUM_DMA 2
#define PNPRES_NUM_MEM 4

/*
 * Set the io_base_mask or mem_base_mask = 0 to signify end of list.
 * Set dma_mask or irq_mask to 0 for the same.
 */

struct pnp_res_config
{
	struct pnp_res_config *next;
	
	int io_base_start[PNPRES_NUM_IO], io_base_end[PNPRES_NUM_IO];
	int io_len[PNPRES_NUM_IO], io_base_align[PNPRES_NUM_IO];
	int io_mask[PNPRES_NUM_IO];
	
	int irq_mask[PNPRES_NUM_IRQ];
	int dma_mask[PNPRES_NUM_DMA];
	
	int mem_base_start[PNPRES_NUM_MEM], mem_base_end[PNPRES_NUM_MEM];
	int mem_len[PNPRES_NUM_MEM], mem_base_align[PNPRES_NUM_MEM];
	int mem_mask[PNPRES_NUM_MEM];
};

/* resource.c */
extern struct pnp_resource *pnp_kernel_resources;

#define PNPSYS_NUM_IRQ 16
#define PNPSYS_NUM_DMA 8
#define PNP_MASK_IRQ ((1 << (PNPSYS_NUM_IRQ)) - 1)
#define PNP_MASK_DMA ((1 << (PNPSYS_NUM_DMA)) - 1)

#define PNP_FLG_SHARED 0x1
#define PNP_FLG_PNPRESERVE 0x2		/* Reserved - not for use by PnP devices */
#define PNP_FLG_RESERVE 0x4		/* Reserved - not for use by *ANYTHING* */
#define PNP_FLG_NOMATCHOWNER 0x8	/* No need to match owner field to split resource */
#define PNP_FLG_MATCHDEVID 0x10		/* Match dev_id */

/* resource.c */
extern int pnp_check_resource (struct pnp_resource *r, int is_pnp);
#define check_resource(r) pnp_check_resource (r, 0)
extern int register_resource (struct pnp_resource *r);
extern void unregister_resource (struct pnp_resource *r);
extern void pnp_resource_freechain (struct pnp_resource *r);

#ifdef CONFIG_KERNEL_PNP_RESOURCE
extern int check_region (unsigned long from, unsigned long extent);
extern void request_region (unsigned long from, unsigned long extent, const char *name);
extern void release_region (unsigned long from, unsigned long extent);
extern void pnp_reserve_setup (char *str, int *ints);
extern int request_irq (unsigned int irq, void (*handler)(int, void *, struct pt_regs *),
	unsigned long flags, const char *device, void *dev_id);
extern void free_irq (unsigned int irq, void *dev_id);
extern int request_dma (unsigned int dmanr, const char *device_id);
extern void free_dma (unsigned int dmanr);
#else
#ifndef HAVE_KERNEL_CHECK_IRQ_DMA
extern int check_irq (unsigned int irq);
extern int check_dma (unsigned int dmanr);
#endif
#endif

#endif /* _LINUX_PNP_RESOURCE_H_ */

/* End of file. */
