/* sbus.c:  SBus support routines.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/system.h>
#include <asm/oplib.h>
#include <asm/sbus.h>
#include <asm/dma.h>

struct linux_sbus Linux_SBus;   /* Support one SBus for now. */
static char lbuf[128];

extern unsigned long probe_esp(int, unsigned long);

/* We call this for each SBus device, and fill the structure based
 * upon the prom device tree.  We return the start of memory after
 * the things we have allocated.
 */
unsigned long
fill_sbus_device(int nd, struct linux_sbus_device *sbus_dev, unsigned long mem_start)
{
  int grrr, len;
  unsigned long dev_base_addr, base;

  sbus_dev->prom_node = nd;
  prom_getstring(nd, "name", lbuf, sizeof(lbuf));
  sbus_dev->prom_name = (char *) mem_start;
  mem_start += (unsigned long) strlen(lbuf);
  strcpy(sbus_dev->prom_name, lbuf);

  dev_base_addr = prom_getint(nd, "address");
  if(dev_base_addr != -1) {
    sbus_dev->sbus_addr = dev_base_addr;
  }

  len = prom_getproperty(nd, "reg", (void *) sbus_dev->reg_addrs,
			 sizeof(sbus_dev->reg_addrs));
  if(len%sizeof(struct linux_prom_registers)) {
    printk("WHOOPS:  proplen for %s was %d, need multiple of %d\n",
	   sbus_dev->prom_name, len, (int) sizeof(struct linux_prom_registers));
    printk("Halting...\n");
    prom_halt();
  }
  sbus_dev->num_registers = (len/sizeof(struct linux_prom_registers));

  base = (unsigned long) sbus_dev->reg_addrs[0].phys_addr;
  if(base>=SUN_SBUS_BVADDR) {  /* Ahh, we can determine the slot and offset */
    sbus_dev->slot = sbus_dev_slot(base);
    sbus_dev->offset = sbus_dev_offset(base);
  } else {   /* Grrr, gotta do calculations to fix things up */
    sbus_dev->slot = sbus_dev->reg_addrs[0].which_io;
    sbus_dev->offset = base;
    sbus_dev->reg_addrs[0].phys_addr = 
      (char *) sbus_devaddr(sbus_dev->slot, base);
    for(grrr=1; grrr<sbus_dev->num_registers; grrr++)
      {
	base = (unsigned long) sbus_dev->reg_addrs[grrr].phys_addr;
	sbus_dev->reg_addrs[grrr].phys_addr = (char *) 
	  sbus_devaddr(sbus_dev->slot, base);
      }
    /* That surely sucked */
  }
  sbus_dev->sbus_addr = (unsigned long) sbus_dev->reg_addrs[0].phys_addr;

  if(len>(sizeof(struct linux_prom_registers)*PROMREG_MAX)) {
    printk("WHOOPS:  I got too many register addresses for %s  len=%d\n",
	   sbus_dev->prom_name, len);
    printk("Trying to continue\n");
  }

  len = prom_getproperty(nd, "address", (void *) sbus_dev->sbus_vaddrs,
			 sizeof(sbus_dev->sbus_vaddrs));
  if(len == -1) len=0;
  if(len&3) {
    printk("Grrr, I didn't get a multiple of 4 proplen for device %s got %d\n",
	   sbus_dev->prom_name, len);
    len=0;
  }
  sbus_dev->num_vaddrs = (len/4);
  
  len = prom_getproperty(nd, "intr", (void *)sbus_dev->irqs,
			 sizeof(sbus_dev->irqs));
  if (len == -1) len=0;
  if (len&7) {
    printk("Grrr, I didn't get a multiple of 8 proplen for device %s got %d\n",
	   sbus_dev->prom_name, len);
    len=0;
  }
  sbus_dev->num_irqs=(len/8);
  /* Grrr, V3 prom tries to be efficient */
  for(len=0; len<sbus_dev->num_irqs; len++) {
	  sbus_dev->irqs[len].pri &= 0xf;
  }
  if(sbus_dev->num_irqs == 0) sbus_dev->irqs[0].pri=0;

  printk("Found %s at SBUS slot %d offset %08lx irq-level %d\n",
	 sbus_dev->prom_name, sbus_dev->slot, sbus_dev->offset,
	 sbus_dev->irqs[0].pri);
#if 0
  if (!strcmp (sbus_dev->prom_name, "le")){
      printk ("Calling lance_init\n");
      mem_start = lance_init (mem_start, sbus_dev, 0);
      printk ("Back from lance init\n");
  }
#endif

#if 0
  printk("Base address %08lx\n", sbus_dev->sbus_addr);
  printk("REGISTERS: Probed %d register(s)\n", sbus_dev->num_registers);
  for(len=0; len<sbus_dev->num_registers; len++) {
    printk("Register %d at address %08lx IO-space %d size %d bytes %d words\n",
	   (int) len, (unsigned long) sbus_dev->reg_addrs[len].phys_addr,
	   sbus_dev->reg_addrs[len].which_io, sbus_dev->reg_addrs[len].reg_size,
	   (sbus_dev->reg_addrs[len].reg_size/4));
  }
#endif

  return mem_start;
}

/* This routine gets called from probe_devices() to scan the SBus
 * device tree.  It gets passed the PROM tree node which is the
 * child of the root-cpu tree.  Currently it just prints out the
 * devices found on the bus, then calls probe_esp() for the ESP
 * SCSI node.  We return the start of memory after all the kernel
 * static allocations.
 */
unsigned long
probe_sbus(int cpu_child_node, unsigned long mem_start)
{
  register int nd, espnd=0;
  unsigned int sbus_clock;
  struct linux_sbus_device *this_dev;

  if((nd = prom_searchsiblings(cpu_child_node, "sbus")) == 0) {
	  if((nd = prom_searchsiblings(cpu_child_node, "iommu")) == 0 ||
	     (nd = prom_getchild(nd)) == 0 ||
	     (nd = prom_searchsiblings(nd, "sbus")) == 0)
	  {
		  /* No reason to run further - the data access trap will occur. */
		  printk("sbus not found, halting\n");
		  prom_halt();
	  }
  }

  sbus_clock = prom_getint(nd, "clock-frequency");
  if(sbus_clock==-1) sbus_clock = (25*1000*1000);
  printk("SBUS Clock %d.%d MHz\n", (int) ((sbus_clock/1000)/1000),
	 (int) (((sbus_clock/1000)%1000 != 0) ? 
		(((sbus_clock/1000)%1000) + 1000) : 0));

  /* For now we only handle one SBus. */
  prom_getstring(nd, "name", lbuf, sizeof(lbuf));
  Linux_SBus.prom_node = nd;
  Linux_SBus.prom_name = (char *) mem_start;
  mem_start += (unsigned long) strlen(lbuf)+1;
  strcpy(Linux_SBus.prom_name, lbuf);
  Linux_SBus.clock_freq = sbus_clock;

  nd = prom_getchild(nd);

  mem_start = STRUCT_ALIGN(mem_start);
  Linux_SBus.devices = (struct linux_sbus_device *) (mem_start);
  mem_start += (unsigned long) sizeof(struct linux_sbus_device);

  this_dev = Linux_SBus.devices;
  this_dev->next = 0;

  mem_start = fill_sbus_device(nd, this_dev, mem_start);

  if(strcmp(lbuf, "esp") == 0) {
    espnd = nd;
  };

  while((nd = prom_getsibling(nd)) != 0) {
    mem_start = STRUCT_ALIGN(mem_start);
    this_dev->next = (struct linux_sbus_device *) mem_start;
    mem_start += (unsigned long) sizeof(struct linux_sbus_device);
    this_dev=this_dev->next;
    this_dev->next=0;

    mem_start = fill_sbus_device(nd, this_dev, mem_start);

    if(strcmp(lbuf, "esp") == 0) {
      espnd = nd;
    };
  };

  if(sparc_cpu_model == sun4c) {
	  mem_start = probe_dma(mem_start);

	  mem_start = probe_esp(espnd, mem_start);
  }

  return STRUCT_ALIGN(mem_start);  /* I take no chances ;) */
}
