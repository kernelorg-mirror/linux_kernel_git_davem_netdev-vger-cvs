/*
 *  linux/drivers/block/hd.c
 *
 *  Copyright (C) 1991, 1992  Linus Torvalds
 */

/*
 * This is the low-level hd interrupt support. It traverses the
 * request-list, using interrupts to jump between functions. As
 * all the functions are called within interrupts, we may not
 * sleep. Special care is recommended.
 * 
 *  modified by Drew Eckhardt to check nr of hd's from the CMOS.
 *
 *  Thanks to Branko Lankester, lankeste@fwi.uva.nl, who found a bug
 *  in the early extended-partition checks and added DM partitions
 *
 *  IRQ-unmask, drive-id, multiple-mode, support for ">16 heads",
 *  and general streamlining by Mark Lord.
 *
 *  Removed 99% of above. Use Mark's ide driver for those options.
 *  This is now a lightweight ST-506 driver. (Paul Gortmaker)
 *
 *  Converted to io_request interface [Thomas Schoebel-Theuer]
 */
  
/* Uncomment the following if you want verbose error reports. */
#define VERBOSE_ERRORS
  
#include <asm/irq.h>
#include <linux/errno.h>
#include <linux/signal.h>
#include <linux/sched.h>
#include <linux/timer.h>
#include <linux/fs.h>
#include <linux/kernel.h>
#include <linux/hdreg.h>
#include <linux/genhd.h>
#include <linux/malloc.h>
#include <linux/string.h>
#include <linux/ioport.h>
#include <linux/mc146818rtc.h> /* CMOS defines */
#include <linux/init.h>

#define REALLY_SLOW_IO
#include <asm/system.h>
#include <asm/io.h>
#include <asm/uaccess.h>

/* <linux/blk.h> is no longer included */

#include <linux/major.h>
#include <linux/io_req.h>

#define	HD_DELAY	0

#define MAX_ERRORS     16	/* Max read/write errors/sector */
#define RESET_FREQ      8	/* Reset controller every 8th retry */
#define RECAL_FREQ      4	/* Recalibrate every 4th retry */
#define MAX_HD		2

#define STAT_OK		(READY_STAT|SEEK_STAT)
#define OK_STATUS(s)	(((s)&(STAT_OK|(BUSY_STAT|WRERR_STAT|ERR_STAT)))==STAT_OK)

/*------------------------------------------------------*/

static struct io_group hd_group;
#define DEVICE_INTR   _DEVICE_INTR(hd_group)
#define SET_INTR(x)   _SET_INTR(hd_group,x)
#define CLEAR_INTR    _CLEAR_INTR(hd_group)
#define CURRENT       _CURRENT(hd_group)
#define SET_TIMER     _SET_TIMER(hd_group)
#define CLEAR_TIMER   _CLEAR_TIMER(hd_group)

#define DEVICE_NR(device) (MINOR(device)>>6)

/* this should go to some header file again... */
#define RO_IOCTLS(dev,where) \
  case BLKROSET: { int __val;  if (!suser()) return -EACCES; \
                   if (get_user(__val, (int *)(where))) return -EFAULT; \
                   set_device_ro((dev),__val); return 0; } \
  case BLKROGET: { int __val = (is_read_only(dev) != 0) ; \
                    return put_user(__val,(int *) (where)); }

static struct io_target hd_target[MAX_HD];

static struct io_query hd_query;

static struct hd_info hd_gen_info[MAX_HD<<6];

/*--------------------------------------------------------*/

static int revalidate_hddisk(kdev_t, int);


static void recal_intr(void);
static void bad_rw_intr(void);

static int reset = 0;
static int hd_error = 0;

/*
 *  This struct defines the HD's and their types, followed by dynamic data.
 */
struct hd_i_struct {
	/* "invariant" data */
	unsigned int head,sect,cyl,wpcom,lzone,ctl;
	/* dynamic data */
	char special_op, recalibrate;
};
	
static struct hd_i_struct hd_info[] = { {0,0,0,0,0,0},{0,0,0,0,0,0} };
static int NR_HD = 0;

#if (HD_DELAY > 0)
unsigned long last_req;

unsigned long read_timer(void)
{
	unsigned long t, flags;
	int i;

	save_flags(flags);
	cli();
	t = jiffies * 11932;
    	outb_p(0, 0x43);
	i = inb_p(0x40);
	i |= inb(0x40) << 8;
	restore_flags(flags);
	return(t - i);
}
#endif

__initfunc(void hd_setup(char *str, int *ints))
{
	int hdind = 0;

	if (ints[0] != 3)
		return;
	if (hd_info[0].head != 0)
		hdind=1;
	hd_info[hdind].head = ints[2];
	hd_info[hdind].sect = ints[3];
	hd_info[hdind].cyl = ints[1];
	hd_info[hdind].wpcom = 0;
	hd_info[hdind].lzone = ints[1];
	hd_info[hdind].ctl = (ints[2] > 8 ? 8 : 0);
	NR_HD = hdind+1;
}

static void dump_status (const char *msg, unsigned int stat)
{
	unsigned long flags;
	char devc;

	devc = CURRENT ? 'a' + CURRENT->iodev->target->device_nr : '?';
	save_flags (flags);
	sti();
#ifdef VERBOSE_ERRORS
	printk("hd%c: %s: status=0x%02x { ", devc, msg, stat & 0xff);
	if (stat & BUSY_STAT)	printk("Busy ");
	if (stat & READY_STAT)	printk("DriveReady ");
	if (stat & WRERR_STAT)	printk("WriteFault ");
	if (stat & SEEK_STAT)	printk("SeekComplete ");
	if (stat & DRQ_STAT)	printk("DataRequest ");
	if (stat & ECC_STAT)	printk("CorrectedError ");
	if (stat & INDEX_STAT)	printk("Index ");
	if (stat & ERR_STAT)	printk("Error ");
	printk("}\n");
	if ((stat & ERR_STAT) == 0) {
		hd_error = 0;
	} else {
		hd_error = inb(HD_ERROR);
		printk("hd%c: %s: error=0x%02x { ", devc, msg, hd_error & 0xff);
		if (hd_error & BBD_ERR)		printk("BadSector ");
		if (hd_error & ECC_ERR)		printk("UncorrectableError ");
		if (hd_error & ID_ERR)		printk("SectorIdNotFound ");
		if (hd_error & ABRT_ERR)	printk("DriveStatusError ");
		if (hd_error & TRK0_ERR)	printk("TrackZeroNotFound ");
		if (hd_error & MARK_ERR)	printk("AddrMarkNotFound ");
		printk("}");
		if (hd_error & (BBD_ERR|ECC_ERR|ID_ERR|MARK_ERR)) {
			printk(", CHS=%d/%d/%d", (inb(HD_HCYL)<<8) + inb(HD_LCYL),
				inb(HD_CURRENT) & 0xf, inb(HD_SECTOR));
			if (CURRENT)
				printk(", sector=%lld", CURRENT->offset>>9);
		}
		printk("\n");
	}
#else
	printk("hd%c: %s: status=0x%02x.\n", devc, msg, stat & 0xff);
	if ((stat & ERR_STAT) == 0) {
		hd_error = 0;
	} else {
		hd_error = inb(HD_ERROR);
		printk("hd%c: %s: error=0x%02x.\n", devc, msg, hd_error & 0xff);
	}
#endif	/* verbose errors */
	restore_flags (flags);
}

void check_status(void)
{
	int i = inb_p(HD_STATUS);

	if (!OK_STATUS(i)) {
		dump_status("check_status", i);
		bad_rw_intr();
	}
}

static int controller_busy(void)
{
	int retries = 100000;
	unsigned char status;

	do {
		status = inb_p(HD_STATUS);
	} while ((status & BUSY_STAT) && --retries);
	return status;
}

static int status_ok(void)
{
	unsigned char status = inb_p(HD_STATUS);

	if (status & BUSY_STAT)
		return 1;	/* Ancient, but does it make sense??? */
	if (status & WRERR_STAT)
		return 0;
	if (!(status & READY_STAT))
		return 0;
	if (!(status & SEEK_STAT))
		return 0;
	return 1;
}

static int controller_ready(unsigned int drive, unsigned int head)
{
	int retry = 100;

	do {
		if (controller_busy() & BUSY_STAT)
			return 0;
		outb_p(0xA0 | (drive<<4) | head, HD_CURRENT);
		if (status_ok())
			return 1;
	} while (--retry);
	return 0;
}

static void hd_out(unsigned int drive,unsigned int nsect,unsigned int sect,
		unsigned int head,unsigned int cyl,unsigned int cmd,
		void (*intr_addr)(void))
{
	unsigned short port;

#if (HD_DELAY > 0)
	while (read_timer() - last_req < HD_DELAY)
		/* nothing */;
#endif
	if (reset)
		return;
	if (!controller_ready(drive, head)) {
		reset = 1;
		return;
	}
	SET_INTR(intr_addr);
	outb_p(hd_info[drive].ctl,HD_CMD);
	port=HD_DATA;
	outb_p(hd_info[drive].wpcom>>2,++port);
	outb_p(nsect,++port);
	outb_p(sect,++port);
	outb_p(cyl,++port);
	outb_p(cyl>>8,++port);
	outb_p(0xA0|(drive<<4)|head,++port);
	outb_p(cmd,++port);
}

static void hd_request (void);

static int drive_busy(void)
{
	unsigned int i;
	unsigned char c;

	for (i = 0; i < 500000 ; i++) {
		c = inb_p(HD_STATUS);
		if ((c & (BUSY_STAT | READY_STAT | SEEK_STAT)) == STAT_OK)
			return 0;
	}
	dump_status("reset timed out", c);
	return 1;
}

static void reset_controller(void)
{
	int	i;

	outb_p(4,HD_CMD);
	for(i = 0; i < 1000; i++) barrier();
	outb_p(hd_info[0].ctl & 0x0f,HD_CMD);
	for(i = 0; i < 1000; i++) barrier();
	if (drive_busy())
		printk("hd: controller still busy\n");
	else if ((hd_error = inb(HD_ERROR)) != 1)
		printk("hd: controller reset failed: %02x\n",hd_error);
}

static void reset_hd(void)
{
	static int i;

repeat:
	if (reset) {
		reset = 0;
		i = -1;
		reset_controller();
	} else {
		check_status();
		if (reset)
			goto repeat;
	}
	if (++i < NR_HD) {
		hd_info[i].special_op = hd_info[i].recalibrate = 1;
		hd_out(i,hd_info[i].sect,hd_info[i].sect,hd_info[i].head-1,
			hd_info[i].cyl,WIN_SPECIFY,&reset_hd);
		if (reset)
			goto repeat;
	} else
		hd_request();
}

/*
 * Ok, don't know what to do with the unexpected interrupts: on some machines
 * doing a reset and a retry seems to result in an eternal loop. Right now I
 * ignore it, and just set the timeout.
 *
 * On laptops (and "green" PCs), an unexpected interrupt occurs whenever the
 * drive enters "idle", "standby", or "sleep" mode, so if the status looks
 * "good", we just ignore the interrupt completely.
 */
void unexpected_hd_interrupt(void)
{
	unsigned int stat = inb_p(HD_STATUS);

	if (stat & (BUSY_STAT|DRQ_STAT|ECC_STAT|ERR_STAT)) {
		dump_status ("unexpected interrupt", stat);
		SET_TIMER;
	}
}

/*
 * bad_rw_intr() now tries to be a bit smarter and does things
 * according to the error returned by the controller.
 * -Mika Liljeberg (liljeber@cs.Helsinki.FI)
 */
static void bad_rw_intr(void)
{
	struct hd_i_struct * hd;

	if (!CURRENT)
		return;
	hd = CURRENT->iodev->target->local;
	if (++CURRENT->status.errors >= MAX_ERRORS || (hd_error & BBD_ERR)) {
		end_requests_all(CURRENT,0);
		CURRENT = NULL;
		hd->special_op = hd->recalibrate = 1;
	} else if (CURRENT->status.errors % RESET_FREQ == 0)
		reset = 1;
	else if ((hd_error & TRK0_ERR) || CURRENT->status.errors % RECAL_FREQ == 0)
		hd->special_op = hd->recalibrate = 1;
	/* Otherwise just retry */
}

static inline int wait_DRQ(void)
{
	int retries = 100000, stat;

	while (--retries > 0)
		if ((stat = inb_p(HD_STATUS)) & DRQ_STAT)
			return 0;
	dump_status("wait_DRQ", stat);
	return -1;
}

static void read_intr(void)
{
	int i, retries = 100000;

	do {
		i = (unsigned) inb_p(HD_STATUS);
		if (i & BUSY_STAT)
			continue;
		if (!OK_STATUS(i))
			break;
		if (i & DRQ_STAT)
			goto ok_to_read;
	} while (--retries > 0);
	dump_status("read_intr", i);
	bad_rw_intr();
	hd_request();
	return;
ok_to_read:
	insw(HD_DATA,CURRENT->region.adr,256);
	CURRENT = cluster_done(CURRENT, 512);
	if(CURRENT && CURRENT->cluster_len > 0) {
		SET_INTR(&read_intr);
		return;
	}


#ifdef DEBUG /* to be updated */
	printk("hd%c: read: sector %ld, remaining = %ld, buffer=0x%08lx\n",
		dev+'a', CURRENT->sector, CURRENT->nr_sectors,
	       (unsigned long) CURRENT->buffer+512);
#endif
	(void) inb_p(HD_STATUS);
#if (HD_DELAY > 0)
	last_req = read_timer();
#endif
	hd_request();
}

static void write_intr(void)
{
	int i;
	int retries = 100000;

	do {
		i = (unsigned) inb_p(HD_STATUS);
		if (i & BUSY_STAT)
			continue;
		if (!OK_STATUS(i))
			break;
		goto ok_to_write;
	} while (--retries > 0);
	dump_status("write_intr", i);
	bad_rw_intr();
	hd_request();
	return;
ok_to_write:
	CURRENT = cluster_done(CURRENT, 512);
	if(CURRENT && CURRENT->cluster_len > 0) {
		SET_INTR(&write_intr);
		outsw(HD_DATA,CURRENT->region.adr,256);
		sti();
		return;
	}
#if (HD_DELAY > 0)
	last_req = read_timer();
#endif
	hd_request();
	return;
}

static void recal_intr(void)
{
	check_status();
#if (HD_DELAY > 0)
	last_req = read_timer();
#endif
	hd_request();
}

/*
 * This is another of the error-routines I don't know what to do with. The
 * best idea seems to just set reset, and start all over again.
 */
static void hd_times_out(void)
{
	unsigned int dev;

	DEVICE_INTR = NULL;
	if (!CURRENT)
		return;
	disable_irq(HD_IRQ);
	sti();
	reset = 1;
	dev = CURRENT->iodev->target->device_nr;
	printk("hd%c: timeout\n", dev+'a');
	if (++CURRENT->status.errors >= MAX_ERRORS) {
#ifdef DEBUG
		printk("hd%c: too many errors\n", dev+'a');
#endif
		end_requests_all(CURRENT, 0);
		CURRENT = NULL;
	}
	cli();
	hd_request();
	enable_irq(HD_IRQ);
}

int do_special_op (struct io_target * targ)
{
	struct hd_i_struct * hd = targ->local;
	if (hd->recalibrate) {
		hd->recalibrate = 0;
		hd_out(targ->device_nr,hd->sect,0,0,0,WIN_RESTORE,&recal_intr);
		return reset;
	}
	if (hd->head > 16) {
		printk ("hd%c: cannot handle device with more than 16 heads - giving up\n", targ->device_nr+'a');
		CURRENT->status.errors++;
		end_requests_all(CURRENT, 0);
		CURRENT = NULL;
	}
	hd->special_op = 0;
	return 1;
}

/*
 * The driver enables interrupts as much as possible.  In order to do this,
 * (a) the device-interrupt is disabled before entering hd_request(),
 * and (b) the timeout-interrupt is disabled before the sti().
 *
 * Interrupts are still masked (by default) whenever we are exchanging
 * data/cmds with a drive, because some drives seem to have very poor
 * tolerance for latency during I/O. The IDE driver has support to unmask
 * interrupts for non-broken hardware, so use that driver if required.
 */
static void hd_request(void)
{
	unsigned int block, nsect, sec, track, head, cyl, restsect;
	loff_t offset;
	loff_t end_offset;
	struct io_target * target;
	struct hd_info * hd;
	struct hd_i_struct * h;

	if (DEVICE_INTR)
		return;

repeat:
	timer_active &= ~(1<<HD_TIMER);
	if (reset) {
		cli();
		reset_hd();
		return;
	}
	if(CURRENT) {
		/* giveback any rest */
		end_requests_all(CURRENT, 0);
	}
	cli();
	CURRENT = query_requests(&hd_query);
	sti();
	if(!CURRENT) {
		return;
	}
	
	target = CURRENT->iodev->target;
	hd = CURRENT->iodev->hd;
	offset = CURRENT->offset;
	/* Well, this check should be superfluous now, but anyway... */
	end_offset = hd->start_offset + hd->max_size;
	if (offset >= end_offset ||
	    (offset + CURRENT->region.len) > end_offset) {
#ifdef DEBUG
		printk("hd%c: bad access: block=%d, count=%d\n",
				(MINOR(CURRENT->rq_dev)>>6)+'a', block, nsect);
#endif
		CURRENT->status.errors++;
		end_requests_all(CURRENT, 0);
		CURRENT = NULL;
		goto repeat;
	}
	nsect = CURRENT->cluster_len >> 9;
	block = offset >> 9;

	h = target->local;
	if (h->special_op) {
		if (do_special_op(target))
			goto repeat;
		return;
	}
	sec   = block % h->sect + 1;
	track = block / h->sect;
	head  = track % h->head;
	cyl   = track / h->head;

	/* test for hardware limit ... */
	restsect = h->sect - sec + 1;
	if(nsect > restsect) {
		nsect = restsect;
		CURRENT->cluster_len = nsect << 9;
		/* ... and the giveback mechanism later will automatically
		 * do the rest */
	}
#ifdef DEBUG
	printk("hd%c: %sing: CHS=%d/%d/%d, sectors=%d, buffer=0x%08lx\n",
		dev+'a', (CURRENT->operation == READ)?"read":"writ",
		cyl, head, sec, nsect, (unsigned long) CURRENT->buffer);
#endif
	if (CURRENT->operation == READ) {
		hd_out(target->device_nr,nsect,sec,head,cyl,WIN_READ,&read_intr);
		if (reset)
			goto repeat;
		return;
	}
	if (CURRENT->operation == WRITE) {
		hd_out(target->device_nr,nsect,sec,head,cyl,WIN_WRITE,&write_intr);
		if (reset)
			goto repeat;
		if (wait_DRQ()) {
			bad_rw_intr();
			goto repeat;
		}
		outsw(HD_DATA,CURRENT->region.adr,256);
		return;
	}
	panic("unknown hd-command");
}

static void do_hd_request (void)
{
	disable_irq(HD_IRQ);
	hd_request();
	enable_irq(HD_IRQ);
}

static int hd_ioctl(struct inode * inode, struct file * file,
	unsigned int cmd, unsigned long arg)
{
	struct hd_geometry *loc = (struct hd_geometry *) arg;
	struct io_device * dev;
	struct hd_i_struct * h;

	if ((!inode) || !(inode->i_rdev))
		return -EINVAL;
	dev = lookup_io_device(inode->i_rdev);
	if (!dev)
		return -EINVAL;
	h = dev->target->local;
	switch (cmd) {
		case HDIO_GETGEO:
		{
			struct hd_geometry g; 
			if (!loc)  return -EINVAL;
			g.heads = h->head;
			g.sectors = h->sect;
			g.cylinders = h->cyl;
			g.start = dev->hd->start_offset / dev->hd->default_blocksize;
			return copy_to_user(loc, &g, sizeof g) ? -EFAULT : 0; 
		}
		case BLKRASET:
			if(!suser())  return -EACCES;
			if(arg > 0xff) return -EINVAL;
			read_ahead[MAJOR(inode->i_rdev)] = arg;
			return 0;
		case BLKRAGET:
			if (!arg)  return -EINVAL;
			return put_user(read_ahead[MAJOR(inode->i_rdev)],
					(long *) arg); 
         	case BLKGETSIZE:   /* Return device size */
			if (!arg)  return -EINVAL;
			return put_user(dev->hd->max_size / dev->hd->default_blocksize, 
					(long *) arg);
		case BLKFLSBUF:
			if(!suser())  return -EACCES;
			fsync_dev(inode->i_rdev);
			invalidate_buffers(inode->i_rdev);
			return 0;

		case BLKRRPART: /* Re-read partition tables */
			return revalidate_hddisk(inode->i_rdev, 1);

		RO_IOCTLS(inode->i_rdev,arg);
		default:
			return -EINVAL;
	}
}

static int hd_open(struct inode * inode, struct file * filp)
{
	
	int targ_no = DEVICE_NR(inode->i_rdev);
	struct io_device * dev;

#if 1
	if (MINOR(inode->i_rdev) >= (NR_HD<<6)) {
		printk("hd: bad minor number: device=%s\n",
		       kdevname(inode->i_rdev));
		return 1;
	}
#endif
	if (targ_no >= NR_HD)
		return -ENODEV;

	dev = get_io_device(inode->i_rdev, hd_target + targ_no, 9999);
	if(!dev)
		return -ENODEV; /*?*/
	dev->hd = hd_gen_info + MINOR(inode->i_rdev);
	return 0;
}

static int hd_release(struct inode * inode, struct file * file)
{
	struct io_device * dev = lookup_io_device(inode->i_rdev);
	sync_dev(inode->i_rdev);
	put_io_device(dev);
	return 0;
}

static void hd_geninit(struct gen_disk *);

static struct gen_disk hd_gendisk = {
	HD_MAJOR,	/* Major number */	
	"hd",		/* Major name */
	6,		/* Bits to shift to get real from partition */
	1 << 6,		/* Number of partitions per real */
	MAX_HD,		/* maximum number of real */
	0,		/* number */
	hd_geninit,	/* init function */
	hd_gen_info,	/* hd_info struct */
	LINK_INIT(&hd_gendisk.gdlink)
};
	
static void hd_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	void (*handler)(void) = DEVICE_INTR;

	DEVICE_INTR = NULL;
	timer_active &= ~(1<<HD_TIMER);
	if (!handler)
		handler = unexpected_hd_interrupt;
	handler();
	sti();
}

/*
 * This is the harddisk IRQ description. The SA_INTERRUPT in sa_flags
 * means we run the IRQ-handler with interrupts disabled: this is bad for
 * interrupt latency, but anything else has led to problems on some
 * machines...
 *
 * We enable interrupts in some of the routines after making sure it's
 * safe.
 */
static void hd_geninit(struct gen_disk * ignored)
{
	int drive;

#ifdef __i386__
	if (!NR_HD) {
		extern struct drive_info drive_info;
		unsigned char *BIOS = (unsigned char *) &drive_info;
		int cmos_disks;

		for (drive=0 ; drive<2 ; drive++) {
			hd_info[drive].cyl = *(unsigned short *) BIOS;
			hd_info[drive].head = *(2+BIOS);
			hd_info[drive].wpcom = *(unsigned short *) (5+BIOS);
			hd_info[drive].ctl = *(8+BIOS);
			hd_info[drive].lzone = *(unsigned short *) (12+BIOS);
			hd_info[drive].sect = *(14+BIOS);
#ifdef does_not_work_for_everybody_with_scsi_but_helps_ibm_vp
			if (hd_info[drive].cyl && NR_HD == drive)
				NR_HD++;
#endif
			BIOS += 16;
		}

	/*
		We query CMOS about hard disks : it could be that 
		we have a SCSI/ESDI/etc controller that is BIOS
		compatible with ST-506, and thus showing up in our
		BIOS table, but not register compatible, and therefore
		not present in CMOS.

		Furthermore, we will assume that our ST-506 drives
		<if any> are the primary drives in the system, and 
		the ones reflected as drive 1 or 2.

		The first drive is stored in the high nibble of CMOS
		byte 0x12, the second in the low nibble.  This will be
		either a 4 bit drive type or 0xf indicating use byte 0x19 
		for an 8 bit type, drive 1, 0x1a for drive 2 in CMOS.

		Needless to say, a non-zero value means we have 
		an AT controller hard disk for that drive.

		
	*/

		if ((cmos_disks = CMOS_READ(0x12)) & 0xf0)
			if (cmos_disks & 0x0f)
				NR_HD = 2;
			else
				NR_HD = 1;
	}
#endif /* __i386__ */
	for (drive=0 ; drive < NR_HD ; drive++) {
		unsigned long nr_sects;
		nr_sects = (loff_t)hd_info[drive].head *
			hd_info[drive].sect * hd_info[drive].cyl;
		printk ("hd%c: %ldMB, CHS=%d/%d/%d\n", drive+'a',
			nr_sects / 2048, hd_info[drive].cyl,
			hd_info[drive].head, hd_info[drive].sect);
		hd_gen_info[drive<<6].max_size = (loff_t)nr_sects << 9;
		targlist_insert(&hd_group.targanchor, &hd_target[drive]);
	}
	hd_query.nr_targets = NR_HD;
	if (NR_HD) {
		if (request_irq(HD_IRQ, hd_interrupt, SA_INTERRUPT, "hd", NULL)) {
			printk("hd: unable to get IRQ%d for the harddisk driver\n",HD_IRQ);
			NR_HD = 0;
		} else {
			request_region(HD_DATA, 8, "hd");
			request_region(HD_CMD, 1, "hd(cmd)");
		}
	}
	hd_gendisk.nr_real = NR_HD;
}

#ifdef USE_CAN_MERGE
static int hd_can_merge(struct io_request * a, struct io_request * b)
{
	struct hd_i_struct * h = a->iodev->target->local;
	long track_a = (a->offset >> 9) / h->sect;
	long track_b = (b->offset >> 9) / h->sect;
	return track_a == track_b;
}
#endif

static long hd_merge_len(struct io_request * a)
{
	struct hd_i_struct * h = a->iodev->target->local;
	return (h->sect - ((long)(a->offset >> 9) % h->sect)) << 9;
}

static struct file_operations hd_fops = {
	NULL,			/* lseek - default */
	block_read,		/* read - general block-dev read */
	block_write,		/* write - general block-dev write */
	NULL,			/* readdir - bad */
	NULL,			/* poll */
	hd_ioctl,		/* ioctl */
	NULL,			/* mmap */
	hd_open,		/* open */
	hd_release,		/* release */
	block_fsync		/* fsync */
};

__initfunc(int hd_init(void))
{
	int i;
	io_group_init(&hd_group);
	hd_group.device_name = "hd";
	hd_group.major_nr = HD_MAJOR;
	if (register_blkdev(HD_MAJOR,hd_group.device_name,&hd_fops)) {
		printk("hd: unable to get major %d for harddisk\n",HD_MAJOR);
		return -1;
	}
	hd_group.request_fn = do_hd_request;
	/* well, this array should finally disappear also... */
	read_ahead[HD_MAJOR] = 8;		/* 8 sector (4kB) read-ahead */
	gdlist_insert(&gendisk_anchor, &hd_gendisk);
	timer_table[HD_TIMER].fn = hd_times_out;
	for(i = 0; i< MAX_HD; i++) {
		io_target_init(hd_target + i, &hd_group);
		hd_target[i].device_nr = i;
		hd_target[i].max_blocksize = 512 * 254;
		hd_target[i].local = hd_info + i;
	}
	memset(&hd_query, 0, sizeof(hd_query));
	hd_query.strategy = query_sawtooth;
#ifdef USE_CAN_MERGE
	hd_query.can_merge = hd_can_merge;
#endif
	hd_query.merge_len = hd_merge_len;
	for(i = 0; i < MAX_HD; i++) {
		hd_query.targets[i] = hd_target + i;
		hd_query.max.max_len[i] = 512 * 128;
		hd_query.max.max_cluster_chainlen[i] = 64;
	}
	return 0;
}

#define CAPACITY (hd_info[target].head*hd_info[target].sect*hd_info[target].cyl)
/* We assume that the the bios parameters do not change, so the disk capacity
   will not change */
#undef MAYBE_REINIT
#define GENDISK_STRUCT hd_gendisk

/*
 * This routine is called to flush all partitions and partition tables
 * for a changed disk, and then re-read the new partition table.
 * If we are revalidating a disk because of a media change, then we
 * enter with usage == 0.  If we are using an ioctl, we automatically have
 * usage == 1 (we need an open channel to use an ioctl :-), so this
 * is our limit.
 */
static int revalidate_hddisk(kdev_t dev, int maxusage)
{
	struct io_device * iodev;
	struct io_target * targ;
	int target = DEVICE_NR(dev);
	struct gen_disk * gdev;
	int max_part;
	int start;
	int i;
	long flags;

	iodev = lookup_io_device(dev);
	if(!iodev)
		return -ENODEV;
	targ = iodev->target;
	

	gdev = &GENDISK_STRUCT;

	save_flags(flags);
	cli();

	down(&targ->busy_mutex);
	if (targ->access_count > maxusage) {
		up(&targ->busy_mutex);
		restore_flags(flags);
		return -EBUSY;
	};

	max_part = gdev->max_part;
	start = target << gdev->minor_shift;

	for (i = max_part - 1; i >=0 ; i--) {
		int minor = start + i;
		kdev_t devi = MKDEV(HD_MAJOR, minor);
		struct super_block *sb = get_super(devi); 
		sync_dev(devi);
		if (sb)
			invalidate_inodes(sb);
		invalidate_buffers(devi);
		gdev->part[minor].start_offset = 0;
		gdev->part[minor].max_size = 0;
	};

#ifdef MAYBE_REINIT
	MAYBE_REINIT;
#endif

	gdev->part[start].max_size = (loff_t)CAPACITY << 9;
	resetup_partitions(gdev, target);

	up(&targ->busy_mutex);
	restore_flags(flags);
	return 0;
}

