/* $Id: mach64.c,v 1.4 1997-08-23 21:18:47 ecd Exp $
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

#include <asm/oplib.h>

#include "pcicons.h"
#include "mach64.h"

extern unsigned char linux_logo_red[];
extern unsigned char linux_logo_green[];
extern unsigned char linux_logo_blue[];
extern unsigned char linux_logo[];
#define LINUX_LOGO_COLORS 215

struct mach64_regvals {
     int	offset[3];		 /* first pixel address */

     int	crtc_h_sync_strt_wid[3]; /* depth dependant */
     int	crtc_gen_cntl[3];
     int	mem_cntl[3];

     int	crtc_h_tot_disp;         /* mode dependant */
     int	crtc_v_tot_disp;
     int	crtc_v_sync_strt_wid;
     int	crtc_off_pitch;

     unsigned char clock_val[2];        /* vals for 20 and 21 */
};

/* Register values for 1280x1024, 60Hz mode (20) */
static struct mach64_regvals mach64_reg_init_20 = {
	{ 0, 0, 0 },
	{ 0x002e02a7, 0x002e02a7, 0x002e02a7},
	{ 0x03070200, 0x03070200, 0x03070200},
	{ 0x0200cb22, 0x0300cb23, 0x0600cb24 },
	
	0x9f00d2, 0x03ff0429, 0x00030400, 0x28000000,
	{ 0x00, 0xaa }
};

/* Register values for 1152x900, 75Hz mode (19) */
static struct mach64_regvals mach64_reg_init_19 = {
	{ (18 * 1152 + 64), 0, 0 },
	{ 0x00100097, 0x00300194, 0x00300194 },
	{ 0x030a8200, 0x030e0300, 0x030e0300 },
	{ 0x02673b73, 0x0300cb22, 0x0600cb23 },
    
	0x008f00bb,
	0x038303b0,
	0x00080385,
	0x24000000,

	{ 0x00, 0xdd }
};

/* Register values for 1152x870, 75Hz mode (18) */
static struct mach64_regvals mach64_reg_init_18 = {
	{ 0, 0, 0 },
	{ 0x300295, 0x300194, 0x300194 },
	{ 0x3060200, 0x30e0300, 0x30e0300 },
	{ 0x200cb21, 0x300cb22, 0x600cb23 },
    
	0x008f00b5,
	0x03650392,
	0x00230368,
	0x24000000,

	{ 0x00, 0x9d }
	/* pixel clock = 100.33MHz for V=75.31Hz */
};

/* Register values for 1024x768, 75Hz mode (17) */
static struct mach64_regvals mach64_reg_init_17 = {
    { 0, 0, 0 },

    { 0x2c0283, 0x2c0182, 0x2c0182 },
    { 0x3060200, 0x30a0300, 0x30a0300 },
    { 0x200cb21, 0x300cb22, 0x600cb23 },
    
    0x7f00a3, 0x2ff031f, 0x30300, 0x20000000,
    { 0x01, 0xf7 }
};

/* Register values for 1024x768, 72Hz mode (15) */
static struct mach64_regvals mach64_reg_init_15 = {
    { 0, 0, 0 },

    { 0x310284, 0x310183, 0x310183 },
    { 0x3060200, 0x3090300, 0x3090600 },
    { 0x200cb21, 0x300cb22, 0x600cb23 },
    
    0x7f00a5, 0x2ff0325, 0x260302, 0x20000000,
    { 0x01, 0xeb }
};    

/* Register values for 1024x768, 60Hz mode (14) */
static struct mach64_regvals mach64_reg_init_14 = {
	{ 0, 0, 0 },
    { 0x310284, 0x310183, 0x310183 },
    { 0x3060200, 0x3080300, 0x30f0600 },
    { 0x200cb21, 0x300cb22, 0x600cb23 },
    
    0x7f00a7, 0x2ff0325, 0x260302, 0x20000000,
    { 0x01, 0xcc }
};  

/* Register values for 832x624, 75Hz mode (13) */
static struct mach64_regvals mach64_reg_init_13 = {
	{ 0, 0, 0 },

    { 0x28026d, 0x28016c, 0x28016c },
    { 0x3060200, 0x3080300, 0x30f0600 },
    { 0x200cb21, 0x300cb21, 0x600cb22 },
    
    0x67008f, 0x26f029a, 0x230270, 0x1a000000,
    { 0x01, 0xb4 }
};

/* Register values for 800x600, 75Hz mode (12) */
static struct mach64_regvals mach64_reg_init_12 = {
	{ 0, 0, 0 },
    { 0x2a0267, 0x2a0166, 0x2a0565 },
    { 0x3040200, 0x3060300, 0x30d0600 },
    { 0x200cb21, 0x300cb21, 0x600cb22 },
    
    0x630083, 0x2570270, 0x30258, 0x19000000,
    { 0x01, 0x9c }
	/* pixel clock = 49.11MHz for V=74.40Hz */
};

/* Register values for 800x600, 72Hz mode (11) */
static struct mach64_regvals mach64_reg_init_11 = {
	{ 0, 0, 0 },
    
    { 0x002f026c, 0x002f016b, 0x002f056a },
    { 0x03040200, 0x03060300, 0x030d0600 },
    { 0x0207cb21, 0x0307cb21, 0x0607cb22 },
    
    0x630081, 0x257029b, 0x6027c, 0x19000000,
    { 0x01, 0x9d }
	/* pixel clock = 49.63MHz for V=71.66Hz */
};

/* Register values for 800x600, 60Hz mode (10) */
static struct mach64_regvals mach64_reg_init_10 = {
	{ 0, 0, 0 },
    { 0x30026a, 0x300169, 0x300568 },
    { 0x3030200, 0x3050300, 0x30b0600 },
    { 0x200cb21, 0x300cb21, 0x600cb22 },
    
    0x630083, 0x2570273, 0x40258, 0x19000000,
    { 0x02, 0xfb }
/* pixel clock = 41.41MHz for V=59.78Hz */
};

/* Register values for 640x480, 67Hz mode (6) */
static struct mach64_regvals mach64_reg_init_6 = {
	{ 0, 0, 0 },

    { 0x280259, 0x280158, 0x280557 },
    { 0x3030200, 0x3040300, 0x3080600 },
    { 0x200cb21, 0x300cb21, 0x600cb22 },
    
    0x4f006b, 0x1df020c, 0x2301e2, 0x14000000,
    { 0x02, 0xbe }
};

/* Register values for 640x480, 60Hz mode (5) */
static struct mach64_regvals mach64_reg_init_5 = {
	{ 0, 0, 0 },
	
    { 0x2c0253, 0x2c0152, 0x2c0551 },
    { 0x3030200, 0x3040300, 0x3060600 },
    { 0x200cb21, 0x300cb21, 0x600cb22 },
    
    0x4f0063, 0x1df020c, 0x2201e9, 0x14000000,
    { 0x02, 0x9e }
};

static struct mach64_regvals *mach64_reg_init[20] = {
	NULL, NULL, NULL, NULL,
	&mach64_reg_init_5,
	&mach64_reg_init_6,
	NULL,
	NULL, NULL,
	&mach64_reg_init_10,
	&mach64_reg_init_11,
	&mach64_reg_init_12,
	&mach64_reg_init_13,
	&mach64_reg_init_14,
	&mach64_reg_init_15,
	NULL,
	&mach64_reg_init_17,
	&mach64_reg_init_18,
	&mach64_reg_init_19,
	&mach64_reg_init_20
};

static int total_vram;
static int is_vt_chip;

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

static void mach64_st_514(int offset, char val)
{
	mach64_waitq(5);
	pcivga_writeb(1,			(MACH64_REGOFF + DAC_CNTL));
	pcivga_writeb((offset & 0xff),		(MACH64_REGOFF + DAC_W_INDEX));
	pcivga_writeb(((offset>>8)&0xff),	(MACH64_REGOFF + DAC_DATA));
	pcivga_writeb(val,			(MACH64_REGOFF + DAC_MASK));
	pcivga_writeb(0,			(MACH64_REGOFF + DAC_CNTL));
}

static void mach64_st_pll(int offset, char val)
{
	mach64_waitq(3);
	pcivga_writeb(((offset<<2)|PLL_WR_EN),	(MACH64_REGOFF + CLOCK_CNTL + 1));
	pcivga_writeb(val,			(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(((offset<<2)&~PLL_WR_EN),	(MACH64_REGOFF + CLOCK_CNTL + 1));
}

void mach64_set_palette(unsigned int *red, unsigned int *green,
			unsigned int *blue, int index, int ncolors)
{
	int i, scale;
	unsigned char tmp;

	mach64_waitq(2);
	tmp = pcivga_readb(MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb(tmp & 0xfc,		(MACH64_REGOFF + DAC_CNTL));
	pcivga_writeb(0xff,			(MACH64_REGOFF + DAC_MASK));
	scale = 0;
	for(i = 0; i < ncolors; i++) {
		mach64_waitq(4);
		pcivga_writeb((index+i)<<scale,	(MACH64_REGOFF + DAC_W_INDEX));
		pcivga_writeb(red[i],		(MACH64_REGOFF + DAC_DATA));
		pcivga_writeb(green[i],		(MACH64_REGOFF + DAC_DATA));
		pcivga_writeb(blue[i],		(MACH64_REGOFF + DAC_DATA));
	}
}

static void
mach64_draw_logo_8(void)
{
	unsigned char *fb = (unsigned char *)(pcivga_membase + MACH64_FBOFF);
	unsigned char *p = linux_logo;
	unsigned char tmp;
	int i;

	mach64_waitq(2);
	tmp = pcivga_readb(MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb(tmp & 0xfc, MACH64_REGOFF + DAC_CNTL);
	pcivga_writeb(0xff, MACH64_REGOFF + DAC_MASK);
	for(i = 0; i < LINUX_LOGO_COLORS; i++) {
		mach64_waitq(4);
		pcivga_writeb(32 + i, MACH64_REGOFF + DAC_W_INDEX);
		pcivga_writeb(linux_logo_red[i], MACH64_REGOFF + DAC_DATA);
		pcivga_writeb(linux_logo_green[i], MACH64_REGOFF + DAC_DATA);
		pcivga_writeb(linux_logo_blue[i], MACH64_REGOFF + DAC_DATA);
	}

	fb += 18 * 1152;
	fb += 64;
	for (i = 0; i < 80; i++, fb += 1152, p += 80)
		memcpy(fb, p, 80);
}

static __u32 expand_bits_8[16] = {
	0x00000000,
	0x000000ff,
	0x0000ff00,
	0x0000ffff,
	0x00ff0000,
	0x00ff00ff,
	0x00ffff00,
	0x00ffffff,
	0xff000000,
	0xff0000ff,
	0xff00ff00,
	0xff00ffff,
	0xffff0000,
	0xffff00ff,
	0xffffff00,
	0xffffffff
};

static __u32 expand_bits_16[4] = {
	0x00000000,
	0x0000ffff,
	0xffff0000,
	0xffffffff
};

static void
mach64_blitc(unsigned int charattr, unsigned long addr)
{

}


static char mstr[] = "Hello World!";

static void mach64_hello(void)
{
	unsigned long fbuff = pcivga_membase + MACH64_FBOFF
				+ 18 * 1152 + 32 * 1152 + 576;
	__u32 *fb;
	unsigned int bg = 0x01010101;
	unsigned int fg = 0x00000000;
	unsigned char *fp, *msg;
	int i = 0;

	msg = &mstr[0];
	while(*msg) {
		int l;

		fb = (__u32 *) (fbuff + (8 * i++));

		fp = &vga_font[*msg * 16];
		for(l = 0; l < 16; l++) {
			int bits = *fp++;
			__u32 data;

			data = expand_bits_8[bits >> 4];
			fb[0] = (data & fg) | (~data & bg);
			data = expand_bits_8[bits & 0x0f];
			fb[1] = (data & fg) | (~data & bg);
			fb = (__u32 *) (((unsigned long)fb) + 1152);
		}
		msg++;
	}
}

static struct mach64_info mach64;

int mach64_init(void)
{
	struct mach64_regvals *init;
	struct pci_dev *pdev;
	unsigned long addr, tmp;
	unsigned short cmd;
	int mode, cmode;
	int red[16], grn[16], blu[16];
	int i;

	/* XXX Tweak these */
	mode = 18;
	cmode = 0;

	init = mach64_reg_init[mode];

	memset(&mach64, 0, sizeof(mach64));
	for(pdev = pci_devices; pdev; pdev = pdev->next) {
		if((pdev->vendor == PCI_VENDOR_ID_ATI) &&
		   (pdev->device == PCI_DEVICE_ID_ATI_264VT))
			break;
	}
	if(!pdev)
		return -1;

	/* PSYCHO probing/fixup code has enabled IO/MEM in config space for us. */
	pcibios_read_config_word(pdev->bus->number, pdev->devfn,
				 PCI_COMMAND, &cmd);
	printk("%s: cmd = %04x\n", __FUNCTION__, cmd);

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

	printk("mach64_init: H_TOTAL        %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_H_TOTAL_DISP));
	printk("mach64_init: H_SYNC_STRT    %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_H_SYNC_STRT));
	printk("mach64_init: V_TOTAL        %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_V_TOTAL_DISP));
	printk("mach64_init: V_SYNC_STRT    %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_V_SYNC_STRT));
	printk("mach64_init: OFF_PITCH      %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_OFF_PITCH));
	printk("mach64_init: GEN_CNTL       %08x\n",
		pcivga_readl(MACH64_REGOFF + CRTC_GEN_CNTL));
	printk("mach64_init: MEM_CNTL       %08x\n",
		pcivga_readl(MACH64_REGOFF + MEM_CNTL));
	mach64_waitq(2);
	pcivga_writeb(VCLK_POST_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: VCLK_POST_DIV  %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	mach64_waitq(2);
	pcivga_writeb(VCLK0_FB_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: VCLK0_FB_DIV   %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(VCLK1_FB_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: VCLK1_FB_DIV   %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(VCLK2_FB_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: VCLK2_FB_DIV   %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(VCLK3_FB_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: VCLK3_FB_DIV   %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));

	pcivga_writeb(PLL_MACRO_CNTL << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_MACRO_CNTL %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_VCLK_CNTL << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_VCLK_CNTL  %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_REF_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_REF_DIV    %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_GEN_CNTL << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_GEN_CNTL   %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(MCLK_FB_DIV << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: MCLK_FB_DIV    %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_XCLK_CNTL << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_XCLK_CNTL  %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_TEST_CTRL << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_TEST_CTRL  %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));
	pcivga_writeb(PLL_TEST_COUNT << 2, MACH64_REGOFF + CLOCK_CNTL + 1);
	printk("mach64_init: PLL_TEST_COUNT %08x\n",
		pcivga_readb(MACH64_REGOFF + CLOCK_CNTL + 2));

	switch(pcivga_readl(MACH64_REGOFF + MEM_CNTL) & MEM_SIZE_ALIAS) {
	case MEM_SIZE_512K:
		total_vram = 0x80000;
		break;
	case MEM_SIZE_1M:
		total_vram = 0x100000;
		break;
	case MEM_SIZE_2M:
		total_vram = 0x200000;
		break;
	case MEM_SIZE_4M:
		total_vram = 0x400000;
		break;
	case MEM_SIZE_6M:
		total_vram = 0x600000;
		break;
	case MEM_SIZE_8M:
		total_vram = 0x800000;
		break;
	default:
		total_vram = 0x80000;
		break;
	}

	is_vt_chip = (pcivga_readl(MACH64_REGOFF + CONFIG_CHIP_ID)
					& CFG_CHIP_TYPE) == MACH64_VT_ID;

	printk("mach64_init: MEM_CNTL[%lx]: %08x\n",
		pcivga_membase + MACH64_REGOFF + MEM_CNTL,
		pcivga_readl(MACH64_REGOFF + MEM_CNTL));

	printk("mach64_init: total_vram[%08x] is_vt_chip[%d]\n",
		total_vram, is_vt_chip);

	goto xxx;

	/* Ack any pending host/fifo errors. */
	pcivga_writel(pcivga_readl(MACH64_REGOFF+BUS_CNTL)|BUS_HOST_ERR_ACK|BUS_FIFO_ERR_ACK,
		      (MACH64_REGOFF + BUS_CNTL));

	/* Reset GUI engine. */
	tmp = pcivga_readl(MACH64_REGOFF + GEN_TEST_CNTL);
	pcivga_writel(tmp & ~GUI_ENGINE_ENABLE, MACH64_REGOFF + GEN_TEST_CNTL);

	mach64_idle();

	pcivga_writel(tmp | GUI_ENGINE_ENABLE, MACH64_REGOFF + GEN_TEST_CNTL);

	mach64_idle();

	tmp = pcivga_readb(MACH64_REGOFF + CRTC_GEN_CNTL + 3);
	pcivga_writeb(tmp | (CRTC_EXT_DISP_EN >> 24), MACH64_REGOFF + CRTC_GEN_CNTL + 3);

	/* Turn off Vesa blanking. */
	tmp = pcivga_readb(MACH64_REGOFF + CRTC_GEN_CNTL);
	pcivga_writeb(tmp & ~(0x4c), MACH64_REGOFF + CRTC_GEN_CNTL);

	tmp = pcivga_readb(MACH64_REGOFF + GEN_TEST_CNTL);
	pcivga_writeb(tmp | GEN_OVR_OUTPUT_EN, MACH64_REGOFF + GEN_TEST_CNTL);

	if(!is_vt_chip) {
		/* mach64_rgb514_program(); */
		mach64_idle();
		mach64_st_514(0x06, 0x02);
		mach64_st_514(0x10, 0x01);
		mach64_st_514(0x70, 0x01);
		mach64_st_514(0x8f, 0x1f);
		mach64_st_514(0x03, 0x00);
		mach64_st_514(0x05, 0x00);

		mach64_st_514(0x20, init->clock_val[0]);
		mach64_st_514(0x21, init->clock_val[1]);
	} else {
		int i;

		mach64_waitq(2);
		pcivga_writeb(0xff, MACH64_REGOFF + DAC_MASK);
		pcivga_writeb(0x0, MACH64_REGOFF + DAC_W_INDEX);
		for(i = 0; i < 256; i++) {
			mach64_waitq(3);
			pcivga_writeb(i, MACH64_REGOFF + DAC_DATA);
			pcivga_writeb(i, MACH64_REGOFF + DAC_DATA);
			pcivga_writeb(i, MACH64_REGOFF + DAC_DATA);
		}

		mach64_st_pll(PLL_MACRO_CNTL, 0xd4);
		mach64_st_pll(PLL_REF_DIV, 0x36);
		mach64_st_pll(PLL_GEN_CNTL, 0x14);
		mach64_st_pll(MCLK_FB_DIV, 0xc6);
		mach64_st_pll(PLL_VCLK_CNTL, 0x03);

		mach64_st_pll(VCLK_POST_DIV, init->clock_val[0]);
		mach64_st_pll(VCLK0_FB_DIV, init->clock_val[1]);

		mach64_st_pll(VCLK1_FB_DIV, 0xdd);
		mach64_st_pll(VCLK2_FB_DIV, 0xdd);
		mach64_st_pll(VCLK3_FB_DIV, 0xcf);
		mach64_st_pll(PLL_XCLK_CNTL, 0x00);
		mach64_st_pll(PLL_TEST_CTRL, 0x00);
		mach64_st_pll(PLL_TEST_COUNT, 0x00);
	}

	pcivga_readb(MACH64_REGOFF + DAC_REGS);

	mach64_idle();

	pcivga_writel(init->crtc_h_tot_disp, MACH64_REGOFF + CRTC_H_TOTAL_DISP);
	pcivga_writel(init->crtc_h_sync_strt_wid[cmode],
		      MACH64_REGOFF + CRTC_H_SYNC_STRT_WID);
	pcivga_writel(init->crtc_v_tot_disp, MACH64_REGOFF + CRTC_V_TOTAL_DISP);
	pcivga_writel(init->crtc_v_sync_strt_wid, MACH64_REGOFF + CRTC_V_SYNC_STRT_WID);

	pcivga_writeb(0, MACH64_REGOFF + CLOCK_CNTL);
	pcivga_writeb(CLOCK_STROBE, MACH64_REGOFF + CLOCK_CNTL);

	pcivga_writel(init->crtc_off_pitch, MACH64_REGOFF + CRTC_OFF_PITCH);
	pcivga_writel(0x14e01d0, MACH64_REGOFF + CRTC_VLINE_CRNT_VLINE);

	pcivga_writel(0x590e10ff, MACH64_REGOFF + BUS_CNTL);

	tmp = pcivga_readl(MACH64_REGOFF + MEM_CNTL) & MEM_SIZE_ALIAS;
	tmp |= (init->mem_cntl[cmode] & ~MEM_SIZE_ALIAS);
	pcivga_writel(tmp, MACH64_REGOFF + MEM_CNTL);

	printk("mach64_init: MEM_CNTL[%lx]: %08x\n",
		pcivga_membase + MACH64_REGOFF + MEM_CNTL,
		pcivga_readl(MACH64_REGOFF + MEM_CNTL));

	pcivga_writel(0x2, MACH64_REGOFF + CRTC_INT_CNTL);

	mach64_idle();

	/* Don't brighten up the VT as PMac does. */
	pcivga_writel(0x47012100, MACH64_REGOFF + DAC_CNTL);

	pcivga_writeb(0xff, MACH64_REGOFF + DAC_MASK);
	pcivga_writel(0x00000002, MACH64_REGOFF + CRTC_INT_CNTL);

	pcivga_writeb(((char *)&init->crtc_gen_cntl[cmode])[1],
		      MACH64_REGOFF + CRTC_FIFO);
	pcivga_writeb(((char *)&init->crtc_gen_cntl[cmode])[2],
		      MACH64_REGOFF + CRTC_PIX_WIDTH);
	pcivga_writeb(((char *)&init->crtc_gen_cntl[cmode])[0],
		      MACH64_REGOFF + CRTC_EXT_DISP);

	pcivga_writel(GUI_ENGINE_ENABLE|BLOCK_WRITE_ENABLE|GEN_OVR_OUTPUT_EN,
		      MACH64_REGOFF + GEN_TEST_CNTL);

xxx:
	for (i = 0; i < 16; i++) {
		extern unsigned char sparc_color_table[];
		int j;

		j = sparc_color_table[i];
		red[i] = default_red[j];
		grn[i] = default_grn[j];
		blu[i] = default_blu[j];
	}
	mach64_set_palette(&red[0], &grn[0], &blu[0], 0, 16);

	for (i = 0; i < (900 * 1152 * 2) / sizeof(__u32); i++)
		pcivga_writel(0x01010101, MACH64_FBOFF + i * sizeof(__u32));

	mach64_hello();

	mach64_draw_logo_8();

	prom_printf("Test\n");

#if 0
	prom_halt();
#endif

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
