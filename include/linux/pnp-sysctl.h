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
 * $Id: pnp-sysctl.h,v 1.2 1998-03-29 16:17:15 alan Exp $
 */

#ifndef _LINUX_PNP_SYSCTL_H_
#define _LINUX_PNP_SYSCTL_H_

#include <linux/pnp-resource.h>

/*
 * The Plug'n'Play driver communicates with user-space programs via a
 * sysctl interface.
 */

#define PNP_SYSCTL_VERSION 1

/* General commands */
enum pnp_sysctl
{
	PNP_SYSCTL_GETSTATUS = 0,/* Return detailed status */
	PNP_SYSCTL_GETDEVICES,
	PNP_SYSCTL_GETDRIVERS,
	PNP_SYSCTL_GETHANDLERS,
	PNP_SYSCTL_GETCONFIG,
	PNP_SYSCTL_GETCLIST_LEN,
	PNP_SYSCTL_GETCLIST,
	PNP_SYSCTL_GETSTRLEN,
	PNP_SYSCTL_GETSTRING,
	PNP_SYSCTL_GETRESLIST_LEN,
	PNP_SYSCTL_GETRESLIST,
	PNP_SYSCTL_GETIDLIST_LEN,
	PNP_SYSCTL_GETIDLIST,
	
	PNP_SYSCTL_STARTCONFIG,
	PNP_SYSCTL_DONECONFIG,
	PNP_SYSCTL_CONFIG,
	PNP_SYSCTL_DECONFIG,
	PNP_SYSCTL_AUTOCONFIG,	
	PNP_SYSCTL_SETDRIVER,
};

struct pnp_sysctl_status
{
	int num_drivers, num_devices, num_handlers;
};

#define PNP_LIST(x,y) struct pnp_sysctl_##x##list \
{ \
	int num_##x##s; \
	struct y *x##s; \
}

PNP_LIST(dev,pnp_device);
PNP_LIST(drv,pnp_driver);
PNP_LIST(hdl,pnp_handler);

#undef PNP_LIST

struct pnp_sysctl_info
{
	enum pnp_sysctl comm;
	union
	{
		int version;
		struct pnp_sysctl_status stat;
		struct pnp_sysctl_devlist devl;
		struct pnp_sysctl_drvlist drvl;
		struct pnp_sysctl_hdllist hdll;
		struct
		{
			char *s, *to;
			int len;
		} string;
		struct
		{
			struct pnp_resource *r, *to;
			int len;
		} reslist;
		struct
		{
			struct pnp_res_config *c, *to;
			int len;
		} getconfig;
		struct
		{
			pnp_dev_t *dt, *to;
			int len;
		} idlist;
		int dev_num;
		struct
		{
			int dev_num;
			struct pnp_resource *r;
			int config_num;
		} config;
		struct
		{
			int dev_num;
			int drv_num;
		} setdriver;
	} d;
};

/* Return codes */
#define PNP_OK 1
#define PNP_ERR 2

#endif /* _LINUX_PNP_SYSCTL_H_ */

/* End of file. */
