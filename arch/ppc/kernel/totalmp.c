/*
 * $Id: totalmp.c,v 1.3 1998-08-18 02:01:39 cort Exp $
 *
 * Support for Total Impact's TotalMP PowerPC accelerator board.
 *
 * Written by Cort Dougan (cort@cs.nmt.edu)
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version
 * 2 of the License, or (at your option) any later version.
 */

#include <linux/pci.h>
#include <linux/init.h>
#include <linux/openpic.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/mm.h>

#include <asm/io.h>

extern int totalmp_probe(void);

extern inline void openpic_writefield(volatile u_int *addr, u_int mask,
				      u_int field);
__initfunc(int totalmp_probe(void))
{
	struct pci_dev *dev;
	u32 val;
	unsigned long ctl_area, ctl_area_phys;
	
	/* it's pci card */
	if ( !pci_present() ) return -ENODEV;

	/* search for a MPIC.  For now, we assume
	 * only one TotalMP card installed. -- Cort
	 */
	for(dev=pci_devices; dev; dev=dev->next)
	{
		if ( (dev->vendor == PCI_VENDOR_ID_IBM)
		     && (dev->devfn == PCI_DEVICE_ID_IBM_MPIC) )
		{
			break;
		}
	}

	if ( !dev ) return -ENODEV;

	OpenPIC = (struct OpenPIC *)dev->base_address[0];
	openpic_init();

	/* put openpic in 8259-cascade mode -- Cort */
	openpic_writefield(&OpenPIC->Global.Global_Configuration0, 0, 0x20000000);
	/* set ipi to highest priority */
	openpic_writefield(&OpenPIC->Global._IPI_Vector_Priority[0].Reg, 0, 0x000f0000);

	/* allocate and remap the control area to be no-cache */
	ctl_area = __get_free_pages(GFP_ATOMIC, 1);
	ctl_area_phys = (unsigned long) virt_to_phys((void *)ctl_area);
	ctl_area = (unsigned long)ioremap(ctl_area, 0x2000);
	
	/* soft reset cpu 0 */
	openpic_writefield(&OpenPIC->Global._Processor_Initialization.Reg, 0, 0x1);

	/* wait for base address reg to change, signaling that cpu 0 is done */
#define wait_for() { 						\
	udelay(10); 						\
	pci_read_config_dword(dev, PCI_BASE_ADDRESS_0, &val); 	\
	if ( val != 0x77700000 ) 				\
	{ 							\
		printk("TotalMP: CPU0 did not respond\n"); 	\
		free_pages(ctl_area,1);	   			\
		return -ENODEV; 				\
	} }
	
	/* tell cpu0 where the control area is */
	pci_write_config_dword(dev, PCI_BASE_ADDRESS_0,
			       (~(dev->base_address[0])) >> 16);
	wait_for();
	pci_write_config_dword(dev, PCI_BASE_ADDRESS_0,
			       ((ulong)ctl_area & 0xff000000)>>20);
	wait_for();
	pci_write_config_dword(dev, PCI_BASE_ADDRESS_0,
			       ((ulong)ctl_area & 0x00ff0000)>>12);
	wait_for();
	pci_write_config_dword(dev, PCI_BASE_ADDRESS_0,
			       ((ulong)ctl_area & 0x0000ff00)>>4);
	wait_for();
	pci_write_config_dword(dev, PCI_BASE_ADDRESS_0,
			       ((ulong)ctl_area & 0x000000ff)<<4);
	wait_for();
#undef wait_for
	/* wait for cpu0 to "sign-on" */
	
	return 1;
}

