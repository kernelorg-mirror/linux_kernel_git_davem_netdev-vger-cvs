/* smp.c: Sparc SMP support.
 *
 * Copyright (C) 1996 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>
#include <linux/smp.h>

/*
 *	Why isnt this somewhere standard ??
 */
 
extern __inline int max(int a,int b)
{
	if(a>b)
		return a;
	return b;
}

int smp_found_config=0;					/* Have we found an SMP box 				*/

unsigned long cpu_present_map = 0;			/* Bitmask of existing CPU's 				*/
int smp_num_cpus;					/* Total count of live CPU's 				*/
int smp_threads_ready=0;				/* Set when the idlers are all forked 			*/
volatile int cpu_number_map[NR_CPUS];			/* which CPU maps to which logical number		*/
volatile unsigned long cpu_callin_map[NR_CPUS] = {0,};	/* We always use 0 the rest is ready for parallel delivery */
volatile unsigned long smp_invalidate_needed;		/* Used for the invalidate map thats also checked in the spinlock */
struct cpuinfo_sparc cpu_data[NR_CPUS];			/* Per cpu bogomips 			 		*/
static unsigned int num_processors = 1;			/* Internal processor count				*/
int smp_top_cpu = 0;					/* Highest used MID	 				*/
unsigned char boot_cpu_id = 0;				/* Processor that is doing the boot up 			*/
static int smp_activated = 0;				/* Tripped once we need to start cross invalidating 	*/
static volatile int smp_commenced=0;			/* Tripped when we start scheduling 		    	*/

static volatile unsigned char smp_cpu_in_msg[NR_CPUS];	/* True if this processor is sending an IPI		*/
static volatile unsigned long smp_msg_data;		/* IPI data pointer					*/
static volatile int smp_src_cpu;			/* IPI sender processor					*/
static volatile int smp_msg_id;				/* Message being sent					*/

/* The only guarenteed locking primitive available on all Sparc
 * processors is 'ldstub [%addr_reg + imm], %dest_reg' which atomicly
 * places the current byte at the effective address into dest_reg and
 * places 0xff there afterwards.  Pretty lame locking primitive
 * compared to the Alpha and the intel no?  Most Sparcs have 'swap'
 * instruction which is much better...
 */
klock_t kernel_lock;					/* Kernel spinlock 					*/
volatile unsigned char active_kernel_processor = NO_PROC_ID;	/* Processor holding kernel spinlock		*/
volatile unsigned long kernel_counter=0;		/* Number of times the processor holds the lock		*/
volatile unsigned long syscall_count=0;			/* Number of times the processor holds the syscall lock	*/

volatile unsigned long ipi_count;			/* Number of IPI's delivered				*/
#ifdef __SMP_PROF__
volatile unsigned long smp_spins[NR_CPUS]={0};          /* Count interrupt spins 				*/
volatile unsigned long smp_spins_syscall[NR_CPUS]={0};  /* Count syscall spins                   		*/
volatile unsigned long smp_spins_syscall_cur[NR_CPUS]={0};/* Count spins for the actual syscall                 */
volatile unsigned long smp_spins_sys_idle[NR_CPUS]={0}; /* Count spins for sys_idle 				*/
volatile unsigned long smp_idle_count[1+NR_CPUS]={0,};	/* Count idle ticks					*/
#endif
#if defined (__SMP_PROF__)
volatile unsigned long smp_idle_map=0;			/* Map for idle processors 				*/
#endif

volatile unsigned long smp_proc_in_lock[NR_CPUS] = {0,};/* for computing process time */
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
	int cpuid = smp_get_processor_id();

	sti();
	calibrate_delay();
	smp_store_cpu_info(cpuid);
	set_bit(cpuid, (unsigned long *)&cpu_callin_map[0]);
	local_invalidate_all();
	while(!smp_commenced);
	if(cpu_number_map[cpuid] == -1)
		while(1);
	local_invalidate_all();

	/* Return to start idling. */
}

/*
 *	Cycle through the processors asking the PROM to start each one.
 */
 
extern struct prom_cpuinfo linux_cpus[NCPUS];

void smp_boot_cpus(void)
{
	struct linux_prom_registers penguin_ctable;
	int i, ctr = 0;

	printk("Entering SparclinuxMultiPenguin(SMP) Mode...\n");
	for(i = 0; i < NR_CPUS; i++)
		cpu_number_map[i] = -1;

	penguin_ctable.which_io = 0;
	penguin_ctable.phys_addr = (char *) srmmu_ctx_table_phys;
	penguin_ctable.reg_size = 4;

	cpu_present_map |= (1 << smp_processor_id());
	cpu_number_map[boot_cpu_id] = ctr++;
	for(i = 0 ; i < linux_num_cpus; i++) {
		cpu_present_map |= (1 << i);
		if(i != boot_cpu_id)
			cpu_number_map[i] = ctr++;
	}
	active_kernel_processor = boot_cpu_id;
	for(i = 0; i < 4; i++) {
		if(i == boot_cpu_id) {
			smp_top_cpu = max(smp_top_cpu, i);
			continue;
		}
		if(cpu_present_map & (1 << i)) {
			extern unsigned long sparc_cpu_startup;
			unsigned long *entry = &sparc_cpu_startup;

			entry += (i * 6);

			/* whirrr, whirrr, whirrrrrrrrr... */
			prom_startcpu(linux_cpus[i].prom_node,
				      &penguin_ctable, 0, (char *)entry);

			/* wheee... it's going... */
			for(timeout = 0; timeout < 50000; timeout++) {
				if(cpu_callin_map[0]&(1<<i))
					break;
				udelay(100);
			}
			if(cpu_callin_map[0]&(1<<i)) {
				cpucount++;
				cpu_number_map[i] = cpucount;
				smp_top_cpu = max(smp_top_cpu,i);
			} else {
				printk("Penguin %d is stuck in the bottle.\n", i);
			}
		}
		if(cpu_number_map[i] == -1)
			cpu_present_map &= ~(1 << i);
	}
	if(cpucount == 0) {
		printk("Error: only one Penguin found.\n");
		cpu_present_map = (1 << smp_processor_id());
	} else {
		unsigned long bogosum = 0;
		for(i = 0; i < 4; i++) {
			if(cpu_present_map & (1 << i))
				bogodum += cpu_data[i].udelay_val;
		}
		printk("Total of %d Penguins activated (%lu.%02lu BogoMIPS).\n",
		       cpucount + 1,
		       (bogosum + 2500)/500000,
		       ((bogosum + 2500)/5000)%100);
		smp_activated = 1;
		smp_num_cpus = cpucount + 1;
	}
}

/*
 *	A non wait message cannot pass data or cpu source info. This current setup
 *	is only safe because the kernel lock owner is the only person who can send a message.
 *
 *	Wrapping this whole block in a spinlock is not the safe answer either. A processor may
 *	get stuck with irq's off waiting to send a message and thus not replying to the person
 *	spinning for a reply....
 *
 *	In the end invalidate ought to be the NMI and a very very short function (to avoid the old
 *	IDE disk problems), and other messages sent with IRQ's enabled in a civilised fashion. That
 *	will also boost performance.
 */

void smp_message_pass(int target, int msg, unsigned long data, int wait)
{
	struct sparc_ipimsg *msg = (struct sparc_ipimsg *) data;
	unsigned long target_map;
	int p = smp_processor_id();
	static volatile int message_cpu = NO_PROC_ID;

	if(!smp_activated || !smp_commenced)
		return;

	if(msg == MSG_RESCHEDULE) {
		if(smp_cpu_in_msg[p])
			return;
	}

	if(message_cpu != NO_PROC_ID && msg != MSG_STOP_CPU) {
		panic("CPU #%d: Message pass %d but pass in progress by %d of %d\n",
		      smp_processor_id(),msg,message_cpu, smp_msg_id);
	}
	message_cpu = smp_processor_id();
	smp_cpu_in_msg[p]++;
	if(msg != MSG_RESCHEDULE) {
		smp_src_cpu = p;
		smp_msg_id = msg;
		smp_msg_data = data;
	}

	if(target == MSG_ALL_BUT_SELF) {
		target_map = cpu_present_map;
		cpu_callin_map[0] = (1<<smp_src_cpu);
	} else if(target == MSG_ALL) {
		target_map = cpu_present_map;
		cpu_callin_map[0] = 0;
	} else {
		target_map = (1<<target);
		cpu_callin_map[0] = 0;
	}

	/* XXX Send lvl15 soft interrupt to cpus here XXX */

	switch(wait) {
	case 1:
		while(cpu_callin_map[0] != target_map);
		break;
	case 2:
		while(smp_invalidate_needed);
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

inline void smp_invalidate(int type, unsigned long a, unsigned long b, unsigned long c)
{
	unsigned long flags;

	smp_invalidate_needed = cpu_present_map & ~(1<<smp_processor_id());
	save_flags(flags); cli();
	smp_message_pass(MSG_ALL_BUT_SELF, MSG_INVALIDATE_TLB, 0L, 2);
	local_invalidate();
	restore_flags(flags);
}

void smp_invalidate_all(void)
{
	smp_invalidate(0, 0, 0, 0);
}

void smp_invalidate_mm(struct mm_struct *mm)
{
	smp_invalidate(1, (unsigned long) mm, 0, 0);
}

void smp_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end)
{
	smp_invalidate(2, (unsigned long) mm, start, end);
}

void smp_invalidate_page(struct vm_area_struct *vmap, unsigned long page)
{
	smp_invalidate(3, (unsigned long)vmap->vm_mm, page, 0);
}

void smp_reschedule_irq(int cpl, struct pt_regs *regs)
{
	if(smp_processor_id() != active_kernel_processor)
		panic("SMP Reschedule on CPU #%d, but #%d is active.\n",
		      smp_processor_id(), active_kernel_processor);
	if(user_mode(regs)) {
		current->utime++;
		if (current->pid) {
			if (current->priority < 15)
				kstat.cpu_nice++;
			else
				kstat.cpu_user++;
		}
		/* Update ITIMER_VIRT for current task if not in a system call */
		if (current->it_virt_value && !(--current->it_virt_value)) {
			current->it_virt_value = current->it_virt_incr;
			send_sig(SIGVTALRM,current,1);
		}
	} else {
		current->stime++;
		if(current->pid)
			kstat.cpu_system++;
#ifdef CONFIG_PROFILE
		if (prof_buffer && current->pid) {
			extern int _stext;
			unsigned long eip = regs->eip - (unsigned long) &_stext;
			eip >>= CONFIG_PROFILE_SHIFT;
			if (eip < prof_len)
				prof_buffer[eip]++;
		}
#endif
	}

	/*
	 * check the cpu time limit on the process.
	 */
	if ((current->rlim[RLIMIT_CPU].rlim_max != RLIM_INFINITY) &&
	    (((current->stime + current->utime) / HZ) >= current->rlim[RLIMIT_CPU].rlim_max))
		send_sig(SIGKILL, current, 1);
	if ((current->rlim[RLIMIT_CPU].rlim_cur != RLIM_INFINITY) &&
	    (((current->stime + current->utime) % HZ) == 0)) {
		unsigned long psecs = (current->stime + current->utime) / HZ;
		/* send when equal */
		if (psecs == current->rlim[RLIMIT_CPU].rlim_cur)
			send_sig(SIGXCPU, current, 1);
		/* and every five seconds thereafter. */
		else if ((psecs > current->rlim[RLIMIT_CPU].rlim_cur) &&
			 ((psecs - current->rlim[RLIMIT_CPU].rlim_cur) % 5) == 0)
			send_sig(SIGXCPU, current, 1);
	}

	/* Update ITIMER_PROF for the current task */
	if (current->it_prof_value && !(--current->it_prof_value)) {
		current->it_prof_value = current->it_prof_incr;
		send_sig(SIGPROF,current,1);
	}

	if(0 > --current->counter || current->pid == 0) {
		current->counter = 0;
		need_resched = 1;
	}
}

/*	
 *	Reschedule call back
 */

void smp_reschedule_irq(int cpl, struct pt_regs *regs)
{
#ifdef DEBUGGING_SMP_RESCHED
	static int ct=0;
	if(ct==0)
	{
		printk("Beginning scheduling on CPU#%d\n",smp_processor_id());
		ct=1;
	}
#endif	
	if(smp_processor_id()!=active_kernel_processor)
		panic("SMP Reschedule on CPU #%d, but #%d is active.\n",
			smp_processor_id(), active_kernel_processor);

	need_resched=1;
}	

/*
 *	Message call back.
 */
 
void smp_message_irq(int cpl, struct pt_regs *regs)
{
	int i=smp_processor_id();

	switch(smp_msg_id) {
	case 0:	/* IRQ 13 testing - boring */
		return;
			
		/*
		 *	A TLB flush is needed.
		 */
		 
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
			;
	default:
		printk("CPU #%d sent invalid cross CPU message to CPU #%d: %X(%lX).\n",
		       smp_src_cpu,smp_processor_id(),smp_msg_id,smp_msg_data);
		break;
	}
}
