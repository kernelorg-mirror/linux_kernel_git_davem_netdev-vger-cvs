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
 * $Id: pnp.h,v 1.2 1998-03-29 16:17:16 alan Exp $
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

struct pnp_legacy_dev;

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
			__u32 class;
			unsigned short vendor, device;
			unsigned short bus;
			unsigned char devfn;
		} pci;
		struct
		{
			__u32 id;
			__u8 handle;
		} bios;
		struct pnp_legacy_dev *legacy;
		unsigned char pad[16];	/* Padding */
	} t;
	struct pnp_dev_id *next;
} pnp_dev_t;

/* PnP is divided into several layers:-
    - The device layer handles abstract devices, which can be of any PnP type
    - The driver layer handles driver software which can use devices
    - The handler layer interfaces to the actual low-level PnP parts
 */

/**** General PnP device structure ****/
struct pnp_bootinfo_data;

struct pnp_device
{
	int struct_serial;
	union
	{
		struct
		{
			struct pnp_device *next;	/* Chain through for linked list */
			struct pnp_handler *handler;	/* The handler for a device */
			struct pnp_driver *driver;	/* The driver for the device */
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
	
	struct pnp_bootinfo_data *bid;
	
	int alloc : 1;
};

/**** PnP Driver structures ****/

/* Returns 0 if successful, non-zero otherwise */
struct pnp_drv_event;
typedef int (*pnp_drv_func_t)(struct pnp_device *d,
	struct pnp_drv_event *e);

struct pnp_driver
{
	int struct_serial;
	struct pnp_driver *next;	/* Chain through for linked list */
	
	/* Some miscellaneous flags */
	unsigned char flags;
#define PNP_DRV_INUSE 1	/* Driver cannot handle any more devices */
#define PNP_DRV_LOCK 2	/* Device configuration must be locked */
#define PNP_DRV_VITAL 4	/* Device is vital to operation of system */
#define PNP_DRV_PASSIVE 8 /* A "passive" driver (as opposed to "active") */
	
	char *name;			/* driver name */
	
	pnp_dev_t id;			/* id of the device this driver can
					   handle */
	pnp_drv_func_t event;		/* Event handling callback */
	int alloc : 1;
};

struct pnp_drv_event
{
	enum
	{
		PNP_DRV_DISABLE = 0,	/* We want to disable the device */
		PNP_DRV_ALLOC,		/* Called to notify the driver of a
					   new device */
		PNP_DRV_RECONFIG,	/* Prepare for reconfiguration */
		PNP_DRV_CONFIG,		/* Device now configured */
		PNP_DRV_EMERGSTOP,	/* Emergency stop (device removed) */
	} type;
	
};

/**** General PnP handler structures ****/

enum pnp_handler_type
{
	PNP_HDL_LEGACY = 0,
	PNP_HDL_ISA,
	PNP_HDL_PCI,
	PNP_HDL_BIOS,
	PNP_HDL_PARPORT,
	
	PNP_HDL_DYNAMIC = 128,		/* Will be registered a new type */
};

struct pnp_hdl_event;
typedef int (*pnp_hdl_func_t)(struct pnp_device *d,
	struct pnp_hdl_event *event);

struct pnp_handler
{
	int struct_serial;
	struct pnp_handler *next;	/* Chain through for linked list */
	
	enum pnp_handler_type type;
	pnp_hdl_func_t event;
	int significant_id;		/* Size of pnp_dev_t which is significant to
					   identify a *type* of device (not a specific
					   device) */
	int size_id;			/* Size of pnp_dev_t which identifies a device
					   uniquely */
	char *name;
	int alloc : 1;
};

struct pnp_hdl_event
{
	enum
	{
		PNP_HDL_DISABLE = 0,	/* Disable this device */
		PNP_HDL_CONFIG,		/* Configure as specified */
		PNP_HDL_GETCONFIG,	/* Get valid configurations */
	} type;
	union
	{
		struct
		{
			int num_res;
			struct pnp_resource *res;
		} config;
		struct pnp_res_config *getconfig;
	} data;
};

/**** PnP kerneld stuff ****/

/*#ifdef CONFIG_KERNELD
int pnp_kdconfig (struct pnp_res_config *rc);
#endif*/

/**** Global variables ****/

/* registry.c */
extern struct pnp_device *pnp_devices;
extern struct pnp_driver *pnp_drivers;
extern struct pnp_handler *pnp_handlers;

/**** Function Prototypes ****/

/* registry.c */
extern struct pnp_device *pnp_register_device (struct pnp_device *dev, int alloc);
extern int pnp_unregister_device (struct pnp_device *dev);
extern struct pnp_driver *pnp_register_driver (struct pnp_driver *dev, int alloc);
extern int pnp_unregister_driver (struct pnp_driver *dev);
extern struct pnp_handler *pnp_register_handler (struct pnp_handler *dev, int alloc);
extern int pnp_unregister_handler (struct pnp_handler *dev);

/* config.c */
extern void pnp_check_devices (void);
extern int pnp_set_driver (struct pnp_device *d, struct pnp_driver *dr);
extern int pnp_device_config (struct pnp_device *d);
extern void pnp_device_deconfig (struct pnp_device *d);

/* misc.c */
extern int pnp_cmp_devt (pnp_dev_t *t1, pnp_dev_t *t2);
extern int pnp_cmp_devi (pnp_dev_t *t1, pnp_dev_t *t2);

/* sysctl.c */
extern void pnp_sysctl_init (void);
extern void pnp_sysctl_uninit (void);

/* kerneld.c */
#ifdef CONFIG_KERNELD
extern int pnp_kdconfig (struct pnp_device *d);
#endif

/* legacy.c */
extern int pnp_legacy_init (void);
extern void pnp_legacy_uninit (void);

#endif /* _LINUX_PNP_H_ */

/* End of file. */
