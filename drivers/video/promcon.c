/* $Id: promcon.c,v 1.2 1998/07/05 23:42:48 ecd Exp $
 * Console driver utilizing PROM sun terminal emulation
 *
 * Copyright (C) 1998  Eddie C. Dost  (ecd@skynet.be)
 * Copyright (C) 1998  Jakub Jelinek  (jj@ultra.linux.cz)
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/tty.h>
#include <linux/malloc.h>
#include <linux/delay.h>
#include <linux/console.h>
#include <linux/console_struct.h>
#include <linux/fb.h>

#include <asm/oplib.h>

static short pw = 80 - 1, ph = 34 - 1;
static short px, py;

#ifdef __sparc_v9__
extern void prom_puts(char *, int);
#else
extern inline void prom_puts(char *str, int cnt)
{
	while (cnt--) prom_putchar(*str++);
}
#endif

__initfunc(const char *promcon_startup(void))
{
	const char *display_desc = "PROM";
	int node;
	char buf[40];
	
	node = prom_getchild(prom_root_node);
	node = prom_searchsiblings(node, "options");
	if (prom_getproperty(node,  "screen-#columns", buf, 40) != -1) {
		pw = simple_strtoul(buf, NULL, 0);
		if (pw < 10 || pw > 256)
			pw = 80;
		pw--;
	}
	if (prom_getproperty(node,  "screen-#rows", buf, 40) != -1) {
		ph = simple_strtoul(buf, NULL, 0);
		if (ph < 10 || ph > 256)
			ph = 34;
		ph--;
	}
	prom_puts("\033[H\033[J", 6);
	return display_desc;
}

static void promcon_init(struct vc_data *conp, int init)
{
	conp->vc_can_do_color = 0;
	conp->vc_cols = pw + 1;
	conp->vc_rows = ph + 1;
}

static int promcon_switch(struct vc_data *conp)
{
	return 1;
}

static unsigned short *promcon_repaint_line(unsigned short *s, unsigned char *b, unsigned char **bp)
{
	int cnt = pw + 1;
	unsigned short attr = 0;
	unsigned char *buf = *bp;
	
	while (cnt--) {
		if (attr != (*s & 0x0800)) {
			attr = (*s & 0x0800);
			if (attr) {
				strcpy (buf, "\033[7m");
				buf += 4;
			} else {
				strcpy (buf, "\033[m");
				buf += 3;
			}
		}
		*buf++ = *s++;
		if (buf - b >= 240) {
			prom_puts(b, buf - b);
			buf = b;
		}
	}
	*bp = buf;
	return s;
}

static void promcon_putcs(struct vc_data *conp, const unsigned short *s, int count, int y, int x)
{
	unsigned char b[256], *buf = b;
	unsigned short attr = *s;
	int i, last = 0;

	if (attr & 0x0800) {
		strcpy(buf, "\033[7m");
		buf += 4;
	}
	
	if (px != x || py != y) {
		buf += sprintf(buf, "\033[%d;%dH", y + 1, x + 1);
		px = x;
		py = y;
	}
	
	if (x + count == pw + 1) {
		if ((s[count - 1] & 0x8ff) == ' ') {
			unsigned short *t = s + count - 2;
			last = 2;
			while (--count > 0)
				if ((*t-- & 0x8ff) != ' ')
					break;
		} else if (y == ph) {
			count--;
//			last = 1;
		}
	}

	for (i = 0; i < count; i++) {
		if (buf - b >= 240) {
			prom_puts(b, buf - b);
			buf = b;
		}
		*buf++ = *s++;
	}

	px += count;
	if (px == pw + 1) {
		px = 0;
		py++;
	}
	
#if 0	
	if (last == 1) {
		strcpy(buf, "\033[r");
		buf += 3;
		*buf++ = *s++;
	}
#endif
	
	if (attr & 0x0800) {
		strcpy(buf, "\033[m");
		buf += 3;
	}

#if 0	
	if (last == 1) {
		strcpy(buf, "\033[1r");
		buf += 4;
		promcon_repaint_line((unsigned short *)conp->vc_origin, b, &buf);
		buf += sprintf(buf, "\033[%d;%dH", ph + 1, pw + 1);
	}
#endif
	if (last == 2) {
		strcpy(buf, "\033[K");
		buf += 3;
	}
	
	prom_puts(b, buf - b);
}

static void promcon_putc(struct vc_data *conp, int c, int y, int x)
{
	unsigned short s = c;
	promcon_putcs(conp, &s, 1, y, x);
}

static void promcon_clear(struct vc_data *conp, int sy, int sx, int height, int width)
{
	int i, j;
	unsigned char b[256], *buf = b;
	
	if (!sx && width == pw + 1) {
		if (!sy && height == ph + 1)
			return prom_puts("\033[2J", 4);
#if 0
/* Seems like I have found a bug in PROM... and I don't want to die in the depths of PROM -jj */
		else if (!sy)
			return prom_printf("\033[%d;%dH\033[1J\033[%d;%dH", height, pw + 1, py + 1, px + 1);
#endif			
		else if (sy + height == ph + 1)
			return prom_printf("\033[%dH\033[J\033[%d;%dH", sy + 1, py + 1, px + 1);
		buf += sprintf(buf, "\033[%dH", sy + 1);
		for (i = 1; i < height; i++) {
			strcpy(buf, "\033[2K\n");
			buf += 5;
		}
		buf += sprintf(buf, "\033[2K\033[%d;%dH", py + 1, px + 1);
		return prom_puts(b, buf - b);
	} else if (!sx) {
		buf += sprintf(buf, "\033[%d;%dH", sy + 1, width + 1);
		for (i = 1; i < height; i++) {
			strcpy(buf, "\033[1K\n");
			buf += 5;
		}
		buf += sprintf(buf, "\033[1K\033[%d;%dH", py + 1, px + 1);
		return prom_puts(b, buf - b);
	} else if (sx + width == pw + 1) {
		buf += sprintf(buf, "\033[%d;%dH", sy + 1, sx + 1);
		for (i = 1; i < height; i++) {
			strcpy(buf, "\033[K\n");
			buf += 4;
		}
		buf += sprintf(buf, "\033[K\033[%d;%dH", py + 1, px + 1);
		return prom_puts(b, buf - b);
	}
	for (i = sy + 1; i <= sy + height; i++) {
		buf += sprintf(buf, "\033[%d;%dH", i, sx + 1);
		for (j = 0; j < width; j++)
			*buf++ = ' ';
		if (buf - b + width >= 240) {
			prom_puts(b, buf - b);
			buf = b;
		}
	}
	buf += sprintf(buf, "\033[%d;%dH", py + 1, px + 1);
	prom_puts(b, buf - b);
}
                        
static void promcon_bmove(struct vc_data *conp, int sy, int sx, int dy, int dx, int h, int w)
{
	if (sy == dy && h == 1) {
		if (dx > sx && dx + w == conp->vc_cols)
			return prom_printf("\033[%d;%dH\033[%d@\033[%d;%dH", sy + 1, sx + 1, dx - sx, py + 1, px + 1);
		else if (dx < sx && sx + w == conp->vc_cols)
			return prom_printf("\033[%d;%dH\033[%dP\033[%d;%dH", dy + 1, dx + 1, sx - dx, py + 1, px + 1);
	}
	/* FIXME: What to do here??? Current console.c should not call it like that ever. */
	prom_printf("\033[7mFIXME: bmove not handled\033[m\n");
}

static void promcon_cursor(struct vc_data *conp, int mode)
{
	switch (mode) {
	case CM_ERASE:
		break;

	case CM_MOVE:
	case CM_DRAW:
		if (px != conp->vc_x || py != conp->vc_y) {
			px = conp->vc_x; py = conp->vc_y;
			prom_printf("\033[%d;%dH", py + 1, px + 1);
		}
		break;
	}
}

static int promcon_get_font(struct vc_data *conp, int *w, int *h, char *data)
{
	return -ENOSYS;
}
        
static int promcon_set_font(struct vc_data *conp, int w, int h, char *data)
{
	return -ENOSYS;
}

static int promcon_blank(int blank)
{
	if (blank) {
		prom_printf("\033[2J");
		return 0;
	} else
		/* Let console.c redraw */
		return 1;
}

static int promcon_scroll(struct vc_data *conp, int t, int b, int dir, int count)
{
	int i;
	unsigned short *s;
	unsigned char buff[256], *buf;
	
	switch (dir) {
	case SM_UP:
		if (b == ph + 1) {
			prom_printf("\033[%dH\033[%dM", t + 1, count);
			px = 0; py = t;
			break;
		}
		s = (unsigned short *)(conp->vc_origin + (t + count)*conp->vc_size_row);
		buf = buff + sprintf(buff, "\033[%dH", t + 1);
		for (i = t; i < b - count; i++)
			s = promcon_repaint_line(s, buff, &buf);
		for (; i < b - 1; i++) {
			strcpy(buf, "\033[2K\n");
			buf += 5;
			if (buf - buff >= 240) {
				prom_puts(buff, buf - buff);
				buf = buff;
			}
		}
		buf += sprintf(buf, "\033[2K\033[%d;%dH", py + 1, px + 1);
		prom_puts(buff, buf - buff);
		break;
	case SM_DOWN:
		if (b == ph + 1) {
			prom_printf("\033[%dH\033[%dL", t + 1, count);
			px = 0; py = t;
			break;
		}
		s = (unsigned short *)(conp->vc_origin + t*conp->vc_size_row);
		buf = buff + sprintf(buff, "\033[%dH", t + 1);
		for (i = t; i < t + count; i++) {
			strcpy(buf, "\033[2K\n");
			buf += 5;
			if (buf - buff >= 240) {
				prom_puts(buff, buf - buff);
				buf = buff;
			}
		}
		for (; i < b; i++)
			s = promcon_repaint_line(s, buff, &buf);
		buf += sprintf(buf, "\033[%d;%dH", py + 1, px + 1);
		prom_puts(buff, buf - buff);
		break;
	}
	return 0;
}
                
/*
 *  The console witch' structure for the VGA based console
 */

static int promcon_dummy(void)
{
        return 0;
}

#define DUMMY (void *) promcon_dummy

struct consw prom_con = {
	con_startup:		promcon_startup,
	con_init:		promcon_init,
	con_deinit:		DUMMY,
	con_clear:		promcon_clear,
	con_putc:		promcon_putc,
	con_putcs:		promcon_putcs,
	con_cursor:		promcon_cursor,
	con_scroll:		promcon_scroll,
	con_bmove:		promcon_bmove,
	con_switch:		promcon_switch,
	con_blank:		promcon_blank,
	con_get_font:		promcon_get_font,
	con_set_font:		promcon_set_font,
	con_set_palette:	DUMMY,
	con_scrolldelta:	DUMMY,
	con_set_origin:		NULL,
	con_save_screen:	NULL,
};
