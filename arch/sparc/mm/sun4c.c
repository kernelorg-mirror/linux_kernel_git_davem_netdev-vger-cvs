/* sun4c.c:  Sun4C specific mm routines.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/* The SUN4C has an MMU based upon a Translation Lookaside Buffer scheme
 * where only so many translations can be loaded at once.  As Linus said
 * in Boston, this is a broken way of doing things.
 */

#include <linux/kernel.h>  /* for printk */
#include <linux/sched.h>

#include <asm/processor.h> /* for wp_works_ok */
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/vac-ops.h>

unsigned int sun4c_pmd_align(unsigned int addr) { return SUN4C_PMD_ALIGN(addr); }
unsigned int sun4c_pgdir_align(unsigned int addr) { return SUN4C_PGDIR_ALIGN(addr); }

unsigned long
sun4c_vmalloc_start(void)
{
	return ((high_memory + SUN4C_VMALLOC_OFFSET) & ~(SUN4C_VMALLOC_OFFSET-1));
}

/* Note that I have 16 page tables per page, thus four less
 * bits of shifting than normal.
 */

unsigned long
sun4c_pte_page(pte_t pte)
{
	return ((pte_val(pte) & _SUN4C_PFN_MASK) << (PAGE_SHIFT));
}

unsigned long 
sun4c_pmd_page(pmd_t pmd)
{
	return ((pmd_val(pmd) & _SUN4C_PGD_PFN_MASK) << (_SUN4C_PGD_PAGE_SHIFT));
}

unsigned long
sun4c_pgd_page(pgd_t pgd)
{
	return ((pgd_val(pgd) & _SUN4C_PGD_PFN_MASK) << (_SUN4C_PGD_PAGE_SHIFT));
}

/* This is a nop on the sun4c. */
void
sun4c_update_rootmmu_dir(struct task_struct *tsk, pgd_t *pgdir) { return; }

int sun4c_pte_none(pte_t pte)		{ return !pte_val(pte); }
int sun4c_pte_present(pte_t pte)	{ return pte_val(pte) & _SUN4C_PAGE_VALID; }
int sun4c_pte_inuse(pte_t *ptep)        { return mem_map[MAP_NR(ptep)] != 1; }
void sun4c_pte_clear(pte_t *ptep)	{ pte_val(*ptep) = 0; }
void sun4c_pte_reuse(pte_t *ptep)
{
  if(!(mem_map[MAP_NR(ptep)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(ptep)]++;
}

int sun4c_pmd_none(pmd_t pmd)		{ return !pmd_val(pmd); }
int sun4c_pmd_bad(pmd_t pmd)
{
	return ((pmd_val(pmd) & _SUN4C_PGD_MMU_MASK) != _SUN4C_PAGE_TABLE);
}

int sun4c_pmd_present(pmd_t pmd)	{ return pmd_val(pmd) & _SUN4C_PAGE_VALID; }
int sun4c_pmd_inuse(pmd_t *pmdp)        { return 0; }
void sun4c_pmd_clear(pmd_t *pmdp)	{ pmd_val(*pmdp) = 0; }
void sun4c_pmd_reuse(pmd_t * pmdp)      { }

int sun4c_pgd_none(pgd_t pgd)		{ return 0; }
int sun4c_pgd_bad(pgd_t pgd)		{ return 0; }
int sun4c_pgd_present(pgd_t pgd)	{ return 1; }
int sun4c_pgd_inuse(pgd_t *pgdp)        { return mem_map[MAP_NR(pgdp)] != 1; }
void sun4c_pgd_clear(pgd_t * pgdp)	{ }
void sun4c_pgd_reuse(pgd_t *pgdp)
{
  if (!(mem_map[MAP_NR(pgdp)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(pgdp)]++;
}

/*
 * The following only work if pte_present() is true.
 * Undefined behaviour if not..
 */
int sun4c_pte_read(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_VALID; }
int sun4c_pte_write(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_WRITE; }
int sun4c_pte_exec(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_VALID; }
int sun4c_pte_dirty(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_DIRTY; }
int sun4c_pte_young(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_REF; }
int sun4c_pte_cow(pte_t pte)		{ return pte_val(pte) & _SUN4C_PAGE_COW; }

pte_t sun4c_pte_wrprotect(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_WRITE; return pte; }
pte_t sun4c_pte_rdprotect(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_PRIV; return pte; }
pte_t sun4c_pte_exprotect(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkclean(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_DIRTY; return pte; }
pte_t sun4c_pte_mkold(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_REF; return pte; }
pte_t sun4c_pte_uncow(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_COW; return pte; }
pte_t sun4c_pte_mkwrite(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_WRITE; return pte; }
pte_t sun4c_pte_mkread(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkexec(pte_t pte)	{ pte_val(pte) &= ~_SUN4C_PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkdirty(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_DIRTY; return pte; }
pte_t sun4c_pte_mkyoung(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_REF; return pte; }
pte_t sun4c_pte_mkcow(pte_t pte)	{ pte_val(pte) |= _SUN4C_PAGE_COW; return pte; }

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
pte_t
sun4c_mk_pte(unsigned long page, pgprot_t pgprot)
{
	pte_t pte;
	pte_val(pte) = ((page>>PAGE_SHIFT)&_SUN4C_PFN_MASK);
	pte_val(pte) |= (pgprot_val(pgprot) & _SUN4C_MMU_MASK);
	return pte;
}

void
sun4c_pgd_set(pgd_t * pgdp, pte_t * ptep)
{
	pgd_val(*pgdp) = (_SUN4C_PAGE_TABLE & _SUN4C_PGD_MMU_MASK);
	pgd_val(*pgdp) |= ((((unsigned long) ptep) >> (_SUN4C_PGD_PAGE_SHIFT)) & _SUN4C_PGD_PFN_MASK);
}

pte_t
sun4c_pte_modify(pte_t pte, pgprot_t newprot)
{
	pte_val(pte) = (pte_val(pte) & _SUN4C_PAGE_CHG_MASK);
	pte_val(pte) |= pgprot_val(newprot);
	return pte;
}

/* to find an entry in a page-table-directory */
pgd_t *
sun4c_pgd_offset(struct task_struct * tsk, unsigned long address)
{
	return (pgd_t *) tsk->tss.pgd_ptr + (address >> SUN4C_PGDIR_SHIFT);
}

/* Find an entry in the second-level page table.. */
pmd_t *
sun4c_pmd_offset(pgd_t * dir, unsigned long address)
{
	return (pmd_t *) dir;
}

/* Find an entry in the third-level page table.. */ 
pte_t *
sun4c_pte_offset(pmd_t * dir, unsigned long address)
{
	return (pte_t *) sun4c_pmd_page(*dir) +	((address >> PAGE_SHIFT) & (SUN4C_PTRS_PER_PTE - 1));
}

/*
 * Allocate and free page tables. The xxx_kernel() versions are
 * used to allocate a kernel page table - this turns on ASN bits
 * if any, and marks the page tables reserved.
 */
void
sun4c_pte_free_kernel(pte_t *pte)
{
	mem_map[MAP_NR(pte)] = 1;
	free_page((unsigned long) pte);
}

static inline void
sun4c_pmd_set(pmd_t * pmdp, pte_t * ptep)
{
	pmd_val(*pmdp) = (_SUN4C_PAGE_TABLE & _SUN4C_PGD_MMU_MASK);
	pmd_val(*pmdp) |= ((((unsigned long) ptep) >> (_SUN4C_PGD_PAGE_SHIFT)) & _SUN4C_PGD_PFN_MASK);
}


#define DEBUG_PTE_ALLOC_KERNEL

pte_t *
sun4c_pte_alloc_kernel(pmd_t *pmd, unsigned long address)
{
	pte_t *page;

#ifdef DEBUG_PTE_ALLOC_KERNEL
	printk("sun4c_pte_alloc_kernel: (pmd = %p, address = %08lx)\n",
	       pmd, address);
#endif

	address = (address >> PAGE_SHIFT) & (SUN4C_PTRS_PER_PTE - 1);

#ifdef DEBUG_PTE_ALLOC_KERNEL
	printk("address after offset calc = %08lx\n", address);
#endif

	if (sun4c_pmd_none(*pmd)) {
		/* I hope this works like I intend it to */

#ifdef DEBUG_PTE_ALLOC_KERNEL
		printk("sun4c_pte_alloc_kernel: pmd_none is true pmd_val(*pmd) = %08lx\n",
		       (unsigned long) pmd_val(*pmd));
#endif

		/* New scheme, use a whole page, grrr ;( */
		page = (pte_t *) get_free_page(GFP_KERNEL);

#ifdef DEBUG_PTE_ALLOC_KERNEL
		printk("pte_alloc_kernel: get_free_page returns %p\n", page);
#endif

		if (sun4c_pmd_none(*pmd)) {

#ifdef DEBUG_PTE_ALLOC_KERNEL
			printk("sun4c_pte_alloc_kernel: sun4c_pmd_none is true pmd_val(*pmd) = %08lx\n",
			       (unsigned long) pmd_val(*pmd));
#endif

			if (page) {

#ifdef DEBUG_PTE_ALLOC_KERNEL
				printk("sun4c_pte_alloc_kernel: Page is ok, setting ");
#endif

				sun4c_pmd_set(pmd, page);

#ifdef DEBUG_PTE_ALLOC_KERNEL
				printk("pmd_val(*pmd) to %08lx\n",
				       (unsigned long) pmd_val(*pmd));
#endif

				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;

#ifdef DEBUG_PTE_ALLOC_KERNEL
				printk("sun4c_pte_alloc_kernel: Returning page(%08lx) + address(%08lx) = %08lx\n",
				       (unsigned long) page,
				       (unsigned long) address,
				       (unsigned long) (page + address));
#endif

				return page + address;
			}

#ifdef DEBUG_PTE_ALLOC_KERNEL
			printk("sun4c_pte_alloc_kernel: Uh oh making page bad because \"page\" was NULL\n");
#endif

			sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);

#ifdef DEBUG_PTE_ALLOC_KERNEL
			printk("sun4c_pte_alloc_kernel: pmd_val(*pmd) = %08lx  returning NULL\n",
			       (unsigned long) pmd_val(*pmd));
#endif

			return NULL;
		}

#ifdef DEBUG_PTE_ALLOC_KERNEL
		printk("sun4c_pte_alloc_kernel: Freeing page, aieee\n");
#endif

		free_page((unsigned long) page);

	}
	if (sun4c_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
		sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);

#ifdef DEBUG_PTE_ALLOC_KERNEL
		printk("sun4c_pte_alloc_kernel: Returning NULL\n");
#endif

		return NULL;
	}

#ifdef DEBUG_PTE_ALLOC_KERNEL
	printk("sun4c_pte_alloc_kernel: Returning sun4c_pmd_page(*pmd<%08lx,%08lx>)<%08lx> + address<%08lx> = %08lx\n",
	       (unsigned long) pmd,
	       (unsigned long) pmd_val(*pmd),
	       (unsigned long) sun4c_pmd_page(*pmd),
	       (unsigned long) address,
	       (unsigned long) (sun4c_pmd_page(*pmd) + address));
#endif

	return (pte_t *) sun4c_pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
/* #define DEBUG_PMD_FREE_KERNEL */
void
sun4c_pmd_free_kernel(pmd_t *pmd)
{
#ifdef DEBUG_PMD_FREE_KERNEL
	printk("sun4c_pmd_free_kernel pmdp<%08lx>pmd_val<%08lx>\n", 
	       (unsigned long) pmd,
	       (unsigned long) pmd_val(*pmd));
#endif
	return;
}

/* #define DEBUG_PMD_ALLOC_KERNEL */

pmd_t *
sun4c_pmd_alloc_kernel(pgd_t *pgd, unsigned long address)
{
#ifdef DEBUG_PMD_ALLOC_KERNEL
	printk("sun4c_pmd_alloc_kernel: pgdp<%08lx>pgd_val<%08lx> address<%08lx>\n",
	       (unsigned long) pgd, 
	       (unsigned long) pgd_val(*pgd),
	       (unsigned long) address);
#endif
	return (pmd_t *) pgd;
}

/* #define DEBUG_PTE_FREE */

void
sun4c_pte_free(pte_t *pte)
{
#ifdef DEBUG_PTE_FREE
	printk("sun4c_pte_free: ptep<%08lx>pte_val<%08lx>\n",
	       (unsigned long) pte,
	       (unsigned long) pte_val(*pte));
#endif
	free_page((unsigned long) pte);
}

pte_t *
sun4c_pte_alloc(pmd_t * pmd, unsigned long address)
{
	pte_t *page;

	address = (address >> PAGE_SHIFT) & (SUN4C_PTRS_PER_PTE - 1);
	if (sun4c_pmd_none(*pmd)) {

		page = (pte_t *) get_free_page(GFP_KERNEL);

		if (sun4c_pmd_none(*pmd)) {
			if (page) {
				sun4c_pmd_set(pmd, page);
				return page + address;
			}
			sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);

	}
	if (sun4c_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc: %08lx\n", pmd_val(*pmd));
		sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
		halt();
		return NULL;
	}
	return (pte_t *) sun4c_pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
void 
sun4c_pmd_free(pmd_t * pmd)
{
	return;
}

pmd_t *
sun4c_pmd_alloc(pgd_t * pgd, unsigned long address)
{
	return (pmd_t *) pgd;
}

void
sun4c_pgd_free(pgd_t *pgd)
{
	free_page((unsigned long) pgd);
}

/* A page directory on the sun4c needs 64k, thus we request an order of
 * four.  We must also clear it by hand, very inefficient.
 */

pgd_t *
sun4c_pgd_alloc(void)
{
	unsigned long pgdp;
	pgdp = __get_free_pages(GFP_KERNEL, 4);
	if (pgdp)
		memset((void *) pgdp, 0, (64*1024));
	return (pgd_t *) pgdp;
}

void
sun4c_invalidate(void)
{
	flush_vac_context();
}

void
sun4c_switch_to_context(int context)
{
	__asm__ __volatile__("stba %0, [%1] 0x2" : :
			     "r" (context),
			     "r" (0x30000000));		       

	return;
}

int 
sun4c_get_context(void)
{
	register int ctx;

	__asm__ __volatile__("lduba [%1] 0x2, %0" :
			     "=r" (ctx) :
			     "r" (0x30000000));

	return ctx;
}

/* Low level IO area allocation on the Sun4c MMU. */
void sun4c_mapioaddr(unsigned long physaddr, unsigned long virt_addr)
{
  unsigned long page_entry;

  page_entry = physaddr >> PAGE_SHIFT;
  page_entry |= (PTE_V | PTE_ACC | PTE_NC | PTE_IO);  /* kernel io addr */

  put_pte(virt_addr, page_entry);
  return;
}

/* Paging initialization on the Sun4c. */
extern unsigned long free_area_init(unsigned long, unsigned long);
extern int map_the_prom(int);
extern struct sparc_phys_banks sp_banks[SPARC_PHYS_BANKS];

/* This code was soooo krufty, I have to rewrite this now! XXX */

#define DEBUG_PAGING
unsigned long
sun4c_paging_init(unsigned long start_mem, unsigned long end_mem)
{
	unsigned long i, a, b, mask=0;
	pgd_t *pg_dir;
	pte_t *pg_table;
	unsigned long curseg, curpte, num_inval;
	unsigned long address, end_of_kern_static;
	unsigned long ptpp_ctr;

	register int num_segs, num_ctx, seg_used;
	register char * c;

	num_segs = num_segmaps;
	num_ctx = num_contexts;

	num_segs -= 1;
	invalid_segment = num_segs; /* 127 on most sun4c's, 255 on SS2 I think */

	memset(swapper_pg_dir, 0, PAGE_SIZE);
	memset(pg0, 0, PAGE_SIZE);
	start_mem = PAGE_ALIGN(start_mem);
	start_mem = free_area_init(start_mem, end_mem);

	/* Remember this is in upper addresses */
	end_of_kern_static = PAGE_ALIGN((((unsigned long) &end) + 524288));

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
	 * on the sun4c.  Only keep the 0xf8000000 mapping of the kernel.
	 */

	pg_dir = swapper_pg_dir;
	for(i=0; i<=SUN4C_PTRS_PER_PGD; i++) {
		if(i<16) sun4c_pgd_set(&pg_dir[i], (pte_t *) (pg0+(64*i)));
		if(i>=16 && i<3968) pgd_val(pg_dir[i])=0;
		if(i>=15872 && i<(15872 + 16))
		   sun4c_pgd_set(&pg_dir[i], (pte_t *) (pg0+(64*(i-15872))));
		if(i>=(15872+16)) pgd_val(pg_dir[i])=0;
	}

        printk("Mapped swapper_pg_dir for 0 -> 4MB and 0xf8000000 -> (0xf80000+4MB)\n");
#if 0
	printk("Table DUMP:\n");
	pg_dir = swapper_pg_dir;
	for(i=0; i<=SUN4C_PTRS_PER_PGD; i++) {
		if((i>16 && i<15872) || (i>(15872+16))) {
			pg_dir++;
			continue;
		}
		printk("%d <%08lx> PAGE_TABLE_PTR<%08lx> PROT<%08lx> start addr<%08lx>\n",
		       (int) i, (unsigned long) pgd_val(*pg_dir),
		       (unsigned long) ((pgd_val(*pg_dir) & _SUN4C_PGD_PFN_MASK) << _SUN4C_PGD_PAGE_SHIFT),
		       (unsigned long) ((pgd_val(*pg_dir) & _SUN4C_PGD_MMU_MASK)),
		       (unsigned long) (i << SUN4C_PGDIR_SHIFT));
		pg_dir++;
	}
#endif

	/* First set up swapper_pg_dir for the first 4MB */

	pg_table = (pte_t *) sun4c_pgd_page(*pgd_offset(&init_task,0xf8000000));
	for(i=0xf8000000; i<((4*1024*1024) + 0xf8000000); i+=PAGE_SIZE) {
		if(i<end_of_kern_static)
			pte_val(*pg_table++) = get_pte(i);
		else
			sun4c_pte_clear(pg_table++);
	}

	printk("Set up page tables for first 4MB\n");
#if 0
	pg_table = (pte_t *) sun4c_pgd_page(*pgd_offset(&init_task,0xf8000000));
	printk("Initial pg_table = %p <%08lx>\n", pg_table, pte_val(*pg_table));
	for(i=0xf8000000; i<((4*1024*1024) + 0xf8000000); i+=PAGE_SIZE) {
		if(i<end_of_kern_static) {
			printk("highaddr<%08lx> pgd<%08lx> pte<%08lx> lowaddr<%08lx> pgd<%08lx> pte<%08lx>\n",
			       (unsigned long) i,
			       (unsigned long) pgd_val(*sun4c_pgd_offset(&init_task, i)),
			       (unsigned long) pte_val(*sun4c_pte_offset((pmd_t *)sun4c_pgd_offset(&init_task, i), i)),
			       (unsigned long) (i - 0xf8000000),
			       (unsigned long) pgd_val(*sun4c_pgd_offset(&init_task, (i - 0xf8000000))),
			       (unsigned long) pte_val(*sun4c_pte_offset((pmd_t *)sun4c_pgd_offset(&init_task, (i - 0xf8000000)), (i - 0xf8000000))));
		};
		if(i>=end_of_kern_static) pg_table++;
	}
#endif

	address = 0; /* ((unsigned long) &end) + 524288; */
	curseg = curpte = num_inval = ptpp_ctr = 0;
	pg_dir = swapper_pg_dir;	
	while(address < (end_mem - 0xf8000000)) {
		if (!pgd_val(pg_dir[0])) {
			sun4c_pgd_set(&pg_dir[0], (pte_t *) start_mem);
			memset((void *) start_mem, 0, SUN4C_PAGE_TABLE_SIZE);
			start_mem += (SUN4C_PAGE_TABLE_SIZE);
		}
		pg_table = (pte_t *) sun4c_pgd_page(pg_dir[0]);
		for(i = 0; i < PTRS_PER_PTE; i++,pg_table++) {
			if(address >= (4*1024*1024))
				sun4c_pte_clear(pg_table);
			address += PAGE_SIZE;
		}
		pg_dir++;
	}

	ptr_in_current_pgd = start_mem;

#ifdef DEBUG_PAGING
	printk("priming mmu TLB...\n");
#endif
	address = 0; seg_used = 0;
	while(address < (end_mem - 0xf8000000)) {
		if(curpte == 0)
		{
			put_segmap((address&SUN4C_PGDIR_MASK), curseg);
			seg_used = 0; /* Reset state */
		}
		for(i=0; sp_banks[i].num_bytes != 0; i++)
			if((address >= sp_banks[i].base_addr) && 
			   (address < (sp_banks[i].base_addr + sp_banks[i].num_bytes)))
				goto good_address;
		/* No physical memory here, so set the virtual segment to
		 * the invalid one, and put an invalid pte in the static
		 * kernel table.
		 */
		curpte++;
		if(curpte > 63) {
			if(!seg_used) {
				put_segmap((address&SUN4C_PGDIR_MASK), invalid_segment);
			} else {
				/* Mark as used, in mem_init we'll mark it PSEG_KERNEL
				 * if necessary.
				 */
				phys_seg_map[curseg] = PSEG_USED;
				curseg++;
			}
			seg_used = 0;  /* Reset state */
			curpte = 0;
		}
		address += PAGE_SIZE;
		continue;

	good_address:
		/* Create pte entry. */
		if(address >= (end_of_kern_static - 0xf8000000)) {
			put_pte(address, pte_val(sun4c_mk_pte(address, SUN4C_PAGE_KERNEL)));
			pg_table = sun4c_pte_offset((pmd_t *) sun4c_pgd_offset(&init_task, address), address);
			*pg_table = sun4c_mk_pte(address, SUN4C_PAGE_KERNEL);
			seg_used = 1; /* This segmap is now in use */
		}

		curpte++;
		if(curpte > 63) {
			/* Mark as used, in mem_init we'll mark it PSEG_KERNEL
			 * if necessary.
			 */
			phys_seg_map[curseg] = PSEG_USED;
			curseg++;
			curpte = 0;
			seg_used = 0; /* Reset state */
		}
		address += PAGE_SIZE;
	}


	/* Unmap first page to catch NULL pointer dereferences */
	put_pte((unsigned long) 0x0, 0x0);
	put_pte((unsigned long) 0xf8000000, 0x0);
	pg_table = (pte_t *) sun4c_pgd_page(*sun4c_pgd_offset(&init_task,0));
	sun4c_pte_clear(pg_table);
	pg_table = (pte_t *) sun4c_pgd_page(*sun4c_pgd_offset(&init_task,0xf8000000));
	sun4c_pte_clear(pg_table);

	/* Now make the rest of the virtual segmaps point to
	 * the invalid physical segmap.
	 */
#ifdef DEBUG_PAGING
	printk("Invalidating rest of segmap...");
#endif
	address=SUN4C_PGDIR_ALIGN(address);
	while(address < (0x1fffffff)) {
		put_segmap((address&SUN4C_PGDIR_MASK), invalid_segment);
		pg_dir = sun4c_pgd_offset(&init_task, address);
		pgd_val(*pg_dir) = 0;
		address += SUN4C_PGDIR_SIZE;
	}
	/* This is the hole in the address space */
	while(address < 0xe0000000) {
		pg_dir = sun4c_pgd_offset(&init_task, address);
		pgd_val(*pg_dir) = 0;
		address += SUN4C_PGDIR_SIZE;
	}
	address=SUN4C_PGDIR_ALIGN(0xe0000000);
	while(address < (0xf8000000)) {  /* Don't stomp on the kernel */
		put_segmap((address&SUN4C_PGDIR_MASK), invalid_segment);
		pg_dir = sun4c_pgd_offset(&init_task, address);
		pgd_val(*pg_dir) = 0;
		address += SUN4C_PGDIR_SIZE;
	}
#ifdef DEBUG_PAGING
	printk("done\n");
#endif
	start_mem = PAGE_ALIGN(start_mem);

	b=SUN4C_PGDIR_ALIGN((end_of_kern_static - 0xf8000000))>>SUN4C_PGDIR_SHIFT;
	c= (char *)0xf8000000;

#ifdef DEBUG_PAGING
	printk("mapping kernel in all contexts...\n");
#endif
	for(a=0; a<b; a++) {
		for(i=0; i<num_contexts; i++) {
			/* map the kernel virt_addrs */
			(*(romvec->pv_setctxt))(i, (char *) c, a);
		}
		c += SUN4C_PGDIR_SIZE;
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

	for(i=0; i<num_contexts; i++) {
		b=(((unsigned long) &empty_zero_page)+PAGE_SIZE);

		switch_to_context(i);
		for(;b<a; b+=PAGE_SIZE) {
			put_pte(b, (get_pte(b) & mask));
		}
	}

	invalidate(); /* flush the virtual address cache */
	switch_to_context(0);

	/* Initialize every ctx_task to NULL which means unallocated. */
	for(i=0; i<MAX_CTXS; i++) ctx_tasks[i] = NULL;
	ctx_tasks_last_frd = 0;

#if 0
	/* DUMP */
	address = 0;
	printk("Done initialization, dumping page tables for your pleasure\n");
	while(address < 0xf8000000) {
		if(pgd_val(*sun4c_pgd_offset(&init_task, address))) {
			printk("addr<%08lx> pgd<%08lx> ", (unsigned long) address,
			       (unsigned long) pgd_val(*sun4c_pgd_offset(&init_task, address)));
			printk("pte's:\n");
			for(i=0; i<SUN4C_PTRS_PER_PTE; i++) {
				printk("<%08lx>", (unsigned long) pte_val(*sun4c_pte_offset((pmd_t *) sun4c_pgd_offset(&init_task, (address + (i*PAGE_SIZE))), (address + (i*PAGE_SIZE)))));
			}
			printk("\n");
		}
		address += SUN4C_PGDIR_SIZE;
	   }
	halt();
#endif

	return start_mem;
}

/* Test the WP bit on the sun4c. */
unsigned long
sun4c_test_wp(unsigned long start_mem)
{
	unsigned long addr, segmap;

	wp_works_ok = -1;
	pg0[0] = pte_val(sun4c_mk_pte(0, SUN4C_PAGE_READONLY));
	put_pte((unsigned long) 0x0, pg0[0]);

	/* Let it rip... */
	__asm__ __volatile__("st %%g0, [0x0]\n\t": : :"memory");
	pg0[0] = 0;
	put_pte((unsigned long) 0x0, pg0[0]);
	if (wp_works_ok < 0)
		wp_works_ok = 0;

	/* Make all kernet static segmaps PSEG_KERNEL. */
	for(addr=0xf8000000; addr<start_mem; addr+=SUN4C_PGDIR_SIZE)
		phys_seg_map[get_segmap(addr)]=PSEG_KERNEL;

	phys_seg_map[invalid_segment]=PSEG_KERNEL;

	for(segmap=invalid_segment; segmap<PSEG_ENTRIES; segmap++)
		phys_seg_map[segmap]=PSEG_RSV;

	return start_mem;
}

/* Real work gets done here. */

/* Load up routines and constants for sun4c mmu */
void
ld_mmu_sun4c(void)
{
	printk("Loading sun4c MMU routines\n");

	/* First the constants */
	pmd_shift = SUN4C_PMD_SHIFT;
	pmd_size = SUN4C_PMD_SIZE;
	pmd_mask = SUN4C_PMD_MASK;
	pgdir_shift = SUN4C_PGDIR_SHIFT;
	pgdir_size = SUN4C_PGDIR_SIZE;
	pgdir_mask = SUN4C_PGDIR_MASK;

	ptrs_per_pte = SUN4C_PTRS_PER_PTE;
	ptrs_per_pmd = SUN4C_PTRS_PER_PMD;
	ptrs_per_pgd = SUN4C_PTRS_PER_PGD;

	page_none = SUN4C_PAGE_NONE;
	page_shared = SUN4C_PAGE_SHARED;
	page_copy = SUN4C_PAGE_COPY;
	page_readonly = SUN4C_PAGE_READONLY;
	page_kernel = SUN4C_PAGE_KERNEL;
	page_invalid = SUN4C_PAGE_INVALID;
	
	/* Functions */
	invalidate = sun4c_invalidate;
	switch_to_context = sun4c_switch_to_context;
	pmd_align = sun4c_pmd_align;
	pgdir_align = sun4c_pgdir_align;
	vmalloc_start = sun4c_vmalloc_start;

	pte_page = sun4c_pte_page;
	pmd_page = sun4c_pmd_page;
	pgd_page = sun4c_pgd_page;

	sparc_update_rootmmu_dir = sun4c_update_rootmmu_dir;

	pte_none = sun4c_pte_none;
	pte_present = sun4c_pte_present;
	pte_inuse = sun4c_pte_inuse;
	pte_clear = sun4c_pte_clear;
	pte_reuse = sun4c_pte_reuse;

	pmd_none = sun4c_pmd_none;
	pmd_bad = sun4c_pmd_bad;
	pmd_present = sun4c_pmd_present;
	pmd_inuse = sun4c_pmd_inuse;
	pmd_clear = sun4c_pmd_clear;
	pmd_reuse = sun4c_pmd_reuse;

	pgd_none = sun4c_pgd_none;
	pgd_bad = sun4c_pgd_bad;
	pgd_present = sun4c_pgd_present;
	pgd_inuse = sun4c_pgd_inuse;
	pgd_clear = sun4c_pgd_clear;
	pgd_reuse = sun4c_pgd_reuse;

	mk_pte = sun4c_mk_pte;
	pgd_set = sun4c_pgd_set;
	pte_modify = sun4c_pte_modify;
	pgd_offset = sun4c_pgd_offset;
	pmd_offset = sun4c_pmd_offset;
	pte_offset = sun4c_pte_offset;
	pte_free_kernel = sun4c_pte_free_kernel;
	pmd_free_kernel = sun4c_pmd_free_kernel;
	pte_alloc_kernel = sun4c_pte_alloc_kernel;
	pmd_alloc_kernel = sun4c_pmd_alloc_kernel;
	pte_free = sun4c_pte_free;
	pte_alloc = sun4c_pte_alloc;
	pmd_free = sun4c_pmd_free;
	pmd_alloc = sun4c_pmd_alloc;
	pgd_free = sun4c_pgd_free;
	pgd_alloc = sun4c_pgd_alloc;

	pte_read = sun4c_pte_read;
	pte_write = sun4c_pte_write;
	pte_exec = sun4c_pte_exec;
	pte_dirty = sun4c_pte_dirty;
	pte_young = sun4c_pte_young;
	pte_cow = sun4c_pte_cow;
	pte_wrprotect = sun4c_pte_wrprotect;
	pte_rdprotect = sun4c_pte_rdprotect;
	pte_exprotect = sun4c_pte_exprotect;
	pte_mkclean = sun4c_pte_mkclean;
	pte_mkold = sun4c_pte_mkold;
	pte_uncow = sun4c_pte_uncow;
	pte_mkwrite = sun4c_pte_mkwrite;
	pte_mkread = sun4c_pte_mkread;
	pte_mkexec = sun4c_pte_mkexec;
	pte_mkdirty = sun4c_pte_mkdirty;
	pte_mkyoung = sun4c_pte_mkyoung;
	pte_mkcow = sun4c_pte_mkcow;

	return;
}
