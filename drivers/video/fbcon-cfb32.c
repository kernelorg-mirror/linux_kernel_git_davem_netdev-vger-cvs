/*
 *  linux/drivers/video/cfb32.c -- Low level frame buffer operations for 32 bpp
 *				   truecolor packed pixels
 *
 *	Created 28 Dec 1997 by Geert Uytterhoeven
 *
 *  This file is subject to the terms and conditions of the GNU General Public
 *  License.  See the file COPYING in the main directory of this archive for
 *  more details.
 */

#include <linux/module.h>
#include <linux/tty.h>
#include <linux/console.h>
#include <linux/string.h>
#include <linux/config.h>
#include <linux/fb.h>

#include "fbcon.h"


    /*
     *  Prototypes
     */

static int open_cfb32(struct display *p);
static void release_cfb32(void);
static void bmove_cfb32(struct display *p, int sy, int sx, int dy, int dx,
			int height, int width);
static void clear_cfb32(struct vc_data *conp, struct display *p, int sy,
			int sx, int height, int width);
static void putc_cfb32(struct vc_data *conp, struct display *p, int c,
		       int yy, int xx);
static void putcs_cfb32(struct vc_data *conp, struct display *p,
			const char *s, int count, int yy, int xx);
static void rev_char_cfb32(struct display *p, int xx, int yy);


    /*
     *  `switch' for the low level operations
     */

static struct display_switch dispsw_cfb32 = {
    open_cfb32, release_cfb32, bmove_cfb32, clear_cfb32, putc_cfb32,
    putcs_cfb32, rev_char_cfb32
};


    /*
     *  32 bpp packed pixels
     */

u32 cfb32_cmap[16];

static int open_cfb32(struct display *p)
{
    if (p->type != FB_TYPE_PACKED_PIXELS || p->var.bits_per_pixel != 32 ||
	(p->visual != FB_VISUAL_TRUECOLOR &&
	 p->visual != FB_VISUAL_DIRECTCOLOR))
	return -EINVAL;

    p->next_line = p->var.xres_virtual<<2;
    p->next_plane = 0;
    MOD_INC_USE_COUNT;
    return 0;
}

static void release_cfb32(void)
{
    MOD_DEC_USE_COUNT;
}

static void bmove_cfb32(struct display *p, int sy, int sx, int dy, int dx,
			int height, int width)
{
    int bytes = p->next_line, linesize = bytes * p->fontheight, rows;
    u_char *src, *dst;

    if (sx == 0 && dx == 0 && width * 32 == bytes)
	mymemmove(p->screen_base + dy * linesize,
		  p->screen_base + sy * linesize,
		  height * linesize);
    else if (dy < sy || (dy == sy && dx < sx)) {
	src = p->screen_base + sy * linesize + sx * 32;
	dst = p->screen_base + dy * linesize + dx * 32;
	for (rows = height * p->fontheight ; rows-- ;) {
	    mymemmove(dst, src, width * 32);
	    src += bytes;
	    dst += bytes;
	}
    } else {
	src = p->screen_base + (sy+height) * linesize + sx * 32 - bytes;
	dst = p->screen_base + (dy+height) * linesize + dx * 32 - bytes;
	for (rows = height * p->fontheight ; rows-- ;) {
	    mymemmove(dst, src, width * 32);
	    src -= bytes;
	    dst -= bytes;
	}
    }
}

static void clear_cfb32(struct vc_data *conp, struct display *p, int sy,
			int sx, int height, int width)
{
    u_char *dest0, *dest;
    int bytes = p->next_line, lines = height * p->fontheight, rows, i;
    u32 bgx;

    dest = p->screen_base + sy * p->fontheight * bytes + sx * 32;

    bgx = cfb32_cmap[attr_bgcol_ec(p, conp)];

    if (sx == 0 && width * 32 == bytes)
	for (i = 0 ; i < lines * width ; i++) {
	    ((u32 *)dest)[0] = bgx;
	    ((u32 *)dest)[1] = bgx;
	    ((u32 *)dest)[2] = bgx;
	    ((u32 *)dest)[3] = bgx;
	    ((u32 *)dest)[4] = bgx;
	    ((u32 *)dest)[5] = bgx;
	    ((u32 *)dest)[6] = bgx;
	    ((u32 *)dest)[7] = bgx;
	    dest += 32;
	}
    else {
	dest0 = dest;
	for (rows = lines; rows-- ; dest0 += bytes) {
	    dest = dest0;
	    for (i = 0 ; i < width ; i++) {
		((u32 *)dest)[0] = bgx;
		((u32 *)dest)[1] = bgx;
		((u32 *)dest)[2] = bgx;
		((u32 *)dest)[3] = bgx;
		((u32 *)dest)[4] = bgx;
		((u32 *)dest)[5] = bgx;
		((u32 *)dest)[6] = bgx;
		((u32 *)dest)[7] = bgx;
		dest += 32;
	    }
	}
    }
}

static void putc_cfb32(struct vc_data *conp, struct display *p, int c, int yy,
		       int xx)
{
    u_char *dest, *cdat;
    int bytes = p->next_line, rows;
    u32 eorx, fgx, bgx;

    c &= 0xff;

    dest = p->screen_base + yy * p->fontheight * bytes + xx * 32;
    cdat = p->fontdata + c * p->fontheight;

    fgx = cfb32_cmap[attr_fgcol(p, conp)];
    bgx = cfb32_cmap[attr_bgcol(p, conp)];
    eorx = fgx ^ bgx;

    for (rows = p->fontheight ; rows-- ; dest += bytes) {
	u_char bits = *cdat++;
	((u32 *)dest)[0] = (-(bits >> 7) & eorx) ^ bgx;
	((u32 *)dest)[1] = (-(bits >> 6 & 1) & eorx) ^ bgx;
	((u32 *)dest)[2] = (-(bits >> 5 & 1) & eorx) ^ bgx;
	((u32 *)dest)[3] = (-(bits >> 4 & 1) & eorx) ^ bgx;
	((u32 *)dest)[4] = (-(bits >> 3 & 1) & eorx) ^ bgx;
	((u32 *)dest)[5] = (-(bits >> 2 & 1) & eorx) ^ bgx;
	((u32 *)dest)[6] = (-(bits >> 1 & 1) & eorx) ^ bgx;
	((u32 *)dest)[7] = (-(bits & 1) & eorx) ^ bgx;
    }
}

static void putcs_cfb32(struct vc_data *conp, struct display *p, const char *s,
			int count, int yy, int xx)
{
    u_char *cdat, c, *dest, *dest0;
    int rows, bytes = p->next_line;
    u32 eorx, fgx, bgx;

    dest0 = p->screen_base + yy * p->fontheight * bytes + xx * 32;
    fgx = cfb32_cmap[attr_fgcol(p, conp)];
    bgx = cfb32_cmap[attr_bgcol(p, conp)];
    eorx = fgx ^ bgx;
    while (count--) {
	c = *s++;
	cdat = p->fontdata + c * p->fontheight;

	for (rows = p->fontheight, dest = dest0; rows-- ; dest += bytes) {
	    u_char bits = *cdat++;
	    ((u32 *)dest)[0] = (-(bits >> 7) & eorx) ^ bgx;
	    ((u32 *)dest)[1] = (-(bits >> 6 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[2] = (-(bits >> 5 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[3] = (-(bits >> 4 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[4] = (-(bits >> 3 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[5] = (-(bits >> 2 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[6] = (-(bits >> 1 & 1) & eorx) ^ bgx;
	    ((u32 *)dest)[7] = (-(bits & 1) & eorx) ^ bgx;
	}
	dest0 += 32;
    }
}

static void rev_char_cfb32(struct display *p, int xx, int yy)
{
    u_char *dest;
    int bytes = p->next_line, rows;

    dest = p->screen_base + yy * p->fontheight * bytes + xx * 32;
    for (rows = p->fontheight ; rows-- ; dest += bytes) {
	((u32 *)dest)[0] ^= 0xffffffff;
	((u32 *)dest)[1] ^= 0xffffffff;
	((u32 *)dest)[2] ^= 0xffffffff;
	((u32 *)dest)[3] ^= 0xffffffff;
	((u32 *)dest)[4] ^= 0xffffffff;
	((u32 *)dest)[5] ^= 0xffffffff;
	((u32 *)dest)[6] ^= 0xffffffff;
	((u32 *)dest)[7] ^= 0xffffffff;
    }
}


#ifdef MODULE
int init_module(void)
#else
int fbcon_init_cfb32(void)
#endif
{
    return(fbcon_register_driver(&dispsw_cfb32, 0));
}

#ifdef MODULE
void cleanup_module(void)
{
    fbcon_unregister_driver(&dispsw_cfb32);
}
#endif /* MODULE */


    /*
     *  Visible symbols for modules
     */

EXPORT_SYMBOL(cfb32_cmap);
