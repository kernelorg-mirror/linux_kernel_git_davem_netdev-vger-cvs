/*
 * drivers/sbus/audio/audio.c
 *
 * Copyright (C) 1996 Thomas K. Dyas (tdyas@noc.rutgers.edu)
 *
 * This is the audio midlayer that sits between the VFS character
 * devices and the low-level audio hardware device drivers.
 */

#include <linux/module>


#include <linux/module.h>
#include <linux/config.h>
#include <linux/fs.h>
#include <linux/sched.h>
#include <linux/init.h>
#include "audio.h"

static struct sparcaudio_driver *drivers[NR_SPARCAUDIO_DRIVERS];
static int num_drivers = 0;

int register_sparcaudio_driver(struct sparcaudio_driver *drv)
{
	if (num_drivers >= NR_SPARCAUDIO_DRIVERS)
		return -EIO;

	drivers[num_drivers] = drv;
	num_drivers++;
	MOD_INC_USE_COUNT;
	return 0;
}

int unregister_sparcaudio_driver(struct sparcaudio_driver *drv)
{
	register int i,j;

	for (i = 0; i < num_drivers; i++)
		if (drivers[i] == drv) {
			for (j = i; j < num_drivers - 1; j++)
				drivers[j] = drivers[j+1];
			num_drivers--;
			MOD_DEC_USE_COUNT;
			return 0;
		}
	return -EINVAL;
}

static int sparcaudio_lseek(struct inode * inode, struct file * file,
			    off_t offset, int origin)
{
	return -ESPIPE;
}

static int sparcaudio_read(struct inode * inode, struct file * file,
			   char *buf, int count)
{
	return -EINVAL;
}

static int sparcaudio_write(struct inode * inode, struct file * file,
			    const char *buf, int count)
{
	return -EINVAL;
}

static int sparcaudio_ioctl(struct inode * inode, struct file * file,
			    unsigned int cmd, unsigned long arg)
{
	unsigned int minor = MINOR(inode->i_rdev);
	struct sparcaudio_driver *drv = drivers[minor];

	switch (cmd) {
	default:
		if (drv->d_op->ioctl)
			return drv->d_op->ioctl(inode,file,cmd,arg,drv);
		else
			return -EINVAL;
	}
	return 0;
}

static int sparcaudio_open(struct inode * inode, struct file * file)
{
	unsigned int minor = MINOR(inode->i_rdev);
	struct sparcaudio_driver *drv;
	struct sparcaudio_buffer *buf;
	int i;

	if (minor >= NR_SPARCAUDIO_DRIVERS)
		return -ENXIO;

	drv = drivers[minor];

	if (drv->d_busy)
		return -EBUSY;

	drv->d_num_buffers = NR_SPARCAUDIO_BUFFERS;
	drv->d_buf_head = 0;
	drv->d_buf_tail = d->buf_active = -1;
	drv->d_buffers = kmalloc(NR_SPARCAUDIO_BUFFERS
				 * sizeof(struct sparcaudio_buffer *));
	if (! drv->d_buffers)
		return -ENOMEM;

	/* Allocate space for the bounce buffers. */
	for (i = 0; i < NR_BOUNCE_PAGES; i++) {
		buf = __get_free_page(GFP_KERNEL);
		if (!buf)
			return -ENOMEM;

		drv->d_buffers[i] = buf;
	}

	/* Allow the low-level driver to initialize itself. */
	if (drv->d_op->open)
		drv->d_op->open(inode,file,drv);

	drv->d_busy = 1;
	MOD_INC_USE_COUNT;
	return 0;
}

static void sparcaudio_release(struct inode * inode, struct file * file)
{
}

static struct file_operations sparcaudio_fops = {
	sparcaudio_lseek,
	sparcaudio_read,
	sparcaudio_write,
	NULL,			/* sparcaudio_readdir */
	NULL,			/* sparcaudio_select */
	sparcaudio_ioctl,
	NULL,			/* sparcaudio_mmap */
	sparcaudio_open,
	sparcaudio_release
};


#ifdef MODULE
int init_module(void)
#else
__initfunc(int audio_init(void))
#endif
{
	/* Register our character device driver with the VFS. */
	if (register_chrdev(SOUND_MAJOR, "sparcaudio", &sparcaudio_fops))
		return -EIO;

#ifdef CONFIG_SPARCAUDIO_AMD7930
	amd7930_init();
#endif

	return 0;
}

