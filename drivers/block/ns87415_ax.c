/* $Id: ns87415_ax.c,v 1.1 1998-01-10 19:05:20 ecd Exp $
 * ns87415_ax.c: National Semiconductor 87415 PCI EIDE controller support.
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
#include "ide_modes.h"

static char *version =
   "ns87415_ax.c:v1.3 (DMA+PIO+ENH) 28/Aug/97 David S. Miller (davem@caipfs.rutgers.edu)\n";

int sparc64_ide_ports_known = 0;
ide_ioreg_t sparc64_ide_regbase[MAX_HWIFS];
ide_ioreg_t sparc64_idedma_regbase;
unsigned int sparc64_ide_irq;

static ide_hwif_t *ns_hwif0, *ns_hwif1;
static ide_drive_t *ns_drives[4];

static byte ns_active_pci_clocks[4];
static byte ns_recovery_pci_clocks[4];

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

	/* Stop DMA engine. */
	outb(inb(dma_base) & ~1, dma_base);

	/* Get DMA status. */
	dma_stat = inb(dma_base + 2);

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

	/* Clear all error bits. */
	outb(dma_stat & ~0x3, dma_base + 2);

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
				*table++ = cpu_to_le32(addr);
				*table++ = cpu_to_le32(bcount & 0xffff);
				addr += bcount;
				size -= bcount;
			}
		}
	} while(bh != NULL);
	if(count) {
		*--table |= cpu_to_le32(0x80000000); /* Set End of Table bit */
		return 0;
	}
	printk("%s: Empty DMA table?  Tell DaveM!\n", drive->name);
	return 1;
}

static int config_drive_for_dma(ide_drive_t *, ide_ioreg_t);

static int dmaproc(ide_dma_action_t func, ide_drive_t *drive)
{
	ide_ioreg_t dma_base = sparc64_idedma_regbase + HWIF(drive)->dma_base;
	unsigned int ide_config, bit, channel;
	unsigned int reading = (1 << 3);

	switch(func) {
	case ide_dma_off:
		/* fallthrough */
	case ide_dma_off_quietly:
	case ide_dma_on:
		drive->using_dma = (func == ide_dma_on);

		if(drive->using_dma)
			printk("%s: NS87415 DMA Enabled.\n", drive->name);
		else
			printk("%s: NS87415 DMA Disabled.\n", drive->name);

		/* If enabling DMA, we need to switch from IORDY to
		 * DMARQ/ACK handshakes, and vice versa.
		 */
		pcibios_read_config_dword(sparc64_ide_pcibus,
					  sparc64_ide_pcidevfn,
					  0x40, &ide_config);
		channel = HWIF(drive)->io_ports[IDE_DATA_OFFSET] !=
			sparc64_ide_regbase[0];

		if(channel == 0)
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

	case ide_dma_check:
		return config_drive_for_dma(drive, dma_base);

	case ide_dma_write:
		reading = 0;
		/* Fallthrough */
	case ide_dma_read:
		break;

	case ide_dma_begin:
		outb(inb(dma_base)|1, dma_base);
		return 0;

	case ide_dma_end:
	{
		byte dma_stat = inb(dma_base + 2);
		int rc = (dma_stat & 3) != 0;
		outb(inb(dma_base) & ~1, dma_base);	/* stop DMA */
		outb(dma_stat | 6, dma_base + 2);	/* clear INTR & ERROR */
		return rc;				/* verify DMA status */
	}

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

	if(drive->media != ide_disk)
		return 0;

	/* Issue it. */
	ide_set_handler(drive, &dma_intr, WAIT_CMD);

	OUT_BYTE(reading ? WIN_READDMA : WIN_WRITEDMA, IDE_COMMAND_REG);

	/* Drive is waiting for DMA req/ack signals to start popping,
	 * so enable DMA engine.
	 */
	outb(inb(dma_base)|1, dma_base);

	return 0;
}

static int config_drive_for_dma(ide_drive_t *drive, ide_ioreg_t dma_base)
{
	struct hd_driveid *id = drive->id;

	if(id && (id->capability & 1)) {
		if(id->field_valid & 2) {
			int bit = (1 << (5 + drive->select.b.unit));

			if((id->dma_mword & 0x404) == 0x404 ||
			   (id->dma_1word & 0x404) == 0x404) {
				outb((inb(dma_base + 2) & 0x60) | bit, dma_base + 2);
				return dmaproc(ide_dma_on, drive);
			}
		}
	}
	return dmaproc(ide_dma_off, drive);
}

static void ns87415_ax_program_modes(ide_drive_t *drive, unsigned int index)
{
	unsigned long flags;
	int channel, unit;
	byte cfg_reg, regval;

	channel = HWIF(drive)->io_ports[IDE_DATA_OFFSET] !=
		sparc64_ide_regbase[0];
	unit = drive->select.b.unit;

	cfg_reg = (0x44 + (8 * channel) + (4 * unit));

	/* We set both read and write PIO timings to be the same. */
	regval  = (17 - ns_active_pci_clocks[index]);
	regval |= ((16 - ns_recovery_pci_clocks[index]) << 4);

	/* Ok, now do it. */
	save_flags(flags);
	cli();
	pcibios_write_config_byte(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  cfg_reg, regval);
	pcibios_write_config_byte(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  cfg_reg + 1, regval);
	restore_flags(flags);
}

static void set_ide_modes(ide_drive_t *drive, unsigned int index,
			  ide_pio_data_t *d, int bus_speed)
{
	int setup_time, active_time, cycle_time = d->cycle_time;
	byte setup_count, active_count, pio_mode = d->pio_mode;
	byte recovery_count, recovery_count2, cycle_count;
	int recovery_time, clock_time;

	if(pio_mode > 5)
		pio_mode = 5;

	setup_time = ide_pio_timings[pio_mode].setup_time;
	active_time = ide_pio_timings[pio_mode].active_time;

	recovery_time = cycle_time - (setup_time + active_time);
	clock_time = 1000 / bus_speed;

	cycle_count  = (cycle_time  + clock_time - 1) / clock_time;
	setup_count  = (setup_time  + clock_time - 1) / clock_time;
	active_count = (active_time + clock_time - 1) / clock_time;

	if(active_count < 2)
		active_count = 2;

	recovery_count  = (recovery_time + clock_time - 1) / clock_time;
	recovery_count2 = cycle_count - (setup_count + active_count);

	if(recovery_count2 > recovery_count)
		recovery_count = recovery_count2;
	if(recovery_count < 2)
		recovery_count = 2;
	if(recovery_count > 17) {
		active_count += recovery_count - 17;
		recovery_count = 17;
	}

	if(active_count > 16)
		active_count = 16;
	if(recovery_count > 16)
		recovery_count = 16;

	printk("active[%d CLKS] recovery[%d CLKS]\n",
	       ns_active_pci_clocks[index] = active_count,
	       ns_recovery_pci_clocks[index] = recovery_count);

	ns87415_ax_program_modes(drive, index);
}

static void enable_channel_irq_line(ide_drive_t *drive)
{
	unsigned int ide_control;
	int bit;

	bit = (1 << (8 + (HWIF(drive) == ns_hwif1)));

	pcibios_read_config_dword(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  0x40, &ide_control);
	ide_control &= ~(bit);
	pcibios_write_config_dword(sparc64_ide_pcibus,
				   sparc64_ide_pcidevfn,
				   0x40, ide_control);
}

/* Configure for best PIO mode. */
static void tune_drive(ide_drive_t *drive, byte mode_wanted)
{
	ide_pio_data_t d;
	unsigned int index = 0;
	int bus_speed = ide_system_bus_speed();

	while(drive != ns_drives[index] && index <= 3)
		index++;

	if(index > 3) {
		printk("%s: Invalid drive index in ns87415_ax tune_drive()\n",
		       drive->name);
		return;
	}

	if(mode_wanted == 255)
		enable_channel_irq_line(drive);

	switch(mode_wanted) {
	case 6:
	case 7:
		/* Changes to Fast-devsel are unsupported. */
		return;

	case 8:
	case 9:
		mode_wanted &= 1;
		/* XXX set_prefetch_mode(index, mode_wanted); */
		printk("%s: %sbled NS87415 prefetching...\n",
		       drive->name,
		       mode_wanted ? "en" : "dis");
		return;
	};

	(void) ide_get_best_pio_mode(drive, mode_wanted, 5, &d);

	printk("%s: selected NS87415 PIO mode%d (%dns)%s ",
	       drive->name, d.pio_mode, d.cycle_time,
	       d.overridden ? " (overriding vendor mode)" : "");

	set_ide_modes(drive, index, &d, bus_speed);
}

static void setup_device_ptrs(void)
{
	int i;

	ns_hwif0 = &ide_hwifs[0];
	ns_hwif1 = &ide_hwifs[1];
	ns_drives[0] = &ns_hwif0->drives[0];
	ns_drives[1] = &ns_hwif0->drives[1];
	ns_drives[2] = &ns_hwif1->drives[0];
	ns_drives[3] = &ns_hwif1->drives[1];

	for(i = 0; i < 4; i++)
		ns_drives[i]->autotune = 1;
	ns_hwif0->tuneproc = tune_drive;
	ns_hwif1->tuneproc = tune_drive;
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

static void
ide_init_ns87415_ax(byte bus, byte fn)
{
	static unsigned long dma_table = 0;
	struct pci_dev *pdev;
	unsigned int ide_control;
	unsigned short pci_command;
	unsigned char pfsz;

	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if(pdev->devfn == fn && pdev->bus->number == bus)
			break;
	}
	if(!pdev) {
		printk("ide_init_ns87415_ax: Aieee, cannot find pdev for ns87415_ax.\n");
		prom_halt();
	}
	sparc64_ide_pcibus = bus;
	sparc64_ide_pcidevfn = fn;

	pcibios_read_config_dword(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  0x40, &ide_control);

	printk(version);

	/* We enable INTA, but disable the per-channel IRQ's.
	 * Later as drives are actually found, our tuneproc is
	 * called, if this is the first time we've seen a real
	 * probed drive for that channel, we enable his interrupt
	 * then.
	 *
	 * This works around a problem in the NS87415 part, where
	 * if no drives are connected to a channel, this will flood
	 * the cpu with unexpected interrupts.
	 */
	ide_control &= ~(1 << 6);
	ide_control |= ((1 << 8) | (1 << 9));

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

	setup_device_ptrs();

	/* Set chipset ident. */
	ns_hwif0->chipset = ide_ns87415_ax;
	ns_hwif0->pci_devid.vid = pdev->vendor;
	ns_hwif0->pci_devid.did = pdev->device;
	ns_hwif1->chipset = ide_ns87415_ax;
	ns_hwif1->pci_devid.vid = pdev->vendor;
	ns_hwif1->pci_devid.did = pdev->device;

	/* Save dma regbase offsets for each hwif. */
	ns_hwif0->dma_base = 0x0;
	ns_hwif1->dma_base = 0x8;

	/* Setup DMA tables... */
	dma_table = __get_free_page(GFP_DMA);
	ns_hwif0->dmatable = (unsigned long *)dma_table;
	dma_table += (PRD_ENTRIES * PRD_BYTES);
	outl(virt_to_bus(ns_hwif0->dmatable),
	     sparc64_idedma_regbase + ns_hwif0->dma_base);
	ns_hwif0->dmaproc = &dmaproc;

	ns_hwif1->dmatable = (unsigned long *)dma_table;
	outl(virt_to_bus(ns_hwif1->dmatable),
	     sparc64_idedma_regbase + ns_hwif1->dma_base);
	ns_hwif1->dmaproc = &dmaproc;

	/* Set sector size (on both channels) for prefetching to
	 * the default (512 bytes).
	 */
	pfsz = 0xee;
	pcibios_write_config_byte(sparc64_ide_pcibus,
				  sparc64_ide_pcidevfn,
				  0x55, pfsz);
}

void
ide_probe_for_ns87415_ax(void)
{
	byte index, bus, fn;

	for (index = 0; !pcibios_find_device(PCI_VENDOR_ID_NS, PCI_DEVICE_ID_NS_87415, index, &bus, &fn); ++index)
		ide_init_ns87415_ax(bus, fn);
}
