/* $Id: rtc.c,v 1.1 1996-08-10 17:49:20 ecd Exp $
 *
 * Linux/SPARC Real Time Clock Driver
 * Copyright (C) 1996 Thomas K. Dyas (tdyas@eden.rutgers.edu)
 *
 * This is a little driver that lets a user-level program access
 * the SPARC Mostek real time clock chip. It is no use unless you
 * use the hacked-up clock utility also provided to do anything.
 */

#include <linux/module.h>
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/miscdevice.h>
#include <linux/malloc.h>
#include <linux/fcntl.h>
#include <asm/mostek.h>
#include <asm/system.h>

#include <asm/rtc.h>

static int rtc_busy = 0;

/* Retrieve the current date and time from the real time clock. */
void get_rtc_time(struct rtc_time *t)
{
	register struct mostek48t02 *regs = mstk48t02_regs;
	unsigned long flags;

	save_flags(flags);
	cli();
	regs->creg |= MSTK_CREG_READ;

	t->sec = MSTK_REG_SEC(regs);
	t->min = MSTK_REG_MIN(regs);
	t->hour = MSTK_REG_HOUR(regs);
	t->dow = MSTK_REG_DOW(regs);
	t->dom = MSTK_REG_DOM(regs);
	t->month = MSTK_REG_MONTH(regs);
	t->year = MSTK_CVT_YEAR( MSTK_REG_YEAR(regs) );

	regs->creg &= ~MSTK_CREG_READ;
	restore_flags(flags);
}

/* Set the current date and time inthe real time clock. */
void set_rtc_time(struct rtc_time *t)
{
	register struct mostek48t02 *regs = mstk48t02_regs;
	unsigned long flags;

	save_flags(flags);
	cli();
	regs->creg |= MSTK_CREG_WRITE;

	regs->sec = BIN_TO_BCD(t->sec & MSTK_SEC_MASK);
	regs->min = BIN_TO_BCD(t->min & MSTK_MIN_MASK);
	regs->hour = BIN_TO_BCD(t->hour & MSTK_HOUR_MASK);
	regs->dow = BIN_TO_BCD(t->dow & MSTK_DOW_MASK);
	regs->dom = BIN_TO_BCD(t->dom & MSTK_DOM_MASK);
	regs->month = BIN_TO_BCD(t->month & MSTK_MONTH_MASK);
	regs->year = BIN_TO_BCD((t->year - MSTK_YEAR_ZERO) & MSTK_YEAR_MASK);

	regs->creg &= ~MSTK_CREG_WRITE;
	restore_flags(flags);
}

static int rtc_lseek(struct inode *inode, struct file *file, off_t offset,
	int origin)
{
	return -ESPIPE;
}

static int rtc_ioctl(struct inode *inode, struct file *file, unsigned int cmd,
	unsigned long arg)
{
	struct rtc_time rtc_tm;
	int error;

	switch (cmd)
	{
	case RTCGET:
		error = verify_area(VERIFY_WRITE, (struct rtc_time*)arg, sizeof(struct rtc_time));
		if (error)
			return error;

		get_rtc_time(&rtc_tm);

		memcpy_tofs((struct rtc_time*)arg, &rtc_tm, sizeof(struct rtc_time));

		return 0;


	case RTCSET:
		if (!suser())
			return -EPERM;

		error = verify_area(VERIFY_READ, (struct rtc_time*)arg, sizeof(struct rtc_time));
		if (error)
			return error;

		memcpy_fromfs(&rtc_tm, (struct rtc_time*)arg, sizeof(struct rtc_time));

		set_rtc_time(&rtc_tm);

		return 0;

	default:
		return -EINVAL;
	}
}

static int rtc_open(struct inode *inode, struct file *file)
{
	if (rtc_busy)
		return -EBUSY;

	rtc_busy = 1;

	MOD_INC_USE_COUNT;

	return 0;
}

static void rtc_release(struct inode *inode, struct file *file)
{
	MOD_DEC_USE_COUNT;
	rtc_busy = 0;
}

static struct file_operations rtc_fops = {
	rtc_lseek,
	NULL,		/* rtc_read */
	NULL,		/* rtc_write */
	NULL,		/* rtc_readdir */
	NULL,		/* rtc_select */
	rtc_ioctl,
	NULL,		/* rtc_mmap */
	rtc_open,
	rtc_release
};

static struct miscdevice rtc_dev = { SUN_MOSTEK_RTC_MINOR, "rtc", &rtc_fops };

#ifdef MODULE
int init_module(void)
#else
int rtc_init(void)
#endif
{
#ifdef MODULE
	register_symtab(0);
#endif
	misc_register(&rtc_dev);
	return 0;
}

#ifdef MODULE
void cleanup_module(void)
{
	misc_deregister(&rtc_dev);
}
#endif
