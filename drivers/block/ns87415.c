/* $Id: ns87415.c,v 1.1 1997-08-27 04:59:05 davem Exp $
 * ns87415.c: National Semiconductor 87415 PCI EIDE controller support.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */
#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/timer.h>
#include <linux/mm.h>
#include <linux/ioport.h>
#include <linux/interrupt.h>
#include <linux/blkdev.h>
#include <linux/hdreg.h>
#include <linux/pci.h>
#include <linux/bios32.h>

#include <asm/io.h>
#include <asm/dma.h>
#include <asm/oplib.h>

#include "ide.h"

static char *version =
   "ns87415.c:v1.0 (PIO only) 27/Aug/97 David S. Miller (davem@caipfs.rutgers.edu)\n";

int sparc64_ide_ports_known = 0;
ide_ioreg_t sparc64_ide_regbase[MAX_HWIFS];
ide_ioreg_t sparc64_idedma_regbase;
unsigned int sparc64_ide_irq;

/* Initial hack, no DMA support, will do that later. */

static void check_if_IO(ide_ioreg_t breg)
{
	if((breg & PCI_BASE_ADDRESS_SPACE) != PCI_BASE_ADDRESS_SPACE_IO) {
		printk("fill_hwifs: NS87415 PCI base reg is not I/O\n");
		prom_halt();
	}
}

static void fill_iobases(struct pci_dev *pdev)
{
	ide_ioreg_t ioport;

	ioport = pdev->base_address[0];
	check_if_IO(ioport);
	ioport &= PCI_BASE_ADDRESS_IO_MASK;
	sparc64_ide_regbase[0] = ioport;

	ioport = pdev->base_address[2];
	check_if_IO(ioport);
	ioport &= PCI_BASE_ADDRESS_IO_MASK;
	sparc64_ide_regbase[1] = ioport;

	ioport = pdev->base_address[4];
	check_if_IO(ioport);
	ioport &= PCI_BASE_ADDRESS_IO_MASK;
	sparc64_idedma_regbase = ioport;
}

static void fill_irqs(struct pci_dev *pdev)
{
	sparc64_ide_irq = pdev->irq;
}

void sparc64_ide_probe(void)
{
	struct pci_dev *pdev;

	sparc64_ide_ports_known = 1;
	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if(pdev->vendor == PCI_VENDOR_ID_NS &&
		   pdev->device == PCI_DEVICE_ID_NS_87415)
			break;
	}
	if(pdev) {
		fill_iobases(pdev);
		fill_irqs(pdev);
	}
}

/* Called from ide.c:probe_for_hwifs(). */
void ide_init_ns87415(byte bus, byte fn)
{
	struct pci_dev *pdev;
	unsigned int ide_control;

	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if(pdev->devfn == fn && pdev->bus->number == bus)
			break;
	}
	if(!pdev) {
		printk("ide_init_ns87415: Aieee, cannot find pdev for ns87415.\n");
		prom_halt();
	}
	pcibios_read_config_dword(pdev->bus->number,
				  pdev->devfn,
				  0x40, &ide_control);

	printk(version);

	ide_control &= ~((1 << 6) | (1 << 8) | (1 << 9));
	ide_control |= ((1 << 4) | (1 << 5));

	pcibios_write_config_dword(pdev->bus->number,
				   pdev->devfn,
				   0x40, ide_control);
}
