/* $Id: ns87415.c,v 1.4 1997-08-28 09:29:53 davem Exp $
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
   "ns87415.c:v1.1 (DMA+PIO) 27/Aug/97 David S. Miller (davem@caipfs.rutgers.edu)\n";

int sparc64_ide_ports_known = 0;
ide_ioreg_t sparc64_ide_regbase[MAX_HWIFS];
ide_ioreg_t sparc64_idedma_regbase;
unsigned int sparc64_ide_irq;

/* We need to make modifications to PCI config space while we enable/disable
 * DMA for a channels device.  So we have the following.
 */
static byte sparc64_ide_pcibus, sparc64_ide_pcidevfn;

/* The DMA stuff looks remarkably like the Triton's. */
#define PRD_BYTES	8
#define PRD_ENTRIES	(PAGE_SIZE / (2 * PRD_BYTES))

/* NOTE: We treat dma_base in hwif as an offset from iodma_regbase
 *       since it is an unsigned short.
 */

/* IDE dma_intr() handler. */
static void dma_intr(ide_drive_t *drive)
{
	struct request *rq = HWGROUP(drive)->rq;
	ide_ioreg_t dma_base = sparc64_idedma_regbase + HWIF(drive)->dma_base;
	byte stat, dma_stat;
	int i;

	/* Get DMA status. */
	dma_stat = inb(dma_base + 2);

	/* Stop DMA engine. */
	outb(inb(dma_base) & ~1, dma_base);

	stat = GET_STAT();
	if (OK_STAT(stat,DRIVE_READY,drive->bad_wstat|DRQ_STAT)) {
		/* Bit zero is "master active", bit one is "DMA error",
		 * if both are clear, we're set.
		 */
		if(!(dma_stat & 3)) {
			for(i = rq->nr_sectors; i > 0; ) {
				i -= rq->current_nr_sectors;
				ide_end_request(1, HWGROUP(drive));
			}
			return;
		}
		printk("%s: bad DMA status: 0x%02x [", drive->name, dma_stat);
		if(dma_stat & 1)
			printk("MSTR_ACTIVE ");
		if(dma_stat & 2)
			printk("DMA_ERROR ");
		printk("]\n");
	}
	sti();
	ide_error(drive, "dma_intr", stat);
}

/* Get ready for an IDE DMA request. */
static int build_dmatable(ide_drive_t *drive)
{
	struct request *rq = HWGROUP(drive)->rq;
	struct buffer_head *bh = rq->bh;
	unsigned int size, addr, *table = (unsigned int *)HWIF(drive)->dmatable;
	unsigned int count = 0;

	do {
		if(bh == NULL) {
			/* Paging request... */
			addr = virt_to_bus(rq->buffer);
			size = rq->nr_sectors << 9;
		} else {
			addr = virt_to_bus(bh->b_data);
			size = bh->b_size;
			while((bh = bh->b_reqnext) != NULL) {
				if((addr+size) != virt_to_bus(bh->b_data))
					break;
				size += bh->b_size;
			}
		}

		while(size) {
			if(++count >= PRD_ENTRIES) {
				printk("%s: DMA table too small, tell DaveM!\n",
				       drive->name);
				return 1;
			} else {
				unsigned int bcount = 0x10000 - (addr & 0xffff);

				if(bcount > size)
					bcount = size;
				__asm__ __volatile__("
				stwa	%3, [%0] %2
				stwa	%4, [%1] %2"
				: /* no outputs */
				: "r" (table), "r" (table+1),
				  "i" (ASI_PL), "r" (addr), "r" (bcount & 0xffff));
				table += 2;
				addr += bcount;
				size -= bcount;
			}
		}
	} while(bh != NULL);
	if(count) {
		/* Note, sparc64 endian conversion! */
		*(table - 1) |= 0x80; /* Set End of Table bit */
		return 0;
	}
	printk("%s: Empty DMA table?  Tell DaveM!\n", drive->name);
	return 1;
}

static int config_drive_for_dma(ide_drive_t *, ide_ioreg_t);

static int dmaproc(ide_dma_action_t func, ide_drive_t *drive)
{
	ide_ioreg_t dma_base = sparc64_idedma_regbase + HWIF(drive)->dma_base;
	unsigned int ide_config, bit;
	unsigned int reading = (1 << 3); /* XXX this means "write" fix this name */

	switch(func) {
	case ide_dma_off:
		/* fallthrough */
	case ide_dma_on:
		drive->using_dma = (func == ide_dma_on);

		/* If enabling DMA, we need to switch from IORDY to
		 * DMARQ/ACK handshakes, and vice versa.
		 */
		pcibios_read_config_dword(sparc64_ide_pcibus,
					  sparc64_ide_pcidevfn,
					  0x40, &ide_config);
		if(HWIF(drive)->io_ports[IDE_DATA_OFFSET] == sparc64_ide_regbase[0])
			bit = (1 << (20 + drive->select.b.unit));
		else
			bit = (1 << (22 + drive->select.b.unit));

		if(func == ide_dma_on)
			ide_config |= bit;
		else
			ide_config &= ~bit;

		pcibios_write_config_dword(sparc64_ide_pcibus,
					   sparc64_ide_pcidevfn,
					   0x40, ide_config);

		return 0;

	case ide_dma_abort:
		outb(inb(dma_base) & ~1, dma_base);
		return 0;

	case ide_dma_check:
		return config_drive_for_dma(drive, dma_base);

	case ide_dma_write:
		reading = 0;
		/* Fallthrough */
	case ide_dma_read:
		break;

	case ide_dma_status_bad:
		return (inb(dma_base + 2) & 3);

	case ide_dma_transferred:
		/* XXX Triton drive don't implement this either... */
		return 0;

	case ide_dma_begin:
		outb(inb(dma_base)|1, dma_base);
		return 0;

	default:
		printk("IDE: dmaproc(), unsupported func %d, tell DaveM!\n", func);
		return 1;
	};
	if(build_dmatable(drive))
		return 1;

	/* Load up table base address. */
	outl(virt_to_bus(HWIF(drive)->dmatable), dma_base + 4);

	/* Set direction bit. */
	outb(reading, dma_base);

	/* Clear error status.
	 *
	 * NOTE: The NS parts have a hardware bug in the status bit clearing
	 *       logic.  You clear the bits in the reserved I/O byte after
	 *       the status register.  We clear both regs just to make sure.
	 */
	outw(0x22, dma_base + 2);

	if(drive->media != ide_disk)
		return 0;

	/* Issue it. */
	ide_set_handler(drive, &dma_intr, WAIT_CMD);

	OUT_BYTE(reading ? WIN_READDMA : WIN_WRITEDMA, IDE_COMMAND_REG);

	/* Drive is waiting for DMA req/ack signals to start popping,
	 * start it up.
	 */
	outb(inb(dma_base)|1, dma_base);

	return 0;
}

static int config_drive_for_dma(ide_drive_t *drive, ide_ioreg_t dma_base)
{
#if 0
	int bit = (1 << (5 + drive->select.b.unit));

	if(inb(dma_base + 2) & bit)
		return dmaproc(ide_dma_on, drive);
	else
#endif
		return dmaproc(ide_dma_off, drive);
}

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
	static unsigned long dma_table = 0;
	struct pci_dev *pdev;
	unsigned int ide_control;
	unsigned short pci_command;
	int h;

	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if(pdev->devfn == fn && pdev->bus->number == bus)
			break;
	}
	if(!pdev) {
		printk("ide_init_ns87415: Aieee, cannot find pdev for ns87415.\n");
		prom_halt();
	}
	sparc64_ide_pcibus = bus;
	sparc64_ide_pcidevfn = fn;

	pcibios_read_config_dword(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  0x40, &ide_control);

	printk(version);

	ide_control &= ~((1 << 6) | (1 << 8) | (1 << 9));
	ide_control |= ((1 << 4) | (1 << 5) /* | (1 << 16) | (1 << 17) */ );

	pcibios_write_config_dword(sparc64_ide_pcibus,
				   sparc64_ide_pcidevfn,
				   0x40, ide_control);

	/* Enable PCI bus mastering so we can do DMA if we so choose... */
	pcibios_read_config_word(sparc64_ide_pcibus,
				 sparc64_ide_pcidevfn,
				 PCI_COMMAND, &pci_command);
	pci_command |= PCI_COMMAND_MASTER;
	pcibios_write_config_word(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  PCI_COMMAND, pci_command);

	printk("ns87415: PCI bus mastering enabled.\n");

	/* Save dma regbase offsets for each hwif. */
	for(h = 0; h < MAX_HWIFS; h++) {
		ide_hwif_t *hwif = &ide_hwifs[h];

		/* See if primary or secondary. */
		if(hwif->io_ports[IDE_DATA_OFFSET] == sparc64_ide_regbase[0])
			hwif->dma_base = 0x0;
		else
			hwif->dma_base = 0x8;

		if(!dma_table)
			dma_table = __get_free_page(GFP_DMA);
		if(dma_table) {
			hwif->dmatable = (unsigned long *)dma_table;

			dma_table += (PRD_ENTRIES * PRD_BYTES);
			outl(virt_to_bus(hwif->dmatable),
			     sparc64_idedma_regbase + hwif->dma_base);

			hwif->dmaproc = &dmaproc;
		}
	}
}
