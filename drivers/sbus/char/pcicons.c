/* $Id: pcicons.c,v 1.2 1997-08-21 08:03:18 davem Exp $
 * pcicons.c: PCI specific probing and console operations layer.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/config.h>

#ifdef CONFIG_PCI

#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/tty.h>
#include <linux/console.h>
#include <linux/selection.h>
#include <linux/init.h>

#include <asm/oplib.h>

#include "pcicons.h"

extern int serial_console;

__initfunc(static unsigned long
	   pci_con_type_init(unsigned long kmem_start, const char **display_desc))
{
	video_type = VIDEO_TYPE_SUNPCI;
	*display_desc = "SUNPCI";

	if(!serial_console) {
		/* If we fall back to PROM then our output have to remain readable. */
		prom_putchar('\033');
		prom_putchar('[');
		prom_putchar('H');
	}

	return kmem_start;
}

__initfunc(static void pci_con_type_init_finish(void))
{
}

unsigned long pcivga_iobase = 0;
unsigned long pcivga_membase = 0;

extern int mach64_init(void);

__initfunc(int pci_console_probe(void))
{
	return mach64_init();
}

__initfunc(void pci_console_inithook(void))
{
	suncons_ops.con_type_init = pci_con_type_init;
	suncons_ops.con_type_init_finish = pci_con_type_init_finish;
}

#endif /* CONFIG_PCI */
