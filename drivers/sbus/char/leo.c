/* $Id: leo.c,v 1.1 1996-09-25 07:07:04 davem Exp $
 * leo.c: SUNW,leo 24/8bit frame buffer driver
 *
 * Copyright (C) 1996 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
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

#define LEO_OFF_LC_SS0_KRN	0x00200000
#define LEO_OFF_LC_SS0_USR	0x00201000
#define LEO_OFF_LC_SS1_KRN	0x01200000
#define LEO_OFF_LC_SS1_USR	0x01201000
#define LEO_OFF_LD_SS0		0x00400000
#define LEO_OFF_LD_SS1		0x01400000
#define LEO_OFF_LD_GBL		0x00401000
#define LEO_OFF_LX_KRN		0x00600000
#define LEO_OFF_LX_CURSOR	0x00601000
#define LEO_OFF_SS0		0x00800000
#define LEO_OFF_SS1		0x01800000
#define LEO_OFF_UNK		0x00602000
#define LEO_OFF_UNK2		0x00000000

#define LEO_VOFF_SS0		0x00000000
#define LEO_VOFF_LC_SS0_USR	0x00800000
#define LEO_VOFF_LD_SS0		0x00801000
#define LEO_VOFF_LX_CURSOR	0x00802000
#define LEO_VOFF_SS1		0x00803000
#define LEO_VOFF_LC_SS1_USR	0x01003000
#define LEO_VOFF_LD_SS1		0x01004000
#define LEO_VOFF_UNK		0x01005000
#define LEO_VOFF_LX_KRN		0x01006000
#define LEO_VOFF_LC_SS0_KRN	0x01007000
#define LEO_VOFF_LC_SS1_KRN	0x01008000
#define LEO_VOFF_LD_GBL		0x01009000
#define LEO_VOFF_UNK2		0x0100a000

#define LEO_CUR_ENABLE		0x00000080
#define LEO_CUR_UPDATE		0x00000030
#define LEO_CUR_PROGRESS	0x00000006
#define LEO_CUR_UPDATECMAP	0x00000003

#define LEO_CUR_TYPE_MASK	0x00000000
#define LEO_CUR_TYPE_IMAGE	0x00000020
#define LEO_CUR_TYPE_CMAP	0x00000050

struct leo_cursor {
	u8 xxx0[16];
	volatile u32 cur_type;
	volatile u32 cur_misc;
	volatile u32 cur_cursxy;
	volatile u32 cur_data;
};

#define LEO_KRN_TYPE_WID	0x00001003
#define LEO_KRN_TYPE_VIDEO	0x00002003
#define LEO_KRN_CSR_ENABLE	0x00000008
#define LEO_KRN_CSR_PROGRESS	0x00000004
#define LEO_KRN_CSR_UNK	0x00000002
#define LEO_KRN_CSR_UNK2	0x00000001

struct leo_lx_krn {
	volatile u32 krn_type;
	volatile u32 krn_csr;
	volatile u32 krn_value;
};

struct leo_lc_ss0_krn {
	volatile u32 rev;
};

struct leo_lc_ss0_usr {
	u8	unknown;
};

struct leo_lc_ss1_krn {
	u8	unknown;
};

struct leo_lc_ss1_usr {
	u8	unknown;
};

struct leo_ld_ss0 {
	u8	unknown;
};

#define LEO_SS1_MISC_ENABLE	0x00000001
#define LEO_SS1_MISC_STEREO	0x00000002
struct leo_ld_ss1 {
	u8	xxx0[0xef4];
	u32	ss1_misc;
};

struct leo_ld_gbl {
	u8	unknown;
};


static void
leo_restore_palette (fbinfo_t *fb)
{
	fb->info.leo.ld_ss1.ss1_misc &= ~(LEO_SS1_MISC_ENABLE);
}

/* Ugh: X wants to mmap a bunch of cute stuff at the same time :-( */
/* So, we just mmap the things that are being asked for */
static int
leo_mmap (struct inode *inode, struct file *file, struct vm_area_struct *vma,
	  long base, fbinfo_t *fb)
{
	uint size, page, r, map_size;
	uint map_offset = 0, i;
			     
	size = vma->vm_end - vma->vm_start;
        if (vma->vm_offset & ~PAGE_MASK)
                return -ENXIO;

	/* To stop the swapper from even considering these pages */
	vma->vm_flags |= FB_MMAP_VM_FLAGS;
	
	/* Each page, see which map applies */
	for (page = 0; page < size; ){
		switch (vma->vm_offset+page){
		case LEO_VOFF_SS0:
			map_size = 0x800000;
			map_offset = base + LEO_OFF_SS0;
			break;
		case LEO_VOFF_LC_SS0_USR:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LD_SS0:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LX_CURSOR:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_SS1:	
			map_size = 0x800000;
			map_offset = base + LEO_OFF_SS1;
			break;
		case LEO_VOFF_LC_SS1_USR:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LD_SS1:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_UNK:	
			map_size = PAGE_SIZE;
			map_offset = base + LEO_OFF_UNK;
			break;
		case LEO_VOFF_LX_KRN:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LC_SS0_KRN:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LC_SS1_KRN:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_LD_GBL:
			map_size = PAGE_SIZE;
			map_offset = get_phys ((uint)fb->info.leo.tec);
			break;
		case LEO_VOFF_UNK2:
			map_size = 0x100000;
			map_offset = base + LEO_OFF_UNK2;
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
leo_loadcmap (fbinfo_t *fb, int index, int count)
{
}

static void
leo_setcursormap (fbinfo_t *fb, unsigned char *red,
				 unsigned char *green,
				 unsigned char *blue)
{
	struct leo_cursor *l = fb->info.leo.cursor;
	int i;

	for (i = 0; (l->cur_misc & LEO_CUR_PROGRESS) && i < 300000; i++)
		udelay (1); /* Busy wait at most 0.3 sec */
	if (i == 300000) return; /* Timed out - should we print some message? */
	l->cur_type = LEO_CUR_TYPE_CMAP;
	l->cur_data = (red[0] | (green[0]<<8) | (blue[0]<<16));
	l->cur_data = (red[1] | (green[1]<<8) | (blue[1]<<16));
	l->cur_misc = LEO_CUR_UPDATECMAP;
}

/* Load cursor information */
static void
leo_setcursor (fbinfo_t *fb)
{
	struct cg_cursor *c = &fb->cursor;
	struct leo_cursor *l = fb->info.leo.cursor;

	l->cur_misc &= ~LEO_CUR_ENABLE;
	l->cur_cursxy = ((c->cpos.fbx - c->chot.fbx) & 0x7ff)
			|(((c->cpos.fby - c->chot.fby) & 0x7ff) << 11);
	l->cur_misc |= LEO_CUR_UPDATE;
	if (c->enable)
		l->cur_misc |= LEO_CUR_ENABLE;
}

/* Set cursor shape */
static void
leo_setcurshape (fbinfo_t *fb)
{
	int i, j;
	u32 m, n, mask;
	struct leo_cursor *l = fb->info.leo.cursor;

	l->cur_misc &= ~LEO_CUR_ENABLE;
	for (k = 0; k < 2; k ++) {
		l->cur_type = (k * LEO_CUR_TYPE_IMAGE); /* LEO_CUR_TYPE_MASK is 0 */
		for (i = 0; i < 32; i++) {
			mask = 0;
			m = fb->cursor.bits[k][i];
			/* mask = m with reversed bit order */
			for (j = 0, n = 1; j < 32; j++, n <<= 1)
				if (m & n)
					mask |= (0x80000000 >> j);
			l->cur_data = mask;
		}
	}
	l->cur_misc |= LEO_CUR_ENABLE;
}

static void
leo_blank (fbinfo_t *fb)
{
	fb->info.leo.lx_krn->krn_type = LEO_KRN_TYPE_VIDEO;
	fb->info.leo.lx_krn->krn_csr &= ~LEO_KRN_CSR_ENABLE;
}

static void
leo_unblank (fbinfo_t *fb)
{
	fb->info.leo.lx_krn->krn_type = LEO_KRN_TYPE_VIDEO;
	if (!(fb->info.leo.lx_krn->krn_csr & LEO_KRN_CSR_ENABLE))
		fb->info.leo.lx_krn->krn_csr |= LEO_KRN_CSR_ENABLE;
}

static int
leo_wid_get (fbinfo_t *fb, struct fb_wid_list *wl)
{
	struct leo_lx_krn *lx_krn = fb->info.leo.lx_krn;
	struct fb_wid_item *wi;
	int i, j;
	u32 l;
	
	lx_krn->krn_type = LEO_KRN_TYPE_WID;
	for (i = 0; (lx_krn->krn_csr & LEO_KRN_CSR_PROGRESS) && i < 300000; i++)
		udelay (1); /* Busy wait at most 0.3 sec */
	if (i == 300000) return -EFAULT; /* Timed out - should we print some message? */
	lx_krn->krn_csr &= ~LEO_KRN_CSR_UNK2;
	lx_krn->krn_csr |= LEO_KRN_CSR_UNK;
	lx_krn->krn_type = LEO_KRN_TYPE_WID;
	for (i = 0; (lx_krn->krn_csr & LEO_KRN_CSR_PROGRESS) && i < 300000; i++)
		udelay (1); /* Busy wait at most 0.3 sec */
	if (i == 300000) return -EFAULT; /* Timed out - should we print some message? */
	for (i = 0, wi = wl->wl_list; i < wl->count; i++, wi++) {
		if (wi->type != FB_WID_DBL_8 && wi->type != FB_WID_DBL_24) return -EINVAL;
		wi->attrs = 0xffff;
		lx_krn->krn_type = 0x5800 + ((wi->type == FB_WID_DBL_8) ? 0x40 : 0) + (wi->wi_index & 0xf);
		l = lx_krn->krn_value;
		for (j = 0; j < 32; j++)
			wi->values [j] = l;
	}
	return 0;
}

/* Handle leo-specific ioctls */
static int
leo_ioctl (struct inode *inode, struct file *file, unsigned cmd, unsigned long arg, fbinfo_t *fb)
{
	int i;
	
	switch (cmd) {
	case FBIO_WID_GET:
		i = verify_area (VERIFY_READ, (void *)arg, sizeof (struct fb_wid_list));
		if (i) return i;
		if (((struct fb_wid_list *)arg)->wl_count != 1 ||
		    !((struct fb_wid_list *)arg)->wl_list) return -EINVAL;
		i = verify_area (VERIFY_WRITE, (void *)(((struct fb_wid_list *)arg)->wl_list), 
			((struct fb_wid_list *)arg)->wl_count * sizeof (struct fb_wid_item));
		if (i) return i;
		return leo_wid_get (fb, (struct fb_wid_list *)arg);
		
	default:
		return -ENOSYS;
	}
}

void
leo_reset (fbinfo_t *fb)
{
	struct leo_info *leo = &(fb->info.leo);

	if (fb->setcursor)
		sun_hw_hide_cursor ();
}

void
leo_setup (fbinfo_t *fb, int slot, uint leo, int leo_io)
{
	struct leo_info *leoinfo;
	int i;

	printk ("leo%d at 0x%8.8x ", slot, (uint) leo);
	
	/* Fill in parameters we left out */
	fb->type.fb_size = 0x803000; /* 8MB + 3 pages */
	fb->type.fb_cmsize = 256;
	fb->mmap = leo_mmap;
	fb->loadcmap = leo_loadcmap;
	fb->ioctl = (void *)leo_ioctl;
	fb->reset = leo_reset;
	fb->blank = leo_blank;
	fb->unblank = leo_unblank;
	fb->setcursor = leo_setcursor;
	fb->setcursormap = leo_setcursormap;
	fb->setcurshape = leo_setcurshape;
	
	leoinfo = (struct leo_info *) &fb->info.leo;
	
	memset (leoinfo, 0, sizeof(struct leo_info));
	
	/* Map the hardware registers */
	leoinfo->lc_ss0_krn = sparc_alloc_io ((void *) leo + LEO_OFF_LC_SS0_KRN, 0,
		 PAGE_SIZE,"leo_lc_ss0_krn", fb->space, 0);
	leoinfo->lc_ss0_usr = sparc_alloc_io ((void *) leo + LEO_OFF_LC_SS0_USR, 0,
		 PAGE_SIZE,"leo_lc_ss0_usr", fb->space, 0);
	leoinfo->lc_ss1_krn = sparc_alloc_io ((void *) leo + LEO_OFF_LC_SS1_KRN, 0,
		 PAGE_SIZE,"leo_lc_ss1_krn", fb->space, 0);
	leoinfo->lc_ss1_usr = sparc_alloc_io ((void *) leo + LEO_OFF_LC_SS1_USR, 0,
		 PAGE_SIZE,"leo_lc_ss1_usr", fb->space, 0);
	leoinfo->ld_ss0 = sparc_alloc_io ((void *) leo + LEO_OFF_LD_SS0, 0,
		 PAGE_SIZE,"leo_ld_ss0", fb->space, 0);
	leoinfo->ld_ss1 = sparc_alloc_io ((void *) leo + LEO_OFF_LD_SS1, 0,
		 PAGE_SIZE,"leo_ld_ss1", fb->space, 0);
	leoinfo->ld_gbl = sparc_alloc_io ((void *) leo + LEO_OFF_LD_GBL, 0,
		 PAGE_SIZE,"leo_ld_gbl", fb->space, 0);
	leoinfo->lx_krn = sparc_alloc_io ((void *) leo + LEO_OFF_LX_KRN, 0,
		 PAGE_SIZE,"leo_lx_krn", fb->space, 0);
	leoinfo->cursor = sparc_alloc_io ((void *) leo + LEO_OFF_LX_CURSOR, 0,
		 sizeof(struct leo_cursor),"leo_lx_crsr", fb->space, 0);
	if (!fb->base){
	}
	
	fb->info.leo.ld_ss1.ss1_misc |= LEO_SS1_MISC_ENABLE;
	if (!slot) {
		fb_restore_palette = leo_restore_palette;
	}
	
	i = fb->type.fb_size;
		
	printk("Cmd Rev %d\n",
		(leoinfo->lc_ss0_krn->rev >> 28));
	
	/* Reset the leo */
	leo_reset(fb);

	if (!slot)	
	/* Enable Video */
		leo_unblank (fb);
	else
		leo_blank (fb);
}
