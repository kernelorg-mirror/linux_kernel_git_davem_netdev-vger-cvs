/* $Id: cmd646.c,v 1.4 1998-04-23 09:54:50 davem Exp $
 * cmd646.c: Enable interrupts at initialization time on Ultra/PCI machines.
 *           Note, this driver is not used at all on other systems because
 *           there the "BIOS" has done all of the following already.
 *
 * Copyright (C) 1998       Eddie C. Dost  (ecd@skynet.be)
 * Copyright (C) 1998       David S. Miller (davem@dm.cobaltmicro.com)
 */

#include <linux/pci.h>
#include <linux/delay.h>
#include <asm/io.h>
#include "ide.h"

/* Not working just yet... */
#undef UDMA_ENABLE

static int cmd646_config_drive_for_dma(ide_drive_t *drive)
{
	struct hd_driveid *id = drive->id;
	ide_hwif_t *hwif = HWIF(drive);

	/* Even if the drive is not _currently_ in a DMA
	 * mode, we succeed, and we'll enable it manually
	 * below in cmd646_dma_onoff.
	 */
	if(id && (id->capability & 1) && !hwif->no_autodma) {
		if(id->field_valid & 0x0004) {
			if(id->dma_ultra & 0x0007)
				return hwif->dmaproc(ide_dma_on, drive);
		}
		if(id->field_valid & 0x0002)
			if((id->dma_mword & 0x0004) || (id->dma_1word & 0x0004))
				return hwif->dmaproc(ide_dma_on, drive);
	}
	return hwif->dmaproc(ide_dma_off_quietly, drive);
}

/* This is fun.  -DaveM */
#define IDE_SETXFER		0x03
#define IDE_SETFEATURE		0xef
#define IDE_DMA2_ENABLE		0x22
#define IDE_DMA1_ENABLE		0x21
#define IDE_DMA0_ENABLE		0x20
#define IDE_UDMA2_ENABLE	0x42
#define IDE_UDMA1_ENABLE	0x41
#define IDE_UDMA0_ENABLE	0x40

static __inline__ unsigned char dma2_bits_to_command(unsigned char bits)
{
	if(bits & 0x04)
		return IDE_DMA2_ENABLE;
	if(bits & 0x02)
		return IDE_DMA1_ENABLE;
	return IDE_DMA0_ENABLE;
}

static __inline__ unsigned char udma2_bits_to_command(unsigned char bits)
{
	if(bits & 0x04)
		return IDE_UDMA2_ENABLE;
	if(bits & 0x02)
		return IDE_UDMA1_ENABLE;
	return IDE_UDMA0_ENABLE;
}

static __inline__ int wait_for_ready(ide_drive_t *drive)
{
	int timeout = 100000;

	while(--timeout) {
		byte stat = GET_STAT();

		if(!(stat & BUSY_STAT) && !(stat & ERR_STAT)) {
			if(stat & READY_STAT)
				break;
		}
		if(stat & ERR_STAT)
			return 1;
	}
	if(timeout == 0)
		return 1;

	/* Success. */
	return 0;
}

/* Caller my __cli() so this runs with ints off. */
static int cmd646_do_setfeature(ide_drive_t *drive, byte command)
{
	byte old_select;

	old_select = IN_BYTE(IDE_SELECT_REG);
	OUT_BYTE(drive->select.all, IDE_SELECT_REG);
	OUT_BYTE(IDE_SETXFER, IDE_FEATURE_REG);
	OUT_BYTE(command, IDE_NSECTOR_REG);
	if(wait_for_ready(drive))
		goto fail;
	OUT_BYTE(IDE_SETFEATURE, IDE_COMMAND_REG);
	if(wait_for_ready(drive))
		goto fail;

	/* Success. */
	OUT_BYTE(old_select, IDE_SELECT_REG);
	return 0;

	/* Failure. */
fail:
	OUT_BYTE(old_select, IDE_SELECT_REG);
	return 1;
}

static int cmd646_dma2_enable(ide_drive_t *drive, unsigned long dma_base)
{
	unsigned long flags;
	byte unit = (drive->select.b.unit & 0x01);
	byte bits = (drive->id->dma_mword | drive->id->dma_1word) & 0x07;
	int ret = 0;

	__save_and_cli(flags);
	if(cmd646_do_setfeature(drive, dma2_bits_to_command(bits)) == 0) {
		/* Enable DMA */
		outb(inb(dma_base+2)|(1<<(5+unit)), dma_base+2);
	} else {
		ret = 1;
	}
	__restore_flags(flags);
	return ret;
}

#ifdef UDMA_ENABLE
static int cmd646_udma_enable(ide_drive_t *drive, unsigned long dma_base)
{
	unsigned long flags;
	byte unit = (drive->select.b.unit & 0x01);
	byte udma_ctrl, bits = drive->id->dma_ultra & 0x07;
	byte udma_timing_bits;
	int ret = 0;

	__save_and_cli(flags);
	if(cmd646_do_setfeature(drive, udma2_bits_to_command(bits)) == 0) {
		/* Enable DMA and UltraDMA */
		outb(inb(dma_base+2)|(1<<(5+unit)), dma_base+2);

		udma_ctrl = inb(dma_base + 3);

		/* Put this channel into UDMA mode. */
		udma_ctrl |= (1 << unit);

		/* Set UDMA2 usable timings. */
		if(bits & 0x04)
			udma_timing_bits = 0x10;
		else if(bits & 0x02)
			udma_timing_bits = 0x20;
		else
			udma_timing_bits = 0x30;
		udma_ctrl &= ~(0x30 << (unit * 2));
		udma_ctrl |=  (udma_timing_bits << (unit * 2));

		outb(udma_ctrl, dma_base+3);
	} else {
		ret = 1;
	}
	__restore_flags(flags);
	return ret;
}
#endif /* UDMA_ENABLE */

static int cmd646_dma_onoff(ide_drive_t *drive, int enable)
{
	if(enable) {
		ide_hwif_t *hwif = HWIF(drive);
		unsigned long dma_base = hwif->dma_base;
		struct hd_driveid *id = drive->id;
#ifdef UDMA_ENABLE
		unsigned int class_rev;

		pci_read_config_dword(hwif->pci_dev, PCI_CLASS_REVISION, &class_rev);
		class_rev &= 0xff;
		/* UltraDMA only supported on PCI646U and PCI646U2,
		 * which correspond to revisions 0x03 and 0x05 respectively.
		 * Actually, although the CMD tech support people won't
		 * tell me the details, the 0x03 revision is so full
		 * of hardware bugs wrt. UDMA that it cannot be used.
		 * So we only do this on revision 0x05.
		 */
		if((class_rev == 0x05) &&
		   (id->field_valid & 0x0004) &&
		   (id->dma_ultra & 0x0007))
			cmd646_udma_enable(drive, dma_base);
		else
#endif
			/* Many drives do not like to be put into
			 * MDMA2 mode when they are already in it.
			 */
			if((id->dma_mword & 0x0404) == 0x0004)
				cmd646_dma2_enable(drive, dma_base);
	}
	drive->using_dma = enable;
	return 0;
}

static int cmd646_dmaproc(ide_dma_action_t func, ide_drive_t *drive)
{
	if(func == ide_dma_check)
		return cmd646_config_drive_for_dma(drive);
	else if(func == ide_dma_on || func == ide_dma_off || func == ide_dma_off_quietly)
		return cmd646_dma_onoff(drive, (func == ide_dma_on));
	else if(func == ide_dma_end) {
		unsigned long dma_base = HWIF(drive)->dma_base;
		byte dma_stat = inb(dma_base+2);
		int rc = (dma_stat & 6) != 4;
#if 0		/* XXX UDMA debugging -DaveM */
		printk("D<%d:%x:%x", drive->select.b.unit, dma_stat,
		       inb(dma_base + 3));
		/* In UDMA mode, I get early interrupts,
		 * no DMA error conditions, but the DMA
		 * transfer is not complete, aparently we
		 * need to sit for a bit. -DaveM
		 */
		if((dma_stat & 7) == 1) {
			do {	dma_stat = inb(dma_base+2);
			} while((dma_stat & 7)==1);
		}
		printk(">");
#endif
		outb(inb(dma_base)&~1, dma_base);
		outb(dma_stat|7, dma_base+2);
		return rc;	/* verify good DMA status */
	}

	/* Other cases are done by generic IDE-DMA code. */
	return ide_dmaproc(func, drive);
}

__initfunc(void ide_init_cmd646 (ide_hwif_t *hwif))
{
	struct pci_dev *dev = hwif->pci_dev;
	unsigned char mrdmode, stat;
	int timeout;

	hwif->chipset = ide_cmd646;

	/* Set a good latency timer value. */
	(void) pci_write_config_byte(dev, PCI_LATENCY_TIMER, 240);

	/* Setup interrupts. */
	(void) pci_read_config_byte(dev, 0x71, &mrdmode);
	mrdmode &= ~(0x30);
	(void) pci_write_config_byte(dev, 0x71, mrdmode);

	/* Use MEMORY READ LINE for reads.
	 * NOTE: Although not mentioned in the PCI0646U specs,
	 *       these bits are write only and won't be read
	 *       back as set or not.  The PCI0646U2 specs clarify
	 *       this point.
	 */
	(void) pci_write_config_byte(dev, 0x71, mrdmode | 0x02);

	/* Set reasonable active/recovery/address-setup values. */
	(void) pci_write_config_byte(dev, 0x53, 0x40);
	(void) pci_write_config_byte(dev, 0x54, 0x3f);
	(void) pci_write_config_byte(dev, 0x55, 0x40);
	(void) pci_write_config_byte(dev, 0x56, 0x3f);
	(void) pci_write_config_byte(dev, 0x57, 0x5c);
	(void) pci_write_config_byte(dev, 0x58, 0x3f);
	(void) pci_write_config_byte(dev, 0x5b, 0x3f);

	hwif->dmaproc = &cmd646_dmaproc;

	/* Reset the IDE interface. */
	timeout = 10000;
	outb(12, hwif->io_ports[IDE_CONTROL_OFFSET]);
	udelay(10);
	outb(8, hwif->io_ports[IDE_CONTROL_OFFSET]);
	do {
		udelay(50);
		stat = inb(hwif->io_ports[IDE_STATUS_OFFSET]);
		if (stat == 0xff)
			break;
	} while ((stat & BUSY_STAT) && --timeout);
}
