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
#if 0 /* For now, play we're a dumb color fb */
  { P9100_SYSCTL_OFF, 0x38000000, 0x100 },
  { P9100_VIDEOCTL_OFF, 0x38000100, 0x80 },
  { P9100_VRAMCTL_OFF, 0x38000180, 0x20 },
  { P9100_RAMDAC_OFF, 0x38000200, 0x200 },
  { P9100_VIDEOCOPROC_OFF, 0x38000400, 0x600 },
  { P9100_CMD_OFF, 0x38002000, 0x2000 },
  { P9100_FB_OFF, 0x38800000, 0x200000 },
#else
  { CG3_MMAP_OFFSET, 0x38800000, 0x200000 },
#endif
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
  p->screen_base += (y_margin - fb->y_margin) * p->line_length + 
    (x_margin - fb->x_margin);
}

static char idstring[60] __initdata = { 0 };

static u32
p9100_readctl(struct fb_info_sbusfb *fb, struct display *p, u32 off)
{
  u32 tmp;
  /* Enable read */
  memcpy(&tmp, p->screen_base+off, 4);
  memcpy(&tmp, fb->s.p9100.ctrl_system+off, 4);
  return tmp;
}

static void
p9100_writectl(struct fb_info_sbusfb *fb, struct display *p, u32 off, u32 v)
{
  u32 tmp;
  /* Enable read */
  memcpy(&tmp, p->screen_base+off, 4);
  memcpy(fb->s.p9100.ctrl_system+off, &v, 4);
}

__initfunc(char *p9100fb_init(struct fb_info_sbusfb *fb))
{
	struct fb_fix_screeninfo *fix = &fb->fix;
	struct display *disp = &fb->disp;
	struct fbtype *type = &fb->type;
	unsigned long phys = fb->sbdp->reg_addrs[2].phys_addr;
	int tmp;

#ifndef FBCON_HAS_CFB8
	return NULL;
#endif

	/* Control regs: fb->sbdp->reg_addrs[0].phys_addr 
	 * Command regs: fb->sbdp->reg_addrs[1].phys_addr 
	 * Frame buffer: fb->sbdp->reg_addrs[2].phys_addr 
         */

	if (!fb->s.p9100.ctrl_system) {
	  fb->s.p9100.ctrl_system = (struct p9100_ctrl_system *)
	    sparc_alloc_io(fb->sbdp->reg_addrs[0].phys_addr, 0, fb->sbdp->reg_addrs[1].reg_size, "p9100_ctrl", fb->iospace, 0);
	  fb->s.p9100.ctrl_video = (struct p9100_ctrl_video *) 
	    fb->s.p9100.ctrl_system + P9100_VIDEOCTL_OFF;
	  fb->s.p9100.ctrl_vram = (struct p9100_ctrl_vram *)
	    fb->s.p9100.ctrl_system + P9100_VRAMCTL_OFF;
	  fb->s.p9100.ctrl_ramdac = (struct p9100_ctrl_ramdac *)
	    fb->s.p9100.ctrl_system + P9100_RAMDAC_OFF;
	}

	strcpy(fb->info.modename, "p9100");
	strcpy(fix->id, "p9100");
	fix->accel = FB_ACCEL_SUN_CGTHREE;
	fix->line_length = fb->var.xres_virtual;

	disp->scrollmode = SCROLL_YREDRAW;
	if (!disp->screen_base)
		disp->screen_base = 
		  (char *)sparc_alloc_io(phys, 0, type->fb_size, "p9100_ram", 
					 fb->iospace, 0);
	disp->screen_base += fix->line_length * fb->y_margin + fb->x_margin;

	tmp = p9100_readctl(fb, disp, 0x0004);
        switch ((tmp >> 26) & 7) {
	case 7: 
	  type->fb_depth = 24; 
	  break;
	case 5: 
	  type->fb_depth = 32;
	  break;
	case 3: 
	  type->fb_depth = 16; 
	  break;
	case 2: 
	  type->fb_depth = 8; 
	  break;
	default: 
	  printk("p9100: screen depth unknown: 0x%x", tmp);
	  /*	  return NULL;*/
        }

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

