/* probe.c: Preliminary device tree probing routines...
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/sched.h>
#include <linux/string.h>

#include <asm/oplib.h>
#include <asm/vac-ops.h>
#include <asm/idprom.h>
#include <asm/io.h>
#include <asm/vaddrs.h>
#include <asm/param.h>
#include <asm/timer.h>
#include <asm/mostek.h>
#include <asm/auxio.h>
#include <asm/system.h>
#include <asm/mbus.h>

/* #define DEBUG_PROBING */

/* XXX Grrr, this stuff should have it's own file, only generic stuff goes
 * XXX here.  Possibly clock.c and timer.c?
 */
enum sparc_clock_type sp_clock_typ;
struct mostek48t02 *mstk48t02_regs;
struct mostek48t08 *mstk48t08_regs;
volatile unsigned int *master_l10_limit = 0;
struct sun4m_timer_regs *sun4m_timers;

static char node_str[128];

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

/* In order to get the fpu type correct, you need to take the IDPROM's
 * machine type value into consideration too.  I will fix this.
 */
struct cpu_fp_info linux_sparc_fpu[] = {
  { 0, 0, "Fujitsu MB86910 or Weitek WTL1164/5"},
  { 0, 1, "Fujitsu MB86911 or Weitek WTL1164/5 or LSI L64831"},
  { 0, 2, "LSI Logic L64802 or Texas Instruments ACT8847"},
  /* SparcStation SLC, SparcStation1 */
  { 0, 3, "Weitek WTL3170/2"},
  /* SPARCstation-5 */
  { 0, 4, "Lsi Logic/Meiko L64804 or compatible"},
  { 0, 5, "reserved"},
  { 0, 6, "reserved"},
  { 0, 7, "No FPU"},
  { 1, 0, "Lsi Logic L64812 or Texas Instruments ACT8847"},
  { 1, 1, "Lsi Logic L64814"},
  { 1, 2, "Texas Instruments TMS390-C602A"},
  { 1, 3, "Weitek WTL3171 or LSI Logic L64831 combined IU/FPU"},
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
  /* SparcClassic */
  { 4, 4, "TI MicroSparc on chip FPU"},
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
  /* Sun4/100, 4/200, SLC */
  { 0, 0, "Fujitsu  MB86900/1A or LSI L64831 SparcKIT-40"},
  /* borned STP1012PGA */
  { 0, 4, "Fujitsu  MB86904"},
  /* SparcStation2, SparcServer 490 & 690 */
  { 1, 0, "Cypress/ROSS CY7C601"},
  /* SparcStation2 */
  { 1, 1, "LSI Logic Corporation - L64811"},
  /* Embedded controller */
  { 1, 3, "Cypress/ROSS CY7C611"},
  /* ECL Implementation, CRAY S-MP Supercomputer... AIEEE! */
  /* Someone please write the code to support this beast! ;) */
  { 2, 0, "Bipolar Integrated Technology - B5010"},
  { 3, 0, "LSI Logic Corporation - unknown-type"},
  { 4, 0, "Texas Instruments, Inc. - unknown"},
  /* SparcClassic  --  borned STP1010TAB-50*/
  { 4, 1, "Texas Instruments, Inc. - MicroSparc"},
  { 4, 2, "Texas Instruments, Inc. - unknown"},
  { 4, 3, "Texas Instruments, Inc. - unknown"},
  { 4, 4, "Texas Instruments, Inc. - unknown"},
  { 4, 5, "Texas Instruments, Inc. - unknown"},
  { 5, 0, "Matsushita - MN10501"},
  { 6, 0, "Philips Corporation - unknown"},
  { 7, 0, "Harvest VLSI Design Center, Inc. - unknown"},
  /* Gallium arsenide 200MHz, BOOOOGOOOOMIPS!!! */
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

char *sparc_cpu_type[NCPUS] = { "cpu-oops", "cpu-oops1", "cpu-oops2", "cpu-oops3" };
char *sparc_fpu_type[NCPUS] = { "fpu-oops", "fpu-oops1", "fpu-oops2", "fpu-oops3" };

/* various Virtual Address Cache parameters we find at boot time... */

extern int vac_size, vac_linesize, vac_do_hw_vac_flushes;
extern int vac_entries_per_context, vac_entries_per_segment;
extern int vac_entries_per_page;

extern int find_vac_size(void);
extern int find_vac_linesize(void);
extern int find_vac_hwflushes(void);

static inline int find_mmu_num_contexts(int cpu)
{
	return prom_getintdefault(cpu, "mmu-nctx", 0x8);
}

unsigned int fsr_storage;

void
probe_cpu(void)
{
  int psr_impl, psr_vers, fpu_vers;
  int i, cpuid;

  cpuid = get_cpuid();

  psr_impl = ((get_psr()>>28)&0xf);
  psr_vers = ((get_psr()>>24)&0xf);

  fpu_vers = ((get_fsr()>>17)&0x7);

  for(i = 0; i<NSPARCCHIPS; i++)
    {
      if(linux_sparc_chips[i].psr_impl == psr_impl)
	if(linux_sparc_chips[i].psr_vers == psr_vers)
	  {
	    sparc_cpu_type[cpuid] = linux_sparc_chips[i].cpu_name;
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
      /* If I don't know about this CPU, I don't want people running on it
       * until I do.....
       */
      halt();
    }

  for(i = 0; i<NSPARCFPU; i++)
    {
      if(linux_sparc_fpu[i].psr_impl == psr_impl)
	if(linux_sparc_fpu[i].fp_vers == fpu_vers)
	  {
	    sparc_fpu_type[cpuid] = linux_sparc_fpu[i].fp_name;
	    break;
	  }
    }

  if(i == NSPARCFPU)
    {
      printk("No FPU type! You don't completely lose though...\n");
      printk("DEBUG: psr.impl = 0x%x  fsr.vers = 0x%x\n", psr_impl, fpu_vers);
      printk("Send this information and the type of SUN and CPU/FPU type you have\n");
      printk("to davem@caip.rutgers.edu so that this can be fixed.\n");
      sparc_fpu_type[cpuid] = linux_sparc_fpu[31].fp_name;
    }

  printk("cpu%d CPU: %s \n", cpuid, sparc_cpu_type[cpuid]);
  printk("cpu%d FPU: %s \n", cpuid, sparc_fpu_type[cpuid]);

  return;
}

void
probe_vac(void)
{
	unsigned int x,y;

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

	/* Here we want to 'invalidate' all the software VAC "tags"
	 * just in case there is garbage in there. Then we enable it.
	 */

	for(x=AC_CACHETAGS; x<(AC_CACHETAGS+vac_size); x+=vac_linesize)
		__asm__("sta %%g0, [%0] %1" : : "r" (x), "i" (0x2));
	x=enable_vac();
	return;
}

extern int num_segmaps, num_contexts;

void
probe_mmu(int prom_node_cpu)
{
	int cpuid;

	/* who are we? */
	cpuid = get_cpuid();
	switch(sparc_cpu_model) {
	case sun4:
		break;
	case sun4c:
		/* A sun4, sun4c. */
		num_segmaps = prom_getintdefault(prom_node_cpu, "mmu-npmg", 128);
		num_contexts = find_mmu_num_contexts(prom_node_cpu);

		printk("cpu%d MMU segmaps: %d     MMU contexts: %d\n", cpuid,
		       num_segmaps, num_contexts);
		break;
	case sun4m:
	case sun4d:
	case sun4e:
		/* Any Reference MMU derivate should be handled here, hopefuly. */
		num_segmaps = 0;
		num_contexts = find_mmu_num_contexts(prom_node_cpu);
		printk("cpu%d MMU contexts: %d\n", cpuid, num_contexts);
		break;
	default:
		printk("cpu%d probe_mmu: sparc_cpu_model botch\n", cpuid);
		break;
	};

	return;
}

/* Clock probing, we probe the timers here also. */
/* #define DEBUG_PROBE_CLOCK */

void
probe_clock(int fchild)
{
  register int node, type;
  register unsigned int virt_addr;
  struct linux_prom_registers clk_reg[2];

  /* This will basically traverse the node-tree of the prom to see
   * which timer chip is on this machine.
   */

  /* XXX GOAL: Make it work on all Sun4 machines. */

  node = 0;
  if(sparc_cpu_model == sun4) {
	  printk("probe_clock: No SUN4 Clock/Timer support yet...\n");
	  return;
  }
  if(sparc_cpu_model == sun4c) node=prom_getchild(prom_root_node);
  else
	  if(sparc_cpu_model == sun4m)
		  node=prom_getchild(prom_searchsiblings(prom_getchild(prom_root_node), "obio"));
  type = 0;
  sp_clock_typ = MSTK_INVALID;
  for(;;) {
	  prom_getstring(node, "model", node_str, sizeof(node_str));
	  if(strcmp(node_str, "mk48t02") == 0) {
		  sp_clock_typ = MSTK48T02;
		  if(prom_getproperty(node, "reg", (char *) clk_reg, sizeof(clk_reg)) == -1) {
			  printk("probe_clock: FAILED!\n");
			  halt();
		  }
		  mstk48t02_regs = (struct mostek48t02 *) 
			  sparc_alloc_io((void *) clk_reg[0].phys_addr,
					 (void *) 0, sizeof(*mstk48t02_regs),
					 "clock", 0x0);
		  /* Make pages read-only for now. */
		  /* XXX Ugly and sun4c specific. XXX */
		  if(sparc_cpu_model == sun4c) {
			  for(virt_addr = (unsigned long) mstk48t02_regs;
			      virt_addr < ((unsigned long) mstk48t02_regs + 
					   sizeof(*mstk48t02_regs));
			      virt_addr += PAGE_SIZE)
				  put_pte(virt_addr, (get_pte(virt_addr)&(~PTE_W)));
		  }

		  mstk48t08_regs = 0;  /* To catch weirdness */
		  break;
	  }

	  if(strcmp(node_str, "mk48t08") == 0) {
		  sp_clock_typ = MSTK48T08;
		  if(prom_getproperty(node, "reg", (char *) clk_reg,
				      sizeof(clk_reg)) == -1) {
			  printk("probe_clock: FAILED!\n");
			  halt();
		  }
		  mstk48t08_regs = (struct mostek48t08 *)
			  sparc_alloc_io((void *) clk_reg[0].phys_addr,
					 (void *) 0, sizeof(*mstk48t08_regs),
					 "clock", 0x0);
		  /* Make pages read-only for now. */
		  /* XXX Ugly and sun4c specific. XXX */
		  if(sparc_cpu_model == sun4c) {
			  for(virt_addr = (unsigned long) mstk48t08_regs;
			      virt_addr < ((unsigned long) mstk48t08_regs + 
					   sizeof(*mstk48t08_regs));
			      virt_addr += PAGE_SIZE)
				  put_pte(virt_addr, (get_pte(virt_addr)&(~PTE_W)));
		  }

		  mstk48t02_regs = &mstk48t08_regs->regs;
		  break;
	  }

	  node = prom_getsibling(node);
	  if(node == 0) {
		  printk("Aieee, could not find timer chip type\n");
		  return;
	  }
  }

  if(sparc_cpu_model == sun4c) {

  /* Map the Timer chip, this is implemented in hardware inside
   * the cache chip on the sun4c.
   */
  sparc_alloc_io ((void *) SUN4C_TIMER_PHYSADDR, (void *) TIMER_VADDR,
		  sizeof (*SUN4C_TIMER_STRUCT), "timer", 0x0);

  /* Have the level 10 timer tick at 100HZ.  We don't touch the
   * level 14 timer limit since we are letting the prom handle
   * them until we have a real console driver so L1-A works.
   */
  SUN4C_TIMER_STRUCT->timer_limit10 = (((1000000/HZ) + 1) << 10);
  master_l10_limit = &(SUN4C_TIMER_STRUCT->timer_limit10);

  } else {
	  /* Aurora has two counters at levels 0x0F and 0x0E. Which is which?   */
	  /* Galaxy and Campus-2 follows the same scheme, probably all sun4m's  */
	  /* are the same here. --P3                                            */

	  /* Once again, I have no idea how this works completely.  Will enable
           * when and if I get a clue.
	   */
#if 0 /* XXX */
	  int reg_count, range_count;
	  struct linux_prom_registers bufa[NCPUS + 1];
	  struct linux_prom_ranges bufr[NCPUS + 1];
	  int obio_node, cnt_node;

	  cnt_node = 0;
	  if((obio_node = find_node (first_descent, "obio")) == 0 ||
	     (node = prom_nextchild (obio_node)) == 0 ||
	     (cnt_node = find_node (node, "counter")) == 0) {
		  printk ("Cannot find /obio/counter node\n");
		  prom_halt ();
	  }
	  range_count = prom_getprop(obio_node, "ranges", bufr, sizeof(bufr));
	  reg_count = prom_getprop(cnt_node, "reg", bufa, sizeof(bufa));

	  range_count = (range_count/sizeof(struct linux_prom_ranges));
	  reg_count = (reg_count/sizeof(struct linux_prom_registers));

	  /* I ignore space here. This is valid for Aurora but will fail   */
	  /* on Campus-2 and other true MBus systems with 36 bit address.  */
	  /* Probably sparc_alloc_io() needs other interface?  --P3        */

	  adjust_regs(bufa, reg_count, bufr, range_count);

	  for(cnt_node = 0; cnt_node < (NCPUS+1); cnt_node++)
		  printk("reg %d io %d phys_addr %p reg_size %d\n",
			 cnt_node, bufa[cnt_node].which_io,
			 bufa[cnt_node].phys_addr,
			 bufa[cnt_node].reg_size);

          printk("Mapping counter phys=%p virt=%08lx\n",
		 bufa[0].phys_addr, (unsigned long) TIMER_VADDR);

          sparc_alloc_io ((void*)bufa[0].phys_addr, (void*)TIMER_VADDR,
			  (PAGE_SIZE*5), "timer0", bufa[0].which_io);

	  sun4m_timers = (struct sun4m_timer_regs *) TIMER_VADDR;
	  printk("Counters before changing...\n");
	  for(cnt_node = 0; cnt_node < (NCPUS+1); cnt_node++)
		  printk("cpu%d: l14_timer_limit %08lx l14_cur_count %08lx l14_limit_noclear %08lx cntrl %08lx\n", cnt_node, sun4m_timers->cpu_timers[cnt_node].l14_timer_limit,
			 sun4m_timers->cpu_timers[cnt_node].l14_cur_count,
			 sun4m_timers->cpu_timers[cnt_node].l14_limit_noclear,
			 sun4m_timers->cpu_timers[cnt_node].cntrl);
	  printk("System: l10_timer_limit %08lx l10_cur_count %08lx l10_limit_noclear %08lx foobar %08lx cfg %08lx\n",
		 sun4m_timers->l10_timer_limit, sun4m_timers->l10_cur_count,
		 sun4m_timers->l10_limit_noclear, sun4m_timers->foobar,
		 sun4m_timers->cfg);

          printk("Counter mapped, setting\n");
          ((struct sun4m_timer_regs *)TIMER_VADDR)->l10_timer_limit =
		  ((1000000/HZ << 10) & SUN4M_PRM_CNT_LVALUE);   /* 0x9c4000 */
	  master_l10_limit =
		  &(((struct sun4m_timer_regs *)TIMER_VADDR)->l10_timer_limit);
          printk("Counter set\n");
#endif /* XXX */
  }

  return;
}


extern unsigned long probe_memory(void);
extern struct sparc_phys_banks sp_banks[SPARC_PHYS_BANKS];
unsigned int phys_bytes_of_ram, end_of_phys_memory;
extern unsigned long probe_sbus(int, unsigned long);
extern void probe_mbus(void);

/* #define DEBUG_PROBE_DEVICES */

unsigned long
probe_devices(unsigned long mem_start)
{
  int nd, i, prom_node_cpu;
  int cpu_nds[NCPUS];  /* One node for each cpu */
  int cpu_ctr = 0;

  prom_getstring(prom_root_node, "device_type", node_str, sizeof(node_str));
  if(strcmp(node_str, "cpu") == 0) {
    cpu_nds[0] = prom_root_node;
  } else {
    int scan;
    scan = prom_getchild(prom_root_node);
    nd = 0;
    while((scan = prom_getsibling(scan)) != 0) {
      prom_getstring(scan, "device_type", node_str, sizeof(node_str));
      if(strcmp(node_str, "cpu") == 0)
	      cpu_nds[cpu_ctr++] = scan;
    };
    if(cpu_ctr == 0) {
      printk("No CPU nodes found, cannot continue.\n");
      /* Probably a sun4d or sun4e, Sun is trying to trick us ;-) */
      halt();
    }
    printk("Found %d CPU prom device tree node(s).\n", cpu_ctr);
  };
  prom_node_cpu = cpu_nds[0];

  for(i=0; i<cpu_ctr; i++) {
	  prom_getstring(cpu_nds[i], "name", node_str, sizeof(node_str));
	  printk("cpu%d: %s \n", i, node_str);
  }

/* Ok, here will go a call to each specific device probe. We can
 * call these now that we have the 'root' node and the child of
 * this node to send to the routines. ORDER IS IMPORTANT!
 */

  probe_cpu();
  if(sparc_cpu_model == sun4c) probe_vac();
  if(sparc_cpu_model != sun4c) probe_mbus(); /* Are MBUS's relevant on sun4c's? */
  probe_mmu(prom_node_cpu);
  phys_bytes_of_ram = probe_memory();

  printk("Physical Memory: %d bytes (in hex %08lx)\n", (int) phys_bytes_of_ram,
	 (unsigned long) phys_bytes_of_ram);

/* #define DEBUG_SPARC_PHYSMEM */
  for(i=0; sp_banks[i].num_bytes != 0; i++) {
#ifdef DEBUG_SPARC_PHYSMEM
    printk("Bank %d:  base 0x%x  bytes %d\n", i,
	   (unsigned int) sp_banks[i].base_addr, 
	   (int) sp_banks[i].num_bytes);
#endif
    end_of_phys_memory = sp_banks[i].base_addr + sp_banks[i].num_bytes;
  }

  mem_start = probe_sbus(prom_getchild(prom_root_node), mem_start);

  return mem_start;
}
