/* sunos_ioctl.c: The Linux Operating system: SunOS ioctl compatibility.
 * 
 * Copyright (C) 1995 Miguel de Icaza (miguel@nuclecu.unam.mx)
 *
 */

#include <asm/segment.h>

#include <linux/sched.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/termios.h>
#include <linux/ioctl.h>
#include <linux/fs.h>

#define SUNOS_IOC_IN      0x80000000
#define SUNOS_IOC_OUT     0x40000000
#define SUNOS_IOC_INOUT   (SUNOS_IOC_IN|SUNOS_IOC_OUT)
#define SUNOS_IOCCMD_MASK 0x0000ffff /* Command code */

int bsd_ioctl_termios (int fd, long cmd, void *arg)
{
    printk ("bsd_ioctl_termios called\n");
    return -1;
}

/* David, I would recommend that we keep the DEBUG_SUNOS_IOCTL
 * defined as it is, it clobbers the screen, but it helps
 * pointing out unimplemented ioctls, just like the sys_ni
 * you defined.
 */
#define DEBUG_SUNOS_IOCTL

/* I undefined it just to keep David's screen clean */
#undef DEBUG_SUNOS_IOCTL

asmlinkage int sunos_ioctl (int fd, unsigned long cmd, void *arg)
{
	struct file *filp;
	int magic, subcode;
	int par_size;
	int ret = -1;

	par_size = cmd & SUNOS_IOC_INOUT;
	magic   = (cmd & SUNOS_IOCCMD_MASK) >> 8;
	subcode = (cmd & 0xff);
	
#ifdef DEBUG_SUNOS_IOCTL
	printk ("IOCTL: FD=%d class=%c,%c <%2.2x,%2.2x> (s:%d)\n",
		fd, magic, subcode, magic, subcode, par_size);
#endif
	
	if (fd >= NR_OPEN || !(filp = current->files->fd [fd]))
		return -EBADF;
	
	/* SysV like ioctls */
	switch (magic){
	case 'f':
		ret = bsd_ioctl_file (fd, cmd, arg);
#ifdef DEBUG_SUNOS_IOCTL
		printk ("BSD/File IOCTLs returns: %d\n", ret);
#endif
		return ret;
		
	case 'T':
		/* removed because it has a little problem */
	    break;
	}

	/* BSD like ioctls.  Handled after the SysV have been handled */
	/* There are some magic = 'i' with other use codes */
	switch (magic){
	case 'r':
	case 'i':
		ret = ibcs_ioctl_socksys (fd, cmd, arg);
		return ret;
	}

#ifdef DEBUG_SUNOS_IOCTL
	/* Print the debugging information if we haven't handled the
	 * ioctl yet, and provide the Linux default ioctl.
	 */
	printk ("FD=%d class=%c,%c <%2.2x,%2.2x> (s:%d)\n",
		fd, magic, subcode, magic, subcode, par_size);
#endif
	ret = sys_ioctl (fd, cmd, arg);
	return ret;
}


