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
 * $Id: pnp-config.h,v 1.1 1997-11-19 22:38:23 alan Exp $
 */

#ifndef PNP_CONFIG_H
#define PNP_CONFIG_H

/* This parameter is the number assigned to the PnP sysctl interface. 
 * The sysctl interface is registered in the CTL_KERN domain. */
#define PNP_KERN_PNP 0x20

/* This parameter is the number assigned to the kerneld protocol number
 * for the PnP daemon communication. If it conflicts with something else
 * you have, change it here. */
#define PNP_KERNELD 0x20

#endif /* PNP_CONFIG_H */

/* End of file. */
