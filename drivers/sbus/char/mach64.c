/* $Id: mach64.c,v 1.1 1997-08-19 06:19:14 davem Exp $
 * mach64.c: Ultra/PCI Mach64 console driver.
 *
 * Just about all of this is from the PPC/mac driver, see that for
 * author info.  I'm only responsible for grafting it into working
 * on PCI Ultra's.  The two drivers should be merged.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

static inline mach64_waitq(struct mach64_info *mp, int entries)
{
	unsigned short base = (0x8000 >> entries);

	while((readl(mp->regbase + FIFO_STAT) & 0xffff) > base)
		barrier();
}

static inline mach64_idle(struct mach64_info *mp)
{
	mach64_waitq(mp, 16);
	while(readl(mp->regbase + GUI_STAT) & 1)
		barrier();
}

void mach64_st_514(struct mach64_info *mp, int offset, char val)
{
	mach64_waitq(mp, 5);
	writeb(1,			(mp->regbase + DAC_CNTL));
	writeb((offset & 0xff),		(mp->regbase + DAC_W_INDEX));
	writeb(((offset>>8)&0xff),	(mp->regbase + DAC_DATA));
	writeb(val,			(mp->regbase + DAC_MASK));
	writeb(0,			(mp->regbase + DAC_CNTL));
}

void mach64_st_pll(struct mach64_info *mp, int offset, char val)
{
	mach64_waitq(mp, 3);
	writeb(((offset<<2)|PLL_WR_EN),	(mp->regbase + CLOCK_CNTL + 1));
	writeb(val,			(mp->regbase + CLOCK_CNTL + 2));
	writeb(((offset<<2)&~PLL_WR_EN),(mp->regbase + CLOCK_CNTL + 1));
}

void mach64_set_palette(struct mach64_info *mp,
			unsigned char *reg, unsigned char *green,
			unsigned char *blue, int index, int ncolors)
{
	int i, scale;
	unsigned char tmp;

	mach64_waitq(mp, 2);
	tmp = readb(mp->regbase + DAC_CNTL);
	writeb(tmp & 0xfc,		(mp->regbase + DAC_CNTL));
	writeb(0xff,			(mp->regbase + DAC_MASK));
	scale = (mp->flags & MACH64_VT) ? ((mp->color_mode == CMODE_16) ? 3 : 0) : 0;
	for(i = 0; i < ncolors; i++) {
		mach64_waitq(mp, 4);
		writeb((index+i)<<scale,	(mp->regbase + CMAP_WINDEX));
		writeb(reg[i],			(mp->regbase + CMAP_LUT));
		writeb(green[i],		(mp->regbase + CMAP_LUT));
		writeb(blue[i],			(mp->regbase + CMAP_LUT));
	}
}
