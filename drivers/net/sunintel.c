/* 
 * intel.c: Linux/Sparc/Intel driver
 *
 * Sources:
 *  sunlance.c
 *
 * NOTES:
 *   First of all, this is just the framework for the driver,
 *   the core is not written yet.
 *   Currently supports only the onboard ie for the sun4/260
 */

#include <linux/config.h>
#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/types.h>
#include <linux/fcntl.h>
#include <linux/interrupt.h>
#include <linux/ptrace.h>
#include <linux/ioport.h>
#include <linux/in.h>
#include <linux/malloc.h>
#include <linux/string.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/vmalloc.h>
#include <asm/system.h>
#include <asm/bitops.h>
#include <asm/io.h>
#include <asm/dma.h>
#include <asm/pgtable.h>
#include <linux/errno.h>
#include <asm/byteorder.h>	/* Used by the checksum routines */
#include <asm/sun4paddr.h> /* since we are sun4 only */

/* Used for the temporal inet entries and routing */
#include <linux/socket.h>
#include <linux/route.h>

#include <asm/idprom.h>
#include <asm/sbus.h>
#include <asm/openprom.h>
#include <asm/oplib.h>
#include <asm/auxio.h>		/* For tpe-link-test? setting */
#include <asm/irq.h>

#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/skbuff.h>

#include <asm/idprom.h>
#include <asm/machines.h>
#include <asm/psr.h>

__initfunc(int sparc_intel_probe (struct device *dev))
{
	static int called = 0;
	int i;
	unsigned int x;
	
	if(called)
		return ENODEV;
	called++;

	if (idprom->id_machtype == (SM_SUN4|SM_4_260)) {
		printk ("%s: Intel 82586 ", dev->name);

		for (i = 0; i < 6; i++)
			printk ("%2.2x%c", dev->dev_addr[i] = idprom->id_ethaddr[i], i == 5 ? ' ': ':');
		printk("\n");

	  /*
	    alloc io area
	    alloc mem area
	    setup:
	       iscp
	       scb
	       scp
	       buffers
	    
	    clear memory
	    ?
	    */

	}
	return ENODEV;
}
