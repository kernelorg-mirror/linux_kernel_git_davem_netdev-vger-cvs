/*
 * $Id$
 *
 * Code to deal with the PReP residual data.
 *
 * Written by: Cort Dougan (cort@cs.nmt.edu)
 */

#include <linux/config.h>
#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/stddef.h>
#include <linux/unistd.h>
#include <linux/ptrace.h>
#include <linux/malloc.h>
#include <linux/user.h>
#include <linux/a.out.h>
#include <linux/tty.h>
#include <linux/major.h>
#include <linux/interrupt.h>
#include <linux/reboot.h>
#include <linux/init.h>
#include <linux/blk.h>
#include <linux/ioport.h>
#include <linux/pci.h>

#include <asm/mmu.h>
#include <asm/processor.h>
#include <asm/residual.h>
#include <asm/io.h>
#include <asm/pgtable.h>
#include <asm/ide.h>
#include <asm/pnp.h>


/*
 * Spit out some info about residual data
 */
void print_residual_device_info(void)
{
	int i;
	union _PnP_TAG_PACKET *pnp_packet;
	
	/* make sure we have residual data first */
	if ( res.ResidualLength == 0 )
		return;
	
	printk("Residual: %ld devices\n", res.ActualNumDevices);
	for ( i = 0;
	      i < res.ActualNumDevices ;
	      i++ )
	{
		/*
		 * pci devices
		 */
		if ( res.Devices[i].DeviceId.BusId == PCIDEVICE )
		{
			printk("PCI Device:");
			printk(" id %08lx %s %s",
			       res.Devices[i].DeviceId.DevId,
			       pci_strvendor(res.Devices[i].DeviceId.DevId>>16),
			       pci_strdev(res.Devices[i].DeviceId.DevId>>16,
					  res.Devices[i].DeviceId.DevId&0xffff)
				);
#if 0
			pnp_packet = (union _PnP_TAG_PACKET *)
				&res.DevicePnPHeap[res.Devices[i].AllocatedOffset];
			for (; pnp_packet->S1_Pack.Tag != DF_END_TAG; pnp_packet++ )
			{
				if ( (pnp_packet->S1_Pack.Tag == S4_Packet) ||
				     (pnp_packet->S1_Pack.Tag == S4_Packet_flags) )
					printk("irq %04x %04x",
					       pnp_packet->S4_Pack.IRQMask[0],
					       pnp_packet->S4_Pack.IRQMask[1]);
			}
#endif			
			printk("\n");
		}
		/*
		 * isa devices
		 */
		if ( res.Devices[i].DeviceId.BusId == ISADEVICE )
		{
			printk("ISA Device: basetype: %d subtype: %d slot %d devnr %d",
			       res.Devices[i].DeviceId.BaseType,
			       res.Devices[i].DeviceId.SubType,
			       res.Devices[i].BusAccess.ISAAccess.SlotNumber,
			       res.Devices[i].BusAccess.ISAAccess.LogicalDevNumber
			       );
			printk("\n");
		}		
		/*
		 * eisa devices
		 */
		if ( res.Devices[i].DeviceId.BusId == EISADEVICE )
		{
			printk("EISA Device: basetype: %d subtype: %d",
			       res.Devices[i].DeviceId.BaseType,
			       res.Devices[i].DeviceId.SubType);
			printk("\n");
		}		
		/*
		 * proc bus devices
		 */
		if ( res.Devices[i].DeviceId.BusId == PROCESSORDEVICE )
		{
			printk("ProcBus Device: basetype: %d subtype: %d",
			       res.Devices[i].DeviceId.BaseType,
			       res.Devices[i].DeviceId.SubType);
			printk("\n");
		}		
		/*
		 * pnp devices
		 */
		if ( res.Devices[i].DeviceId.BusId == PNPISADEVICE )
		{
			printk("PnP Device: basetype: %d subtype: %d",
			       res.Devices[i].DeviceId.BaseType,
			       res.Devices[i].DeviceId.SubType);
			printk("\n");
		}		
	}
}






