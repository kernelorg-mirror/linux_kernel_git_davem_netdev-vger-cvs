/*
 *  linux/drivers/video/cfb2.c -- Low level frame buffer operations for 2 bpp
 *				  packed pixels
 *
 *	Created 26 Dec 1997 by Michael Schmitz
 *	Based on 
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

static int open_cfb2(struct display *p);
static void release_cfb2(void);
static void bmove_cfb2(struct display *p, int sy, int sx, int dy, int dx,
		       int height, int width);
static void clear_cfb2(struct vc_data *conp, struct display *p, int sy,
		       int sx, int height, int width);
static void putc_cfb2(struct vc_data *conp, struct display *p, int c, int yy,
		      int xx);
static void putcs_cfb2(struct vc_data *conp, struct display *p,
		       const char *s, int count, int yy, int xx);
static void rev_char_cfb2(struct display *p, int xx, int yy);


    /*
     *  `switch' for the low level operations
     */

static struct display_switch dispsw_cfb2 = {
    open_cfb2, release_cfb2, bmove_cfb2, clear_cfb2, putc_cfb2, putcs_cfb2,
    rev_char_cfb2
};


    /*
     *  4 bpp packed pixels
     */

   /*
    *		IFF the font is even pixel aligned (that is to say each
    *		character start is a byte start in the pixel pairs). That
    *		avoids us having to mask bytes and means we won't be here
    *		all week. On a MacII that matters _lots_
    */

static u_short nibbletab_cfb2[]={
0x0000,0x0003,0x000c,0x000f,
0x0030,0x0033,0x003c,0x003f,
0x00c0,0x00c3,0x00cc,0x00cf,
0x00f0,0x00f3,0x00fc,0x00ff,

0x0300,0x0303,0x030c,0x030f,
0x0330,0x0333,0x033c,0x033f,
0x03c0,0x03c3,0x03cc,0x03cf,
0x03f0,0x03f3,0x03fc,0x03ff,

0x0c00,0x0c03,0x0c0c,0x0c0f,
0x0c30,0x0c33,0x0c3c,0x0c3f,
0x0cc0,0x0cc3,0x0ccc,0x0ccf,
0x0cf0,0x0cf3,0x0cfc,0x0cff,

0x0f00,0x0f03,0x0f0c,0x000f,
0x0f30,0x0f33,0x0f3c,0x003f,
0x0fc0,0x0fc3,0x0fcc,0x00cf,
0x0ff0,0x0ff3,0x0ffc,0x0fff,

/* */
0x3000,0x3003,0x300c,0x300f,
0x3030,0x3033,0x303c,0x303f,
0x30c0,0x30c3,0x30cc,0x30cf,
0x30f0,0x30f3,0x30fc,0x30ff,

0x3300,0x3303,0x330c,0x330f,
0x3330,0x3333,0x333c,0x333f,
0x33c0,0x33c3,0x33cc,0x33cf,
0x33f0,0x33f3,0x33fc,0x33ff,

0x3c00,0x3c03,0x3c0c,0x3c0f,
0x3c30,0x3c33,0x3c3c,0x3c3f,
0x3cc0,0x3cc3,0x3ccc,0x3ccf,
0x3cf0,0x3cf3,0x3cfc,0x3cff,

0x3f00,0x3f03,0x3f0c,0x3f0f,
0x3f30,0x3f33,0x3f3c,0x3f3f,
0x3fc0,0x3fc3,0x3fcc,0x3fcf,
0x3ff0,0x3ff3,0x3ffc,0x3fff,

/* */
0xc000,0xc003,0xc00c,0xc00f,
0xc030,0xc033,0xc03c,0xc03f,
0xc0c0,0xc0c3,0xc0cc,0xc0cf,
0xc0f0,0xc0f3,0xc0fc,0xc0ff,

0xc300,0xc303,0xc30c,0xc30f,
0xc330,0xc333,0xc33c,0xc33f,
0xc3c0,0xc3c3,0xc3cc,0xc3cf,
0xc3f0,0xc3f3,0xc3fc,0xc3ff,

0xcc00,0xcc03,0xcc0c,0xcc0f,
0xcc30,0xcc33,0xcc3c,0xcc3f,
0xccc0,0xccc3,0xcccc,0xcccf,
0xccf0,0xccf3,0xccfc,0xccff,

0xcf00,0xcf03,0xcf0c,0xcf0f,
0xcf30,0xcf33,0xcf3c,0xcf3f,
0xcfc0,0xcfc3,0xcfcc,0xcfcf,
0xcff0,0xcff3,0xcffc,0xcfff,

/* */
0xf000,0xf003,0xf00c,0xf00f,
0xf030,0xf033,0xf03c,0xf03f,
0xf0c0,0xf0c3,0xf0cc,0xf0cf,
0xf0f0,0xf0f3,0xf0fc,0xf0ff,

0xf300,0xf303,0xf30c,0xf30f,
0xf330,0xf333,0xf33c,0xf33f,
0xf3c0,0xf3c3,0xf3cc,0xf3cf,
0xf3f0,0xf3f3,0xf3fc,0xf3ff,

0xfc00,0xfc03,0xfc0c,0xfc0f,
0xfc30,0xfc33,0xfc3c,0xfc3f,
0xfcc0,0xfcc3,0xfccc,0xfccf,
0xfcf0,0xfcf3,0xfcfc,0xfcff,

0xff00,0xff03,0xff0c,0xff0f,
0xff30,0xff33,0xff3c,0xff3f,
0xffc0,0xffc3,0xffcc,0xffcf,
0xfff0,0xfff3,0xfffc,0xffff};

static int open_cfb2(struct display *p)
{
    if (p->type != FB_TYPE_PACKED_PIXELS || p->var.bits_per_pixel != 2)
	return -EINVAL;

    p->next_line = p->var.xres_virtual>>2;
    p->next_plane = 0;
    MOD_INC_USE_COUNT;
    return 0;
}

static void release_cfb2(void)
{
    MOD_DEC_USE_COUNT;
}

static void bmove_cfb2(struct display *p, int sy, int sx, int dy, int dx,
                       int height, int width)
{
	int bytes = p->next_line, linesize = bytes * p->fontheight, rows;
	u_char *src,*dst;

	if (sx == 0 && dx == 0 && width * 2 == bytes) {
		mymemmove(p->screen_base + dy * linesize,
			  p->screen_base + sy * linesize,
			  height * linesize);
	}
	else {
		if (dy < sy || (dy == sy && dx < sx)) {
			src = p->screen_base + sy * linesize + sx * 2;
			dst = p->screen_base + dy * linesize + dx * 2;
			for (rows = height * p->fontheight ; rows-- ;) {
				mymemmove(dst, src, width * 2);
				src += bytes;
				dst += bytes;
			}
		}
		else {
			src = p->screen_base + (sy+height) * linesize + sx * 2
				- bytes;
			dst = p->screen_base + (dy+height) * linesize + dx * 2
				- bytes;
			for (rows = height * p->fontheight ; rows-- ;) {
				mymemmove(dst, src, width * 2);
				src -= bytes;
				dst -= bytes;
			}
		}
	}
}

static void clear_cfb2(struct vc_data *conp, struct display *p, int sy,
                       int sx, int height, int width)
{
	u_char *dest0,*dest;
	int bytes=p->next_line,lines=height * p->fontheight, rows, i;
	u_long bgx;

/*	if(p->screen_base!=0xFDD00020)
		mac_boom(1);*/
	dest = p->screen_base + sy * p->fontheight * bytes + sx * 2;

	bgx=attr_bgcol_ec(p,conp);
	bgx |= (bgx << 2);	/* expand the colour to 32bits */
	bgx |= (bgx << 4);
	bgx |= (bgx << 8);
	bgx |= (bgx << 16);

	if (sx == 0 && width * 2 == bytes) {
		for (i = 0 ; i < lines * width ; i++) {
			((u_long *)dest)[0]=bgx;
			dest+=2;
		}
	} else {
		dest0=dest;
		for (rows = lines; rows-- ; dest0 += bytes) {
			dest=dest0;
			for (i = 0 ; i < width ; i++) {
				/* memset ?? */
				((u_long *)dest)[0]=bgx;
				dest+=2;
			}
		}
	}
}

static void putc_cfb2(struct vc_data *conp, struct display *p, int c, int yy,
                      int xx)
{
	u_char *dest,*cdat;
	int bytes=p->next_line,rows;
	ulong eorx,fgx,bgx;

	c &= 0xff;

	dest = p->screen_base + yy * p->fontheight * bytes + xx * 4;
	cdat = p->fontdata + c * p->fontheight;

	fgx=3;/*attr_fgcol(p,conp)&0x0F;*/
	bgx=attr_bgcol(p,conp)&0x0F;
	fgx |= (fgx << 2);
	fgx |= (fgx << 4);
	fgx |= (fgx << 8);
	bgx |= (bgx << 2);
	bgx |= (bgx << 4);
	bgx |= (bgx << 8);
	eorx = fgx ^ bgx;

	for (rows = p->fontheight ; rows-- ; dest += bytes) {
		((u_short *)dest)[0]=
			(nibbletab_cfb2[*cdat >> 6] & eorx) ^ bgx;
		((u_short *)dest)[1]=
			(nibbletab_cfb2[(*cdat >> 4) & 0x3] & eorx) ^ bgx;
		((u_short *)dest)[2]=
			(nibbletab_cfb2[(*cdat >> 2) & 0x3] & eorx) ^ bgx;
		((u_short *)dest)[4]=
			(nibbletab_cfb2[*cdat++ & 0x3] & eorx) ^ bgx;
	}
}

static void putcs_cfb2(struct vc_data *conp, struct display *p,
                       const char *s, int count, int yy, int xx)
{
	u_char *cdat, c, *dest, *dest0;
	int rows,bytes=p->next_line;
	u_long eorx, fgx, bgx;

	dest0 = p->screen_base + yy * p->fontheight * bytes + xx * 2;
	fgx=3/*attr_fgcol(p,conp)*/;
	bgx=attr_bgcol(p,conp);
	fgx |= (fgx << 2);
	fgx |= (fgx << 4);
	fgx |= (fgx << 8);
	fgx |= (fgx << 16);
	bgx |= (bgx << 2);
	bgx |= (bgx << 4);
	bgx |= (bgx << 8);
	bgx |= (bgx << 16);
	eorx = fgx ^ bgx;
	while (count--) {
		c = *s++;
		cdat = p->fontdata + c * p->fontheight;

		for (rows = p->fontheight, dest = dest0; rows-- ; dest += bytes) {
			((u_short *)dest)[0]=
			(nibbletab_cfb2[*cdat >> 6] & eorx) ^ bgx;
			((u_short *)dest)[1]=
				(nibbletab_cfb2[(*cdat >> 4) & 0x3] & eorx) ^ bgx;
			((u_short *)dest)[2]=
				(nibbletab_cfb2[(*cdat >> 2) & 0x3] & eorx) ^ bgx;
			((u_short *)dest)[1]=
			(nibbletab_cfb2[*cdat++ & 0x3] & eorx) ^ bgx;
		}
		dest0+=2;
	}
}

static void rev_char_cfb2(struct display *p, int xx, int yy)
{
	u_char *dest;
	int bytes=p->next_line, rows;

	dest = p->screen_base + yy * p->fontheight * bytes + xx * 2;
	for (rows = p->fontheight ; rows-- ; dest += bytes) {
		((u_long *)dest)[0] ^= 0x33333333;
	}
}

#ifdef MODULE
int init_module(void)
#else
int fbcon_init_cfb2(void)
#endif
{
    return(fbcon_register_driver(&dispsw_cfb2, 0));
}

#ifdef MODULE
void cleanup_module(void)
{
    fbcon_unregister_driver(&dispsw_cfb2);
}
#endif /* MODULE */

