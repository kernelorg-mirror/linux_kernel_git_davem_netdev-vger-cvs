/* $Id: pcicons.c,v 1.1 1997-08-20 07:38:35 davem Exp $
 * pcicons.c: PCI specific probing and console operations layer.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/config.h>

#ifdef CONFIG_PCI

#include <linux/init.h>

__initfunc(int pci_console_probe(void))
{
	return -1;
}

#endif /* CONFIG_PCI */
