/* $Id: cgsix.c,v 1.8 1996-07-31 13:25:22 ecd Exp $
 * cgsix.c: cgsix frame buffer driver
 *
 * Copyright (C) 1996 Miguel de Icaza (miguel@nuclecu.unam.mx)
 * Copyright (C) 1996 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 * Copyright (C) 1996 Eddie C. Dost (ecd@skynet.be)
 */
#include <linux/config.h>
#include <linux/kd.h>
#include <linux/tty.h>
#include <linux/malloc.h>

#include <asm/sbus.h>
#include <asm/io.h>
#include <asm/fbio.h>
#include <asm/pgtable.h>

#include "../../char/vt_kern.h"
#include "../../char/selection.h"
#include "../../char/console_struct.h"
#include "fb.h"
#include "cg_common.h"

static int cg6_cursor_shown = 0;

/* Offset of interesting structures in the OBIO space */
/*
 * Brooktree is the video dac and is funny to program on the cg6.
 * (it's even funnier on the cg3)
 * The FBC could be the the frame buffer control
 * The FHC could is the frame buffer hardware control.
 */
#define CG6_ROM_OFFSET       0x0
#define CG6_BROOKTREE_OFFSET 0x200000
#define CG6_DHC_OFFSET       0x240000
#define CG6_ALT_OFFSET       0x280000
#define CG6_FHC_OFFSET       0x300000
#define CG6_THC_OFFSET       0x301000
#define CG6_FBC_OFFSET       0x700000
#define CG6_TEC_OFFSET       0x701000
#define CG6_RAM_OFFSET       0x800000

/* FHC definitions */
#define CG6_FHC_FBID_SHIFT           24
#define CG6_FHC_FBID_MASK            255
#define CG6_FHC_REV_SHIFT            20
#define CG6_FHC_REV_MASK             15
#define CG6_FHC_FROP_DISABLE         (1 << 19)
#define CG6_FHC_ROW_DISABLE          (1 << 18)
#define CG6_FHC_SRC_DISABLE          (1 << 17)
#define CG6_FHC_DST_DISABLE          (1 << 16)
#define CG6_FHC_RESET                (1 << 15)
#define CG6_FHC_LITTLE_ENDIAN        (1 << 13)
#define CG6_FHC_RES_MASK             (3 << 11)
#define CG6_FHC_1024                 (0 << 11)
#define CG6_FHC_1152                 (1 << 11)
#define CG6_FHC_1280                 (2 << 11)
#define CG6_FHC_1600                 (3 << 11)
#define CG6_FHC_CPU_MASK             (3 << 9)
#define CG6_FHC_CPU_SPARC            (0 << 9)
#define CG6_FHC_CPU_68020            (1 << 9)
#define CG6_FHC_CPU_386              (2 << 9)

/* THC definitions */
#define CG6_THC_MISC_REV_SHIFT       16
#define CG6_THC_MISC_REV_MASK        15
#define CG6_THC_MISC_RESET           (1 << 12)
#define CG6_THC_MISC_VIDEO           (1 << 10)
#define CG6_THC_MISC_SYNC            (1 << 9)
#define CG6_THC_MISC_VSYNC           (1 << 8)
#define CG6_THC_MISC_SYNC_ENAB       (1 << 7)
#define CG6_THC_MISC_CURS_RES        (1 << 6)
#define CG6_THC_MISC_INT_ENAB        (1 << 5)
#define CG6_THC_MISC_INT             (1 << 4)
#define CG6_THC_MISC_INIT            0x9f

/* The contents are unknown */
struct cg6_tec {
	volatile int tec_matrix;
	volatile int tec_clip;
	volatile int tec_vdc;
};

struct cg6_thc {
        uint thc_pad0[512];
	volatile uint thc_hs;		/* hsync timing */
	volatile uint thc_hsdvs;
	volatile uint thc_hd;
	volatile uint thc_vs;		/* vsync timing */
	volatile uint thc_vd;
	volatile uint thc_refresh;
	volatile uint thc_misc;
	uint thc_pad1[56];
	volatile uint thc_cursxy;	/* cursor x,y position (16 bits each) */
	volatile uint thc_cursmask[32];	/* cursor mask bits */
	volatile uint thc_cursbits[32];	/* what to show where mask enabled */
};

struct cg6_fbc {
	uint		xxx0[1];
	volatile uint	mode;
	volatile uint	clip;
	uint		xxx1[1];	    
	volatile uint	s;
	volatile uint	draw;
	volatile uint	blit;
	volatile uint	font;
	uint		xxx2[24];
	volatile uint	x0, y0, z0, color0;
	volatile uint	x1, y1, z1, color1;
	volatile uint	x2, y2, z2, color2;
	volatile uint	x3, y3, z3, color3;
	volatile uint	offx, offy;
	uint		xxx3[2];
	volatile uint	incx, incy;
	uint		xxx4[2];
	volatile uint	clipminx, clipminy;
	uint		xxx5[2];
	volatile uint	clipmaxx, clipmaxy;
	uint		xxx6[2];
	volatile uint	fg;
	volatile uint	bg;
	volatile uint	alu;
	volatile uint	pm;
	volatile uint	pixelm;
	uint		xxx7[2];
	volatile uint	patalign;
	volatile uint	pattern[8];
	uint		xxx8[432];
	volatile uint	apointx, apointy, apointz;
	uint		xxx9[1];
	volatile uint	rpointx, rpointy, rpointz;
	uint		xxx10[5];
	volatile uint	pointr, pointg, pointb, pointa;
	volatile uint	alinex, aliney, alinez;
	uint		xxx11[1];
	volatile uint	rlinex, rliney, rlinez;
	uint		xxx12[5];
	volatile uint	liner, lineg, lineb, linea;
	volatile uint	atrix, atriy, atriz;
	uint		xxx13[1];
	volatile uint	rtrix, rtriy, rtriz;
	uint		xxx14[5];
	volatile uint	trir, trig, trib, tria;
	volatile uint	aquadx, aquady, aquadz;
	uint		xxx15[1];
	volatile uint	rquadx, rquady, rquadz;
	uint		xxx16[5];
	volatile uint	quadr, quadg, quadb, quada;
	volatile uint	arectx, arecty, arectz;
	uint		xxx17[1];
	volatile uint	rrectx, rrecty, rrectz;
	uint		xxx18[5];
	volatile uint	rectr, rectg, rectb, recta;
};

static void
cg6_restore_palette (fbinfo_t *fbinfo)
{
	volatile struct bt_regs *bt;

	bt = fbinfo->info.cg6.bt;
	bt->addr = 0;
	bt->color_map = 0xffffffff;
	bt->color_map = 0xffffffff;
	bt->color_map = 0xffffffff;
}

/* Ugh: X wants to mmap a bunch of cute stuff at the same time :-( */
/* So, we just mmap the things that are being asked for */
static int
cg6_mmap (struct inode *inode, struct file *file, struct vm_area_struct *vma, long base, void *xx)
{
	uint size, page, r, map_size;
	uint map_offset = 0;
	fbinfo_t *fb = (fbinfo_t *) xx;
	
	size = vma->vm_end - vma->vm_start;
        if (vma->vm_offset & ~PAGE_MASK)
                return -ENXIO;

	/* To stop the swapper from even considering these pages */
	vma->vm_flags |= FB_MMAP_VM_FLAGS;
	
	/* Each page, see which map applies */
	for (page = 0; page < size; ){
		switch (vma->vm_offset+page){
		case CG6_TEC:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.cg6.tec);
			break;
		case CG6_FBC:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.cg6.fbc);
			break;
		case CG6_FHC:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.cg6.fhc);
			break;
		case CG6_THC:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.cg6.thc);
			break;
		case CG6_BTREGS:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.cg6.bt);
			break;
			
		case CG6_DHC:
			map_size = PAGE_SIZE * 40;
			map_offset = get_phys ((uint)fb->info.cg6.dhc);
			break;
			
		case CG6_ROM:
			map_size = 0;
			break;

		case CG6_RAM:
			map_size = size-page;
			map_offset = get_phys ((uint) fb->base);
			if (map_size < fb->type.fb_size)
				map_size = fb->type.fb_size;
			break;
		default:
			map_size = 0;
			break;
		}
		if (!map_size){
			page += PAGE_SIZE;
			continue;
		}
		r = io_remap_page_range (vma->vm_start+page,
					 map_offset,
					 map_size, vma->vm_page_prot,
					 fb->space);
		if (r) return -EAGAIN;
		page += map_size;
	}
        vma->vm_inode = inode;
        inode->i_count++;
        return 0;
}

static void
cg6_loadcmap (void *fbinfo, int index, int count)
{
	fbinfo_t *fb = (fbinfo_t *) fbinfo;
	struct bt_regs *bt = fb->info.cg6.bt;
	int i;
	
	bt->addr = index << 24;
	for (i = index; count--; i++){
		bt->color_map = color_map.map [i][0] << 24;
		bt->color_map = color_map.map [i][1] << 24;
		bt->color_map = color_map.map [i][2] << 24;
	}
}

static void
cg6_loadcursormap (void *fbinfo, unsigned char *red, unsigned char *green, unsigned char *blue)
{
	fbinfo_t *fb = (fbinfo_t *) fbinfo;
	struct bt_regs *bt = fb->info.cg6.bt;
	
	bt->addr = 1 << 24;
	bt->cursor = red[0] << 24;
	bt->cursor = green[0] << 24;
	bt->cursor = blue[0] << 24;
	bt->addr = 3 << 24;
	bt->cursor = red[1] << 24;
	bt->cursor = green[1] << 24;
	bt->cursor = blue[1] << 24;
}

/* Load cursor information */
static void
cg6_setcursor (struct cg6_info *info)
{
	uint v;
	struct cg6_cursor *c = &info->cursor;
	
	if (c->enable){
		v = ((c->cpos.fbx - c->chot.fbx) << 16)
		   |((c->cpos.fby - c->chot.fby) & 0xffff);
	} else {
		/* Magic constant to turn off the cursor */
		v = ((65536-32) << 16) | (65536-32);
	}
	info->thc->thc_cursxy = v;
}

#undef pos
static int
cg6_scursor (struct fbcursor *cursor, fbinfo_t *fb)
{
	int op = cursor->set;
	struct cg6_thc *thc = fb->info.cg6.thc;
	struct cg6_cursor *cursor_info = &fb->info.cg6.cursor;
	int i, bytes = 0;
	
	if (op & FB_CUR_SETSHAPE){
		if ((uint) cursor->size.fbx > 32)
			return -EINVAL;
		if ((uint) cursor->size.fby > 32)
			return -EINVAL;
		bytes = (cursor->size.fby * 32)/8;
		i = verify_area (VERIFY_READ, cursor->image, bytes);
		if (i) return i;
		i = verify_area (VERIFY_READ, cursor->mask, bytes);
		if (i) return i;
	}
	if (op & FB_CUR_SETCMAP){
		if (cursor->cmap.index && cursor->cmap.count != 2)
			return -EINVAL;
		i = verify_area (VERIFY_READ, cursor->cmap.red, 2);
		if (i) return i;
		i = verify_area (VERIFY_READ, cursor->cmap.green, 2);
		if (i) return i;
		i = verify_area (VERIFY_READ, cursor->cmap.blue, 2);
		if (i) return i;
	}
	if (op & (FB_CUR_SETCUR | FB_CUR_SETPOS | FB_CUR_SETHOT)){
		if (op & FB_CUR_SETCUR)
			cursor_info->enable = cursor->enable;
		if (op & FB_CUR_SETPOS)
			cursor_info->cpos = cursor->pos;
		if (op & FB_CUR_SETHOT)
			cursor_info->chot = cursor->hot;
		cg6_setcursor (&fb->info.cg6);
	}
	if (op & FB_CUR_SETCMAP){
		cg6_loadcursormap (fb, cursor->cmap.red, cursor->cmap.green, cursor->cmap.blue);
	}
	if (op & FB_CUR_SETSHAPE){
		uint u;
		
		cursor_info->size = cursor->size;
		memset ((void *)&cursor_info->bits, 0, sizeof (cursor_info->bits));
		memcpy (cursor_info->bits [0], cursor->mask, bytes);
		memcpy (cursor_info->bits [1], cursor->image, bytes);
		u = ~0;
		if (cursor_info->size.fbx < 32)
			u = ~(u  >> cursor_info->size.fbx);
		for (i = 0; i < 32; i++){
			int m = cursor_info->bits [0][i] & u;
			thc->thc_cursmask [i] = m;
			thc->thc_cursbits [i] = m & cursor_info->bits [1][i];
		}
	}
	return 0;
}

/* Handle cg6-specific ioctls */
static int
cg6_ioctl (struct inode *inode, struct file *file, unsigned cmd, unsigned long arg, fbinfo_t *fb)
{
	int i;

	switch (cmd){
	case FBIOGCURMAX:
		i = verify_area (VERIFY_WRITE, (void *) arg, sizeof (struct fbcurpos));
		if (i) return i;
		((struct fbcurpos *) arg)->fbx = 32;
		((struct fbcurpos *) arg)->fby = 32;
		break;

	case FBIOSVIDEO:
		/* vesa_blank and vesa_unblank could do the job on fb [0] */
		break;

	case FBIOSCURSOR:
 		if (fb == fbinfo) {
 			if (vt_cons[fg_console]->vc_mode == KD_TEXT)
 				return -EINVAL; /* Don't let graphics programs hide our nice text cursor */
 			cg6_cursor_shown = 0; /* Forget state of our text cursor */
		}
		return cg6_scursor ((struct fbcursor *) arg, fb);

	case FBIOSCURPOS:
                /* Don't let graphics programs move our nice text cursor */
 		if (fb == fbinfo) {
 			if (vt_cons[fg_console]->vc_mode == KD_TEXT)
 				return -EINVAL; /* Don't let graphics programs move our nice text cursor */
 		}
		i= verify_area (VERIFY_READ, (void *) arg, sizeof (struct fbcurpos));
		if (i) return i;
		fb->info.cg6.cursor.cpos = *(struct fbcurpos *)arg;
		cg6_setcursor (&fb->info.cg6);
		break;
	default:
		return -ENOSYS;
	}
	return 0;
}

#ifdef CONFIG_SUN_FB_GX_ACCEL
#define CHAR_HEIGHT 16

static unsigned char cg6_cursor_cmap[2] = { 0, 0xff };

void
cg6_hide_cursor (void)
{
	(fbinfo[0].info.cg6.thc)->thc_cursxy = ((65536-32) << 16) | (65536-32);
	cg6_cursor_shown = 0;
}

void
cg6_set_cursor (int xoff, int yoff)
{
	register struct cg6_thc * thc = fbinfo[0].info.cg6.thc;
	register int i;
	if (!cg6_cursor_shown) {
		for (i = 0; i < CHAR_HEIGHT - 2; i++) {
			thc->thc_cursmask[i] = 0;
			thc->thc_cursbits[i] = 0;
		}
		thc->thc_cursmask[i] = 0xff000000;
		thc->thc_cursbits[i++] = 0xff000000;
		thc->thc_cursmask[i] = 0xff000000;
		thc->thc_cursbits[i++] = 0xff000000;
		for (; i < 32; i++) {
			thc->thc_cursmask[i] = 0;
			thc->thc_cursbits[i] = 0;
		}
		cg6_loadcursormap(&fbinfo[0], cg6_cursor_cmap, cg6_cursor_cmap, cg6_cursor_cmap);
		cg6_cursor_shown = 1;
	}
	thc->thc_cursxy = (xoff << 16) | (yoff & 0xffff);
}
#endif

void
cg6_setup (fbinfo_t *fb, int slot, uint cg6, int cg6_io)
{
	struct cg6_info *cg6info;
	unsigned int rev, res, cpu, conf;
	int tec_initialized = 0;

	printk ("cgsix%d at 0x%8.8x ", slot, (uint) cg6);
	
	/* Fill in parameters we left out */
	fb->type.fb_cmsize = 256;
	fb->mmap = cg6_mmap;
	fb->loadcmap = cg6_loadcmap;
	fb->ioctl = (void *) cg6_ioctl;
	fb->blank = 0;
	fb->unblank = 0;
	
	cg6info = (struct cg6_info *) &fb->info.cg6;

	/* Map the hardware registers */
	cg6info->bt = sparc_alloc_io ((void *) cg6+CG6_BROOKTREE_OFFSET, 0,
		 sizeof (struct bt_regs),"cgsix_dac", cg6_io, 0);
	cg6info->fhc = sparc_alloc_io ((void *) cg6+CG6_FHC_OFFSET, 0,
		 sizeof (int), "cgsix_fhc", cg6_io, 0);
	cg6info->thc = sparc_alloc_io ((void *) cg6+CG6_THC_OFFSET, 0,
		 sizeof (struct cg6_thc), "cgsix_thc", cg6_io, 0);
	cg6info->tec = sparc_alloc_io ((void *) cg6+CG6_TEC_OFFSET, 0,
		 sizeof (struct cg6_tec), "cgsix_tec", cg6_io, 0);
	cg6info->dhc = sparc_alloc_io ((void *) cg6+CG6_DHC_OFFSET, 0,
		 0x40000, "cgsix_dhc", cg6_io, 0);
	cg6info->fbc = sparc_alloc_io ((void *) cg6+CG6_FBC_OFFSET, 0,
		 0x1000, "cgsix_fbc", cg6_io, 0);
	if (!fb->base){
		fb->base = (uint) sparc_alloc_io ((void *) cg6+CG6_RAM_OFFSET, 0,
                    fb->type.fb_size, "cgsix_ram", cg6_io, 0);
	}
	if (!slot) {
		fb_restore_palette = cg6_restore_palette;
#ifdef CONFIG_SUN_FB_GX_ACCEL		
		hw_hide_cursor_func = cg6_hide_cursor;
		hw_set_cursor_func = cg6_set_cursor;
#endif
	}

	/* Initialize Brooktree DAC */
	cg6info->bt->addr = 0x04 << 24;		/* color planes */
	cg6info->bt->control = 0xff << 24;
	cg6info->bt->addr = 0x05 << 24;
	cg6info->bt->control = 0x00 << 24;
	cg6info->bt->addr = 0x06 << 24;		/* overlay plane */
	cg6info->bt->control = 0x73 << 24;
	cg6info->bt->addr = 0x07 << 24;
	cg6info->bt->control = 0x00 << 24;

	/* Initialize THC
	 *
	 * XXX: don't know how to set timings for other than 1152x900.
	 */
	if (fb->type.fb_width == 1152) {
		int hss;	/* horizontal sync start (shifted >> 4) */
		int hse;	/* horizontal sync end (shifted >> 4) */
		int hsd;	/* XXX horizontal sync ??? */
		int hds;	/* horizontal display start (shifted >> 4) */
		int hde;	/* horizontal display end (shifted >> 4) */
		int vss;	/* vertical sync start */
		int vse;	/* vertical sync end */
		int vds;	/* vertical display start */
		int vde;	/* vertical display end */
		int clk;	/* XXX refresh counter ??? */
		int video = cg6info->thc->thc_misc & CG6_THC_MISC_VIDEO;

		cg6info->thc->thc_misc = CG6_THC_MISC_RESET | CG6_THC_MISC_INIT;
		cg6info->thc->thc_misc = CG6_THC_MISC_INIT;

		switch (fb->type.fb_width) {
			case 1024:
				/* XXX don't know how to set timings. */
				hss = hse = hsd = hds = hde = 0;
				vss = vse = vds = vde = clk = 0;
				break;
			case 1152:
			default:
				hss = 0x01; hse = 0x09;
				hsd = 0x57;
				hds = 0x15; hde = 0x5d;
				vss = 0x01; vse = 0x05;
				vds = 0x024; vde = 0x3a8;
				clk = 0x16b;
				break;
			case 1280:
				/* XXX don't know how to set timings. */
				hss = hse = hsd = hds = hde = 0;
				vss = vse = vds = vde = clk = 0;
				break;
			case 1600:
				/* XXX don't know how to set timings. */
				hss = hse = hsd = hds = hde = 0;
				vss = vse = vds = vde = clk = 0;
				break;
		}

		cg6info->thc->thc_hs =      (hss << 16) | hse;
		cg6info->thc->thc_hsdvs =   (hsd << 16);
		cg6info->thc->thc_hd =      (hds << 16) | hde;
		cg6info->thc->thc_vs =      (vss << 16) | vse;
		cg6info->thc->thc_vd =      (vds << 16) | vde;
		cg6info->thc->thc_refresh = clk;

		cg6info->thc->thc_misc = CG6_THC_MISC_RESET | CG6_THC_MISC_INIT;
		cg6info->thc->thc_misc = CG6_THC_MISC_INIT;
		cg6info->thc->thc_misc = (cg6info->thc->thc_misc &
						~CG6_THC_MISC_VIDEO) |
				 	 (video ? CG6_THC_MISC_VIDEO : 0);

		tec_initialized++;
	}

	printk("TEC Rev %x%s ",
		(cg6info->thc->thc_misc >> CG6_THC_MISC_REV_SHIFT) &
		CG6_THC_MISC_REV_MASK,
		tec_initialized ? "" : " (unknown display size)");

	/* Initialize FHC */
	conf = *(cg6info->fhc);

	cpu = conf & CG6_FHC_CPU_MASK;
	printk("CPU ");
	if (cpu == CG6_FHC_CPU_SPARC)
		printk("sparc ");
	else if (cpu == CG6_FHC_CPU_68020)
		printk("68020 ");
	else
		printk("386 ");

	rev = conf >> CG6_FHC_REV_SHIFT & CG6_FHC_REV_MASK;
	printk("Rev %x", rev);

	if (fb->type.fb_width == 1024)
		res = CG6_FHC_1024;
	else if (fb->type.fb_width == 1280)
		res = CG6_FHC_1280;
	else if (fb->type.fb_width == 1600)
		res = CG6_FHC_1600;
	else
		res = CG6_FHC_1152;

	conf = cpu | res;
	if (rev <= 1) {
		printk(", disabling destination cache");
		conf |= CG6_FHC_DST_DISABLE;
	}

	*(cg6info->fhc) = conf;

	printk("\n");
}

#ifdef CONFIG_SUN_FB_GX_ACCEL
extern unsigned char vga_font[];

#define GX_BLITC_START(attr) \
	{ \
		register struct cg6_fbc *gx = fbinfo[0].info.cg6.fbc; \
		register uint i; \
		do { \
			i = gx->s; \
		} while (i & 0x10000000); \
		gx->fg = attr & 0xf; \
		gx->bg = (attr>>4); \
		gx->mode = 0x140000; \
		gx->alu = 0xe880fc30; \
		gx->pixelm = ~(0); \
		gx->s = 0; \
		gx->clip = 0; \
		gx->pm = 0xff;
#define GX_BLITC_BODY4(count,x,y,start,action) \
		while (count >= 4) { \
			count -= 4; \
		    	gx->incx = 0; \
		    	gx->incy = 1; \
		    	gx->x0 = x; \
		    	gx->x1 = (x += 32) - 1; \
		    	gx->y0 = y; \
		    	start; \
		    	for (i = 0; i < CHAR_HEIGHT; i++) { \
		    		action; \
		    	} \
		}
#define GX_BLITC_BODY1(x,y,action) \
		    	gx->incx = 0; \
		    	gx->incy = 1; \
		    	gx->x0 = x; \
		    	gx->x1 = (x += 8) - 1; \
		    	gx->y0 = y; \
		    	for (i = 0; i < CHAR_HEIGHT; i++) { \
		    		action; \
		    	}
#define GX_BLITC_END \
	}
	
int gx_blitc(unsigned short charattr, int xoff, int yoff)
{
	unsigned char attrib = charattr >> 8;
	unsigned char *p = &vga_font[((unsigned char)charattr) << 4];
	GX_BLITC_START(attrib)
	GX_BLITC_BODY1(xoff, yoff, gx->font=((*p++) << 24))
	GX_BLITC_END
	return 0;
}

void gx_setw(int xoff, int yoff, unsigned short c, int count)
{
	unsigned char attrib = c >> 8;
	unsigned char *p = &vga_font[((unsigned char)c) << 4];
	register unsigned char *q;
	register uint l;
	GX_BLITC_START(attrib)
	if (count >= 4) {
		GX_BLITC_BODY4(count, xoff, yoff, q = p, 
			l = *q++;
			l |= l << 8;
			l |= l << 16;
			gx->font=l)
	}
	while (count) {
		count--;
		q = p;
		GX_BLITC_BODY1(xoff, yoff, gx->font=((*q++) << 24));
	}
	GX_BLITC_END
}

void gx_cpyw(int xoff, int yoff, unsigned short *p, int count)
{
	unsigned char attrib = *p >> 8;
	unsigned char *p1, *p2, *p3, *p4;
	GX_BLITC_START(attrib)
	if (count >= 4) {
		GX_BLITC_BODY4(count, xoff, yoff, 
			p1 = &vga_font[((unsigned char)*p++) << 4];
			p2 = &vga_font[((unsigned char)*p++) << 4];
			p3 = &vga_font[((unsigned char)*p++) << 4];
			p4 = &vga_font[((unsigned char)*p++) << 4], 
			gx->font=((uint)*p4++) | ((((uint)*p3++) | ((((uint)*p2++) | (((uint)*p1++) << 8)) << 8)) << 8))
	}
	while (count) {
		count--;
		p1 = &vga_font[((unsigned char)*p++) << 4];
		GX_BLITC_BODY1(xoff, yoff, gx->font=((*p1++) << 24));
	}
	GX_BLITC_END
}
#endif /* CONFIG_SUN_FB_GX_ACCEL */
