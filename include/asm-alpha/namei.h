/* $Id: namei.h,v 1.2 1996/12/12 09:39:25 jj Exp $
 * linux/include/asm-alpha/namei.h
 *
 * Included from linux/fs/namei.c
 */

#ifndef __ALPHA_NAMEI_H
#define __ALPHA_NAMEI_H

/* These dummy routines maybe changed to something useful
 * for /usr/gnemul/ emulation stuff.
 * Look at asm-sparc/namei.h for details.
 */

#define gnemul_namei(pathname, base, follow_links, res_inode)	\
	do { } while (0)

#define gnemul_open_namei(pathname, flag, mode, res_inode, base) \
	do { } while (0)

#endif /* __ALPHA_NAMEI_H */
