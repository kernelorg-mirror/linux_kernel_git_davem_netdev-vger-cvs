/*
 *  linux/arch/sparc/mm/init.c
 *
 *  Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/config.h>
#include <linux/signal.h>
#include <linux/sched.h>
#include <linux/head.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/types.h>
#include <linux/ptrace.h>
#include <linux/mman.h>
#include <linux/mm.h>

#include <asm/system.h>
#include <asm/segment.h>
#include <asm/vac-ops.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/vaddrs.h>

extern void scsi_mem_init(unsigned long);
extern void sound_mem_init(void);
extern void die_if_kernel(char *,struct pt_regs *,long);
extern void show_net_buffers(void);

extern int map_the_prom(int);

struct sparc_phys_banks sp_banks[SPARC_PHYS_BANKS];

/* The following number keeps track of which page table is to
 * next be allocated in a page.  This is necessary since there
 * are 16 page tables per page on the space.
 */
unsigned long ptr_in_current_pgd;

/* This keeps track of which physical segments are in use right now. */
unsigned int phys_seg_map[PSEG_ENTRIES];
unsigned int phys_seg_life[PSEG_ENTRIES];

/* Context allocation. */
struct task_struct *ctx_tasks[MAX_CTXS];
int ctx_tasks_last_frd;

extern int invalid_segment, num_segmaps, num_contexts;

/*
 * BAD_PAGE is the page that is used for page faults when linux
 * is out-of-memory. Older versions of linux just did a
 * do_exit(), but using this instead means there is less risk
 * for a process dying in kernel mode, possibly leaving a inode
 * unused etc..
 *
 * BAD_PAGETABLE is the accompanying page-table: it is initialized
 * to point to BAD_PAGE entries.
 *
 * ZERO_PAGE is a special page that is used for zero-initialized
 * data and COW.
 */
pte_t *__bad_pagetable(void)
{
	memset((void *) EMPTY_PGT, 0, PAGE_SIZE);
	return (pte_t *) EMPTY_PGT;
}

pte_t __bad_page(void)
{
	memset((void *) EMPTY_PGE, 0, PAGE_SIZE);
	return pte_mkdirty(mk_pte((unsigned long) EMPTY_PGE, PAGE_SHARED));
}

unsigned long __zero_page(void)
{
	memset((void *) ZERO_PGE, 0, PAGE_SIZE);
	return (unsigned long) ZERO_PGE;
}

void show_mem(void)
{
	int i,free = 0,total = 0,reserved = 0;
	int shared = 0;

	printk("Mem-info:\n");
	show_free_areas();
	printk("Free swap:       %6dkB\n",nr_swap_pages<<(PAGE_SHIFT-10));
	i = high_memory >> PAGE_SHIFT;
	while (i-- > 0) {
		total++;
		if (mem_map[i] & MAP_PAGE_RESERVED)
			reserved++;
		else if (!mem_map[i])
			free++;
		else
			shared += mem_map[i]-1;
	}
	printk("%d pages of RAM\n",total);
	printk("%d free pages\n",free);
	printk("%d reserved pages\n",reserved);
	printk("%d pages shared\n",shared);
	show_buffers();
#ifdef CONFIG_NET
	show_net_buffers();
#endif
}

extern unsigned long free_area_init(unsigned long, unsigned long);

/*
 * paging_init() sets up the page tables: in the alpha version this actually
 * unmaps the bootup page table (as we're now in KSEG, so we don't need it).
 *
 * The bootup sequence put the virtual page table into high memory: that
 * means that we can change the L1 page table by just using VL1p below.
 */

unsigned long paging_init(unsigned long start_mem, unsigned long end_mem)
{
	unsigned long i, a, b, mask=0;
	pgd_t *pg_dir;
	pte_t *pg_table;
	unsigned long curseg, curpte, num_inval;
	unsigned long address, end_of_kern_static;
	unsigned long ptpp_ctr;

	register int num_segs, num_ctx;
	register char * c;

	num_segs = num_segmaps;
	num_ctx = num_contexts;

	num_segs -= 1;
	invalid_segment = num_segs;

	memset(swapper_pg_dir, 0, PAGE_SIZE);
	memset(pg0, 0, PAGE_SIZE);
	start_mem = PAGE_ALIGN(start_mem);
	start_mem = free_area_init(start_mem, end_mem);

	end_of_kern_static = PAGE_ALIGN((((unsigned long) &end) + 524288));

#ifndef CONFIG_SRMMU
	/* On the sparc we first need to allocate the segmaps for the
	 * PROM's virtual space, and make those segmaps unusable. We
	 * map the PROM in ALL contexts therefore the break key and the
	 * sync command work no matter what state you took the machine
	 * out of
	 */

	start_mem = PAGE_ALIGN(start_mem);
	/* Mark all physical segments as free */
	memset(phys_seg_map, PSEG_AVL, (sizeof(unsigned int[PSEG_ENTRIES])));

#ifdef DEBUG_PAGING
	printk("mapping the prom...\n");
#endif
	num_segs = map_the_prom(num_segs);

	/* Set up static page tables in kernel space, this will be used
	 * so that the low-level page fault handler can fill in missing
	 * TLB entries since all mmu entries cannot be loaded at once
	 * on the sun4c.
	 */

	pg_dir = swapper_pg_dir;
	for(i=0; i<=767; i++) {
		if(i<16) {
			/* Identity map at both 0x00000000 and 0xC000000 */
			pgd_val(pg_dir[i]) = _PAGE_TABLE |
				((((unsigned long) (pg0+(64*i))) >> (_PGD_PAGE_SHIFT))
				 &_PGD_PFN_MASK);
			pgd_val(pg_dir[i+768]) = _PAGE_TABLE |
				((((unsigned long) (pg0+(64*i))) >> (_PGD_PAGE_SHIFT))
				 &_PGD_PFN_MASK);
		} else {
			pgd_val(pg_dir[i])=0;
			pgd_val(pg_dir[i+768])=0;
		}
	}

	/* First set up swapper_pg_dir for the first 4MB */

	pg_table = (pte_t *) pgd_page(*pgd_offset(&init_task,0));

	for(i=0; i<(4*1024*1024); i+=PAGE_SIZE) {
		if(i<end_of_kern_static)
			pte_val(*pg_table++) = get_pte(i);
		else
			pte_clear(pg_table++);
	}

	address = 0; /* ((unsigned long) &end) + 524288; */
	curseg = curpte = num_inval = ptpp_ctr = 0;
	pg_dir = swapper_pg_dir;	
	while(address < end_mem) {
		if (!pgd_val(pg_dir[768])) {
			pgd_set(&pg_dir[768], (pte_t *) start_mem);
			start_mem += (PAGE_TABLE_SIZE);
		}
		pg_table = (pte_t *) pgd_page(pg_dir[768]);
		pgd_set(&pg_dir[768], pg_table);
		pgd_set(&pg_dir[0], pg_table);
		for(i = 0; i < PTRS_PER_PTE; i++,pg_table++) {
			if(address >= (4*1024*1024))
				pte_clear(pg_table);

			address += PAGE_SIZE;
		}
		pg_dir++;
	}

	ptr_in_current_pgd = start_mem;

#ifdef DEBUG_PAGING
	printk("priming mmu TLB...\n");
#endif
	address = 0;
	while(address < end_mem) {
		if(curpte == 0)
		{
			put_segmap((address&PGDIR_MASK), curseg);
			put_segmap(((address+0xC0000000)&PGDIR_MASK), curseg);
		}
		for(i=0; sp_banks[i].num_bytes != 0; i++)
			if((address >= sp_banks[i].base_addr) && 
			   (address < (sp_banks[i].base_addr + sp_banks[i].num_bytes)))
				goto good_address;
		/* No physical memory here, so set the virtual segment to
		 * the invalid one, and put an invalid pte in the static
		 * kernel table.
		 */
		curpte++; num_inval++;
		if(curpte > 63) {
			if(curpte == num_inval) {
				put_segmap((address&PGDIR_MASK), invalid_segment);
				put_segmap(((address+0xC0000000)&PGDIR_MASK),
					   invalid_segment);
			} else {
				/* Mark as used, in mem_init we'll mark it PSEG_KERNEL
				 * if necessary.
				 */
				phys_seg_map[curseg] = PSEG_USED;
				curseg++;
			}
			curpte = num_inval = 0;
		}
		address += PAGE_SIZE;
		continue;

	good_address:
		/* Create pte entry. */
		if(address >= end_of_kern_static) {
			put_pte(address, pte_val(mk_pte(address, PAGE_KERNEL)));
			pg_table = (pte_t *) pgd_page(*pgd_offset(&init_task, address));
			pg_table += ((address >> PAGE_SHIFT) & (PTRS_PER_PTE-1));
			*pg_table = mk_pte(address, PAGE_KERNEL);
		}

		curpte++;
		if(curpte > 63) {
			curpte = num_inval = 0;

			/* Mark as used, in mem_init we'll mark it PSEG_KERNEL
			 * if necessary.
			 */
			phys_seg_map[curseg] = PSEG_USED;
			curseg++;
		}
		address += PAGE_SIZE;
	}


	/* Unmap first page to catch NULL pointer dereferences */
	put_pte((unsigned long) 0x0, 0x0);
	pg_table = (pte_t *) pgd_page(*pgd_offset(&init_task,0));
	pte_clear(pg_table);

	/* Now make the rest of the virtual segmaps point to
	 * the invalid physical segmap.
	 */
#ifdef DEBUG_PAGING
	printk("Invalidating rest of segmap...");
#endif
	address=PGDIR_ALIGN(address);
	while(address < (0xC000000)) {
		put_segmap((address&PGDIR_MASK), invalid_segment);
		put_segmap(((address+0xC000000)&PGDIR_MASK), invalid_segment);
		address += PGDIR_SIZE;
	}
#ifdef DEBUG_PAGING
	printk("done\n");
#endif
	start_mem = PAGE_ALIGN(start_mem);
	/* ok, allocate the kernel pages, map them in all contexts
	 * (with help from the prom), and lock them. Isn't the sparc
	 * fun kiddies? TODO
	 */

	b=PGDIR_ALIGN(start_mem)>>18;
	c= (char *)0x0;

#ifdef DEBUG_PAGING
	printk("mapping kernel in all contexts...\n");
#endif
	for(a=0; a<b; a++) {
		for(i=0; i<num_contexts; i++) {
			/* map the kernel virt_addrs */
			(*(romvec->pv_setctxt))(i, (char *) c, a);
		}
		c += PMD_SIZE;
	}

	/* Make the kernel text unwritable and cacheable, the prom
	 * loaded our text as writable, only sneaky sunos kernels need
	 * self-modifying code.
	 */

	a= (unsigned long) &etext;
	mask=~(PTE_NC|PTE_W);    /* make cacheable + not writable */

	/* must do for every segment since kernel uses all contexts
	 * and unlike some sun kernels I know of, we can't hard wire
	 * context 0 just for the kernel, that is unnecessary.
	 */

	for(i=0; i<8; i++) {
		b=(((unsigned long) &empty_zero_page)+PAGE_SIZE);

		switch_to_context(i);
		for(;b<a; b+=PAGE_SIZE) {
			put_pte(b, (get_pte(b) & mask));
		}
	}

	invalidate(); /* flush the virtual address cache */
	switch_to_context(0);
#endif /* (CONFIG_SRMMU) */

	/* Initialize every ctx_task to NULL which means unallocated. */
	for(i=0; i<MAX_CTXS; i++) ctx_tasks[i] = NULL;
	ctx_tasks_last_frd = 0;

	return start_mem;
}

void mem_init(unsigned long start_mem, unsigned long end_mem)
{
	int codepages = 0;
	int reservedpages = 0;
	int datapages = 0;
	int i = 0;
	int segmap = 0;
	unsigned long tmp, limit, tmp2, addr;
	extern char etext;

	end_mem &= PAGE_MASK;
	high_memory = end_mem;

	start_mem = PAGE_ALIGN(start_mem);

	for(i = 0; sp_banks[i].num_bytes != 0; i++) {
		tmp = sp_banks[i].base_addr;
		limit = (sp_banks[i].base_addr + sp_banks[i].num_bytes);

		while(tmp<limit) {
			if(tmp<start_mem) {
				mem_map[MAP_NR(tmp)] = MAP_PAGE_RESERVED;
			} else {
				mem_map[MAP_NR(tmp)] = 0;
			}
			tmp += PAGE_SIZE;
		}
	}

#ifdef CONFIG_SCSI
	scsi_mem_init(high_memory);
#endif

	for (addr = PAGE_SIZE; addr < high_memory; addr += PAGE_SIZE) {
		if(mem_map[MAP_NR(addr)]) {
			if (addr < (unsigned long) &etext)
				codepages++;
			else if(addr < start_mem)
				datapages++;
			else
				reservedpages++;
			continue;
		}
		mem_map[MAP_NR(addr)] = 1;
		free_page(addr);
	}

	tmp2 = nr_free_pages << PAGE_SHIFT;

	printk("Memory: %luk/%luk available (%dk kernel code, %dk reserved, %dk data)\n",
	       tmp2 >> 10,
	       high_memory >> 10,
	       codepages << (PAGE_SHIFT-10),
	       reservedpages << (PAGE_SHIFT-10),
	       datapages << (PAGE_SHIFT-10));

/* Heh, test write protection just like the i386, this is bogus but it is
 * fun to do ;)
 */
#ifndef CONFIG_SRMMU
	wp_works_ok = -1;
	pg0[0] = pte_val(mk_pte(0, PAGE_READONLY));
	put_pte((unsigned long) 0x0, pg0[0]);

	/* Let it rip... */
	__asm__ __volatile__("st %%g0, [0x0]\n\t": : :"memory");
	pg0[0] = 0;
	if (wp_works_ok < 0)
		wp_works_ok = 0;

	/* Make all kernet static segmaps PSEG_KERNEL. */
	for(addr=0; addr<start_mem; addr+=PGDIR_SIZE)
		phys_seg_map[get_segmap(addr)]=PSEG_KERNEL;

	phys_seg_map[invalid_segment]=PSEG_KERNEL;

	for(segmap=invalid_segment; segmap<PSEG_ENTRIES; segmap++)
		phys_seg_map[segmap]=PSEG_RSV;

#ifdef DEBUG_MEMINIT
	printk("Breaker breaker...Roger roger.... Over and out...\n");
#endif
	invalidate();
#endif /* (CONFIG_SRMMU) */

	return;
}

void si_meminfo(struct sysinfo *val)
{
	int i;

	i = high_memory >> PAGE_SHIFT;
	val->totalram = 0;
	val->sharedram = 0;
	val->freeram = nr_free_pages << PAGE_SHIFT;
	val->bufferram = buffermem;
	while (i-- > 0)  {
		if (mem_map[i] & MAP_PAGE_RESERVED)
			continue;
		val->totalram++;
		if (!mem_map[i])
			continue;
		val->sharedram += mem_map[i]-1;
	}
	val->totalram <<= PAGE_SHIFT;
	val->sharedram <<= PAGE_SHIFT;
	return;
}
