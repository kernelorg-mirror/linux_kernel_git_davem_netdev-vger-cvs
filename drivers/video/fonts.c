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
#ifdef CONFIG_FONT_8x8
    &font_vga_8x8,
#endif
#ifdef CONFIG_FONT_8x16
    &font_vga_8x16,
#endif
#ifdef CONFIG_FONT_6x11
    &font_vga_6x11,
#endif
#ifdef CONFIG_FONT_SUN8x16
    &font_sun_8x16,
#endif
#ifdef CONFIG_FONT_SUN12x22    
    &font_sun_12x22,
#endif
#ifdef CONFIG_FONT_ACORN_8x8
    &font_acorn_8x8,
#endif
#ifdef CONFIG_FONT_PEARL_8x8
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

/* Try to catch misconfigured fonts at link time */
#if defined(__sparc__) && defined(CONFIG_FONT_SUN12x22) && !defined(CONFIG_FONT_SUN8x16)
    i = SUN12x22_IDX;
#else
#if defined(CONFIG_FONT_8x8) || defined(CONFIG_FONT_PEARL_8x8) || defined(CONFIG_FONT_ACORN_8x8)
#if defined(CONFIG_FONT_8x16) || defined(CONFIG_FONT_SUN8x16)
    if (yres < 400)
#if defined(CONFIG_FONT_PEARL_8x8)
#if defined(CONFIG_FONT_8x8)
	if (MACH_IS_AMIGA)
		i = PEARL8x8_IDX;
	else
		i = VGA8x8_IDX;
#else
	i = PEARL8x8_IDX;
#endif
#elif defined(CONFIG_FONT_ACORN_8x8)
        i = ACORN8x8_IDX;
#else
	i = VGA8x8_IDX;
#endif
    else
#if defined(CONFIG_SUN8x16)
	i = SUN8x16_IDX;
#else
        i = VGA8x16_IDX;
#endif
#endif
#if defined(CONFIG_FONT_PEARL_8x8)
    i = PEARL8x8_IDX;
#elif defined(CONFIG_FONT_ACORN_8x8)
    i = ACORN8x8_IDX;
#else
    i = VGA8x8_IDX;
#endif
#elif defined(CONFIG_FONT_SUN8x16)
    i = SUN8x16_IDX;
#elif defined(CONFIG_FONT_8x16)
    i = VGA8x16_IDX;
#elif defined(CONFIG_MAC) && defined(CONFIG_FONT_6x11)
    i = VGA6x11_IDX;
#else
#error Default font not configured in
#endif
#endif
#if defined(CONFIG_MAC) && defined(CONFIG_FONT_6x11)
    if (MACH_IS_MAC) {
       if (xres < 640)
           i = VGA6x11_IDX;
    }
#endif

    for (j = 0; j < num_fonts; j++)
        if (fbcon_fonts[j]->idx == i)
            break;
    return fbcon_fonts[j];
}
