/*
 * Copyright 2001 Jeff Garzik <jgarzik@mandrakesoft.com>
 * Copyright (C) 2000 Jens Axboe <axboe@suse.de>
 *
 * May be copied or modified under the terms of the GNU General Public
 * License.  See linux/COPYING for more information.
 *
 */
#ifndef __LINUX_SNAP_H
#define __LINUX_SNAP_H

/*
 * 1 for normal debug messages, 2 is very verbose. 0 to turn it off.
 */
#define SNAP_DEBUG		1

/*
 * No user-servicable parts beyond this point ->
 */

#if SNAP_DEBUG
#define DPRINTK(fmt, args...) printk(KERN_NOTICE fmt, ##args)
#else
#define DPRINTK(fmt, args...)
#endif

#if SNAP_DEBUG > 1
#define VPRINTK(fmt, args...) printk(KERN_NOTICE fmt, ##args)
#else
#define VPRINTK(fmt, args...)
#endif

/* bh list unique identifier */
#define SNAP_BUF_LIST		0x93

/*
 * flags
 */
#define SNAP_READONLY		1	/* read only dev */
#define SNAP_ACTIVE		2	/* snapshot dev is active */

/*
 * Very unused stats for now
 */
struct snap_stats
{
	unsigned long		bh_s;
	unsigned long		bh_e;
	unsigned long		bh_cache_hits;
	unsigned long		page_cache_hits;
	unsigned long		secs_w;
	unsigned long		secs_r;
};

#define MAX_LOGDEVS		512 /* arbitrary limit */

struct snap_setup
{
	int			src_fd;
	unsigned int		n_log_fds;
	int			log_fd[0];
};

/*
 * packet ioctls
 */
#define SNAP_IOCTL_MAGIC	('N')
#define SNAP_GET_STATS		_IOR(SNAP_IOCTL_MAGIC, 0xE0, struct snap_stats)
#define SNAP_SETUP_DEV		_IOW(SNAP_IOCTL_MAGIC, 0xE1, struct snap_setup)
#define SNAP_TEARDOWN_DEV	_IOW(SNAP_IOCTL_MAGIC, 0xE2, unsigned int)
#define SNAP_START		_IO(SNAP_IOCTL_MAGIC, 0xE3)
#define SNAP_END		_IO(SNAP_IOCTL_MAGIC, 0xE4)

#ifdef __KERNEL__
#include <linux/blkdev.h>

struct snap_dev_init_info
{
	struct inode *inode;
	struct file *file;
};

struct snap_src
{
	request_queue_t			*q;
	kdev_t				dev;

	make_request_fn			*make_request_fn;

	struct block_device		*bdev;
	struct dentry			*dentry;
	unsigned long			blocks;
};

struct snap_log
{
	kdev_t				dev;
	struct dentry			*dentry;
	unsigned long			size;
	unsigned long			free;
	unsigned long			data_blocks;
};

struct snap_device
{
	struct snap_src			src;
	struct snap_log			*logs;
	unsigned int			n_logs;
	unsigned int			active_logs;
	
	request_queue_t			q;
	atomic_t			refcnt;
	kdev_t				snap_dev;
	unsigned long			flags;
	char				name[20];
	unsigned int			bits_per_block;
	unsigned int			maps_per_block;
	unsigned long			map_base;
	unsigned long			data_base;
	unsigned int			blksz;
	struct snap_stats		stats;
};

#endif /* __KERNEL__ */

#endif /* __LINUX_SNAP_H */
