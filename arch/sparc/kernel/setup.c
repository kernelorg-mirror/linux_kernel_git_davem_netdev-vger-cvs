/*
 *  linux/arch/alpha/kernel/setup.c
 *
 *  Copyright (C) 1995  David S. Miller (davem@caip.rutgers.edu)
 */

/*
 * bootup setup stuff..
 */

#include <linux/errno.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/stddef.h>
#include <linux/unistd.h>
#include <linux/ptrace.h>
#include <linux/malloc.h>
#include <linux/ldt.h>
#include <linux/user.h>
#include <linux/a.out.h>
#include <linux/tty.h>

#include <asm/segment.h>
#include <asm/system.h>
#include <asm/io.h>
#include <asm/processor.h>
#include <asm/oplib.h>    /* The PROM is your friend... */
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/vaddrs.h>
#include <asm/kdebug.h>

extern unsigned long probe_devices(unsigned long);

/*
 * Gcc is hard to keep happy ;-)
 */
struct screen_info screen_info = {
	0, 0,			/* orig-x, orig-y */
	{ 0, 0, },		/* unused */
	0,			/* orig-video-page */
	0,			/* orig-video-mode */
	80,			/* orig-video-cols */
	0,0,0,			/* ega_ax, ega_bx, ega_cx */
	25			/* orig-video-lines */
};

char wp_works_ok = 0;

unsigned long bios32_init(unsigned long memory_start, unsigned long memory_end)
{
	return memory_start;
}

/* Lame prom console routines, gets registered below. Thanks for the
 * tip Linus.  We now use a generic putchar prom routine through the
 * linux prom library.
 */

void sparc_console_print(const char * p)
{
  unsigned char c;

	while ((c = *(p++)) != 0)
	  {
	    if (c == '\n')
	      prom_putchar('\r');
	    prom_putchar(c);
	  }

  return;

}

/* Typing sync at the prom promptcalls the function pointed to by
 * romvec->pv_synchook which I set to the following function.
 * This should sync all filesystems and return, for now it just
 * prints out pretty messages and returns.
 */
void prom_sync_me(void)
{
	printk("PROM SYNC COMMAND...\n");
	show_free_areas();
	printk("Returning to prom\n");
	return;
}

unsigned int boot_flags;
#define BOOTME_DEBUG  0x1
#define BOOTME_SINGLE 0x2

/* This routine does no error checking, make sure your string is sane
 * before calling this!
 * XXX This is cheese, make generic and better.
 */
void
boot_flags_init(char *commands)
{
	int i;
	for(i=0; i<strlen(commands); i++)
		if(commands[i]=='-')
			switch(commands[i+1]) {
			case 'd':
				boot_flags |= BOOTME_DEBUG;
				break;
			case 's':
				boot_flags |= BOOTME_SINGLE;
				break;
			case 'h':
				printk("boot_flags_init: Found halt flag, doing so now...\n");
				halt();
				break;
			default:
				printk("boot_flags_init: Unknown boot arg (-%c)\n",
				       commands[i+1]);
				break;
			};

	return;
}

/* This routine will in the future do all the nasty prom stuff
 * to probe for the mmu type and its parameters, etc. This will
 * also be where SMP things happen plus the Sparc specific memory
 * physical memory probe as on the alpha.
 */

extern void register_console(void (*proc)(const char *));
extern void load_mmu(void);
extern void get_idprom(void);
extern unsigned int prom_iface_vers, end_of_phys_memory, phys_bytes_of_ram;
extern char cputypval;
char sparc_command_line[256];  /* Should be enough */
enum sparc_cpu sparc_cpu_model;

/* #define DEBUG_CMDLINE */

void setup_arch(char **cmdline_p,
	unsigned long * memory_start_p, unsigned long * memory_end_p)
{
	int counter, segmap;
	unsigned int vaddr, pte;

	register_console(sparc_console_print);

	/* Initialize PROM console and command line. */
	*cmdline_p = prom_getbootargs();
	boot_flags_init(*cmdline_p);

	/* Synchronize with debugger if necessary.  Grrr, have to check
	 * the boot flags too. ;(
	 */
	if((boot_flags&BOOTME_DEBUG) && (linux_dbvec!=0) && 
	   ((*(short *)linux_dbvec) != -1)) {
		printk("Booted under debugger. Syncing up trap table.\n");
		/* Sync us up... */
		(*(linux_dbvec->teach_debugger))();

		SP_ENTER_DEBUGGER;
	}

	/* Set sparc_cpu_model */
	sparc_cpu_model = sun_unknown;
	if(!strcmp(&cputypval,"sun4c")) { sparc_cpu_model=sun4c; }
	if(!strcmp(&cputypval,"sun4m")) { sparc_cpu_model=sun4m; }
	if(!strcmp(&cputypval,"sun4d")) { sparc_cpu_model=sun4d; }
	if(!strcmp(&cputypval,"sun4e")) { sparc_cpu_model=sun4e; }
	printk("This machine was probed as a");
	switch(sparc_cpu_model)
	  {
	  case sun4c:
		  /* For a sun4c we may have to map extra pages past
		   * _end if the bootloader did not do this for us.
		   * This hassle is mainly due to the Sun elf bootloader.
		   */
		  for(vaddr = (unsigned long) &end;
		      vaddr < (((unsigned long) &end) + (512*1024));
		      vaddr += PAGE_SIZE) {
			  segmap = get_segmap(vaddr);
			  if(segmap == 127 || segmap == 255)
				  put_segmap(vaddr, get_segmap(vaddr - PAGE_SIZE) + 1);
			  pte = (vaddr-PAGE_OFFSET);
			  pte >>= PAGE_SHIFT;
			  pte |= (PTE_V | PTE_W | PTE_P);
			  put_pte(vaddr, pte);
		  }

		  put_segmap(IOBASE_VADDR, IOBASE_SUN4C_SEGMAP);
		  phys_seg_map[IOBASE_SUN4C_SEGMAP] = PSEG_RSV;

		  printk(" SUN4C\n");
		  break;
          case sun4m:
		  /* XXX Need extra-mapping routine just like sun4c above. XXX */
		  printk(" SUN4M\n");
		  break;
	  case sun4d:
		  printk(" SUN4D\n");
		  break;
	  case sun4e:
		  printk(" SUN4E\n");
		  break;
	  default:
		  printk("n UNKNOWN!\n");
		  break;
	  };

	memset(phys_seg_map, 0x0, sizeof(phys_seg_map[PSEG_ENTRIES]));

	*memory_start_p = (((unsigned long) &end));

	get_idprom();     /* probe_devices expects this to be done */

	/* XXX move to trap_init() XXX */
	*memory_start_p = probe_devices(*memory_start_p);  /* cpu/fpu, mmu probes */

	/* Set prom sync hook pointer */
	prom_setsync(prom_sync_me);

	/* Set pointers to memory management routines. */
	load_mmu();

	init_task.mm->start_code = PAGE_OFFSET;
	init_task.mm->end_code = PAGE_OFFSET + (unsigned long) &etext;
	init_task.mm->end_data = PAGE_OFFSET + (unsigned long) &edata;
	init_task.mm->brk = PAGE_OFFSET + (unsigned long) &end;
	init_task.mm->mmap->vm_page_prot = PAGE_SHARED;

	/* Grrr, wish I knew why I have to do this ;-( */
	for(counter=1; counter<NR_TASKS; counter++) {
		task[counter] = NULL;
	}

	*memory_end_p = (((unsigned long) (phys_bytes_of_ram) + PAGE_OFFSET));
}

asmlinkage int sys_ioperm(unsigned long from, unsigned long num, int on)
{
	return -EIO;
}
