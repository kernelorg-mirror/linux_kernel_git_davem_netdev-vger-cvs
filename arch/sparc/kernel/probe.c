/* probe.c: Preliminary device tree probing routines...
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/string.h>
#include <asm/vac-ops.h>
#include <asm/io.h>
#include <asm/vaddrs.h>
#include <asm/param.h>
#include <asm/timer.h>
#include <asm/system.h>

/* #define DEBUG_PROBING */

int first_descent;

/* Cpu-type information and manufacturer strings */

struct cpu_iu_info {
  int psr_impl;
  int psr_vers;
  char* cpu_name;   /* should be enough I hope... */
};

struct cpu_fp_info {
  int psr_impl;
  int fp_vers;
  char* fp_name;
};

struct cpu_fp_info linux_sparc_fpu[] = {
  { 0, 0, "Fujitsu MB86910 or Weitek WTL1164/5"},
  { 0, 1, "Fujitsu MB86911 or Weitek WTL1164/5 or LSI L64831"},
  { 0, 2, "LSI Logic L64802 or Texas Instruments ACT8847"},
  { 0, 3, "Weitek WTL3170/2"},
  { 0, 4, "Lsi Logic/Meiko L64804 or compatible"}, /* SPARCstation-5 */
  { 0, 5, "reserved"},
  { 0, 6, "reserved"},
  { 0, 7, "No FPU"},
  { 1, 0, "Lsi Logic L64812 or Texas Instruments ACT8847"},
  { 1, 1, "Lsi Logic L64814"},
  { 1, 2, "Texas Instruments TMS390-C602A"},
  { 1, 3, "Weitek WTL3171"},
  { 1, 4, "reserved"},
  { 1, 5, "reserved"},
  { 1, 6, "reserved"},
  { 1, 7, "No FPU"},
  { 2, 0, "BIT B5010 or B5110/20 or B5210"},
  { 2, 1, "reserved"},
  { 2, 2, "reserved"},
  { 2, 3, "reserved"},
  { 2, 4,  "reserved"},
  { 2, 5, "reserved"},
  { 2, 6, "reserved"},
  { 2, 7, "No FPU"},
  { 4, 4, "TI SparcClassic FPU (badname)"},
  { 5, 0, "Matsushita MN10501"},
  { 5, 1, "reserved"},
  { 5, 2, "reserved"},
  { 5, 3, "reserved"},
  { 5, 4, "reserved"},
  { 5, 5, "reserved"},
  { 5, 6, "reserved"},
  { 5, 7, "No FPU"},
};

#define NSPARCFPU  (sizeof(linux_sparc_fpu)/sizeof(struct cpu_fp_info))

struct cpu_iu_info linux_sparc_chips[] = {
  { 0, 0, "Fujitsu Microelectronics, Inc. - MB86900/1A or LSI L64831"},
  { 0, 4, "Fujitsu Microelectronics, Inc. - MB86904"}, /* borned STP1012PGA */
  { 1, 0, "Cypress CY7C601"},
  { 1, 1, "LSI Logic Corporation - L64811"},
  { 1, 3, "Cypress CY7C611"},
  { 2, 0, "Bipolar Integrated Technology - B5010"},
  { 3, 0, "LSI Logic Corporation - unknown-type"},
  { 4, 0, "Texas Instruments, Inc. - unknown"},
  { 4, 1, "Texas Instruments, Inc. - Sparc Classic"}, /* borned STP1010TAB-50*/
  { 4, 2, "Texas Instruments, Inc. - unknown"},
  { 4, 3, "Texas Instruments, Inc. - unknown"},
  { 4, 4, "Texas Instruments, Inc. - unknown"},
  { 4, 5, "Texas Instruments, Inc. - unknown"},
  { 5, 0, "Matsushita - MN10501"},
  { 6, 0, "Philips Corporation - unknown"},
  { 7, 0, "Harvest VLSI Design Center, Inc. - unknown"},
  { 8, 0, "Systems and Processes Engineering Corporation (SPEC)"},
  { 9, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xa, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xb, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xc, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xd, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xe, 0, "UNKNOWN CPU-VENDOR/TYPE"},
  { 0xf, 0, "UNKNOWN CPU-VENDOR/TYPE"},
};

#define NSPARCCHIPS  (sizeof(linux_sparc_chips)/sizeof(struct cpu_iu_info))

char *sparc_cpu_type = "cpu-oops";
char *sparc_fpu_type = "fpu-oops";

/* various Virtual Address Cache parameters we find at boot time... */

extern int vac_size, vac_linesize, vac_do_hw_vac_flushes;
extern int vac_entries_per_context, vac_entries_per_segment;
extern int vac_entries_per_page;

extern int find_vac_size(void);
extern int find_vac_linesize(void);
extern int find_vac_hwflushes(void);

static int find_mmu_num_contexts(int cpu)
{
	int nctx;

	if((nctx = prom_getint(cpu, "mmu-nctx")) == 0xdeadbeef) {
		/* I do not use prom_getint_default() in order to print the warning. */
		printk("Cannot figure out the number of contexts, defaults to 8\n");
		return 8;   /* Will work anyway, only slower :-) */
	}

	return nctx;
}

void
probe_cpu(void)
{
  register int psr_impl=0;
  register int psr_vers = 0;
  register int fpu_vers = 0;
  register int i = 0;
  unsigned int tmp_fsr;
  unsigned int a;

  a = (unsigned int) &tmp_fsr;
  a++;   /* GCC grrr... */

  __asm__("rd %%psr, %0\n\t"
	  "mov %0, %1\n\t"
	  "srl %0, 28, %0\n\t"
	  "srl %1, 24, %1\n\t"
	  "and %0, 0xf, %0\n\t"
	  "and %1, 0xf, %1\n\t" :
	  "=r" (psr_impl),
	  "=r" (psr_vers) :
	  "0" (psr_impl),
	  "1" (psr_vers));


  __asm__("st %%fsr, %1\n\t"
	  "ld %1, %0\n\t"
	  "srl %0, 17, %0\n\t"
	  "and %0, 0x7, %0\n\t" :
	  "=r" (fpu_vers),
	  "=m" (tmp_fsr) :
	  "0" (fpu_vers),
	  "1" (tmp_fsr));

#if 0 /* Only for debugging */
  printk("fpu_vers: %d ", fpu_vers);
  printk("psr_impl: %d ", psr_impl);
  printk("psr_vers: %d \n\n", psr_vers);
#endif

  for(i = 0; i<NSPARCCHIPS; i++)
    {
      if(linux_sparc_chips[i].psr_impl == psr_impl)
	if(linux_sparc_chips[i].psr_vers == psr_vers)
	  {
	    sparc_cpu_type = linux_sparc_chips[i].cpu_name;
	    break;
	  }
    }

  if(i==NSPARCCHIPS)
    {
      printk("No CPU type! You lose\n");
      printk("DEBUG: psr.impl = 0x%x   psr.vers = 0x%x\n", psr_impl, 
	     psr_vers);
      printk("Send this information and the type of SUN and CPU/FPU type you have\n");
      printk("to davem@caip.rutgers.edu so that this can be fixed.\n");
      printk("halting...\n\r\n");
      halt();
    }

  for(i = 0; i<NSPARCFPU; i++)
    {
      if(linux_sparc_fpu[i].psr_impl == psr_impl)
	if(linux_sparc_fpu[i].fp_vers == fpu_vers)
	  {
	    sparc_fpu_type = linux_sparc_fpu[i].fp_name;
	    break;
	  }
    }

  if(i == NSPARCFPU)
    {
      printk("No FPU type! You don't completely lose though...\n");
      printk("DEBUG: psr.impl = 0x%x  fsr.vers = 0x%x\n", psr_impl, fpu_vers);
      printk("Send this information and the type of SUN and CPU/FPU type you have\n");
      printk("to davem@caip.rutgers.edu so that this can be fixed.\n");
      sparc_fpu_type = linux_sparc_fpu[31].fp_name;
    }

  printk("CPU: %s \n", sparc_cpu_type);
  printk("FPU: %s \n", sparc_fpu_type);

  return;
}

void
probe_vac(void)
{


  register unsigned int x,y;

  vac_size = find_vac_size();
  vac_linesize = find_vac_linesize();
  vac_do_hw_vac_flushes = find_vac_hwflushes();

  /* Calculate various constants that make the cache-flushing code
   * mode speedy.
   */

  vac_entries_per_segment = vac_entries_per_context = vac_size >> 12;

  for(x=0,y=vac_linesize; ((1<<x)<y); x++);
  if((1<<x) != vac_linesize) printk("Warning BOGUS VAC linesize 0x%x",
				    vac_size);

  vac_entries_per_page = x;

  printk("Sparc VAC cache: Size=%d bytes  Line-Size=%d bytes ... ", vac_size,
	 vac_linesize);

  /* Here we want to 'invalidate' all the software VAC "tags"
   * just in case there is garbage in there. Then we enable it.
   */

  for(x=0x80000000, y=(x+vac_size); x<y; x+=vac_linesize)
    __asm__("sta %0, [%1] %2" : : "r" (0), "r" (x), "n" (0x2));

  x=enable_vac();
  printk("ENABLED\n");

  return;
}

void
probe_mmu(int prom_node_cpu)
{
	if(sparc_cpu_model == sun4m) {
		/* Any Reference MMU derivate should be handled here, hopefuly. */
		num_segmaps = 0;
		num_contexts = find_mmu_num_contexts(prom_node_cpu);

		printk("MMU contexts: %d\n", num_contexts);
	} else {
		/* A sun4, sun4c. */

		num_segmaps = prom_getint_default(prom_node_cpu, "mmu-npmg", 128);
		num_contexts = find_mmu_num_contexts(prom_node_cpu);

		printk("MMU segmaps: %d     MMU contexts: %d\n", num_segmaps,
		       num_contexts);
	}


	return;
}

void
probe_clock(int fchild)
{
  register int node, type;
  register char *node_str;
  register unsigned int phys_addr;

  /* This will basically traverse the node-tree of the prom to see
   * which timer chip is on this machine.
   */

  if(sparc_cpu_model == sun4c) {
	  type = 0;
	  for(node = fchild ; ; ) {
		  node_str = prom_getstr(node, "model");
		  if(strcmp(node_str, "mk48t02") == 0) {
			  type = 2;
			  break;
		  }

		  if(strcmp(node_str, "mk48t08") == 0) {
			  type = 8;
			  break;
		  }

		  node = prom_nextnode(node);
		  if(node == fchild || node == 0) {
			  printk("Aieee, could not find timer chip type\n");
			  return;
		  }
	  }

	  printk("Mostek %s\n", node_str);

	  /* Map the Timer chip, this is implemented in hardware inside
	   * the cache chip on the sun4c.
	   */
	  sparc_alloc_io ((char *) SUN4C_TIMER_PHYSADDR, (char *) TIMER_VADDR,
			  sizeof (*SUN4C_TIMER_STRUCT), "timer");

	  /* Have the level 10 timer tick at 100HZ.  We don't touch the
	   * level 14 timer limit since we are letting the prom handle
	   * them until we have a real console driver so L1-A works.
	   */
	  SUN4C_TIMER_STRUCT->timer_limit10 = (((1000000/HZ) + 1) << 10);

	  /* Map in the clock, but be careful!  This is also where the
	   * eeprom lives.  We make these pages read-only, simply because
	   * we want to protect ourselves from random things being written
	   * into the eeprom.  For instance you could accidently change the
	   * cpu-type and/or ethernet address in the eeprom area, not good.
	   */


  } else {
	  /* Aurora has two counters at levels 0x0F and 0x0E. Which is which?   */
	  /* Galaxy and Campus-2 follows the same scheme, probably all sun4m's  */
	  /* are the same here. --P3                                            */
	  unsigned base0, base1, leng0, leng1;
	  struct linux_prom_addr bufa[2];
	  struct linux_prom_ranges bufr[1];
	  int obio_node, cnt_node;

	  if((obio_node = find_node (first_descent, "obio")) == 0 ||
	     (node = prom_nextchild (obio_node)) == 0 ||
	     (cnt_node = find_node (node, "counter")) == 0) {
		  printk ("Cannot find /obio/counter node\n");
		  prom_halt ();
	  }
	  if(prom_proplen(obio_node, "ranges") != sizeof(bufr)) {
		  printk ("Cannot read obio address range\n");
		  prom_halt ();
	  }
	  prom_getprop(obio_node, "ranges", bufr, sizeof(bufr));

	  if(prom_proplen(cnt_node, "reg") != sizeof(bufa)) {
		  printk ("Cannot read counter addresses\n");
		  prom_halt ();
	  }
	  prom_getprop(cnt_node, "reg", bufa, sizeof(bufa));

	  /* I ignore space here. This is valid for Aurora but will fail   */
	  /* on Campus-2 and other true MBus systems with 36 bit address.  */
	  /* Probably sparc_alloc_io() needs other interface?  --P3        */
	  base0 = bufr[0].ot_parent_base | bufa[0].oa_base;
	  leng0 = bufa[0].oa_size;
	  base1 = bufr[0].ot_parent_base | bufa[1].oa_base;
	  leng1 = bufa[1].oa_size;

          printk("Mapping counter phys=0x%x virt=0x%x", base0, TIMER_VADDR);

          sparc_alloc_io (base0, (void*)TIMER_VADDR, leng0, "timer0");
	  /* Cannot map them both in one page, they are too sparse. */
	  /* sparc_alloc_io (base1, TIMER_VADDR+0x1000, leng1, "timer1"); */

          printk(" counter mapped, setting\n");

          ((struct sun4m_timer_info *)TIMER_VADDR)->timer_limit =
		  ((1000000/HZ << 10) & SUN4M_PRM_CNT_LVALUE);   /* 0x9c4000 */
          printk("Counter set\n");
  }

  return;
}


extern unsigned long probe_memory(void);
extern struct sparc_phys_banks sp_banks[SPARC_PHYS_BANKS];
unsigned int phys_bytes_of_ram, end_of_phys_memory;
extern unsigned long probe_sbus(int, unsigned long);
extern void probe_mbus(void);

#define AUXIO_IOADDR  0xf7400000

unsigned long
probe_devices(unsigned long mem_start)
{
  register int nd, i, eeprom_node, prom_node_cpu;
  register char* str;

  printk("Mapping in auxiliary IO register.\n");
  sparc_alloc_io((char *) AUXIO_IOADDR, (char *) AUXIO_VADDR, 0x4, "auxio");

  printk("PROBING DEVICES:\n");

  nd = prom_node_root;
  str = prom_getstr(nd, "device_type");
  if(strcmp(str, "cpu") == 0) {
    printk("Found CPU root prom device tree node.\n");
  } else {
    int scan;
    scan = prom_nextchild(nd);
    nd = 0;
    while((scan = prom_nextnode(scan)) != 0) {
      str = prom_getstr(scan, "device_type");
      if(strcmp(str, "cpu") == 0) {
        if(nd != 0) {
          printk("Several CPUs, cannot continue.\n");
          halt();
        }
        nd = scan;
      }
    };
    if(nd == 0) {
      printk("CPU not found, cannot continue.\n");
      halt();
    }
    printk("Found one CPU prom device tree node.\n");
  };
  prom_node_cpu = nd;

#ifdef DEBUG_PROBING
  printk("String address for d_type: 0x%x\n", (unsigned int) str);
  printk("str[0] = %c  str[1] = %c  str[2] = %c \n", str[0], str[1], str[2]);
#endif

  str = prom_getstr(nd, "name");

#ifdef DEBUG_PROBING
  printk("String address for name: 0x%x\n", (unsigned int) str);
  printk("str[0] = %c  str[1] = %c  str[2] = %c \n", str[0], str[1], str[2]);
#endif

  printk("Name: %s \n", str);

  first_descent = nd = prom_nextchild(prom_node_root);

/* Ok, here will go a call to each specific device probe. We can
 * call these now that we have the 'root' node and the child of
 * this node to send to the routines. ORDER IS IMPORTANT!
 */

  probe_cpu();
  if(sparc_cpu_model == sun4c) probe_vac();
  if(sparc_cpu_model != sun4c) probe_mbus();
  probe_mmu(prom_node_cpu);
  phys_bytes_of_ram = probe_memory();

  printk("Physical Memory: %d bytes\n", (int) phys_bytes_of_ram);
  for(i=0; sp_banks[i].num_bytes != 0; i++) {
    printk("Bank %d:  base 0x%x  bytes %d\n", i,
	   (unsigned int) sp_banks[i].base_addr, 
	   (int) sp_banks[i].num_bytes);
    end_of_phys_memory = sp_banks[i].base_addr + sp_banks[i].num_bytes;
  }

  while((nd = prom_nextnode(nd)) != 0) {
    char *name = prom_getstr (nd, "name");

    if (strcmp(name, "eeprom") == 0) {
      eeprom_node=nd;
    }
  };

  printk("\nProbing SBUS:\n");
  mem_start = probe_sbus(first_descent, mem_start);

  return mem_start;
}
