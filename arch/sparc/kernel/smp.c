/* smp.c: Sparc SMP support.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/head.h>
#include <asm/ptrace.h>

#include <linux/kernel.h>
#include <linux/tasks.h>
#include <linux/smp.h>

#include <asm/delay.h>
#include <asm/irq.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/oplib.h>

/*
 *	Why isnt this somewhere standard ??
 */
 
extern __inline int max(int a,int b)
{
	if(a>b)
		return a;
	return b;
}

extern ctxd_t *srmmu_ctx_table_phys;
extern int linux_num_cpus;

extern void calibrate_delay(void);

int smp_found_config = 0;
unsigned long cpu_present_map = 0;
int smp_num_cpus;
int smp_threads_ready=0;
unsigned char mid_xlate[NR_CPUS] = { 0, };
volatile unsigned long cpu_callin_map[NR_CPUS] = {0,};
volatile unsigned long smp_invalidate_needed;
struct cpuinfo_sparc cpu_data[NR_CPUS];
int smp_top_cpu = 0;
unsigned char boot_cpu_id = 0;
static int smp_activated = 0;
static volatile unsigned char smp_cpu_in_msg[NR_CPUS];
static volatile unsigned long smp_msg_data;
static volatile int smp_src_cpu;
static volatile int smp_msg_id;
volatile int cpu_number_map[NR_CPUS] = { 0, 1, 2, 3, };

/* The only guarenteed locking primitive available on all Sparc
 * processors is 'ldstub [%reg + immediate], %dest_reg' which atomicly
 * places the current byte at the effective address into dest_reg and
 * places 0xff there afterwards.  Pretty lame locking primitive
 * compared to the Alpha and the intel no?  Most Sparcs have 'swap'
 * instruction which is much better...
 */
klock_t kernel_flag = KLOCK_CLEAR;
unsigned char bitop_flag = KLOCK_CLEAR;
unsigned char atom_flag = KLOCK_CLEAR;
volatile unsigned char active_kernel_processor = NO_PROC_ID;
volatile unsigned long kernel_counter = 0;
volatile unsigned long syscall_count = 0;
volatile unsigned long ipi_count;
#ifdef __SMP_PROF__
volatile unsigned long smp_spins[NR_CPUS]={0};
volatile unsigned long smp_spins_syscall[NR_CPUS]={0};
volatile unsigned long smp_spins_syscall_cur[NR_CPUS]={0};
volatile unsigned long smp_spins_sys_idle[NR_CPUS]={0};
volatile unsigned long smp_idle_count[1+NR_CPUS]={0,};
#endif
#if defined (__SMP_PROF__)
volatile unsigned long smp_idle_map=0;
#endif

volatile unsigned long smp_proc_in_lock[NR_CPUS] = {0,};
volatile unsigned long smp_process_available=0;

/*#define SMP_DEBUG*/

#ifdef SMP_DEBUG
#define SMP_PRINTK(x)	printk x
#else
#define SMP_PRINTK(x)
#endif

volatile int new_cpu_is_up = 0;

static volatile int smp_commenced = 0;

/*
 *	The bootstrap kernel entry code has set these up. Save them for
 *	a given CPU
 */

void smp_store_cpu_info(int id)
{
	struct cpuinfo_sparc *c=&cpu_data[id];

	c->udelay_val = loops_per_sec; /* this is it on sparc. */
}

/*
 *	Architecture specific routine called by the kernel just before init is
 *	fired off. This allows the BP to have everything in order [we hope].
 *	At the end of this all the AP's will hit the system scheduling and off
 *	we go. Each AP will load the system gdt's and jump through the kernel
 *	init into idle(). At this point the scheduler will one day take over 
 * 	and give them jobs to do. smp_callin is a standard routine
 *	we use to track CPU's as they power up.
 */

void smp_commence(void)
{
	/*
	 *	Lets the callin's below out of their loop.
	 */
	smp_commenced = 1;
}

void smp_callin(void)
{
	int cpuid = smp_processor_id();

	sti();
	calibrate_delay();
	smp_store_cpu_info(cpuid);
	set_bit(cpuid, (unsigned long *)&cpu_callin_map[0]);
	local_invalidate();
	while(!smp_commenced)
		barrier();
	local_invalidate();

	/* Return to start idling.  It's show time. */
}

/*
 *	Cycle through the processors asking the PROM to start each one.
 */
 
extern struct prom_cpuinfo linux_cpus[NCPUS];
static struct linux_prom_registers penguin_ctable;

void smp_boot_cpus(void)
{
	unsigned long flags;
	int cpucount = 0;
	int i = 0;

	printk("Entering SparclinuxMultiPenguin(SMP) Mode...\n");

	penguin_ctable.which_io = 0;
	penguin_ctable.phys_addr = (char *) srmmu_ctx_table_phys;
	penguin_ctable.reg_size = 4;

	cpu_present_map |= (1 << smp_processor_id());
	for(i=0; i < linux_num_cpus; i++)
		cpu_present_map |= (1<<i);
	mid_xlate[boot_cpu_id] = (linux_cpus[i].mid & ~8);
	active_kernel_processor = boot_cpu_id;
	smp_store_cpu_info(boot_cpu_id);
	if(linux_num_cpus == 1)
		return;  /* Not an MP box. */
	for(i = 0; i < 4; i++) {
		if(i == boot_cpu_id) {
			smp_top_cpu = max(smp_top_cpu, i);
			continue;
		}
		if(cpu_present_map & (1 << i)) {
			extern unsigned long sparc_cpu_startup;
			unsigned long *entry = &sparc_cpu_startup;
			int timeout;

			entry += ((i-1) * 6);

			/* whirrr, whirrr, whirrrrrrrrr... */
			mid_xlate[i] = (linux_cpus[i].mid & ~8);
			prom_startcpu(linux_cpus[i].prom_node,
				      &penguin_ctable, 0, (char *)entry);

			/* wheee... it's going... */
			for(timeout = 0; timeout < 5000000; timeout++) {
				if(cpu_callin_map[0]&(1<<i))
					break;
				udelay(100);
			}
			if(cpu_callin_map[0]&(1<<i)) {
				/* Another "Red Snapper". */
				cpucount++;
				smp_top_cpu = max(smp_top_cpu,i);
			} else {
				printk("Penguin %d is stuck in the bottle.\n", i);
			}
		}
		if(!(cpu_callin_map[0] & (1<<i))) {
			cpu_present_map &= ~(1 << i);
			cpu_number_map[i] = -1;
		}
	}
	if(cpucount == 0) {
		printk("Error: only one Penguin found.\n");
		cpu_present_map = (1 << smp_processor_id());
	} else {
		unsigned long bogosum = 0;
		for(i = 0; i < 4; i++) {
			if(cpu_present_map & (1 << i))
				bogosum += cpu_data[i].udelay_val;
		}
		printk("Total of %d Penguins activated (%lu.%02lu PenguinMIPS).\n",
		       cpucount + 1,
		       (bogosum + 2500)/500000,
		       ((bogosum + 2500)/5000)%100);
		smp_activated = 1;
		smp_num_cpus = cpucount + 1;
	}
}

static inline void send_ipi(unsigned long target_map, int irq)
{
	int i;

	for(i = 0; i < 4; i++) {
		if((1<<i) & target_map)
			set_cpu_int(mid_xlate[i], irq);
	}
}

/*
 * A non wait message cannot pass data or cpu source info. This current
 * setup is only safe because the kernel lock owner is the only person
 * who can send a message.
 *
 * Wrapping this whole block in a spinlock is not the safe answer either.
 * A processor may get stuck with irq's off waiting to send a message and
 * thus not replying to the person spinning for a reply....
 *
 * In the end invalidate ought to be the NMI and a very very short
 * function (to avoid the old IDE disk problems), and other messages sent
 * with IRQ's enabled in a civilised fashion. That will also boost
 * performance.
 */

void smp_message_pass(int target, int msg, unsigned long data, int wait)
{
	unsigned long target_map;
	int p = smp_processor_id();
	static volatile int message_cpu = NO_PROC_ID;

	/* During boot up send no messages. */
	if(!smp_activated || !smp_commenced)
		return;

	/* Skip the reschedule if we are waiting to clear a
	 * message at this time. The reschedule cannot wait
	 * but is not critical.
	 */
	if(msg == MSG_RESCHEDULE) {
		if(smp_cpu_in_msg[p])
			return;
	}

	/* Sanity check we don't re-enter this across CPU's. Only the kernel
	 * lock holder may send messages. For a STOP_CPU we are bringing the
	 * entire box to the fastest halt we can.. 
	 */
	if(message_cpu != NO_PROC_ID && msg != MSG_STOP_CPU) {
		panic("CPU #%d: Message pass %d but pass in progress by %d of %d\n",
		      smp_processor_id(),msg,message_cpu, smp_msg_id);
	}
	message_cpu = smp_processor_id();

	/* We are busy. */
	smp_cpu_in_msg[p]++;

	/* Reschedule is currently special. */
	if(msg != MSG_RESCHEDULE) {
		smp_src_cpu = p;
		smp_msg_id = msg;
		smp_msg_data = data;
	}

#if 1
	printk("SMP message pass #%d to %d of %d\n", p, msg, target);
#endif

	/* Set the target requirement. */
	cpu_callin_map[0] = 0;
	if(target == MSG_ALL_BUT_SELF)
		target_map = (cpu_present_map & ~(1<<smp_src_cpu));
	else if(target == MSG_ALL)
		target_map = cpu_present_map;
	else
		target_map = (1<<target);

	/* Fire it off. */
	send_ipi(target_map, 15);

	switch(wait) {
	case 1:
		while(cpu_callin_map[0] != target_map)
			barrier();
		break;
	case 2:
		while(smp_invalidate_needed)
			barrier();
		break;
	}
	smp_cpu_in_msg[p]--;
	message_cpu = NO_PROC_ID;
}

/*
 *	This is fraught with deadlocks. Linus does an invalidate at a whim
 *	even with IRQ's off. We have to avoid a pair of crossing invalidates
 *	or we are doomed.  See the notes about smp_message_pass.
 */

inline void smp_invalidate(void)
{
	unsigned long flags;

	if(smp_activated &&
	   smp_processor_id()!=active_kernel_processor)
		panic("CPU #%d:Attempted invalidate IPI when not AKP(=%d)\n",
		      smp_processor_id(),active_kernel_processor);

#if 1
	printk("SMI-");
#endif

	smp_invalidate_needed=cpu_present_map&~(1<<smp_processor_id());
	
	save_flags(flags);
	cli();
	smp_message_pass(MSG_ALL_BUT_SELF, MSG_INVALIDATE_TLB, 0L, 2);

	/* Flush the local TLB. */
	local_invalidate();
	restore_flags(flags);
	
	/* Completed. */
	printk("SMID<%d> ", smp_processor_id());
}

/* Reschedule call back. */
static void smp_reschedule_irq(void)
{
#if 1
	static int ct=0;
	if(ct==0)
	{
		printk("Beginning scheduling on CPU#%d\n",smp_processor_id());
		ct=1;
	}
#endif	

	if(smp_processor_id() != active_kernel_processor)
		panic("SMP Reschedule on CPU #%d, but #%d is active.\n",
		      smp_processor_id(), active_kernel_processor);

	need_resched=1;
}

/* Message call back. */
void smp_message_irq(void)
{
	int i=smp_processor_id();

#if 1
	static int n=0;
	if(n++<NR_CPUS)
		printk("IPI %d->%d(%d,%ld)\n",smp_src_cpu,i,smp_msg_id,smp_msg_data);
#endif

	switch(smp_msg_id) {
		/* A reschedule request. */
	case MSG_RESCHEDULE:
		smp_reschedule_irq();
		break;

		/* A TLB flush is needed. */
	case MSG_INVALIDATE_TLB:
		if(clear_bit(i,(unsigned long *)&smp_invalidate_needed))
			local_invalidate();
		set_bit(i, (unsigned long *)&cpu_callin_map[0]);
		cpu_callin_map[0]|=1<<smp_processor_id();
		break;
			
		/*
		 *	Halt other CPU's for a panic or reboot
		 */
	case MSG_STOP_CPU:
		while(1)
			barrier();
	default:
		printk("CPU #%d sent invalid cross CPU message to CPU #%d: %X(%lX).\n",
		       smp_src_cpu,smp_processor_id(),smp_msg_id,smp_msg_data);
		break;
	}
}
