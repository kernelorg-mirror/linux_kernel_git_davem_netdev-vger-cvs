/*
 * linux/drivers/video/fonts.c -- `Soft' font definitions
 *
 *    Created 1995 by Geert Uytterhoeven
 *    Rewritten 1998 by Martin Mares <mj@ucw.cz>
 *
 * This file is subject to the terms and conditions of the GNU General Public
 * License.  See the file COPYING in the main directory of this archive
 * for more details.
 */


#include <linux/config.h>
#include <linux/types.h>
#include <linux/string.h>
#if defined(__mc68000__) || defined(CONFIG_APUS)
#include <asm/setup.h>
#endif
#include "font.h"

static struct fbcon_font_desc *fbcon_fonts[] = {
    &font_vga_8x8,
#ifndef __sparc__
    &font_vga_8x16,
    &font_vga_6x11,
#else
    &font_sun_8x16,
    &font_sun_12x22,
#endif
#ifdef __arm__
    &font_acorn_8x8,
#endif
#ifdef __mc68000__
    &font_pearl_8x8,
#endif
};

#define num_fonts (sizeof(fbcon_fonts)/sizeof(*fbcon_fonts))

   /*
    *    Find a font with a specific name
    */

struct fbcon_font_desc *fbcon_find_font(char *name)
{
   unsigned int i;

   for (i = 0; i < num_fonts; i++)
      if (!strcmp(fbcon_fonts[i]->name, name))
	  return fbcon_fonts[i];
   return NULL;
}


   /*
    *    Get the default font for a specific screen size
    */

struct fbcon_font_desc *fbcon_get_default_font(int xres, int yres)
{
    int i, j;
    
    if (yres < 400) {
	i = VGA8x8_IDX;
#ifdef CONFIG_AMIGA
	if (MACH_IS_AMIGA)
	    i = PEARL8x8_IDX;
#endif
    } else
	i = VGA8x16_IDX;

#if defined(CONFIG_MAC)
    if (MACH_IS_MAC) {
#if 0  /* MSch: removed until 6x11 is debugged */
        i = VGA6x11_IDX;   /* I added this for fun ... I like 6x11 */
#endif
       if (xres < 640)
           i = VGA6x11_IDX;
    }
#endif

#ifdef __sparc__
    i = SUN8x16_IDX;
#endif

    for (j = 0; j < num_fonts; j++)
        if (fbcon_fonts[j]->idx == i)
            break;
    return fbcon_fonts[j];
}
