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
 * $Id: kerneld.c,v 1.1 1997-11-17 12:03:36 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>

#include <linux/stddef.h>
#include <linux/errno.h>
#include <linux/kerneld.h>

#ifdef EXTERNAL_COMPILE
#include "pnp-config.h"
#else
#define PNP_KERNELD KERNELD_PNP
#endif

/*
 * The PnP autoconfiguration daemon runs in user space, using the kerneld
 * protocol.
 *
 * The user space configuration daemon will return a batch job id, and it
 * will then use the IOCTL interface to reconfigure the devices and notify
 * the kernel when the task is done.
 *
 * A task serial number of 0 means that configuration failed.
 */

int pnp_kdconfig (struct pnp_device *d)
{
	int i;
	int ret_val;
	struct pnp_drv_event e;
	
	return -ENODEV;
	
	i = kerneld_send (PNP_KERNELD, sizeof (int) | KERNELD_WAIT,
		sizeof (int), (char *)&(d->struct_serial), (char *)&ret_val);
	
	if (ret_val == 0)
		return -EIO;
	
	if (d->l.k.driver != NULL)
	{
		e.type = PNP_DRV_RECONFIG;
		if (d->l.k.driver->event (d, &e))
			return -EIO;
	}
	d->flags |= PNP_DEV_WAITING;
	
	return 0;
}

/* End of file. */
