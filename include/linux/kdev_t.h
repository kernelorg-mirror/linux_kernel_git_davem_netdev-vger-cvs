#ifndef _LINUX_KDEV_T_H
#define _LINUX_KDEV_T_H
#ifdef __KERNEL__
/*
As a preparation for the introduction of larger device numbers,
we introduce a type kdev_t to hold them. No information about
this type is known outside of this include file.

Objects of type kdev_t designate a device. Outside of the kernel
the corresponding things are objects of type dev_t - usually an
integral type with the device major and minor in the high and low
bits, respectively. Conversion is done by

extern kdev_t to_kdev_t(int);

It is up to the various file systems to decide how objects of type
dev_t are stored on disk.
The only other point of contact between kernel and outside world
are the system calls stat and mknod, new versions of which will
eventually have to be used in libc.

[Unfortunately, the floppy control ioctls fail to hide the internal
kernel structures, and the fd_device field of a struct floppy_drive_struct
is user-visible. So, it remains a dev_t for the moment, with some ugly
conversions in floppy.c.]

Inside the kernel, we aim for a kdev_t type that is a pointer
to a structure with information about the device (like major,
minor, size, blocksize, sectorsize, name, read-only flag,
struct file_operations etc.).

However, for the time being we let kdev_t be almost the same as dev_t:

typedef struct { unsigned short major, minor; } kdev_t;

Admissible operations on an object of type kdev_t:
- passing it along
- comparing it for equality with another such object
- storing it in ROOT_DEV, inode->i_dev, inode->i_rdev, sb->s_dev,
  bh->b_dev, req->rq_dev, de->dc_dev, tty->device
- using its bit pattern as argument in a hash function
- finding its major and minor
- complaining about it

An object of type kdev_t is created only by the function MKDEV(),
with the single exception of the constant 0 (no device).

Right now the other information mentioned above is usually found
in static arrays indexed by major or major,minor.

An obstacle to immediately using
    typedef struct { ... (* lots of information *) } *kdev_t
is the case of mknod used to create a block device that the
kernel doesn't know about at present (but first learns about
when some module is inserted).

aeb - 950811
*/

/* Since MINOR(dev) is used as index in static arrays,
   the kernel is not quite ready yet for larger minors.
   However, everything runs fine with an arbitrary kdev_t type. */

#define MINORBITS	22
#define MINORMASK	((1U << MINORBITS) - 1)
#define MAJORBITS	10

typedef unsigned int kdev_t;

#define MAJOR(dev)	((unsigned int) ((dev) >> MINORBITS))
#define MINOR(dev)	((unsigned int) ((dev) & MINORMASK))
#define HASHDEV(dev)	((unsigned int) (dev))
#define NODEV		0
#define MKDEV(ma,mi)	(((ma) << MINORBITS) | (mi))
#define B_FREE		0x7fffffff		/* yuk */

extern char * kdevname(kdev_t);	/* note: returns pointer to static data! */

/*
As long as device numbers in the outside world have 16 bits only,
we use these conversions.
*/

static inline unsigned int kdev_t_to_nr(kdev_t dev) {
#if MINORBITS == 8 && MAJORBITS == 8
	return dev;
#else
	return (MAJOR(dev)<<8) | MINOR(dev);
#endif
}

static inline unsigned int kdev_t_to_1022nr(kdev_t dev) {
	/* Try to optimize a bit. GCC is not clever enough. */
#if MINORBITS == 22 && MAJORBITS == 10
	if (dev & 0xc03fff00)
		return dev;
	return (MAJOR(dev)<<8) | MINOR(dev);
#elif MINORBITS == 8 && MAJORBITS == 8
	return dev;
#else
	if (MAJOR(dev) > 255 || MINOR(dev) > 255) {
		return (MAJOR(dev)<<22) | MINOR(dev);
	}
	return (MAJOR(dev)<<8) | MINOR(dev);
#endif
}

static inline kdev_t to_kdev_t(int dev)
{
#if MINORBITS == 8 && MAJORBITS == 8
	return (kdev_t)dev;
#else
	int major, minor;
	
	if (sizeof(kdev_t) == 16)
		return (kdev_t)dev;
	major = (dev >> 8);
	minor = (dev & 0xff);
	return MKDEV(major, minor);
#endif
}

/*
Convert a 10/22 bit major/minor from userland to kdev_t.
If such major is 0, then take it as formerly used 8/8 bit
major/minor.
*/

static inline kdev_t dev1022_to_kdev_t(unsigned dev)
{
	int major, minor;

	if (dev & 0xffff0000) {
#if MINORBITS == 22 && MAJORBITS == 10
		return (kdev_t)dev;
#else
		major = (dev >> 22);
		minor = (dev & 0x3fffff);
#endif
	} else {
#if MINORBITS == 8 && MAJORBITS == 8
		return (kdev_t)dev;
#else
		major = (dev >> 8);
		minor = (dev & 0xff);
#endif
	}
	return MKDEV(major, minor);
}

#else /* __KERNEL__ */

/*
Some programs want their definitions of MAJOR and MINOR and MKDEV
from the kernel sources. These must be the externally visible ones.
*/
#define MAJOR(dev)	((dev)>>8)
#define MINOR(dev)	((dev) & 0xff)
#define MKDEV(ma,mi)	((ma)<<8 | (mi))
#endif /* __KERNEL__ */
#endif
