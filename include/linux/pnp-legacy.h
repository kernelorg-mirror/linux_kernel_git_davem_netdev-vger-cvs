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
 * $Id: pnp-legacy.h,v 1.2 1998-03-29 16:17:13 alan Exp $
 */

#ifndef _LINUX_PNP_LEGACY_H_
#define _LINUX_PNP_LEGACY_H_

/* Structure to define a legacy device */
struct pnp_legacy_dev
{
	char *name;
	struct pnp_legacy_dev *next;
	struct pnp_resource *res;	/* Resource list */
	struct pnp_device *dev;
	struct pnp_driver *drv;
	int alloc : 1;
};

/* Functions */
/* legacy.c */
struct pnp_legacy_dev *pnp_register_legacy (struct pnp_legacy_dev *devr, int alloc);
void pnp_unregister_legacy (struct pnp_legacy_dev *devr);

#endif /* _LINUX_PNP_LEGACY_H_ */

/* End of file. */
