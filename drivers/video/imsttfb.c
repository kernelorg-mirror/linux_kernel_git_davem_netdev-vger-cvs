/*
 *  drivers/video/imsttfb.c -- frame buffer device for IMS Twin Turbo
 *
 *  This file is derived from the powermac console "imstt" driver:
 *  Copyright (C) 1997 Sigurdur Asgeirsson
 *  With additional hacking by Jeffrey Kuskin (jsk@mojave.stanford.edu)
 *
 *  most of the frame buffer device stuff was copied from atyfb.c
 *
 *  This file is subject to the terms and conditions of the GNU General Public
 *  License. See the file COPYING in the main directory of this archive for
 *  more details.
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/tty.h>
#include <linux/malloc.h>
#include <linux/vmalloc.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/fb.h>
#include <linux/selection.h>
#include <linux/init.h>
#include <linux/pci.h>
#include <asm/io.h>
#include <asm/uaccess.h>

#if defined(CONFIG_PMAC) || defined(CONFIG_CHRP)
#include <linux/nvram.h>
#include <asm/prom.h>
#include <asm/pci-bridge.h>
#include "macmodes.h"
#endif

#include "fbcon.h"
#include "fbcon-cfb8.h"
#include "fbcon-cfb16.h"
#include "fbcon-cfb24.h"
#include "fbcon-cfb32.h"

#ifdef CONFIG_FB_COMPAT_XPMAC
#include <asm/vc_ioctl.h>

extern struct vc_mode display_info;
extern struct fb_info *console_fb_info;

void
set_display_info (struct display *disp)
{
	display_info.width = disp->var.xres;
	display_info.height = disp->var.yres;
	display_info.depth = disp->var.bits_per_pixel;
	display_info.pitch = disp->var.xres * (disp->var.bits_per_pixel / 8);
	switch (disp->var.xres) {
		case 640:
			display_info.mode = 6;
			break;
		case 832:
			display_info.mode = 13;
			break;
		case 1024:
			display_info.mode = 17;
			break;
		case 1152:
			display_info.mode = 18;
			break;
		case 1280:
			display_info.mode = disp->var.yres == 960 ? 19 : 20;
			break;
		default:
			display_info.mode = 0;
	}
}
#endif

enum {
	PADDRW	= 0x00,
	PDATA	= 0x04,
	PPMASK	= 0x08,
	PADDRR	= 0x0C,
	PIDXLO	= 0x10,	
	PIDXHI	= 0x14,	
	PIDXDATA= 0x18,
	PIDXCTL	= 0x1C,

	PPIXREP	= 0x0A,
	PM0	= 0x20,
	PN0	= 0x21,
	PP0	= 0x22,
	PC0	= 0x23,
	MCTL_3	= 0x72
};

struct initvalues {
	__u8 addr, value;
};

static struct initvalues initregs[] = {
	{ 0x02, 0x21 },	/* (0x01) Miscellaneous Clock Control */
	{ 0x03, 0x00 },	/* (0x00) Sync Control */
	{ 0x04, 0x00 },	/* (0x00) Horizontal Sync Position */
	{ 0x05, 0x00 },	/* (0x00) Power Management */
	{ 0x06, 0x03 },	/* (0x02) DAC Operation */
	{ 0x07, 0x00 },	/* (0x00) Palette Control */
	{ 0x08, 0x01 },	/* (0x01) System Clock Control */

	/*
	 * Note that colors in X are correct only if all video data is
	 * passed through the palette in the DAC.  That is, "indirect
	 * color" must be configured.  This is the case for the IBM DAC
	 * used in the 2MB and 4MB cards, at least.
	 */
	{ 0x0B, 0x00 },	/* (U) 8 BPP Control */
	{ 0x0C, 0x01 },	/* (U) 16 BPP Control; the "1" means use 555 RGB color encoding */
	{ 0x0D, 0x00 },	/* (U) 24 BPP Packed Control */
	{ 0x0E, 0x00 },	/* (U) 32 BPP Control */

	{ 0x10, 0x05 },	/* (0x00) Pixel PLL Control 1 */
	{ 0x11, 0x00 },	/* (0x00) Pixel PLL Control 2 */
	{ 0x15, 0x08 },	/* (0x08) SYSCLK N (System PLL Reference Divider) */
	{ 0x16, 0x4f },	/* (0x41) SYSCLK M (System PLL VCO Divider) */
	{ 0x17, 0x00 },	/* (U) SYSCLK P */
	{ 0x18, 0x00 },	/* (U) SYSCLK C */
	{ 0x30, 0x00 },	/* (0x00) Cursor Control */
	{ 0x60, 0xFF },	/* (U) Border Color Red */
	{ 0x61, 0xFF },	/* (U) Border Color Green */
	{ 0x62, 0xFF },	/* (U) Border Color Blue */
	{ 0x70, 0x01 },	/* (0x00) Miscellaneous Control 1 */
	{ 0x71, 0x45 },	/* (0x00) Miscellaneous Control 2 */
	{ 0x72, 0x00 },	/* (0x00) Miscellaneous Control 3 */
	{ 0x78, 0x00 },	/* (0x00) Key Control/DB Operation */
};

enum {
	S1SA	=  0, /* 0x00 */
	S2SA	=  1, /* 0x04 */
	SP	=  2, /* 0x08 */
	DSA	=  3, /* 0x0C */
	CNT	=  4, /* 0x10 */
	DP_OCTRL=  5, /* 0x14 */
	BI	=  8, /* 0x20 */
	MBC	=  9, /* 0x24 */
	BLTCTL	= 10, /* 0x28 */

	/* Scan Timing Generator Registers */
	HES	= 12, /* 0x30 */
	HEB	= 13, /* 0x34 */
	HSB	= 14, /* 0x38 */
	HT	= 15, /* 0x3C */
	VES	= 16, /* 0x40 */
	VEB	= 17, /* 0x44 */
	VSB	= 18, /* 0x48 */
	VT	= 19, /* 0x4C */
	HCIV	= 20, /* 0x50 */
	VCIV	= 21, /* 0x54 */
	TCDR	= 22, /* 0x58 */
	VIL	= 23, /* 0x5C */
	STGCTL	= 24, /* 0x60 */

	/* Screen Refresh Generator Registers */
	SSR	= 25, /* 0x64 */
	HRIR	= 26, /* 0x68 */
	SPR	= 27, /* 0x6C */
	CMR	= 28, /* 0x70 */
	SRGCTL	= 29, /* 0x74 */

	/* RAM Refresh Generator Registers */
	RRCIV	= 30, /* 0x78 */
	RRSC	= 31, /* 0x7C */
	RRCR	= 34, /* 0x88 */

	/* System Registers */
	GIOE	= 32, /* 0x80 */
	GIO	= 33, /* 0x84 */
	SCR	= 35, /* 0x8C */
	SSTATUS	= 36, /* 0x90 */
	PRC	= 37, /* 0x94 */

#if 0	
	/* PCI Registers */
	DVID	= 0x00000000L,
	SC	= 0x00000004L,
	CCR	= 0x00000008L,
	OG	= 0x0000000CL,
	BARM	= 0x00000010L,
	BARER	= 0x00000030L,
#endif
};

#define USE_NV_VMODE
#define INIT_BPP	8
#define INIT_XRES	640
#define INIT_YRES	480
#define MAX_XRES	1600
#define MAX_YRES	1200

/*
 * Dot clock rate is 20MHz * (m + 1) / ((n + 1) * (p ? 2 * p : 1)
 * where m = clk[0], n = clk[1], p = clk[2]
 * clk[3] is c, charge pump bias which depends on the VCO frequency  
 */
struct imstt_regvals {
	__u16 cfg[9];
	__u8 clk[4];
	__u32 pitch;
};

/* 1600x1200, 75Hz */
static struct imstt_regvals imstt_reg_init_1600x1200x75 = {
	{ 0x0018, 0x0040, 0x0108, 0x010c, 0x0003, 0x002a, 0x04da, 0x04dd, 0x04da },
	{ 0x09, 0x00, 0x00, 0x02 },
	1600
};

/* 1280x1024, 75Hz (20) */
static struct imstt_regvals imstt_reg_init_20 = {
	{ 0x0012, 0x002f, 0x00cf, 0x00d3, 0x0003, 0x0029, 0x0429, 0x042a, 0x0429 },
	{ 0x1a, 0x03, 0x00, 0x02 },
	1280
};

/* 1280x960, 75Hz (19) */
static struct imstt_regvals imstt_reg_init_19 = {
	{ 0x0012, 0x0030, 0x00d0, 0x00d2, 0x0003, 0x0027, 0x03e7, 0x03e8, 0x03e7 },
	{ 0x3e, 0x09, 0x00, 0x02 },
	1280
};

/* 1152x870, 75Hz (18) */
static struct imstt_regvals imstt_reg_init_18 = {
	{ 0x0012, 0x0022, 0x00b2, 0x00b6, 0x0003, 0x0031, 0x0397, 0x039a, 0x0397 }, 
	{ 0x3c, 0x0b, 0x00, 0x02 },
	1152
};

/* 1024x768, 75Hz (17) */
#if 1
static struct imstt_regvals imstt_reg_init_17 = {
	{ 0x000a, 0x001c, 0x009c, 0x00a6, 0x0003, 0x0020, 0x0320, 0x0323, 0x0320 }, 
	{ 0x07, 0x00, 0x01, 0x02 },
	1024
};
#else
/* this almost works with a 14" apple multiple scan monitor */
static struct imstt_regvals imstt_reg_init_17 = {
	{ 0x000a, 0x001d, 0x009c, 0x00ac, 0x0003, 0x0020, 0x0320, 0x0323, 0x0320 }, 
	{ 0x3e, 0x0a, 0x01, 0x02 },
	1024
};
#endif

/* 832x624, 75Hz (13) */
static struct imstt_regvals imstt_reg_init_13 = {
	{ 0x0005, 0x0020, 0x0088, 0x0090, 0x0003, 0x0028, 0x0298, 0x029b, 0x0298 },
	{ 0x3e, 0x0a, 0x01, 0x02 },
	832
};

/* 640x480, 67Hz (6) */
static struct imstt_regvals imstt_reg_init_6 = {
	{ 0x0008, 0x0012, 0x0062, 0x006c, 0x0003, 0x002a, 0x020a, 0x020c, 0x020a },
	{ 0x78, 0x13, 0x02, 0x02 },
	640
};

static struct imstt_regvals *
compute_imstt_regvals (int xres, int yres)
{
	struct imstt_regvals *init;

	switch (xres) {
		case 640:
			init = &imstt_reg_init_6;
			break;
		case 832:
			init = &imstt_reg_init_13;
			break;
		case 1024:
			init = &imstt_reg_init_17;
			break;
		case 1152:
			init = &imstt_reg_init_18;
			break;
		case 1280:
			init = yres == 960 ? &imstt_reg_init_19 : &imstt_reg_init_20;
			break;
		case 1600:
			init = &imstt_reg_init_1600x1200x75;
			break;
		default:
			init = 0;
			break;
	}

#if 0
	init->cfg[2] = init->cfg[1] + (xres / 8);
	init->cfg[3] = init->cfg[2] + 8;	// +8 for 13, +4 for 18, +10 for others
	init->cfg[4] = 0x0003;
	init->cfg[7] = init->cfg[6] + 3;
	init->cfg[8] = init->cfg[6];
	
	init->clk[3] = 0x02;

	init->pitch = xres;
#endif

	return init;
}

struct fb_info_imstt {
	struct fb_info info;
	struct fb_fix_screeninfo fix;
	struct fb_var_screeninfo var;
	struct display disp;
	struct {
		__u8 red, green, blue;
	} palette[256];
	__u8 *frame_buffer_phys, *frame_buffer;
	__u32 *dc_regs_phys, *dc_regs;
	__u8 *cmap_regs_phys, *cmap_regs;
	__u32 total_vram;
	union {
#ifdef FBCON_HAS_CFB16
		u16 cfb16[16];
#endif
#ifdef FBCON_HAS_CFB24
		u32 cfb24[16];
#endif
#ifdef FBCON_HAS_CFB32
		u32 cfb32[16];
#endif
	} fbcon_cmap;
};

static int currcon = 0;

static void set_imstt_regvals (struct fb_info_imstt *p, struct imstt_regvals *init, int bpp);

static int
imsttfb_getcolreg (u_int regno, u_int *red, u_int *green,
		   u_int *blue, u_int *transp, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;

	if (regno > 255)
		return 1;
	*red = (p->palette[regno].red<<8) | p->palette[regno].red;
	*green = (p->palette[regno].green<<8) | p->palette[regno].green;
	*blue = (p->palette[regno].blue<<8) | p->palette[regno].blue;
	*transp = 0;
	return 0;
}

static int
imsttfb_setcolreg (u_int regno, u_int red, u_int green, u_int blue,
		   u_int transp, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;
	int i;

	if (regno > 255)
		return 1;

	red >>= 8;
	green >>= 8;
	blue >>= 8;

	p->palette[regno].red = red;
	p->palette[regno].green = green;
	p->palette[regno].blue = blue;

	if (fb_display[currcon].var.bits_per_pixel == 16) {
		p->cmap_regs[PADDRW] = regno << 3;	eieio();
		p->cmap_regs[PDATA] = red;		eieio();
		p->cmap_regs[PDATA] = green;		eieio();
		p->cmap_regs[PDATA] = blue;		eieio();
	} else {
		p->cmap_regs[PADDRW] = regno;	eieio();
		p->cmap_regs[PDATA] = red;	eieio();
		p->cmap_regs[PDATA] = green;	eieio();
		p->cmap_regs[PDATA] = blue;	eieio();
	}

	if (regno < 16)
		switch (fb_display[currcon].var.bits_per_pixel) {
#ifdef FBCON_HAS_CFB16
			case 16:
				p->fbcon_cmap.cfb16[regno] = (regno << 10) | (regno << 5) | regno;
				break;
#endif
#ifdef FBCON_HAS_CFB24
			case 24:
				p->fbcon_cmap.cfb24[regno] = (regno << 16) | (regno << 8) | regno;
				break;
#endif
#ifdef FBCON_HAS_CFB32
			case 32:
				i = (regno << 8) | regno;
				p->fbcon_cmap.cfb32[regno] = (i << 16) | i;
				break;
#endif
		}

	return 0;
}

static void
do_install_cmap (int con, struct fb_info *info)
{
	if (con != currcon)
		return;
	if (fb_display[con].cmap.len)
		fb_set_cmap(&fb_display[con].cmap, 1, imsttfb_setcolreg, info);
	else {
		int size = fb_display[con].var.bits_per_pixel == 16 ? 32 : 256;
		fb_set_cmap(fb_default_cmap(size), 1, imsttfb_setcolreg, info);
	}
}

static int
imsttfb_open (struct fb_info *info, int user)
{
	MOD_INC_USE_COUNT;
	return 0;
}

static int
imsttfb_release (struct fb_info *info, int user)
{
	MOD_DEC_USE_COUNT;
	return 0;
}

static int
imsttfb_get_fix (struct fb_fix_screeninfo *fix, int con, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;

	*fix = p->fix;
	if (con >= 0) {
		struct fb_var_screeninfo *var = &fb_display[con].var;
		fix->visual = var->bits_per_pixel == 8 ? FB_VISUAL_PSEUDOCOLOR
						       : FB_VISUAL_TRUECOLOR;
		fix->line_length = var->xres * (var->bits_per_pixel / 8);
	}

	return 0;
}

static int
imsttfb_get_var (struct fb_var_screeninfo *var, int con, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;

	*var = con >= 0 ? fb_display[con].var : p->disp.var;

	return 0;
}

static int
imsttfb_set_var (struct fb_var_screeninfo *var, int con, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;
	struct display *disp;
	int oldbpp, oldxres;
	struct imstt_regvals *init;

	disp = con >= 0 ? &fb_display[con] : &p->disp;

	if (var->xres > MAX_XRES || var->yres > MAX_YRES
	    || var->xres_virtual > MAX_XRES || var->yres_virtual > MAX_YRES
	    || (var->bits_per_pixel != 8 && var->bits_per_pixel != 16
	        && var->bits_per_pixel != 24 && var->bits_per_pixel != 32)
	    || var->nonstd
	    || (var->vmode & FB_VMODE_MASK) != FB_VMODE_NONINTERLACED)
		return -EINVAL;

	if ((var->xres * var->yres) * (var->bits_per_pixel / 8) > p->total_vram)
		return -EINVAL;

	if (!((var->activate & FB_ACTIVATE_MASK) == FB_ACTIVATE_NOW))
		return 0;

	init = compute_imstt_regvals(var->xres, var->yres);
	if (!init)
		return -EINVAL;

	oldbpp = disp->var.bits_per_pixel;
	oldxres = disp->var.xres;

	disp->var = *var;

	disp->var.xres_virtual = disp->var.xres;
	disp->var.yres_virtual = disp->var.yres;
	disp->var.activate = 0;
	disp->var.red.msb_right = 0;
	disp->var.green.msb_right = 0;
	disp->var.blue.msb_right = 0;
	disp->var.transp.msb_right = 0;
	disp->var.height = -1;
	disp->var.width = -1;
	disp->var.vmode = FB_VMODE_NONINTERLACED;
	disp->var.pixclock = 10000;
	disp->var.left_margin = p->var.right_margin = 16;
	disp->var.upper_margin = p->var.lower_margin = 16;
	disp->var.hsync_len = p->var.vsync_len = 8;

	disp->screen_base = p->frame_buffer;
	disp->inverse = 0;
	disp->scrollmode = SCROLL_YREDRAW;

	if (oldxres != disp->var.xres || oldbpp != disp->var.bits_per_pixel)
		disp->line_length = disp->var.xres * (disp->var.bits_per_pixel / 8);

	if (oldbpp != disp->var.bits_per_pixel) {
		disp->visual = disp->var.bits_per_pixel == 8 ? FB_VISUAL_PSEUDOCOLOR
						 	     : FB_VISUAL_TRUECOLOR;
		disp->dispsw = 0;
		switch (disp->var.bits_per_pixel) {
			case 8:
				disp->var.red.offset = 0;
				disp->var.red.length = 8;
				disp->var.green.offset = 0;
				disp->var.green.length = 8;
				disp->var.blue.offset = 0;
				disp->var.blue.length = 8;
				disp->var.transp.offset = 0;
				disp->var.transp.length = 0;
#ifdef FBCON_HAS_CFB8
				disp->dispsw = &fbcon_cfb8;
#endif
				break;
			case 16:	/* RGB 555 */
				disp->var.red.offset = 10;
				disp->var.red.length = 5;
				disp->var.green.offset = 5;
				disp->var.green.length = 5;
				disp->var.blue.offset = 0;
				disp->var.blue.length = 5;
				disp->var.transp.offset = 0;
				disp->var.transp.length = 0;
#ifdef FBCON_HAS_CFB16
				disp->dispsw = &fbcon_cfb16;
				disp->dispsw_data = p->fbcon_cmap.cfb16;
#endif
				break;
			case 24:	/* RGB 888 */
				disp->var.red.offset = 16;
				disp->var.red.length = 8;
				disp->var.green.offset = 8;
				disp->var.green.length = 8;
				disp->var.blue.offset = 0;
				disp->var.blue.length = 8;
				disp->var.transp.offset = 0;
				disp->var.transp.length = 0;
#ifdef FBCON_HAS_CFB24
				disp->dispsw = &fbcon_cfb24;
				disp->dispsw_data = p->fbcon_cmap.cfb24;
#endif
				break;
			case 32:	/* RGBA 8888 */
				disp->var.red.offset = 16;
				disp->var.red.length = 8;
				disp->var.green.offset = 8;
				disp->var.green.length = 8;
				disp->var.blue.offset = 0;
				disp->var.blue.length = 8;
				disp->var.transp.offset = 24;
				disp->var.transp.length = 8;
#ifdef FBCON_HAS_CFB32
				disp->dispsw = &fbcon_cfb32;
				disp->dispsw_data = p->fbcon_cmap.cfb32;
#endif
				break;
		}
	}

	if (info->changevar)
		(*info->changevar)(con);

#ifdef CONFIG_FB_COMPAT_XPMAC
	set_display_info(disp);
#endif

	if (con == currcon && (oldxres != disp->var.xres || oldbpp != disp->var.bits_per_pixel))
		set_imstt_regvals(p, init, disp->var.bits_per_pixel);

	if (oldbpp != disp->var.bits_per_pixel) {
		fb_alloc_cmap(&disp->cmap, 0, 0);
		fb_set_cmap(&disp->cmap, 1, imsttfb_setcolreg, info);
	}

	return 0;
}

static int
imsttfb_pan_display (struct fb_var_screeninfo *var, int con, struct fb_info *info)
{
	if (var->xoffset != 0 || var->yoffset != 0)
		return -EINVAL;

	return 0;
}

static int
imsttfb_get_cmap (struct fb_cmap *cmap, int kspc, int con, struct fb_info *info)
{
	if (con == currcon)	/* current console? */
		return fb_get_cmap(cmap, kspc, imsttfb_getcolreg, info);
	else if (fb_display[con].cmap.len)	/* non default colormap? */
		fb_copy_cmap(&fb_display[con].cmap, cmap, kspc ? 0 : 2);
	else {
		int size = fb_display[con].var.bits_per_pixel == 16 ? 32 : 256;
		fb_copy_cmap(fb_default_cmap(size), cmap, kspc ? 0 : 2);
	}

	return 0;
}

static int
imsttfb_set_cmap (struct fb_cmap *cmap, int kspc, int con, struct fb_info *info)
{
	int err;

	if (!fb_display[con].cmap.len) {	/* no colormap allocated? */
		int size = fb_display[con].var.bits_per_pixel == 16 ? 32 : 256;
		if ((err = fb_alloc_cmap(&fb_display[con].cmap, size, 0)))
			return err;
	}
	if (con == currcon)			/* current console? */
		return fb_set_cmap(cmap, kspc, imsttfb_setcolreg, info);
	else
		fb_copy_cmap(cmap, &fb_display[con].cmap, kspc ? 0 : 1);

	return 0;
}

static int
imsttfb_ioctl (struct inode *inode, struct file *file, u_int cmd,
	       u_long arg, int con, struct fb_info *info)
{
	int r;

	switch (cmd) {
		case 31337:
			r = verify_area(VERIFY_WRITE, (void *)arg,
					sizeof(struct imstt_regvals));
			if (!r)
				r = copy_to_user((void *)arg, &imstt_reg_init_17,
						 sizeof(struct imstt_regvals));
			break;
		case 31338:
			r = verify_area(VERIFY_READ, (void *)arg,
					sizeof(struct imstt_regvals));
			if (!r)
				r = copy_from_user(&imstt_reg_init_17,
						   (void *)arg, sizeof(struct imstt_regvals));
			break;
		default:
			r = -ENOIOCTLCMD;
			break;
	}

	return r;
}

static struct fb_ops imsttfb_ops = {
	imsttfb_open,
	imsttfb_release,
	imsttfb_get_fix,
	imsttfb_get_var,
	imsttfb_set_var,
	imsttfb_get_cmap,
	imsttfb_set_cmap,
	imsttfb_pan_display,
	imsttfb_ioctl
};

static int
imsttfb_switch (int con, struct fb_info *info)
{
	struct display *old = &fb_display[currcon], *new = &fb_display[con];

	if (old->cmap.len)
		fb_get_cmap(&old->cmap, 1, imsttfb_getcolreg, info);
	currcon = con;
	if (old->var.xres != new->var.xres
	    || old->var.yres != new->var.yres
	    || old->var.bits_per_pixel != new->var.bits_per_pixel) {
		struct imstt_regvals *init = compute_imstt_regvals(new->var.xres, new->var.yres);
		if (!init) /* ?!? */ return 0;
		set_imstt_regvals((struct fb_info_imstt *)info, init, new->var.bits_per_pixel);
#ifdef CONFIG_FB_COMPAT_XPMAC
		set_display_info(new);
#endif
	}
	do_install_cmap(con, info);

	return 0;
}

static int
imsttfb_updatevar (int con, struct fb_info *info)
{
	return 0;
}

static void
imsttfb_blank (int blank, struct fb_info *info)
{
	struct fb_info_imstt *p = (struct fb_info_imstt *)info;
	long ctrl;

	ctrl = ld_le32(&p->dc_regs[STGCTL]) | 0x0030;
	if (blank > 0) {
		switch (blank - 1) {
			case VESA_VSYNC_SUSPEND:
				ctrl &= ~0x0020;
				break;
			case VESA_HSYNC_SUSPEND:
				ctrl &= ~0x0010;
				break;
			case VESA_NO_BLANKING:
				break;
			case VESA_POWERDOWN:
				break;
		}
	}
	out_le32(&p->dc_regs[STGCTL], ctrl);
}

static void
set_imstt_regvals (struct fb_info_imstt *p, struct imstt_regvals *init, int bpp)
{
	__u32 ctl, pitch, byteswap, scr;
	__u8 pformat;

	p->cmap_regs[PIDXHI] = 0;		eieio();
	p->cmap_regs[PIDXLO] = PM0;		eieio();
	p->cmap_regs[PIDXDATA] = init->clk[0];	eieio();
	p->cmap_regs[PIDXLO] = PN0;		eieio();
	p->cmap_regs[PIDXDATA] = init->clk[1];	eieio();
	p->cmap_regs[PIDXLO] = PP0;		eieio();
	p->cmap_regs[PIDXDATA] = init->clk[2];	eieio();
	p->cmap_regs[PIDXLO] = PC0;		eieio();
	p->cmap_regs[PIDXDATA] = init->clk[3];	eieio();

  /*
   * From what I (jsk) can gather poking around with MacsBug,
   * bits 8 and 9 in the SCR register control endianness
   * correction (byte swapping).  These bits must be set according
   * to the color depth as follows:
   *     Color depth    Bit 9   Bit 8
   *     ==========     =====   =====
   *        8bpp          0       0
   *       16bpp          0       1
   *       32bpp          1       1
   */
	switch (bpp) {
		case 32:
			ctl = 0x17b5;
			pitch = init->pitch;
			pformat = 0x06;
			byteswap = 0x3;
			break;
		case 24: /* FIXME */
			ctl = 0x17b5;
			pitch = (init->pitch * 3) / 4;
			pformat = 0x05;
			byteswap = 0x2;
			break;
		case 16:
			ctl = 0x17b3;
			pitch = init->pitch / 2;
			pformat = 0x04;
			byteswap = 0x1;
			break;
		case 8:
		default:
			ctl = 0x17b1;
			pitch = init->pitch / 4;
			pformat = 0x03;
			byteswap = 0x00;
			break;
	}

	out_le32(&p->dc_regs[HES], init->cfg[0]);
	out_le32(&p->dc_regs[HEB], init->cfg[1]);
	out_le32(&p->dc_regs[HSB], init->cfg[2]);
	out_le32(&p->dc_regs[HT], init->cfg[3]);
	out_le32(&p->dc_regs[VES], init->cfg[4]);
	out_le32(&p->dc_regs[VEB], init->cfg[5]);
	out_le32(&p->dc_regs[VSB], init->cfg[6]);
	out_le32(&p->dc_regs[VT], init->cfg[7]);
	out_le32(&p->dc_regs[HCIV], 1);
	out_le32(&p->dc_regs[VCIV], 1);
	out_le32(&p->dc_regs[TCDR], 4);
	out_le32(&p->dc_regs[VIL], init->cfg[8]);  /* JSK 0 */
 
	out_le32(&p->dc_regs[SSR], 0);  /* JSK 0 */
	out_le32(&p->dc_regs[HRIR], 0x0100);
	out_le32(&p->dc_regs[CMR], 0x00FF);
	out_le32(&p->dc_regs[SRGCTL], 0x0073);

	if (p->total_vram == 0x000200000)
		scr = 0x059d | (byteswap << 8);
	else {
		pitch /= 2;
		scr = 0xd0dc | (byteswap << 8);
	}

	out_le32(&p->dc_regs[SCR], scr);
	out_le32(&p->dc_regs[SPR], pitch);

	p->cmap_regs[PIDXHI] = 0;		eieio();
	p->cmap_regs[PIDXLO] = PPIXREP;		eieio();
	p->cmap_regs[PIDXDATA] = pformat;	eieio();
	p->cmap_regs[PIDXHI] = 0;		eieio();

	out_le32(&p->dc_regs[STGCTL], ctl);
}

__initfunc(static void init_imstt(struct fb_info_imstt *p))
{
	int i;
	__u32 tmp;
	struct imstt_regvals *init;

	tmp = in_le32(&p->dc_regs[SSTATUS]);
	/* printk("chip version %ld, ", (tmp & 0x0F00) >> 8); */

	tmp = in_le32(&p->dc_regs[PRC]);
	p->total_vram = (tmp & 0x0004) ? 0x000400000L : 0x000200000L;

	/* initialize the card */
	tmp = in_le32(&p->dc_regs[STGCTL]);
	out_le32(&p->dc_regs[STGCTL], tmp & ~0x1);

	p->cmap_regs[PPMASK] = 0xFF;
	/* set default values for DAC registers */ 
	p->cmap_regs[PIDXHI] = 0;	eieio();
	for (i = 0; i < sizeof(initregs) / sizeof(*initregs); i++) {
		p->cmap_regs[PIDXLO] = initregs[i].addr;	eieio();
		p->cmap_regs[PIDXDATA] = initregs[i].value;	eieio();
	}
#if defined(USE_NV_VMODE) && (defined(CONFIG_PMAC) || defined(CONFIG_CHRP))
	{
		int vmode, cmode;

		vmode = nvram_read_byte(NV_VMODE);
		if (vmode <= 0 || vmode > VMODE_MAX)
			vmode = VMODE_640_480_67;
		cmode = nvram_read_byte(NV_CMODE);
		if (cmode < CMODE_8 || cmode > CMODE_32)
			cmode = CMODE_8;
		if (mac_vmode_to_var(vmode, cmode, &p->var)) {
			p->var.xres = p->var.xres_virtual = INIT_XRES;
			p->var.yres = p->var.yres_virtual = INIT_YRES;
			p->var.bits_per_pixel = INIT_BPP;
		}
	}
#else
	p->var.xres = p->var.xres_virtual = INIT_XRES;
	p->var.yres = p->var.yres_virtual = INIT_YRES;
	p->var.bits_per_pixel = INIT_BPP;
#endif
	if ((p->var.xres * p->var.yres) * (p->var.bits_per_pixel / 8) > p->total_vram
	    || !(init = compute_imstt_regvals(p->var.xres, p->var.yres))) {
		printk("imsttfb: %dx%dx%d not supported\n", p->var.xres, p->var.yres, p->var.bits_per_pixel);
		kfree(p);
		return;
	}

	set_imstt_regvals(p, init, p->var.bits_per_pixel);

	p->var.height = p->var.width = -1;
	p->var.vmode = FB_VMODE_NONINTERLACED;
	p->var.pixclock = 10000;
	p->var.left_margin = p->var.right_margin = 16;
	p->var.upper_margin = p->var.lower_margin = 16;
	p->var.hsync_len = p->var.vsync_len = 8;
	switch (p->var.bits_per_pixel) {
		case 8:
			p->var.red.offset = 0;
			p->var.red.length = 8;
			p->var.green.offset = 0;
			p->var.green.length = 8;
			p->var.blue.offset = 0;
			p->var.blue.length = 8;
			p->var.transp.offset = 0;
			p->var.transp.length = 0;
			break;
		case 16:	/* RGB 555 */
			p->var.red.offset = 10;
			p->var.red.length = 5;
			p->var.green.offset = 5;
			p->var.green.length = 5;
			p->var.blue.offset = 0;
			p->var.blue.length = 5;
			p->var.transp.offset = 0;
			p->var.transp.length = 0;
			break;
		case 24:	/* RGB 888 */
			p->var.red.offset = 16;
			p->var.red.length = 8;
			p->var.green.offset = 8;
			p->var.green.length = 8;
			p->var.blue.offset = 0;
			p->var.blue.length = 8;
			p->var.transp.offset = 0;
			p->var.transp.length = 0;
			break;
		case 32:	/* RGBA 8888 */
			p->var.red.offset = 16;
			p->var.red.length = 8;
			p->var.green.offset = 8;
			p->var.green.length = 8;
			p->var.blue.offset = 0;
			p->var.blue.length = 8;
			p->var.transp.offset = 24;
			p->var.transp.length = 8;
			break;
	}

	strcpy(p->fix.id, "IMS Twin Turbo");
	p->fix.smem_start = (__u8 *)p->frame_buffer_phys;
	p->fix.smem_len = p->total_vram;
	p->fix.mmio_start = (__u8 *)p->dc_regs_phys;
	p->fix.mmio_len = 0x40000;
	p->fix.type = FB_TYPE_PACKED_PIXELS;
	p->fix.visual = p->var.bits_per_pixel == 8 ? FB_VISUAL_PSEUDOCOLOR
						   : FB_VISUAL_TRUECOLOR;
	p->fix.line_length = p->var.xres * (p->var.bits_per_pixel / 8);

	p->disp.var = p->var;
	p->disp.screen_base = p->frame_buffer;
	p->disp.visual = p->fix.visual;
	p->disp.type = p->fix.type;
	p->disp.type_aux = p->fix.type_aux;
	p->disp.line_length = p->fix.line_length;
	p->disp.can_soft_blank = 1;
	p->disp.scrollmode = SCROLL_YREDRAW;
	switch (p->var.bits_per_pixel) {
#ifdef FBCON_HAS_CFB8
		case 8:
			p->disp.dispsw = &fbcon_cfb8;
			break;
#endif
#ifdef FBCON_HAS_CFB16
		case 16:
			p->disp.dispsw = &fbcon_cfb16;
			p->disp.dispsw_data = p->fbcon_cmap.cfb16;
			break;
#endif
#ifdef FBCON_HAS_CFB24
		case 24:
			p->disp.dispsw = &fbcon_cfb24;
			p->disp.dispsw_data = p->fbcon_cmap.cfb24;
			break;
#endif
#ifdef FBCON_HAS_CFB32
		case 32:
			p->disp.dispsw = &fbcon_cfb32;
			p->disp.dispsw_data = p->fbcon_cmap.cfb32;
			break;
#endif
		default:
			p->disp.dispsw = 0;
			break;
	}

	strcpy(p->info.modename, p->fix.id);
	p->info.node = -1;
	p->info.fbops = &imsttfb_ops;
	p->info.disp = &p->disp;
	p->info.fontname[0] = 0;
	p->info.changevar = 0;
	p->info.switch_con = &imsttfb_switch;
	p->info.updatevar = &imsttfb_updatevar;
	p->info.blank = &imsttfb_blank;

	for (i = 0; i < 16; ++i) {
		int j = color_table[i];
		p->palette[i].red = default_red[j];
		p->palette[i].green = default_grn[j];
		p->palette[i].blue = default_blu[j];
	}

	if (register_framebuffer(&p->info) < 0) {
		kfree(p);
		return;
	}

	printk("fb%d: IMS Twin Turbo frame buffer\n", GET_FB_IDX(p->info.node));

#ifdef CONFIG_FB_COMPAT_XPMAC
	strncpy(display_info.name, "IMS,tt128mb", sizeof(display_info.name));
	display_info.fb_address = (__u32)p->frame_buffer_phys;
	display_info.cmap_adr_address = (__u32)&p->cmap_regs_phys[PADDRW];
	display_info.cmap_data_address = (__u32)&p->cmap_regs_phys[PDATA];
	display_info.disp_reg_address = 0;
	set_display_info(&p->disp);
	console_fb_info = &p->info;
#endif /* CONFIG_FB_COMPAT_XPMAC */
}

__initfunc(void imsttfb_of_init(struct device_node *dp))
{
	struct fb_info_imstt *p;
	unsigned long addr, size;
	unsigned char bus, devfn;
	unsigned short cmd;

	if (dp->n_addrs < 2 || dp->addrs[1].size < 0x02000000)
		return;

	addr = dp->addrs[1].address;
	size = dp->addrs[1].size;

	p = kmalloc(sizeof(struct fb_info_imstt), GFP_ATOMIC);
	if (!p)
		return;
	memset(p, 0, sizeof(struct fb_info_imstt));
	p->frame_buffer_phys = (__u8 *)addr;
	p->frame_buffer = (__u8 *)__ioremap(addr, size, _PAGE_NO_CACHE);
	p->dc_regs_phys = (__u32 *)(p->frame_buffer_phys + 0x00800000);
	p->dc_regs = (__u32 *)(p->frame_buffer + 0x00800000);
	p->cmap_regs_phys = (__u8 *)(p->frame_buffer_phys + 0x00840000);
	p->cmap_regs = (__u8 *)(p->frame_buffer + 0x00840000);

	if (pci_device_loc(dp, &bus, &devfn) == 0) {
		pcibios_read_config_word(bus, devfn, PCI_COMMAND, &cmd);
		if (cmd != 0xffff) {
			cmd |= PCI_COMMAND_MEMORY;
			pcibios_write_config_word(bus, devfn, PCI_COMMAND, cmd);
		}
	}

	p->frame_buffer[0] = 0;

	init_imstt(p);
}

