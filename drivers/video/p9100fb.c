/* $id: p9100fb.c,v 1.4 1999/01/26 10:55:01 jj Exp $
 * p9100fb.c: P9100 frame buffer driver
 *
 * Copyright (C) 1996,1998 Jakub Jelinek (jj@ultra.linux.cz)
 * Copyright (C) 1996 Miguel de Icaza (miguel@nuclecu.unam.mx)
 * Copyright (C) 1997 Eddie C. Dost (ecd@skynet.be)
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

//struct bt_regs	cmap;

/* Offset of interesting structures in the OBIO space */
#define CG3_REGS_OFFSET	     0x400000
#define CG3_RAM_OFFSET	     0x800000

static struct sbus_mmap_map p9100_mmap_map[] = {
	{ CG3_MMAP_OFFSET,	CG3_RAM_OFFSET,		SBUS_MMAP_FBSIZE(1) },
	{ 0,			0,			0		    }
};

/* The p9100 palette is loaded with 4 color values at each time  */
/* so you end up with: (rgb)(r), (gb)(rg), (b)(rgb), and so on */

#define D4M3(x) ((((x)>>2)<<1) + ((x)>>2))      /* (x/4)*3 */
#define D4M4(x) ((x)&~0x3)                      /* (x/4)*4 */

static void p9100_loadcmap (struct fb_info_sbusfb *fb, struct display *p, int index, int count)
{
#if 0
	struct bt_regs *bt = &fb->s.cg3.regs->cmap;
	u32 *i;
	int steps;
	        
	i = (((u32 *)fb->color_map) + D4M3(index));
	steps = D4M3(index+count-1) - D4M3(index)+3;
	                        
	*(volatile u8 *)&bt->addr = (u8)D4M4(index);
	while (steps--)
		bt->color_map = *i++;
#endif
}

static void p9100_blank (struct fb_info_sbusfb *fb)
{
}

static void p9100_unblank (struct fb_info_sbusfb *fb)
{
}

static void p9100_margins (struct fb_info_sbusfb *fb, struct display *p, int x_margin, int y_margin)
{
#if 0
	p->screen_base += (y_margin - fb->y_margin) * p->line_length + (x_margin - fb->x_margin);
#endif
}

static char idstring[60] __initdata = { 0 };

__initfunc(static unsigned long get_phys(unsigned long addr))
{
        return __get_phys(addr);
}

__initfunc(static int get_iospace(unsigned long addr))
{
        return __get_iospace(addr);
}

__initfunc(char *p9100fb_init(struct fb_info_sbusfb *fb))
{
	struct fb_fix_screeninfo *fix = &fb->fix;
	struct display *disp = &fb->disp;
	struct fbtype *type = &fb->type;
	unsigned long phys = fb->sbdp->reg_addrs[0].phys_addr;
	unsigned long rphys;
	u32 bases[6];

#ifndef FBCON_HAS_CFB8
	return NULL;
#endif

	printk("ctl %x (size %d)\n", fb->sbdp->reg_addrs[0].phys_addr, fb->sbdp->reg_addrs[0].reg_size );
	printk("cmd %x (size %d)\n", fb->sbdp->reg_addrs[1].phys_addr, fb->sbdp->reg_addrs[1].reg_size );
	printk("fb %x (size %d)\n", fb->sbdp->reg_addrs[2].phys_addr, fb->sbdp->reg_addrs[2].reg_size );
	return NULL;

	strcpy(fb->info.modename, "P9100");
	strcpy(fix->id, "P9100");
	fix->line_length = fb->var.xres_virtual;
	fix->accel = FB_ACCEL_SUN_P9100;
	
	disp->scrollmode = SCROLL_YREDRAW;
	if (!disp->screen_base)
		disp->screen_base = (char *)sparc_alloc_io(phys+CG3_RAM_OFFSET, 0, 
			type->fb_size, "p9100_ram", fb->iospace, 0);
	disp->screen_base += fix->line_length * fb->y_margin + fb->x_margin;
	fb->dispsw = fbcon_cfb8;

	fb->margins = p9100_margins;
	fb->loadcmap = p9100_loadcmap;
	fb->blank = p9100_blank;
	fb->unblank = p9100_unblank;
	
	fb->physbase = phys;
	fb->mmap_map = p9100_mmap_map;
	fb->emulations[1] = FBTYPE_SUN3COLOR;
	
#ifdef __sparc_v9__	
	sprintf(idstring, "%s at %016lx", "p9100", phys);
#else
	sprintf(idstring, "%s at %x.%08lx", "p9100", fb->iospace, phys);
#endif

	return idstring;
}
