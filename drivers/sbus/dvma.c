/* dvma.c:  Routines that are used to access DMA on the Sparc SBus.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/openprom.h>
#include <asm/io.h>
#include <asm/dma.h>
#include <asm/sbus.h>
#include <asm/vaddrs.h>

struct Linux_SBus_DMA Sparc_DMA;

extern struct linux_sbus Linux_SBus;

/* Print out the current values in the DMA control registers */
void
dump_dma_regs(struct sparc_dma_registers *dma_regs)
{
  printk("DMA control register %08lx  st_addr %08lx cnt %08lx dma_test %08lx\n",
	 dma_regs->cond_reg,
	 (unsigned long) dma_regs->st_addr,
	 (unsigned long) dma_regs->cnt,
	 (unsigned long) dma_regs->dma_test);
  return;
}


/* Probe the SBus DMA module */
unsigned long
probe_dma(unsigned long mem_start)
{
	struct linux_sbus_device *this_dev;

	Sparc_DMA.SBus_dev = 0;
	for(this_dev=Linux_SBus.devices; this_dev->next!=0; this_dev=this_dev->next) {
		if(strcmp(this_dev->prom_name, "dma")==0) {
			Sparc_DMA.SBus_dev = this_dev;
			break;
		}
	}

	if(Sparc_DMA.SBus_dev==0) {
		printk("Grrr:  I could not find the DMA device in the LINUX SBUS device tree\n");
		printk("Cannot continue, halting...\n");
		prom_halt();
	}

	printk("Sparc DMA: ");

	/* The constant PAGE_SIZE that is passed to sparc_alloc_io makes the
	 * routine only alloc 1 page, that was what the original code did
	 */
	prom_apply_sbus_ranges(Sparc_DMA.SBus_dev->reg_addrs, 0x1);
	Sparc_DMA.DMA_regs = (struct sparc_dma_registers *)
		sparc_alloc_io (Sparc_DMA.SBus_dev->reg_addrs[0].phys_addr, 0,
				PAGE_SIZE, "dma", 0x0, 0x0);

	Sparc_DMA.node = Sparc_DMA.SBus_dev->prom_node;
	Sparc_DMA.dma_running=0;   /* Not enabled as of yet */
	switch((Sparc_DMA.DMA_regs->cond_reg)&DMA_DEVICE_ID) {
	case DMA_VERS0:
		Sparc_DMA.dma_rev=0;
		printk("Revision 0 ");
		break;
	case DMA_VERS1:
		Sparc_DMA.dma_rev=1;
		printk("Revision 1 ");
		break;
	case DMA_VERS2:
		Sparc_DMA.dma_rev=2;
		printk("Revision 2 ");
		break;
	case DMA_VERSPLUS:
		Sparc_DMA.dma_rev=3;
		printk("Revision 1 PLUS ");
		break;
	default:
		printk("\nGrrr: Could not determine DMA revision!\n");
		printk("Cannot continue, halting...\n");
		prom_halt();
		break;
	}

	printk("\n");

/*	dump_dma_regs(Sparc_DMA.DMA_regs); */
/*	printk("Done probing DMA\n"); */
	return mem_start;
}

/* Initiate a Sparc DMA transfer */
void
sparc_dma_init_transfer(struct sparc_dma_registers *dma_regs,
			unsigned long start_address,
			int num_bytes, int direction)
{
	return;
}

/* Handle a DMA interrupt */
int
sparc_dma_interrupt(struct sparc_dma_registers *dma_regs)
{
	return -1;
}
