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
 * $Id: misc.c,v 1.4 1998-04-03 20:42:17 alan Exp $
 */

#include <linux/config.h>
#include <linux/pnp.h>

#define NULL (void *)0

/* Compare two device _types_ */
int pnp_cmp_devt (pnp_dev_t *t1, pnp_dev_t *t2)
{
	struct pnp_dev_id *i, *j;
	int n;
	
	for (i = t1; i != NULL; i = i->next)
	{
		for (j = t2; j != NULL; j = j->next)
		{
			if (i->type != j->type)
				continue;
			n = memcmp (&i->t, &j->t, 4);
			if (n == 0)
				return 0;
		}
	}
	return -1;
}

/* Compare two device identifiers */
int pnp_cmp_devi (pnp_dev_t *t1, pnp_dev_t *t2)
{
	struct pnp_dev_id *i, *j;
	int n;
	
	for (i = t1; i != NULL; i = i->next)
	{
		for (j = t2; j != NULL; j = j->next)
		{
			if (i->type != j->type)
				continue;
			n = memcmp (&i->t, &j->t, 8);
			if (n == 0)
				return 0;
		}
	}
	return -1;

}

/* End of file. */
