/* $Id: sunserial.c,v 1.48 1997-08-28 02:23:39 ecd Exp $
 * serial.c: Serial port driver infrastructure for the Sparc.
 *
 * Copyright (C) 1997  Eddie C. Dost  (ecd@skynet.be)
 */

#include <linux/config.h>
#include <linux/module.h>
#include <linux/errno.h>
#include <linux/tty.h>
#include <linux/serial.h>

#include <asm/oplib.h>

#include "sunserial.h"

static int nop_rs_init(void)
{
	printk("Oops: %s called\n", __FUNCTION__);
	return -ENODEV;
}

static void nop_rs_cons_hook(int chip, int out, int line)
{
	printk("Oops: %s called\n", __FUNCTION__);
}

static void nop_rs_kgdb_hook(int channel)
{
	printk("Oops: %s called\n", __FUNCTION__);
}

static void nop_rs_change_mouse_baud(int baud)
{
	printk("Oops: %s called\n", __FUNCTION__);
}

static int nop_rs_read_proc(char *page, char **start, off_t off, int count,
			    int *eof, void *data)
{
	printk("Oops: %s called\n", __FUNCTION__);
	return 0;
}


struct sunserial_operations rs_ops = {
	nop_rs_init,
	nop_rs_cons_hook,
	nop_rs_kgdb_hook,
	nop_rs_change_mouse_baud,
	nop_rs_read_proc
};

int rs_init(void)
{
	return rs_ops.rs_init();
}

void rs_cons_hook(int chip, int out, int line)
{
	rs_ops.rs_cons_hook(chip, out, line);
}

void rs_kgdb_hook(int channel)
{
	rs_ops.rs_kgdb_hook(channel);
}

void rs_change_mouse_baud(int baud)
{
	rs_ops.rs_change_mouse_baud(baud);
}

int rs_read_proc(char *page, char **start, off_t off, int count,
		 int *eof, void *data)
{
	return rs_ops.rs_read_proc(page, start, off, count, eof, data);
}

int register_serial(struct serial_struct *req)
{
	return -1;
}

void unregister_serial(int line)
{
}

extern unsigned long zs_probe(unsigned long);
extern unsigned long su_probe(unsigned long);

unsigned long
sun_serial_setup(unsigned long memory_start)
{
	/* probe for controllers. */
	memory_start = zs_probe(memory_start);
	if (rs_ops.rs_init != nop_rs_init)
		return memory_start;
	memory_start = su_probe(memory_start);
	if (rs_ops.rs_init != nop_rs_init)
		return memory_start;

	prom_printf("No serial devices found, bailing out.\n");
	prom_halt();
	return memory_start;
}
