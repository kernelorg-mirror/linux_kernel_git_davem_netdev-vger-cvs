/*
 *  linux/drivers/video/afb.c -- Low level frame buffer operations for
 *				 bitplanes à la Amiga
 *
 *	Created 5 Apr 1997 by Geert Uytterhoeven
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

static int open_afb(struct display *p);
static void release_afb(void);
static void bmove_afb(struct display *p, int sy, int sx, int dy, int dx,
	              int height, int width);
static void clear_afb(struct vc_data *conp, struct display *p, int sy, int sx,
	              int height, int width);
static void putc_afb(struct vc_data *conp, struct display *p, int c, int yy,
	             int xx);
static void putcs_afb(struct vc_data *conp, struct display *p, const char *s,
	              int count, int yy, int xx);
static void rev_char_afb(struct display *p, int xx, int yy);


    /*
     *  `switch' for the low level operations
     */

static struct display_switch dispsw_afb = {
    open_afb, release_afb, bmove_afb, clear_afb, putc_afb, putcs_afb,
    rev_char_afb
};

    /*
     *  Bitplanes à la Amiga
     */

static u_char expand_table[1024];

static int open_afb(struct display *p)
{
    if (p->type != FB_TYPE_PLANES)
	return -EINVAL;

    if (p->line_length)
	p->next_line = p->line_length;
    else
	p->next_line = p->var.xres_virtual>>3;
    p->next_plane = p->var.yres_virtual*p->next_line;
    MOD_INC_USE_COUNT;
    if (!expand_table[1023]) {
	/* initialise the table */
	u_short i;
	for (i = 0; i < 256; i++) {
	    expand_table[i] = 0;	/* bg = fg = 0 */
	    expand_table[i+256] = i;	/* bg = 0, fg = 1 */
	    expand_table[i+512] = ~i;	/* bg = 1, fg = 0 */
	    expand_table[i+768] = 0xff;	/* bg = fg = 1 */
	}
    }
    return 0;
}

static void release_afb(void)
{
    MOD_DEC_USE_COUNT;
}

static void bmove_afb(struct display *p, int sy, int sx, int dy, int dx,
	              int height, int width)
{
    u_char *src, *dest, *src0, *dest0;
    u_short i, j;

    if (sx == 0 && dx == 0 && width == p->next_line) {
	src = p->screen_base+sy*p->fontheight*width;
	dest = p->screen_base+dy*p->fontheight*width;
	i = p->var.bits_per_pixel;
	do {
	    mymemmove(dest, src, height*p->fontheight*width);
	    src += p->next_plane;
	    dest += p->next_plane;
	} while (--i);
    } else if (dy <= sy) {
	src0 = p->screen_base+sy*p->fontheight*p->next_line+sx;
	dest0 = p->screen_base+dy*p->fontheight*p->next_line+dx;
	i = p->var.bits_per_pixel;
	do {
	    src = src0;
	    dest = dest0;
	    j = height*p->fontheight;
	    do {
	        mymemmove(dest, src, width);
	        src += p->next_line;
	        dest += p->next_line;
	    } while (--j);
	    src0 += p->next_plane;
	    dest0 += p->next_plane;
	} while (--i);
    } else {
	src0 = p->screen_base+(sy+height)*p->fontheight*p->next_line+sx;
	dest0 = p->screen_base+(dy+height)*p->fontheight*p->next_line+dx;
	i = p->var.bits_per_pixel;
	do {
	    src = src0;
	    dest = dest0;
	    j = height*p->fontheight;
	    do {
	        src -= p->next_line;
	        dest -= p->next_line;
	        mymemmove(dest, src, width);
	    } while (--j);
	    src0 += p->next_plane;
	    dest0 += p->next_plane;
	} while (--i);
    }
}

static void clear_afb(struct vc_data *conp, struct display *p, int sy, int sx,
	              int height, int width)
{
    u_char *dest, *dest0;
    u_short i, j;
    int bg;

    dest0 = p->screen_base+sy*p->fontheight*p->next_line+sx;

    bg = attr_bgcol_ec(p,conp);
    i = p->var.bits_per_pixel;
    do {
	dest = dest0;
	j = height*p->fontheight;
	do {
	    if (bg & 1)
	        mymemset(dest, width);
	    else
	        mymemclear(dest, width);
	    dest += p->next_line;
	} while (--j);
	bg >>= 1;
	dest0 += p->next_plane;
    } while (--i);
}

static void putc_afb(struct vc_data *conp, struct display *p, int c, int yy,
	             int xx)
{
    u_char *dest, *dest0, *cdat, *cdat0, *expand;
    u_short i, j;
    int fg, bg;

    c &= 0xff;

    dest0 = p->screen_base+yy*p->fontheight*p->next_line+xx;
    cdat0 = p->fontdata+c*p->fontheight;
    fg = attr_fgcol(p,conp);
    bg = attr_bgcol(p,conp);

    i = p->var.bits_per_pixel;
    do {
	dest = dest0;
	cdat = cdat0;
	expand = expand_table;
	if (bg & 1)
	    expand += 512;
	if (fg & 1)
	    expand += 256;
	j = p->fontheight;
	do {
	    *dest = expand[*cdat++];
	    dest += p->next_line;
	} while (--j);
	bg >>= 1;
	fg >>= 1;
	dest0 += p->next_plane;
    } while (--i);
}

    /*
     *  I've split the console character loop in two parts
     *  (cfr. fbcon_putcs_ilbm())
     */

static void putcs_afb(struct vc_data *conp, struct display *p, const char *s,
	              int count, int yy, int xx)
{
    u_char *dest, *dest0, *dest1, *expand;
    u_char *cdat1, *cdat2, *cdat3, *cdat4, *cdat10, *cdat20, *cdat30, *cdat40;
    u_short i, j;
    u_char c1, c2, c3, c4;
    int fg0, bg0, fg, bg;

    dest0 = p->screen_base+yy*p->fontheight*p->next_line+xx;
    fg0 = attr_fgcol(p,conp);
    bg0 = attr_bgcol(p,conp);

    while (count--)
	if (xx&3 || count < 3) {	/* Slow version */
	    c1 = *s++;
	    dest1 = dest0++;
	    xx++;

	    cdat10 = p->fontdata+c1*p->fontheight;
	    fg = fg0;
	    bg = bg0;

	    i = p->var.bits_per_pixel;
	    do {
	        dest = dest1;
	        cdat1 = cdat10;
		expand = expand_table;
		if (bg & 1)
		    expand += 512;
		if (fg & 1)
		    expand += 256;
		j = p->fontheight;
		do {
		    *dest = expand[*cdat1++];
		    dest += p->next_line;
	        } while (--j);
	        bg >>= 1;
	        fg >>= 1;
		dest1 += p->next_plane;
	    } while (--i);
	} else {			/* Fast version */
	    c1 = s[0];
	    c2 = s[1];
	    c3 = s[2];
	    c4 = s[3];

	    dest1 = dest0;
	    cdat10 = p->fontdata+c1*p->fontheight;
	    cdat20 = p->fontdata+c2*p->fontheight;
	    cdat30 = p->fontdata+c3*p->fontheight;
	    cdat40 = p->fontdata+c4*p->fontheight;
	    fg = fg0;
	    bg = bg0;

	    i = p->var.bits_per_pixel;
	    do {
	        dest = dest1;
	        cdat1 = cdat10;
	        cdat2 = cdat20;
	        cdat3 = cdat30;
	        cdat4 = cdat40;
		expand = expand_table;
		if (bg & 1)
		    expand += 512;
		if (fg & 1)
		    expand += 256;
		j = p->fontheight;
	        do {
		    *(u_long *)dest = expand[*cdat1++]<<24 |
				      expand[*cdat2++]<<16 |
				      expand[*cdat3++]<<8 |
				      expand[*cdat4++];
		    dest += p->next_line;
	        } while (--j);
	        bg >>= 1;
	        fg >>= 1;
		dest1 += p->next_plane;
	    } while (--i);
	    s += 4;
	    dest0 += 4;
	    xx += 4;
	    count -= 3;
	}
}

static void rev_char_afb(struct display *p, int xx, int yy)
{
    u_char *dest, *dest0;
    u_short i, j;
    int mask;

    dest0 = p->screen_base+yy*p->fontheight*p->next_line+xx;
    mask = p->fgcol ^ p->bgcol;

    /*
     *  This should really obey the individual character's
     *  background and foreground colors instead of simply
     *  inverting.
     */

    i = p->var.bits_per_pixel;
    do {
	if (mask & 1) {
	    dest = dest0;
	    j = p->fontheight;
	    do {
	        *dest = ~*dest;
		dest += p->next_line;
	    } while (--j);
	}
	mask >>= 1;
	dest0 += p->next_plane;
    } while (--i);
}


#ifdef MODULE
int init_module(void)
#else
int fbcon_init_afb(void)
#endif
{
    return(fbcon_register_driver(&dispsw_afb, 0));
}

#ifdef MODULE
void cleanup_module(void)
{
    fbcon_unregister_driver(&dispsw_afb);
}
#endif /* MODULE */
