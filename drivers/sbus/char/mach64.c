/* $Id: mach64.c,v 1.6 1997-08-24 15:58:05 ecd Exp $
 * mach64.c: Ultra/PCI Mach64 console driver.
 *
 * Just about all of this is from the PPC/mac driver, see that for
 * author info.  I'm only responsible for grafting it into working
 * on PCI Ultra's.  The two drivers should be merged.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/pci.h>
#include <linux/bios32.h>
#include <linux/string.h>
#include <linux/tty.h>
#include <linux/console.h>
#include <linux/selection.h>
#include <linux/proc_fs.h>

#include <asm/oplib.h>
#include <asm/pbm.h>
#include <asm/fbio.h>
#include <asm/sbus.h>
#include <asm/linux_logo.h>

#include "pcicons.h"
#include "mach64.h"
#include "fb.h"

#define MACH64_REGOFF	0x7ffc00
#define MACH64_FBOFF	0x800000

static inline void mach64_waitq(int entries)
{
	unsigned short base = (0x8000 >> entries);

	while((pcivga_readl(MACH64_REGOFF + FIFO_STAT) & 0xffff) > base)
		barrier();
}

static inline void mach64_idle(void)
{
	mach64_waitq(16);
	while(pcivga_readl(MACH64_REGOFF + GUI_STAT) & 1)
		barrier();
}

#if 0	/* not used yet */
static void mach64_st_514(int offset, char val)
{
	mach64_waitq(5);
	pcivga_writeb(1,			MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb((offset & 0xff),		MACH64_REGOFF + DAC_W_INDEX);
	pcivga_writeb(((offset>>8)&0xff),	MACH64_REGOFF + DAC_DATA);
	pcivga_writeb(val,			MACH64_REGOFF + DAC_MASK);
	pcivga_writeb(0,			MACH64_REGOFF + DAC_CNTL);
}

static void mach64_st_pll(int offset, char val)
{
	mach64_waitq(3);
	pcivga_writeb(((offset<<2)|PLL_WR_EN),	MACH64_REGOFF + CLOCK_CNTL + 1);
	pcivga_writeb(val,			MACH64_REGOFF + CLOCK_CNTL + 2);
	pcivga_writeb(((offset<<2)&~PLL_WR_EN),	MACH64_REGOFF + CLOCK_CNTL + 1);
}
#endif

static int
mach64_mmap(struct inode *inode, struct file *file, struct vm_area_struct *vma,
	    long base, fbinfo_t *fb)
{
	return -ENOSYS;
}

static void
mach64_loadcmap(fbinfo_t *fb, int index, int count)
{
	unsigned char tmp;
	int i;

	mach64_waitq(2);
	tmp = pcivga_readb(MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb(tmp & 0xfc, MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb(0xff, MACH64_REGOFF + DAC_MASK);
	for(i = index; count--; i++) {
		mach64_waitq(4);
		pcivga_writeb(i, MACH64_REGOFF + DAC_W_INDEX);
		pcivga_writeb(fb->color_map CM(i, 0), MACH64_REGOFF + DAC_DATA);
		pcivga_writeb(fb->color_map CM(i, 1), MACH64_REGOFF + DAC_DATA);
		pcivga_writeb(fb->color_map CM(i, 2), MACH64_REGOFF + DAC_DATA);
	}
}

static void
mach64_blank(fbinfo_t *fb)
{
	unsigned char gen_cntl;

	gen_cntl = pcivga_readb(MACH64_REGOFF + CRTC_GEN_CNTL);
	gen_cntl |= 0x40;
	pcivga_writeb(gen_cntl, MACH64_REGOFF + CRTC_GEN_CNTL);
}

static void
mach64_unblank(fbinfo_t *fb)
{
	unsigned char gen_cntl;

	gen_cntl = pcivga_readb(MACH64_REGOFF + CRTC_GEN_CNTL);
	gen_cntl &= ~(0x4c);
	pcivga_writeb(gen_cntl, MACH64_REGOFF + CRTC_GEN_CNTL);
}

static struct mach64_info mach64;

int mach64_init(fbinfo_t *fb)
{
	struct pci_dev *pdev;
	struct pcidev_cookie *cookie;
	unsigned long addr;

	memset(&mach64, 0, sizeof(mach64));
	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if((pdev->vendor == PCI_VENDOR_ID_ATI) &&
		   (pdev->device == PCI_DEVICE_ID_ATI_264VT))
			break;
	}
	if(!pdev)
		return -1;

	addr = pdev->base_address[0];
	pcivga_iobase = pcivga_membase = 0;
	if((addr & PCI_BASE_ADDRESS_SPACE) == PCI_BASE_ADDRESS_SPACE_IO)
		pcivga_iobase = addr & PCI_BASE_ADDRESS_IO_MASK;
	else
		pcivga_membase = addr & PCI_BASE_ADDRESS_MEM_MASK;

	addr = pdev->base_address[1];
	if((addr & PCI_BASE_ADDRESS_SPACE) == PCI_BASE_ADDRESS_SPACE_IO)
		pcivga_iobase = addr & PCI_BASE_ADDRESS_IO_MASK;
	else
		pcivga_membase = addr & PCI_BASE_ADDRESS_MEM_MASK;

	if(!pcivga_iobase || !pcivga_membase) {
		prom_printf("mach64_init: I/O or MEM baseaddr is missing\n");
		prom_printf("mach64_init: ba[0]=%016lx ba[1]=%016lx\n",
			    pdev->base_address[0], pdev->base_address[1]);
		prom_halt();
	}

	printk("mach64_init: IOBASE[%016lx] MEMBASE[%016lx]\n",
		pcivga_iobase, pcivga_membase);

	cookie = (struct pcidev_cookie *)pdev->sysdata;
	fb->prom_node = cookie->prom_node;
	fb->proc_entry.node = cookie->pbm->prom_node;

	fb->type.fb_type = FBTYPE_PCI_MACH64;
	fb->type.fb_cmsize = 256;
	fb->info.private = (void *)&mach64;
	fb->base = pcivga_membase + MACH64_FBOFF;

	switch(pcivga_readl(MACH64_REGOFF + MEM_CNTL) & MEM_SIZE_ALIAS) {
	case MEM_SIZE_512K:
		mach64.total_vram = 0x80000;
		break;
	case MEM_SIZE_1M:
		mach64.total_vram = 0x100000;
		break;
	case MEM_SIZE_2M:
		mach64.total_vram = 0x200000;
		break;
	case MEM_SIZE_4M:
		mach64.total_vram = 0x400000;
		break;
	case MEM_SIZE_6M:
		mach64.total_vram = 0x600000;
		break;
	case MEM_SIZE_8M:
		mach64.total_vram = 0x800000;
		break;
	default:
		mach64.total_vram = 0x80000;
		break;
	}

	if ((pcivga_readl(MACH64_REGOFF + CONFIG_CHIP_ID)
					& CFG_CHIP_TYPE) == MACH64_VT_ID)
		mach64.flags |= MACH64_MASK_VT;

	printk("mach64_init: total_vram[%08x] is_vt_chip[%d]\n",
		mach64.total_vram, mach64.flags & MACH64_MASK_VT ? 1 : 0);

	fb->mmap = mach64_mmap;
	fb->loadcmap = mach64_loadcmap;
	fb->ioctl = 0;
	fb->reset = 0;
	fb->blank = mach64_blank;
	fb->unblank = mach64_unblank;
	fb->setcursor = 0;

	return 0;
}

#if 0
static unsigned char mach64_crt[] = {
	0x5f, 0x4f, 0x50, 0x82, 0x55, 0x81, 0xbf, 0x1f,
	0x00, 0x4f, 0x0d, 0x0e, 0x00, 0x00, 0x00, 0x00,
	0x9c, 0xae, 0x8f, 0x28, 0x1f, 0x96, 0xb9, 0xa3
};

static unsigned char mach64_ac[] = {
	0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
	0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f,
	0x0c, 0x00, 0x0f, 0x08, 0x00
};

static unsigned char mach64_gc[] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0e, 0x00,
	0xff
};

static unsigned char mach64_seq[] = {
	0x03, 0x00, 0x03, 0x00, 0x02
};

static unsigned char mach64_dac[] = {
	0x3f, 0x3f, 0x3f, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x2a, 0x00, 0x2a, 0x00,
	0x00, 0x2a, 0x2a, 0x2a, 0x00, 0x00,
	0x2a, 0x00, 0x2a, 0x2a, 0x15, 0x00,
	0x2a, 0x2a, 0x2a, 0x15, 0x15, 0x15,
	0x15, 0x15, 0x3f, 0x15, 0x3f, 0x15,
	0x15, 0x3f, 0x3f, 0x3f, 0x15, 0x15,
	0x3f, 0x15, 0x3f, 0x3f, 0x3f, 0x15
};

int mach64_init(void)
{
	unsigned char vgaregs[0x400];
	struct pci_dev *pdev;
	unsigned long reg_base;
	volatile unsigned int xxx;
	unsigned int user;
	unsigned short cmd;
	unsigned long reg;
	unsigned long offset;
	int i, j;

	for (pdev = pci_devices; pdev; pdev = pdev->next)
		if ((pdev->vendor == PCI_VENDOR_ID_ATI) &&
		    (pdev->device == PCI_DEVICE_ID_ATI_264VT))
			break;
	prom_printf("Found PCI device %016lx\n", (unsigned long)pdev);
	if (!pdev)
		return -1;

	prom_printf("%s: bus %d, device %d, function %d\n", __FUNCTION__,
		    pdev->bus->number, pdev->devfn >> 3, pdev->devfn & 0x07);

	pcibios_read_config_word(pdev->bus->number, pdev->devfn,
				 PCI_COMMAND, &cmd);
	prom_printf("%s: cmd = %04x\n", __FUNCTION__, cmd);
	if (cmd != 0xffff) {
		cmd |= PCI_COMMAND_IO;
		pcibios_write_config_word(pdev->bus->number, pdev->devfn,
				 	  PCI_COMMAND, cmd);
		cmd |= PCI_COMMAND_MEMORY;
		pcibios_write_config_word(pdev->bus->number, pdev->devfn,
				 	  PCI_COMMAND, cmd);
/*
		cmd |= PCI_COMMAND_VGA_PALETTE;
		pcibios_write_config_word(pdev->bus->number, pdev->devfn,
				 	  PCI_COMMAND, cmd);
*/
		pcibios_read_config_word(pdev->bus->number, pdev->devfn,
					 PCI_COMMAND, &cmd);
		prom_printf("%s: cmd = %04x\n", __FUNCTION__, cmd);
	}

	pcivga_membase = pdev->base_address[0] & PCI_BASE_ADDRESS_MEM_MASK;
	prom_printf("%s: Mem at %016lx\n", __FUNCTION__, pcivga_membase);

	reg_base = pdev->base_address[1] & PCI_BASE_ADDRESS_IO_MASK;
	prom_printf("%s: I/O at %016lx\n", __FUNCTION__, reg_base);

	reg_base = pdev->base_address[0] & PCI_BASE_ADDRESS_MEM_MASK;
	reg_base += 0x7ffc00;
	prom_printf("%s: I/O at %016lx\n", __FUNCTION__, reg_base);

	/* Don't know if this is necessary. */
#if 0
	xxx = readl(reg_base + MEM_CNTL);
	prom_printf("%s: MEM CNTL %08x\n", __FUNCTION__, xxx);
	xxx &= ~(MEM_BNDRY | MEM_BNDRY_EN);
	writel(xxx, reg_base + MEM_CNTL);
#endif
	xxx = readl(reg_base + MEM_CNTL);
	prom_printf("%s: MEM CNTL %08x\n", __FUNCTION__, xxx);

	/* Don't know if this is necessary. */
#if 0
	xxx = readl(reg_base + CONFIG_CNTL);
	prom_printf("%s: CNTL %08x\n", __FUNCTION__, xxx);
	xxx |= VGA_APERTURE_ENABLE;
	writel(xxx, reg_base + CONFIG_CNTL);
#endif
	xxx = readl(reg_base + CONFIG_CNTL);
	prom_printf("%s: CNTL %08x\n", __FUNCTION__, xxx);

	xxx = readl(reg_base + CONFIG_CHIP_ID);
	prom_printf("%s: Chip ID %08x\n", __FUNCTION__, xxx);

	xxx = readl(reg_base + MEM_VGA_WP_SEL);
	prom_printf("%s: VGA WP SEL %08x\n", __FUNCTION__, xxx);

	xxx = readl(reg_base + MEM_VGA_RP_SEL);
	prom_printf("%s: VGA RP SEL %08x\n", __FUNCTION__, xxx);

	xxx = readl(reg_base + CONFIG_STAT0);
	prom_printf("%s: STAT0 %08x\n", __FUNCTION__, xxx);

	xxx = readl(reg_base + CONFIG_STAT1);
	prom_printf("%s: STAT1 %08x\n", __FUNCTION__, xxx);

	pcibios_read_config_dword(pdev->bus->number, pdev->devfn,
				  0x40, &user);
	prom_printf("%s: user_config %08x\n", __FUNCTION__, user);

	pcivga_iobase = pdev->base_address[1] & PCI_BASE_ADDRESS_IO_MASK;

	cli();
	for (reg = 0x3c0UL; reg < 0x3d0UL; reg++) {
		vgaregs[reg - 0x3c0] = pcivga_inb(reg);
	}
	sti();

	prom_printf("Register read test done\n");
	for (reg = 0x3c0UL; reg < 0x3d0UL; reg++) {
		prom_printf("inb(0x%lx) = %02x\n", reg, vgaregs[reg - 0x3c0]);
	}

	/* prom_halt(); */

	cli();
	/* Write Misc. Output Register. */
	pcivga_outb(0x67, 0x3c2);

	/* Sync Reset on. */
	pcivga_outb(0x00, 0x3c4);
	pcivga_outb(0x01, 0x3c5);

	/* Write Sequencer Registers. */
	pcivga_outb(0x01, 0x3c4);
	pcivga_outb(mach64_seq[1] | 0x20, 0x3c5);
	for (i = 2; i < sizeof(mach64_seq); i++) {
		pcivga_outb(i, 0x3c4);
		pcivga_outb(mach64_seq[i], 0x3c5);
	}

	/* Sync Reset off. */
	pcivga_outb(0x00, 0x3c4);
	pcivga_outb(0x03, 0x3c5);

	/* Unprotect CRT Registers 0-7. */
	pcivga_outb(0x11, 0x3d4);
	pcivga_outb(pcivga_inb(0x3d5) & 0x7f, 0x3d5);
	/* Write CRT Registers. */
	for (i = 0; i < sizeof(mach64_crt); i++) {
		pcivga_outb(i, 0x3d4);
		pcivga_outb(mach64_crt[i], 0x3d5);
	}

	/* Write Graphics Controller Registers. */
	for (i = 0; i < sizeof(mach64_gc); i++) {
		pcivga_outb(i, 0x3ce);
		pcivga_outb(mach64_gc[i], 0x3cf);
	}

	/* Write Attribute Controller Registers. */
	for (i = 0; i < sizeof(mach64_ac); i++) {
		pcivga_inb(0x3da);
		pcivga_outb(i, 0x3c0);
		pcivga_outb(mach64_ac[i], 0x3c0);
	}

	/* Set Color Table. */
	pcivga_outb(0, 0x3c8);
	for (i = 0; i < 16; i++) {
		for (j = 0; j < 16; j++) {
			pcivga_outb(mach64_dac[3 * j + 0], 0x3c9);
			pcivga_outb(mach64_dac[3 * j + 1], 0x3c9);
			pcivga_outb(mach64_dac[3 * j + 2], 0x3c9);
		}
	}

	/* Load Font. */
	pcivga_outb(0x00, 0x3c4);	/* First, the sequencer */
	pcivga_outb(0x01, 0x3c5);	/* Synchronous reset */
	pcivga_outb(0x02, 0x3c4);
	pcivga_outb(0x04, 0x3c5);	/* CPU writes only to map 2 */
	pcivga_outb(0x04, 0x3c4);
	pcivga_outb(0x07, 0x3c5);	/* Sequential addressing */
	pcivga_outb(0x00, 0x3c4);
	pcivga_outb(0x03, 0x3c5);	/* Clear synchronous reset */

	pcivga_outb(0x04, 0x3ce);	/* Now, the graphics controller */
	pcivga_outb(0x02, 0x3cf);	/* Select map 2 */
	pcivga_outb(0x05, 0x3ce);
	pcivga_outb(0x00, 0x3cf);	/* Disable odd-even addressing */
	pcivga_outb(0x06, 0x3ce);
	pcivga_outb(0x00, 0x3cf);	/* Map start at 0xa0000 */

	offset = 0xa0000;
	for (i = 0; i < sizeof(vga_font); i++)
		pcivga_writeb(vga_font[i], offset);

	pcivga_outb(0x00, 0x3c4);	/* First, the sequencer */
	pcivga_outb(0x01, 0x3c5);	/* Synchronous reset */
	pcivga_outb(0x02, 0x3c4);
	pcivga_outb(0x03, 0x3c5);	/* CPU writes to maps 0 and 1 */
	pcivga_outb(0x04, 0x3c4);
	pcivga_outb(0x03, 0x3c5);	/* Odd-even addressing */
	pcivga_outb(0x03, 0x3c4);
	pcivga_outb(0x0a, 0x3c5);	/* Character Map Select */
	pcivga_outb(0x00, 0x3c4);
	pcivga_outb(0x03, 0x3c5);	/* Clear synchronous reset */

	pcivga_outb(0x04, 0x3ce);	/* Now, the graphics controller */
	pcivga_outb(0x00, 0x3cf);	/* Select map 0 */
	pcivga_outb(0x05, 0x3ce);
	pcivga_outb(0x10, 0x3cf);	/* Enable odd-even addressing */
	pcivga_outb(0x06, 0x3ce);
	pcivga_outb(0x0e, 0x3cf);	/* Map start at 0xb8000 */

	/* Turn Screen on. */
	pcivga_outb(0x01, 0x3c4);
	pcivga_outb(pcivga_inb(0x3c5) & 0xdf, 0x3c5);

	/* Enable Video Output. */
	pcivga_inb(0x3da);
	pcivga_outb(0x20, 0x3c0);

	sti();

	/* Clear Screen. */
	offset = 0xb8000;
        for (i = 0; i < 80 * 25; i++)
		pcivga_writew(0x0000, (offset + (i << 1)));

	/* Test, doesn't show a thing... */
	offset = 0x0;
        for (i = 0; i < 0x200000; i++)
		writeb(i, (mem_base + offset + i));

	return 0;
}
#endif
