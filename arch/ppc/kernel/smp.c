/*
 * $Id: smp.c,v 1.4 1997/09/25 05:26:09 cort Exp $
 *
 * Smp support for ppc.
 *
 * Written by Cort Dougan (cort@cs.nmt.edu)
 */


#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/tasks.h>
#include <linux/smp.h>
#include <linux/smp_lock.h>
#include <linux/interrupt.h>
#include <linux/kernel_stat.h>
#include <linux/delay.h>
#define __KERNEL_SYSCALLS__
#include <linux/unistd.h>

#include <asm/ptrace.h>
#include <asm/atomic.h>
#include <asm/irq.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/spinlock.h>
#include <asm/hardirq.h>
#include <asm/softirq.h>
#include <asm/init.h>

int smp_threads_ready = 0;
volatile int smp_commenced = 0;
int smp_num_cpus = 1;
unsigned long cpu_present_map = 0;
volatile int cpu_number_map[NR_CPUS];
static unsigned char boot_cpu_id = 0;
struct cpuinfo_PPC cpu_data[NR_CPUS];
struct klock_info klock_info = { KLOCK_CLEAR, 0 };
volatile unsigned char active_kernel_processor = NO_PROC_ID;	/* Processor holding kernel spinlock		*/

extern void init_IRQ(void);
extern int cpu_idle(void *unused);

void smp_boot_cpus(void)
{
        printk("Entering SMP Mode...\n");

        /* setup boot cpu info */
        smp_store_cpu_info(boot_cpu_id);
        
        cpu_present_map |= (1 << hard_smp_processor_id());
        cpu_number_map[boot_cpu_id] = 0;
        active_kernel_processor=boot_cpu_id;
}

void smp_commence(void)
{
	printk("smp_commence()\n");
	/*
	 *	Lets the callin's below out of their loop.
	 */
	local_flush_tlb_all();
	smp_commenced = 1;
	local_flush_tlb_all();
}

void initialize_secondary(void)
{
	printk("initialize_secondary()\n");
}

/* Activate a secondary processor. */
int start_secondary(void *unused)
{
	printk("start_secondary()\n");
	trap_init();
	init_IRQ();
	smp_callin();
	return cpu_idle(NULL);
}

void smp_setup(char *str, int *ints)
{
	printk("smp_setup()\n");
}

void smp_callin(void)
{
	void calibrate_delay(void);
	/*int cpuid = hard_smp_processor_id();*/
	
	printk("smp_callin()\n");
	calibrate_delay();
	current->mm->mmap->vm_page_prot = PAGE_SHARED;
	current->mm->mmap->vm_start = PAGE_OFFSET;
	current->mm->mmap->vm_end = init_task.mm->mmap->vm_end;
	
	while(!smp_commenced)
		barrier();
	__sti();
}

void smp_message_pass(int target, int msg, unsigned long data, int wait)
{
	printk("sending smp message\n");
}

int setup_profiling_timer(unsigned int multiplier)
{
	return 0;
}


__initfunc(void smp_store_cpu_info(int id))
{
        struct cpuinfo_PPC *c = &cpu_data[id];
        
        c->loops_per_sec = loops_per_sec;
        c->pvr = _get_PVR();
}

