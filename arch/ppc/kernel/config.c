/*
 * $Id: config.c,v 1.2 1997-09-22 18:08:09 cort Exp $
 *
 * Allow user to see the .config that this kernel was built with.
 *
 * Written by Cort Dougan (cort@cs.nmt.edu)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version
 * 2 of the License, or (at your option) any later version.
 */

#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/proc_fs.h>
#include <linux/stat.h>

#include <asm/uaccess.h>

#include "config.h"

static long config_read(struct inode * inode, struct file * file,
			   char * buf, unsigned long nbytes);
static long long config_lseek(struct inode * inode, struct file * file, 
				 long long offset, int orig);

static struct file_operations config_operations = {
    config_lseek,	/* lseek   */
    config_read,	/* read	   */
    NULL,	/* write   */
    NULL,		/* readdir */
    NULL,		/* poll    */
    NULL,		/* ioctl   */
    NULL,		/* mmap	   */
    NULL,		/* no special open code	   */
    NULL,		/* no special release code */
    NULL		/* can't fsync */
};

/*
 * proc files can do almost nothing..
 */
struct inode_operations proc_config_inode_operations = {
    &config_operations,  /* default proc file-ops */
    NULL,	    /* create	   */
    NULL,	    /* lookup	   */
    NULL,	    /* link	   */
    NULL,	    /* unlink	   */
    NULL,	    /* symlink	   */
    NULL,	    /* mkdir	   */
    NULL,	    /* rmdir	   */
    NULL,	    /* mknod	   */
    NULL,	    /* rename	   */
    NULL,	    /* readlink	   */
    NULL,	    /* follow_link */
    NULL,	    /* readpage	   */
    NULL,	    /* writepage   */
    NULL,	    /* bmap	   */
    NULL,	    /* truncate	   */
    NULL	    /* permission  */
};


static long config_read(struct inode * inode, struct file * file,
			   char * buf, unsigned long nbytes)
{
	int n = 0;
	
	if (nbytes < 0)
		return -EINVAL;

	if (file->f_pos >= strlen(config_string))
		return 0;
	n = strlen(config_string) - file->f_pos;
	if (n > 4096)
		n = 4096;
	if (n > nbytes)
		n = nbytes;
	copy_to_user(buf, config_string + file->f_pos, n);
	file->f_pos += n;
	return n;
}

static long long
config_lseek(struct inode * inode, struct file * file, 
				 long long offset, int orig)
{
    switch (orig) {
    case 0:
	file->f_pos = offset;
	return(file->f_pos);
    case 1:
	file->f_pos += offset;
	return(file->f_pos);
    case 2:
	return(-EINVAL);
    default:
	return(-EINVAL);
    }
}

