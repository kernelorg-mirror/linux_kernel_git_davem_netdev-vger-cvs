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
 * $Id: pnp.h,v 1.3 1998-04-03 20:49:10 alan Exp $
 */

#ifndef _LINUX_PNP_H_
#define _LINUX_PNP_H_

#include <linux/config.h>
#include <linux/pnp-resource.h>

#ifdef __KERNEL__
#include <asm/types.h>
#else
#include <sys/types.h>
typedef u_int32_t __u32;
typedef u_int16_t __u16;
typedef u_int8_t __u8;
#endif

#define PNP_EISAID(V0,V1,V2,I) (\
	((((V0 | 0x20) - 'a' + 1) & 0x1f) << 2) | \
		((((V1 | 0x20) - 'a' + 1) & 0x18) >> 3) | \
		((((V1 | 0x20) - 'a' + 1) & 0x7) << 13) | \
		((((V2 | 0x20) - 'a' + 1) & 0x1f) << 8) | \
		((I & 0xff00) << 8) | \
		((I & 0x00ff) << 24))

typedef struct pnp_dev_id
{
	int type;	/* enum pnp_handler_type plus dynamic handlers */
	union
	{
		struct
		{
			__u32 id;	/* EISA id */
			__u32 serial;
		} isa;
		struct
		{
			__u32 id;
			__u8 handle;
		} bios;
		unsigned char pad[16];	/* Padding */
	} t;
	struct pnp_dev_id *next;
} pnp_dev_t;

/**** General PnP device structure ****/

struct pnp_device
{
	int struct_serial;
	union
	{
		struct
		{
			struct pnp_device *next;	/* Chain through for linked list */
		} k;
		struct
		{
			int handler_num;
			int driver_num;
		} u;
	} l;
	
	/* Some miscellaneous flags */
	unsigned char flags;
#define PNP_DEV_WAITING 1 /* Waiting for reconfiguration */
#define PNP_DEV_LOCK 2	/* Must not be reconfigured */
#define PNP_DEV_INUSE 4	/* In use by a legacy driver */
#define PNP_DEV_NOAUTO 8 /* Don't automatically assign to a driver */
	int in_use;	/* Semaphore */
	
	/* The actual info about the device */
	pnp_dev_t id;
	/* name_up contains the name of any containing structure (e.g. PNP ISA
	 * card) */
	char *name, *name_up;
	
	struct pnp_resource *res;
	int config_num;
	int alloc : 1;
};

/**** PnP Driver structures ****/

/**** General PnP handler structures ****/

enum pnp_handler_type
{
	PNP_HDL_ISA,
	PNP_HDL_PARPORT,
	
	PNP_HDL_DYNAMIC = 128,		/* Will be registered a new type */
};

/**** Global variables ****/

/* registry.c */
extern struct pnp_device *pnp_devices;

/**** Function Prototypes ****/

/* registry.c */
extern struct pnp_device *pnp_register_device (struct pnp_device *dev, int alloc);
extern int pnp_unregister_device (struct pnp_device *dev);

/* config.c */
extern void pnp_check_devices (void);
extern int pnp_device_config (struct pnp_device *d);
extern void pnp_device_deconfig (struct pnp_device *d);

/* misc.c */
extern int pnp_cmp_devt (pnp_dev_t *t1, pnp_dev_t *t2);
extern int pnp_cmp_devi (pnp_dev_t *t1, pnp_dev_t *t2);

/* sysctl.c */
extern void pnp_sysctl_init (void);
extern void pnp_sysctl_uninit (void);

#endif /* _LINUX_PNP_H_ */

/* End of file. */
