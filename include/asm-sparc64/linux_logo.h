/* $Id: linux_logo.h,v 1.2 1997-08-24 12:13:17 ecd Exp $
 * include/asm-sparc64/linux_logo.h: This is a linux logo
 *                                   to be displayed on boot.
 *
 * Copyright (C) 1996 Larry Ewing (lewing@isc.tamu.edu)
 * Copyright (C) 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 *
 * You can put anything here, but:
 * LINUX_LOGO_COLORS has to be less than 224
 * image size has to be 80x80
 * values have to start from 0x20
 * (i.e. RGB(linux_logo_red[0],
 *	     linux_logo_green[0],
 *	     linux_logo_blue[0]) is color 0x20)
 * BW image has to be 80x80 as well, with MS bit
 * on the left
 * Serial_console ascii image can be any size,
 * but should contain %s to display the version
 *
 * Actual logo bits moved to drivers/sbus/char/logo.c (Eddie C. Dost)
 */
 
#ifndef _SPARC64_LINUX_LOGO_H
#define _SPARC64_LINUX_LOGO_H 1

#include <linux/init.h>
#include <linux/version.h>

#define linux_logo_banner "Linux/UltraSPARC version " UTS_RELEASE

#define LINUX_LOGO_COLORS 215

extern unsigned char linux_logo_red[];
extern unsigned char linux_logo_green[];
extern unsigned char linux_logo_blue[];
extern unsigned char linux_logo[];
extern unsigned char linux_logo_bw[];
extern unsigned char *linux_serial_image;

#endif /* !(_SPARC64_LINUX_LOGO_H) */
