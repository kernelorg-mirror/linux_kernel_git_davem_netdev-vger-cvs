/*
 * CybervisionPPC (TVP4020) low level driver for the frame buffer device
 *                          ^^^^^^^^^
 *                          literally ;)
 *
 * Copyright (c) 1998 Ilario Nardinocchi (nardinoc@CS.UniBO.IT) (v124)
 * --------------------------------------------------------------------------
 * based on linux/drivers/video/skeletonfb.c by Geert Uytterhoeven
 * --------------------------------------------------------------------------
 * TODO h/w parameters detect/modify, 8-bit CLUT, acceleration,
 *      24-bit<->32-bit equivalence.
 * --------------------------------------------------------------------------
 * This file is subject to the terms and conditions of the GNU General Public
 * License.  See the file README.legal in the main directory of this archive
 * for more details.
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/tty.h>
#include <linux/malloc.h>
#include <linux/delay.h>
#include <linux/fb.h>
#include <linux/init.h>
#include <asm/uaccess.h>
#include <asm/system.h>
#include <asm/irq.h>
#include <asm/pgtable.h>
#include <asm/amigahw.h>
#include <video/fbcon.h>
#include <video/fbcon-cfb8.h>
#include <video/fbcon-cfb16.h>
#include <video/fbcon-cfb24.h>
#include <video/fbcon-cfb32.h>

#undef CVPPCFBDEBUG

#ifdef CVPPCFBDEBUG
static int cvppcfb_debug=1;
#define ENTER	if (cvppcfb_debug) \
			printk("cvppcfb: entered " __FUNCTION__ "\n");
#define EXIT	if (cvppcfb_debug) \
			printk("cvppcfb: exited " __FUNCTION__ "\n");
#define DPRINTK(a,b...) if (cvppcfb_debug) \
			printk(KERN_DEBUG "%s: " a, __FUNCTION__ , ## b)
#else
#define ENTER
#define EXIT
#define DPRINTK(a,b...)
#endif

#define CVPPC_FBADDR	0xe0000000	/* CVPPC framebuffer memory */
#define CVPPC_FBSIZE	0x00800000	/* CVPPC framebuffer size */

static unsigned long cvppc_base;	/* Mapped framebuffer memory */
static unsigned long cvppc_size;	/* CVPPC_FBSIZE */

static const char cvppcfb_name[16]="CybervisionPPC";

static struct cvppcfb_par {
	u32 xres;
	u32 yres;
	u32 vxres;
	u32 vyres;
	u32 vxoff;
	u32 vyoff;
	u32 depth;
	u32 pixclock;
	u32 sync;
	u32 left_margin;
	u32 right_margin;
	u32 upper_margin;
	u32 lower_margin;
	u32 hsync;
	u32 vsync;
} current_par;
static int current_par_valid=0;

static struct cvppcfb_info {
	struct fb_info_gen gen;
} fb_info;
static struct display disp;
static struct fb_var_screeninfo initial_var __initdata = {
	1024, 768, 1024, 768, 0, 0, 24, 0,
	{ 16, 8, 0 }, { 8, 8, 0 }, { 0, 8, 0 }, { 0, 0, 0 },
	0, 0, -1, -1, 0, 10000, 48, 120, 10, 4, 400, 39,
	FB_SYNC_HOR_HIGH_ACT, FB_VMODE_NONINTERLACED
};
static struct fb_var_screeninfo default_var;
static struct {
	unsigned char red;
	unsigned char green;
	unsigned char blue;
	unsigned char transp;
} palette[256];
#ifdef FBCON_HAS_CFB8
static unsigned char cmap8[16];
#endif
#ifdef FBCON_HAS_CFB16
static unsigned short cmap16[16];
#endif
#ifdef FBCON_HAS_CFB24
static unsigned long cmap24[16];
#endif
#ifdef FBCON_HAS_CFB32
static unsigned long cmap32[16];
#endif

/* ------------------- chipset specific functions -------------------------- */

/*
 * This function should fill in the 'fix' structure based on the values
 * in the `par' structure.
 */
static int cvppc_encode_fix(struct fb_fix_screeninfo* fix,
		struct cvppcfb_par* par, const struct fb_info* info) {

	ENTER;
	strcpy(fix->id, cvppcfb_name);
	fix->smem_start=(char* )cvppc_base;
	fix->smem_len=cvppc_size;
	fix->type=FB_TYPE_PACKED_PIXELS;
	if (par->depth==8)
		fix->visual=FB_VISUAL_PSEUDOCOLOR;
	else
		fix->visual=FB_VISUAL_TRUECOLOR;
	/* fix->accel=FB_ACCEL_3DLABS_PERMEDIA2; */
	fix->accel=FB_ACCEL_NONE;
	EXIT;
	return 0;
}

/*
 * Get the video params out of 'var'. If a value doesn't fit, round it up,
 * if it's too big, return -EINVAL.
 *
 * Suggestion: Round up in the following order: bits_per_pixel, xres,
 * yres, xres_virtual, yres_virtual, xoffset, yoffset, grayscale,
 * bitfields, horizontal timing, vertical timing.
 */
static int cvppc_decode_var(struct fb_var_screeninfo* var,
		struct cvppcfb_par* par, const struct fb_info* info) {
	struct cvppcfb_par p;

	ENTER;
	if (var->bits_per_pixel<9)
	    p.depth=8;
	else if (var->bits_per_pixel<17)
	    p.depth=16;
	else if (var->bits_per_pixel<25)
	    p.depth=24;
	else if (var->bits_per_pixel<33)
	    p.depth=32;
	else {
		DPRINTK("bad depth=%lu\n", var->bits_per_pixel);
		return -EINVAL;
	}
	p.xres=(var->xres+7) & ~7;
	p.yres=var->yres;
	if (p.xres>2048 || p.yres>2048) {	/* FIXME P2 RAMDAC max? */
		DPRINTK("bad width and/or height: %lux%lu\n", p.xres, p.yres);
		return -EINVAL;
	}
	p.vxres=(var->xres_virtual+7) & ~7;
	p.vxoff=(var->xoffset+7) & ~7;
	if (p.vxres<p.xres+p.vxoff)
		p.vxres=p.xres+p.vxoff;
	p.vyres=var->yres_virtual;
	p.vyoff=var->yoffset;
	if (p.vyres<p.yres+p.vyoff)
		p.vyres=p.yres+p.vyoff;
	if (p.vxres*p.vyres*p.depth/8>cvppc_size) {
		DPRINTK("not enough memory for %lux%lux%lu\n",
					p.vxres, p.vyres, p.depth);
		return -EINVAL;
	}
	p.sync=var->sync & (FB_SYNC_HOR_HIGH_ACT | FB_SYNC_VERT_HIGH_ACT);
	p.pixclock=var->pixclock;
	if (p.pixclock<6666) {			/* FIXME max pixclock ? */
		DPRINTK("pixclock too fast: %lu\n", p.pixclock);
		return -EINVAL;
	}
	/*
	 * [Illo] still don't know how to handle these
	 */
	p.left_margin=var->left_margin;
	p.right_margin=var->right_margin;
	p.upper_margin=var->upper_margin;
	p.lower_margin=var->lower_margin;
	p.hsync=var->hsync_len;
	p.vsync=var->vsync_len;

	*par=p;
	EXIT;
	return 0;
}

/*
 * Fill the 'var' structure based on the values in 'par' and maybe other
 * values read out of the hardware.
 */
static int cvppc_encode_var(struct fb_var_screeninfo* var,
		struct cvppcfb_par* par, const struct fb_info* info) {
	struct fb_var_screeninfo v;

	ENTER;
	memset(&v, 0, sizeof(v));
	v.xres=par->xres;
	v.yres=par->yres;
	v.xres_virtual=par->vxres;
	v.yres_virtual=par->vyres;
	v.xoffset=par->vxoff;
	v.yoffset=par->vyoff;
	v.bits_per_pixel=par->depth;
	switch (v.bits_per_pixel) {
		case 16:
			v.red.offset=11;
			v.red.length=5;
			v.green.offset=5;
			v.green.length=6;
			v.blue.length=5;
			break;
		case 32:
			v.transp.offset=24;
			v.transp.length=8;
			/* fallback */
		case 24:
			v.red.offset=16;
			v.green.offset=8;
			/* fallback */
		case 8:
			v.red.length=v.green.length=v.blue.length=8;
			break;
	}
	v.activate=FB_ACTIVATE_NOW;
	v.height=-1;			/* FIXME does that mean "don't care"? */
	v.width=-1;			/* FIXME does that mean "don't care"? */
	v.pixclock=par->pixclock;
	v.left_margin=par->left_margin;
	v.right_margin=par->right_margin;
	v.upper_margin=par->upper_margin;
	v.lower_margin=par->lower_margin;
	v.hsync_len=par->hsync;
	v.vsync_len=par->vsync;
	v.sync=par->sync;
	v.vmode=FB_VMODE_NONINTERLACED;

	*var=v;
	EXIT;
	return 0;
}

/*
 * Fill the hardware's 'par' structure.
 * [Illo] don't know how to read the hw parameters.
 */
static void cvppc_get_par(struct cvppcfb_par* par, const struct fb_info* info) {

	if (current_par_valid)
		*par=current_par;
	else
		cvppc_decode_var(&default_var, par, info);
}

/*
 * Set the hardware according to 'par'.
 * [Illo] same problem here, I don't know how to set the hw parameters.
 */
static void cvppc_set_par(struct cvppcfb_par* par, const struct fb_info* info) {

	current_par=*par;
	current_par_valid=1;
}

/*
 * Read a single color register and split it into colors/transparent.
 * The return values must have a 16 bit magnitude.
 * Return != 0 for invalid regno.
 */
static int cvppc_getcolreg(unsigned regno,
	unsigned* red, unsigned* green, unsigned* blue, unsigned* transp,
					 const struct fb_info* info) {

	if (regno<256) {
		*red=palette[regno].red << 8 | palette[regno].red;
		*green=palette[regno].green << 8 | palette[regno].green;
		*blue=palette[regno].blue << 8 | palette[regno].blue;
		*transp=palette[regno].transp << 8 | palette[regno].transp;
	}
	return regno>255;
}

/*
 *  Set a single color register. The values supplied have a 16 bit
 *  magnitude.
 *  Return != 0 for invalid regno.
 */
static int cvppc_setcolreg(unsigned regno,
	unsigned red, unsigned green, unsigned blue, unsigned transp,
					const struct fb_info* info) {

	if (regno<16) {
		switch (disp.var.bits_per_pixel) {
#ifdef FBCON_HAS_CFB8
			case 8:
				DPRINTK("8 bit depth not supported yet.");
				return 1;
#endif
#ifdef FBCON_HAS_CFB16
			case 16:
				cmap16[regno]=
					((u32 )red & 0xf800) |
					(((u32 )green & 0xfc00)>>5) |
					(((u32 )blue & 0xf800)>>11);
				break;
#endif
#ifdef FBCON_HAS_CFB24
			case 24:
	   			cmap24[regno]=
		    			(((u32 )red & 0xff00) << 8) |
					(((u32 )green & 0xff00)) |
			 		(((u32 )blue & 0xff00) >> 8);
				break;
#endif
#ifdef FBCON_HAS_CFB32
			case 32:
	   			cmap32[regno]=
					(((u32 )transp & 0xff00) << 16) |
		    			(((u32 )red & 0xff00) << 8) |
					(((u32 )green & 0xff00)) |
			 		(((u32 )blue & 0xff00) >> 8);
				break;
#endif
		}
	}
	if (regno<256) {
		palette[regno].red=red >> 8;
		palette[regno].green=green >> 8;
		palette[regno].blue=blue >> 8;
		palette[regno].transp=transp >> 8;
	}
	return regno>255;
}

/*
 *  This function should detect the current video mode settings and store
 *  it as the default video mode
 */
static void cvppc_detect(void) {

	ENTER;
	EXIT;
}

/*
 *  Fill in a pointer to appropriate low level text console operations (and
 *  optionally a pointer to help data) for the video mode `par' of your
 *  video hardware. These can be generic software routines, or hardware
 *  accelerated routines specifically tailored for your hardware.
 *  If you don't have any appropriate operations, you must fill in a
 *  pointer to dummy operations, and there will be no text output.
 */
static void cvppc_set_dispsw( const void* par, struct display* disp,
						struct fb_info_gen* info) {
	unsigned long flags;

	ENTER;
	save_flags(flags);
	cli();
	switch (((struct cvppcfb_par* )par)->depth) {
#ifdef FBCON_HAS_CFB8
		case 8:
			disp->dispsw=&fbcon_cfb8;
			disp->dispsw_data=cmap8;
			break;
#endif
#ifdef FBCON_HAS_CFB16
		case 16:
			disp->dispsw=&fbcon_cfb16;
			disp->dispsw_data=cmap16;
			break;
#endif
#ifdef FBCON_HAS_CFB24
		case 24:
			disp->dispsw=&fbcon_cfb24;
			disp->dispsw_data=cmap24;
			break;
#endif
#ifdef FBCON_HAS_CFB32
		case 32:
			disp->dispsw=&fbcon_cfb32;
			disp->dispsw_data=cmap32;
			break;
#endif
	}
	restore_flags(flags);
}

/* ------------ Interfaces to hardware functions ------------ */

struct fbgen_hwswitch cvppc_switch={
	cvppc_detect, cvppc_encode_fix, cvppc_decode_var, cvppc_encode_var,
	cvppc_get_par, cvppc_set_par, cvppc_getcolreg, cvppc_setcolreg,
	NULL, NULL, cvppc_set_dispsw
};

static struct fb_ops cvppcfb_ops;

/* ------------ Hardware Independent Functions ------------ */


/*
 *  Initialization
 */
__initfunc(void cvppcfb_init(void)) {

	ENTER;
	cvppc_base=kernel_map(CVPPC_FBADDR, CVPPC_FBSIZE,
					KERNELMAP_NOCACHE_SER, NULL);
	cvppc_size=CVPPC_FBSIZE;
	fb_info.gen.fbhw=&cvppc_switch;
	fb_info.gen.parsize=sizeof(struct cvppcfb_par);
	strcpy(fb_info.gen.info.modename, cvppcfb_name);
	fb_info.gen.info.changevar = NULL;
	fb_info.gen.info.node = -1;
	fb_info.gen.info.fbops = &cvppcfb_ops;
	disp.scrollmode=SCROLL_YREDRAW;
	fb_info.gen.info.disp = &disp;
	fb_info.gen.info.switch_con = &fbgen_switch;
	fb_info.gen.info.updatevar = &fbgen_update_var;
	fb_info.gen.info.blank = &fbgen_blank;
	fb_info.gen.info.flags = FBINFO_FLAG_DEFAULT;
	/* this should give a reasonable default video mode */
	fbgen_get_var(&disp.var, -1, &fb_info.gen.info);
	if (fbgen_do_set_var(&disp.var, 1, &fb_info.gen)<0) {
		printk("cvppcfb: bad var: unable to register\n");
		return;
	}
	fbgen_set_disp(-1, &fb_info.gen);
	fbgen_install_cmap(0, &fb_info.gen);
	if (register_framebuffer(&fb_info.gen.info) < 0) {
		printk("cvppcfb: unable to register.\n");
		return;
	}
	printk("fb%d: %s frame buffer device, using %ldK of video memory\n",
				GET_FB_IDX(fb_info.gen.info.node),
				fb_info.gen.info.modename, cvppc_size>>10);
	EXIT;
	MOD_INC_USE_COUNT;
}

/*
 *  Cleanup
 *
 *  If your driver supports multiple boards, you should unregister and
 *  clean up all instances.
 */
void cvppcfb_cleanup(struct fb_info* info) {

	ENTER;
	unregister_framebuffer(info);
	EXIT;
}

/*
 *  Setup
 */

#ifdef CVPPCFBDEBUG
static void cvppcfb_dumpvar(struct fb_var_screeninfo* v) {

	ENTER;
	printk("%lux%lux%lu\n", v->xres, v->yres, v->bits_per_pixel);
	printk("%lux%lu+%lu+%lu\n", v->xres_virtual, v->yres_virtual,
					v->xoffset, v->yoffset);
	printk("red: (%lu,%lu)\n", v->red.offset, v->red.length);
	printk("green: (%lu,%lu)\n", v->green.offset, v->green.length);
	printk("blue: (%lu,%lu)\n", v->blue.offset, v->blue.length);
	printk("transp: (%lu,%lu)\n", v->transp.offset, v->transp.length);
	printk("pixclock=%lu, syncflags=%lu\n", v->pixclock, v->sync);
	printk("margins: (%lu,%lu)-(%lu,%lu)\n", v->left_margin,
		v->upper_margin, v->right_margin, v->lower_margin);
	printk("hsync=%lu, vsync=%lu\n", v->hsync_len, v->vsync_len);
	EXIT;
}
#endif

/*
 * Read the "mode:...." command line option.
 * mode format: x;y;depth;pixclock(MHz);syncflags([H|h][V|v]);leftmrg;
 *              rightmrg;uppermrg;lowermrg;hsynclen;vsynclen
 */
static void cvppcfb_setoptmode(char* options) {
	struct fb_var_screeninfo v;
	struct cvppcfb_par p;
	char* next;
	char c;
	int i;

	ENTER;
	memset(&v, 0, sizeof(v));
	i=0;
	while (i<11 && options) {
		if ((next=strchr(options, ';')))
			*(next++)='\0';
		switch(i++) {
			case 0:
				v.xres=simple_strtoul(options, NULL, 0);
				break;
			case 1:
				v.yres=simple_strtoul(options, NULL, 0);
				break;
			case 2:
				v.bits_per_pixel=simple_strtoul(options,
								NULL, 0);
				break;
			case 3:
				v.pixclock=simple_strtoul(options, NULL, 0);
				v.pixclock=1000000/v.pixclock;
				break;
			case 4:
				while((c=*(options++))) {
					if (c=='H' || c=='h')
						v.sync|=FB_SYNC_HOR_HIGH_ACT;
					if (c=='V' || c=='v')
					    	v.sync|=FB_SYNC_VERT_HIGH_ACT;
				}
				break;
			case 5:
				v.left_margin=simple_strtoul(options, NULL, 0);
				break;
			case 6:
				v.right_margin=simple_strtoul(options,
								NULL, 0);
				break;
			case 7:
				v.upper_margin=simple_strtoul(options,
								NULL, 0);
				break;
			case 8:
				v.lower_margin=simple_strtoul(options,
								NULL, 0);
				break;
			case 9:
				v.hsync_len=simple_strtoul(options, NULL, 0);
				break;
			case 10:
				v.vsync_len=simple_strtoul(options, NULL, 0);
				break;
		}
		options=next;
	}
	if (i<3)
		v=initial_var;
	if (v.pixclock==0) {
		if (v.bits_per_pixel>16)
			v.pixclock=10000;
		else
			v.pixclock=6666;
	}
	cvppc_size=CVPPC_FBSIZE;		/* little kludge */
	if (cvppc_decode_var(&v, &p, NULL)<0)
		cvppc_decode_var(&initial_var, &p, NULL);
	cvppc_encode_var(&default_var, &p, NULL);
#ifdef CVPPCFBDEBUG
	if (cvppcfb_debug)
	    cvppcfb_dumpvar(&default_var);
#endif
	EXIT;
}

/* Parse user speficied options (`video=cvppcfb:') */
__initfunc(void cvppcfb_setup(char* options, int* ints)) {
	char* next;

	ENTER;
	DPRINTK("command line: '%s'\n", options);
	while (options) {
		if ((next=strchr(options, ',')))
			*(next++)='\0';
		if (!strncmp(options, "mode:", 5))
			cvppcfb_setoptmode(options+5);
#ifdef CVPPCFBDEBUG
		else if (!strcmp(options, "nodebug"))
			cvppcfb_debug=0;
#endif
		else
			DPRINTK("unrecognized option: '%s'\n", options);
		options=next;
	}
	EXIT;
}

/* ------------------------------------------------------------------------- */

/*
 *  Frame buffer operations
 */
static int cvppcfb_open(const struct fb_info* info, int user) {
	/* Nothing, only a usage count for the moment */

	MOD_INC_USE_COUNT;
	return 0;
}

static int cvppcfb_release(const struct fb_info* info, int user) {

	MOD_DEC_USE_COUNT;
	return 0;
}

/*
 *  In most cases the `generic' routines (fbgen_*) should be satisfactory.
 *  However, you're free to fill in your own replacements.
 */
static struct fb_ops cvppcfb_ops = {
	cvppcfb_open, cvppcfb_release, fbgen_get_fix, fbgen_get_var,
	fbgen_set_var, fbgen_get_cmap, fbgen_set_cmap, fbgen_pan_display,
	fbgen_ioctl
};

/* ------------------------------------------------------------------------- */

/*
 *  Modularization
 */

#ifdef MODULE
int init_module(void) {

	cvppcfb_init();
	return 0;
}

void cleanup_module(void) {

	cvppcfb_cleanup();
}
#endif /* MODULE */
