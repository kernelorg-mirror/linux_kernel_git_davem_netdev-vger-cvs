/* $id: p9100fb.c,v 1.4 1999/08/18 10:55:01 shadow Exp $
 * p9100fb.c: P9100 frame buffer driver
 *
 * Copyright 1999 Derrick J Brashear (shadow@dementia.org)
 */

#include <linux/module.h>
#include <linux/sched.h>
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
#include <linux/init.h>
#include <linux/selection.h>

#include <video/sbusfb.h>
#include <asm/io.h>

#include <video/fbcon-cfb8.h>

#include "p9100.h"

static struct sbus_mmap_map p9100_mmap_map[] = {
  { P9100_SYSCTL_OFF, 0x38000000, 0x100 },
  { P9100_VIDEOCTL_OFF, 0x38000100, 0x80 },
  { P9100_VRAMCTL_OFF, 0x38000180, 0x20 },
  { P9100_RAMDAC_OFF, 0x38000200, 0x200 },
  { P9100_VIDEOCOPROC_OFF, 0x38000400, 0x600 },
  { P9100_CMD_OFF, 0x38002000, 0x2000 },
  { P9100_FB_OFF, 0x38800000, 0x200000 },
  { 0, 0, 0 }
};

static void p9100_loadcmap (struct fb_info_sbusfb *fb, struct display *p, int index, int count)
{

}

static void p9100_blank (struct fb_info_sbusfb *fb)
{
}

static void p9100_unblank (struct fb_info_sbusfb *fb)
{
}

static void p9100_margins (struct fb_info_sbusfb *fb, struct display *p, int x_margin, int y_margin)
{

}

static char idstring[60] __initdata = { 0 };

__initfunc(char *p9100fb_init(struct fb_info_sbusfb *fb))
{
	struct fb_fix_screeninfo *fix = &fb->fix;
	struct display *disp = &fb->disp;
	struct fbtype *type = &fb->type;
	u32 bases[6];

#ifndef FBCON_HAS_CFB8
	return NULL;
#endif

	/* Control regs: fb->sbdp->reg_addrs[0].phys_addr, 
	 *               fb->sbdp->reg_addrs[0].reg_size
	 * Command regs: fb->sbdp->reg_addrs[1].phys_addr, 
	 *               fb->sbdp->reg_addrs[1].reg_size 
	 * Frame buffer: fb->sbdp->reg_addrs[2].phys_addr, 
	 *               fb->sbdp->reg_addrs[2].reg_size
         */
	return NULL;

	strcpy(fb->info.modename, "p9100");
	strcpy(fix->id, "p9100");
	fix->accel = FB_ACCEL_NONE;
	
	disp->scrollmode = SCROLL_YREDRAW;
	/* FIXME apply sbus ranges */
	if (!disp->screen_base)
		disp->screen_base = 
		  (char *)sparc_alloc_io(fb->sbdp->reg_addrs[2].phys_addr, 0, 
					 fb->sbdp->reg_addrs[2].reg_size,
					 "p9100_ram", 
					 fb->sbdp->reg_addrs[2].which_io,
					 0);
	fb->dispsw = fbcon_cfb8;

	fb->margins = p9100_margins;
	fb->loadcmap = p9100_loadcmap;
	fb->blank = p9100_blank;
	fb->unblank = p9100_unblank;
	
	fb->physbase = phys;
	fb->mmap_map = p9100_mmap_map;
	
	sprintf(idstring, "%s at 0x%x", "p9100", disp->screen_base);

	return idstring;
}

