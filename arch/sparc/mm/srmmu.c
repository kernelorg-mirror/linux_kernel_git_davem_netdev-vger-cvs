/* srmmu.c:  SRMMU specific routines for memory management.
 *
 * Copyright (C) 1995 David S. Miller  (davem@caip.rutgers.edu)
 * Copyright (C) 1995 Peter A. Zaitcev (zaitcev@lab.ipmce.su)
 */

#include <linux/kernel.h>  /* for printk */

#include <asm/page.h>
#include <asm/pgtable.h>

unsigned int srmmu_pmd_align(unsigned int addr) { return SRMMU_PMD_ALIGN(addr); }
unsigned int srmmu_pgdir_align(unsigned int addr) { return SRMMU_PGDIR_ALIGN(addr); }

unsigned long
srmmu_vmalloc_start(void)
{
	return ((high_memory + SRMMU_VMALLOC_OFFSET) & ~(SRMMU_VMALLOC_OFFSET-1));
}

unsigned long 
srmmu_pmd_page(pmd_t pmd)
{
	return ((pmd_val(pmd) & (SRMMU_PTD_PTP_MASK)) >> (SRMMU_PTD_PTP_SHIFT));
}

unsigned long
srmmu_pgd_page(pgd_t pgd)
{
	return ((pgd_val(pgd) & (SRMMU_PTD_PTP_MASK)) >> (SRMMU_PTD_PTP_SHIFT));
}

unsigned long 
srmmu_pte_page(pte_t pte)
{
	return ((pte_val(pte) & (SRMMU_PTE_PPN_MASK)) >> (SRMMU_PTE_PPN_SHIFT));
}

/* This must update the context register for this process.  TODO */
void
srmmu_update_rootmmu_dir(struct task_struct *tsk, pgd_t *pgdir) { return; }

int srmmu_pte_none(pte_t pte)		{ return !((pte_val(pte)&(SRMMU_PTE_ET_MASK)) == SRMMU_ET_PTE); }
int srmmu_pte_present(pte_t pte)	{ return pte_val(pte) & _SRMMU_PAGE_VALID; }
int srmmu_pte_inuse(pte_t *ptep)        { return mem_map[MAP_NR(ptep)] != 1; }
void srmmu_pte_clear(pte_t *ptep)	{ pte_val(*ptep) = 0; }
void srmmu_pte_reuse(pte_t *ptep)
{
  if(!(mem_map[MAP_NR(ptep)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(ptep)]++;
}

int srmmu_pmd_none(pmd_t pmd)		{ return !((pmd_val(pmd)&(SRMMU_PTD_ET_MASK)) == SRMMU_ET_PTD); }
int srmmu_pmd_bad(pmd_t pmd)
{
	return ((pmd_val(pmd) & SRMMU_PTD_ET_MASK) != SRMMU_ET_PTD) || 
		(pmd_page(pmd) > high_memory);
}

int srmmu_pmd_present(pmd_t pmd)	{ return pmd_val(pmd) & _SRMMU_PMD_VALID; }
int srmmu_pmd_inuse(pmd_t *pmdp)        { return ((pmd_val(*pmdp)&SRMMU_PTD_ET_MASK) == SRMMU_ET_PTD); }
void srmmu_pmd_clear(pmd_t *pmdp)	{ pmd_val(*pmdp) &= SRMMU_PTD_PTP_MASK; }
void srmmu_pmd_reuse(pmd_t * pmdp)
{
        if (!(mem_map[MAP_NR(pmdp)] & MAP_PAGE_RESERVED))
                mem_map[MAP_NR(pmdp)]++;
}

int srmmu_pgd_none(pgd_t pgd)		{ return !((pgd_val(pgd)&(SRMMU_PTD_ET_MASK)) == SRMMU_ET_PTD); }
int srmmu_pgd_bad(pgd_t pgd)
{
	return ((pgd_val(pgd) & SRMMU_PTD_ET_MASK) != SRMMU_ET_PTD) || 
		(pgd_page(pgd) > high_memory);
}
int srmmu_pgd_present(pgd_t pgd)	{ return pgd_val(pgd) & _SRMMU_PGD_VALID; }
int srmmu_pgd_inuse(pgd_t *pgdp)        { return mem_map[MAP_NR(pgdp)] != 1; }
void srmmu_pgd_clear(pgd_t * pgdp)	{ pgd_val(*pgdp) &= SRMMU_PTD_PTP_MASK; }
void srmmu_pgd_reuse(pgd_t *pgdp)
{
  if (!(mem_map[MAP_NR(pgdp)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(pgdp)]++;
}

/*
 * The following only work if pte_present() is true.
 * Undefined behaviour if not..
 */
int srmmu_pte_read(pte_t pte)		{ return (pte_val(pte) & _SRMMU_PAGE_RDONLY) || (pte_val(pte) & _SRMMU_PAGE_WRITE_USR); }
int srmmu_pte_write(pte_t pte)		{ return pte_val(pte) & _SRMMU_PAGE_WRITE_USR; }
int srmmu_pte_exec(pte_t pte)		{ return pte_val(pte) & _SRMMU_PAGE_EXEC; }
int srmmu_pte_dirty(pte_t pte)		{ return pte_val(pte) & _SRMMU_PAGE_DIRTY; }
int srmmu_pte_young(pte_t pte)		{ return pte_val(pte) & _SRMMU_PAGE_REF; }
int srmmu_pte_cow(pte_t pte)		{ return pte_val(pte) & _SRMMU_PAGE_COW; }

/* When we change permissions, we first clear all bits in the ACCESS field
 * then apply the wanted bits.
 */
pte_t srmmu_pte_wrprotect(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_EXEC; return pte; }
pte_t srmmu_pte_rdprotect(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_NOREAD; return pte; }
pte_t srmmu_pte_exprotect(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_WRITE_USR; return pte; }
pte_t srmmu_pte_mkclean(pte_t pte)	{ pte_val(pte) &= ~_SRMMU_PAGE_DIRTY; return pte; }
pte_t srmmu_pte_mkold(pte_t pte)	{ pte_val(pte) &= ~_SRMMU_PAGE_REF; return pte; }
pte_t srmmu_pte_uncow(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_UNCOW; return pte; }
pte_t srmmu_pte_mkwrite(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_WRITE_USR; return pte; }
pte_t srmmu_pte_mkread(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_RDONLY; return pte; }
pte_t srmmu_pte_mkexec(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_EXEC; return pte; }
pte_t srmmu_pte_mkdirty(pte_t pte)	{ pte_val(pte) |= _SRMMU_PAGE_DIRTY; return pte; }
pte_t srmmu_pte_mkyoung(pte_t pte)	{ pte_val(pte) |= _SRMMU_PAGE_REF; return pte; }
pte_t srmmu_pte_mkcow(pte_t pte)	{ pte_val(pte) &= ~SRMMU_PTE_ACC_MASK; pte_val(pte) |= _SRMMU_PAGE_COW; return pte; }

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
pte_t
srmmu_mk_pte(unsigned long page, pgprot_t pgprot)
{
	pte_t pte;
	pte_val(pte) = ((page<<SRMMU_PTE_PPN_SHIFT)&SRMMU_PTE_PPN_MASK) | pgprot_val(pgprot);
	return pte;
}

void
srmmu_pgd_set(pgd_t * pgdp, pmd_t * pmdp)
{
	pgd_val(*pgdp) = (((((unsigned long) pmdp) << (SRMMU_PTD_PTP_SHIFT)) &
			  SRMMU_PTD_PTP_MASK) & SRMMU_ET_PTD);
}

void
srmmu_pmd_set(pmd_t * pmdp, pte_t * ptep)
{
	pmd_val(*pmdp) = (((((unsigned long) ptep) << (SRMMU_PTD_PTP_SHIFT)) &
			  SRMMU_PTD_PTP_MASK) & SRMMU_ET_PTD);
}

pte_t
srmmu_pte_modify(pte_t pte, pgprot_t newprot)
{
	pte_val(pte) = (pte_val(pte) & (~SRMMU_PTE_ACC_MASK)) | pgprot_val(newprot);
	return pte;
}

/* to find an entry in a page-table-directory */
pgd_t *
srmmu_pgd_offset(struct task_struct * tsk, unsigned long address)
{
	return (pgd_t *) (tsk)->tss.pgd_ptr + (address >> SRMMU_PGDIR_SHIFT);
}

/* Find an entry in the second-level page table.. */
pmd_t *
srmmu_pmd_offset(pgd_t * dir, unsigned long address)
{
	return (pmd_t *) (((unsigned long) dir) + (address >> SRMMU_PMD_SHIFT));
}

/* Find an entry in the third-level page table.. */ 
pte_t *
srmmu_pte_offset(pmd_t * dir, unsigned long address)
{
	return (pte_t *) pmd_page(*dir) +
		((address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1));
}

/*
 * Allocate and free page tables. The xxx_kernel() versions are
 * used to allocate a kernel page table - this turns on ASN bits
 * if any, and marks the page tables reserved.
 */
void
srmmu_pte_free_kernel(pte_t *pte)
{
	mem_map[MAP_NR(pte)] = 1;
	free_page((unsigned long) pte);
}

pte_t *
srmmu_pte_alloc_kernel(pmd_t *pmd, unsigned long address)
{
	pte_t *page;

	address = (address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1);
	if (srmmu_pmd_none(*pmd)) {
		page = (pte_t *) get_free_page(GFP_KERNEL);
		if (srmmu_pmd_none(*pmd)) {
			if (page) {
				srmmu_pmd_set(pmd, page);
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			srmmu_pmd_set(pmd, (pte_t *) SRMMU_ET_INVALID);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (srmmu_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
		srmmu_pmd_set(pmd, (pte_t *) SRMMU_ET_INVALID);
		return NULL;
	}
	return (pte_t *) srmmu_pmd_page(*pmd) + address;
}

/* Full three level on SRMMU */
void
srmmu_pmd_free_kernel(pmd_t *pmd)
{
	mem_map[MAP_NR(pmd)] = 1;
	free_page((unsigned long) pmd);
}

pmd_t *
srmmu_pmd_alloc_kernel(pgd_t *pgd, unsigned long address)
{
	pmd_t *page;

	address = (address >> SRMMU_PMD_SHIFT) & (SRMMU_PTRS_PER_PMD - 1);
	if (srmmu_pgd_none(*pgd)) {
		page = (pmd_t *) get_free_page(GFP_KERNEL);
		if (srmmu_pgd_none(*pgd)) {
			if (page) {
				srmmu_pgd_set(pgd, page);
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			srmmu_pgd_set(pgd, (pmd_t *) SRMMU_ET_INVALID);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (srmmu_pgd_bad(*pgd)) {
		printk("Bad pgd in pmd_alloc_kernel: %08lx\n", pgd_val(*pgd));
		srmmu_pgd_set(pgd, (pmd_t *) SRMMU_ET_INVALID);
		return NULL;
	}
	return (pmd_t *) srmmu_pgd_page(*pgd) + address;
}

void
srmmu_pte_free(pte_t *pte)
{
	free_page((unsigned long) pte);
}

pte_t *
srmmu_pte_alloc(pmd_t * pmd, unsigned long address)
{
	pte_t *page;

	address = (address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1);
	if (pmd_none(*pmd)) {
		page = (pte_t *) get_free_page(GFP_KERNEL);
		if (pmd_none(*pmd)) {
			if (page) {
				srmmu_pmd_set(pmd, page);
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			srmmu_pmd_set(pmd, (pte_t *) SRMMU_ET_INVALID);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
		srmmu_pmd_set(pmd, (pte_t *) SRMMU_ET_INVALID);
		return NULL;
	}
	return (pte_t *) pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
void 
srmmu_pmd_free(pmd_t * pmd)
{
	free_page((unsigned long) pmd);
}

pmd_t *
srmmu_pmd_alloc(pgd_t * pgd, unsigned long address)
{
	pmd_t *page;

	address = (address >> SRMMU_PMD_SHIFT) & (SRMMU_PTRS_PER_PMD - 1);
	if (pgd_none(*pgd)) {
		page = (pmd_t *) get_free_page(GFP_KERNEL);
		if (srmmu_pgd_none(*pgd)) {
			if (page) {
				srmmu_pgd_set(pgd, (pmd_t *) page);
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			srmmu_pgd_set(pgd, (pmd_t *) SRMMU_ET_INVALID);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (srmmu_pgd_bad(*pgd)) {
		printk("Bad pgd in pmd_alloc_kernel: %08lx\n", pgd_val(*pgd));
		srmmu_pgd_set(pgd, (pmd_t *) SRMMU_ET_INVALID);
		return NULL;
	}
	return (pmd_t *) srmmu_pgd_page(*pgd) + address;
}

void
srmmu_pgd_free(pgd_t *pgd)
{
	free_page((unsigned long) pgd);
}

/* A page directory on the srmmu needs 16k, thus we request an order of
 * two.
 *
 * I need 16k for a srmmu page table, so I use kmalloc since kmalloc_init()
 * is called before pgd_alloc ever is (I think).
 */

pgd_t *
srmmu_pgd_alloc(void)
{
	return (pgd_t *) get_free_page(GFP_KERNEL);
}

/* This needs to be written. XXX */
void
srmmu_invalidate(void)
{
	return;
}

/* XXX Needs to be written */
void
srmmu_switch_to_context(int context)
{
	printk("switching to context %d\n", context);

	return;
}

/* XXX Needs to be written. */
int 
srmmu_get_context(void)
{
	register int ctx;

	ctx = 1;

	printk("I need to get a context\n");

	return ctx;
}

/* Low level IO area allocation on the SRMMU. */
void srmmu_mapioaddr(unsigned long physaddr, unsigned long virt_addr)
{
  unsigned long page_entry;

  page_entry = ((physaddr << SRMMU_PTE_PPN_SHIFT) & SRMMU_PTE_PPN_MASK);
  page_entry |= (SRMMU_ET_PTE | SRMMU_ACC_S_RDWREXEC);
  page_entry &= (~SRMMU_PTE_C_MASK);

  /* Here is where we load the pte entry. */
  return;
}

/* Allocate a block of RAM which is aligned to its size.
 */
void *
srmmu_init_alloc(unsigned long *kbrk, unsigned size)
{
	register unsigned mask = size - 1;
	register unsigned long ret;

	if(size & mask) {
		printk("panic: srmmu_init_alloc botch\n");
		prom_halt();
	}
	ret = (*kbrk + mask) & ~mask;
	*kbrk = ret + size;
	memset((void*) ret, 0, size);
	return (void*) ret;
}

/* Perfom a some soft of MMU tablewalk.
 * Long contiguous mappings are not supported (yet ?).
 */
pte_t
srmmu_init_twalk(unsigned root,        /* Physical (high bits are cut) */
int ctx, unsigned virt,
int trace)                             /* TODO chop this out when stable */
{
	unsigned wh;

	if(trace) printk("0x%x:0x%x >> ", ctx, virt);

	if(trace) printk(" 0x%x :", root);
	wh = ldw_sun4m_bypass(root + ctx*sizeof(pte_t));
	if ((wh & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) return __pte(0);
	if(trace) printk(" 0x%x .", wh);
	wh = ldw_sun4m_bypass(
		((wh & SRMMU_PTD_PTP_MASK) << 4)
		+ ((virt & SRMMU_IDX1_MASK) >> SRMMU_IDX1_SHIFT)*sizeof(pte_t));
	if ((wh & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) return __pte(0);
	if(trace) printk(" 0x%x .", wh);
	wh = ldw_sun4m_bypass(
		((wh & SRMMU_PTD_PTP_MASK) << 4)
		+ ((virt & SRMMU_IDX2_MASK) >> SRMMU_IDX2_SHIFT)*sizeof(pte_t));
	if ((wh & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) return __pte(0);
	if(trace) printk(" 0x%x .", wh);
	wh = ldw_sun4m_bypass(
		((wh & SRMMU_PTD_PTP_MASK) << 4)
		+ ((virt & SRMMU_IDX3_MASK) >> SRMMU_IDX3_SHIFT)*sizeof(pte_t));
	if ((wh & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) return __pte(0);
	if(trace) printk(" 0x%x\n", wh);
	return __pte(wh);
}

/* Perform a mapping for the initial debugging of the kernel.
 * I beleive it is needed to register the allocated pages
 * somewhere in the MM. Can I call srmmu_pmd_alloc() at boot?
 * Also note that I map in shadow tables which will be hanged
 * at CTPR later.      --P3
 */

#define KVIRT2PHY(a)  ((a)-0xf8000000)
#define KPHY2VIRT(a)  ((a)+0xf8000000)

unsigned long
srmmu_init_alloc_pte(pte_t *root, unsigned long start_mem,
	int ctx, unsigned virt,        /* Where to map               */
	pte_t pe)                      /* What to map                */
{
	register pte_t *g;
	register unsigned x;

	if((pte_val(root[ctx]) & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) {
		register pte_t *t1;
		t1 = srmmu_init_alloc(&start_mem, 1024*sizeof(pte_t));
		pte_val(root[ctx]) = (KVIRT2PHY((unsigned)t1) >> 4) | SRMMU_ET_PTD;
	}

	g = (pte_t *) KPHY2VIRT((pte_val(root[ctx]) & SRMMU_PTD_PTP_MASK) << 4);
	x = (virt & SRMMU_IDX1_MASK) >> SRMMU_IDX1_SHIFT;
	if((pte_val(g[x]) & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) {
		register pte_t *t2;
		t2 = srmmu_init_alloc(&start_mem, 256*sizeof(pte_t));
		pte_val(g[x]) = (KVIRT2PHY((unsigned)t2) >> 4) | SRMMU_ET_PTD;
	}

	g = (pte_t *) KPHY2VIRT((pte_val(g[x]) & SRMMU_PTD_PTP_MASK) << 4);
	x = (virt & SRMMU_IDX2_MASK) >> SRMMU_IDX2_SHIFT;
	if((pte_val(g[x]) & SRMMU_PTE_ET_MASK) == SRMMU_ET_INVALID) {
		register pte_t *t3;
		t3 = srmmu_init_alloc(&start_mem, 256*sizeof(pte_t));
		pte_val(g[x]) = (KVIRT2PHY((unsigned)t3) >> 4) | SRMMU_ET_PTD;
	}

	g = (pte_t *) KPHY2VIRT((pte_val(g[x]) & SRMMU_PTD_PTP_MASK) << 4);
	x = (virt & SRMMU_IDX3_MASK) >> SRMMU_IDX3_SHIFT;
	if((pte_val(g[x]) & SRMMU_PTE_ET_MASK) != SRMMU_ET_INVALID) {
		printk("panic: srmmu_init_alloc_pte botch1\n");
		prom_halt();
	}
	pte_val(g[x]) = (pte_val(pe) & SRMMU_PTE_PPN_MASK) | SRMMU_ACC_S_RDWREXEC | SRMMU_ET_PTE;

	return start_mem;
}

/* Copy the PROM mappings for its virtual address.
 * In present it is mapped into current context only.
 *
 * Note how we lose higher four bits when converting virtual addresses
 * to physical for bypass loads. We only hope that PROM places its
 * data in lower 4GB.
 */
unsigned long
srmmu_map_the_prom(unsigned long start_mem, pte_t *root)
{
	register unsigned pt;
	unsigned ctx = srmmu_get_context();
	unsigned ctpr = srmmu_get_ctable_ptr();

#if 1
	for(pt = LINUX_OPPROM_BEGVM; pt < LINUX_OPPROM_ENDVM; pt += PAGE_SIZE) {
		pte_t pe;
		pe = srmmu_init_twalk(ctpr << 4, ctx, pt, 0);
		if((pte_val(pe) & SRMMU_PTE_ET_MASK) != SRMMU_ET_INVALID) {
			start_mem = srmmu_init_alloc_pte(root, start_mem, ctx, pt, pe);
		}
	}
#else
	pte_t pe = srmmu_init_twalk(ctpr << 4, ctx, LINUX_OPPROM_BEGVM, 1);
	start_mem = srmmu_init_alloc_pte(root, start_mem, ctx, LINUX_OPPROM_BEGVM, pe);
	srmmu_init_twalk(KVIRT2PHY((unsigned)root), ctx, LINUX_OPPROM_BEGVM, 1);
	prom_halt();
#endif

	return start_mem;
}

/* Paging initialization on the Sparc Reference MMU. */
/* #define DEBUG_PAGING */
unsigned long
srmmu_paging_init(unsigned long start_mem, unsigned long end_mem)
{
	pte_t *root;          /* Pointer to the new root table */

	root = srmmu_init_alloc(&start_mem, num_contexts*sizeof(pte_t));

	/****/
	/* memset(swapper_pg_dir, 0, PAGE_SIZE); */
	/* memset(pg0, 0, PAGE_SIZE);            */
	/* start_mem = PAGE_ALIGN(start_mem);    */
	/* start_mem = free_area_init(start_mem, end_mem); */

	start_mem = srmmu_map_the_prom(start_mem, root);

	printk("Don't know where to go further yet, halting\n");
	prom_halt();

	return start_mem;
}

/* Test the WP bit on the Sparc Reference MMU. */
void
srmmu_test_wp(void)
{
	wp_works_ok = -1;
	pg0[0] = pte_val(mk_pte(0, SRMMU_PAGE_READONLY));

	/* Let it rip... */
	__asm__ __volatile__("st %%g0, [0x0]\n\t": : :"memory");
	pg0[0] = 0;
	if (wp_works_ok < 0)
		wp_works_ok = 0;
	return;
}


/* Load up routines and constants for sun4m mmu */
void
ld_mmu_srmmu(void)
{
	printk("Loading srmmu MMU routines\n");

	/* First the constants */
	pmd_shift = SRMMU_PMD_SHIFT;
	pmd_size = SRMMU_PMD_SIZE;
	pmd_mask = SRMMU_PMD_MASK;
	pgdir_shift = SRMMU_PGDIR_SHIFT;
	pgdir_size = SRMMU_PGDIR_SIZE;
	pgdir_mask = SRMMU_PGDIR_MASK;

	ptrs_per_pte = SRMMU_PTRS_PER_PTE;
	ptrs_per_pmd = SRMMU_PTRS_PER_PMD;
	ptrs_per_pgd = SRMMU_PTRS_PER_PGD;

	page_none = SRMMU_PAGE_NONE;
	page_shared = SRMMU_PAGE_SHARED;
	page_copy = SRMMU_PAGE_COPY;
	page_readonly = SRMMU_PAGE_READONLY;
	page_kernel = SRMMU_PAGE_KERNEL;
	page_invalid = SRMMU_PAGE_INVALID;
	
	/* Functions */
	invalidate = srmmu_invalidate;
	switch_to_context = srmmu_switch_to_context;
	pmd_align = srmmu_pmd_align;
	pgdir_align = srmmu_pgdir_align;
	vmalloc_start = srmmu_vmalloc_start;

	pte_page = srmmu_pte_page;
	pmd_page = srmmu_pmd_page;
	pgd_page = srmmu_pgd_page;

	sparc_update_rootmmu_dir = srmmu_update_rootmmu_dir;

	pte_none = srmmu_pte_none;
	pte_present = srmmu_pte_present;
	pte_inuse = srmmu_pte_inuse;
	pte_clear = srmmu_pte_clear;
	pte_reuse = srmmu_pte_reuse;

	pmd_none = srmmu_pmd_none;
	pmd_bad = srmmu_pmd_bad;
	pmd_present = srmmu_pmd_present;
	pmd_inuse = srmmu_pmd_inuse;
	pmd_clear = srmmu_pmd_clear;
	pmd_reuse = srmmu_pmd_reuse;

	pgd_none = srmmu_pgd_none;
	pgd_bad = srmmu_pgd_bad;
	pgd_present = srmmu_pgd_present;
	pgd_inuse = srmmu_pgd_inuse;
	pgd_clear = srmmu_pgd_clear;
	pgd_reuse = srmmu_pgd_reuse;

	mk_pte = srmmu_mk_pte;
	pgd_set = srmmu_pgd_set;  /* XXX needs a cast */
	pte_modify = srmmu_pte_modify;
	pgd_offset = srmmu_pgd_offset;
	pmd_offset = srmmu_pmd_offset;
	pte_offset = srmmu_pte_offset;
	pte_free_kernel = srmmu_pte_free_kernel;
	pmd_free_kernel = srmmu_pmd_free_kernel;
	pte_alloc_kernel = srmmu_pte_alloc_kernel;
	pmd_alloc_kernel = srmmu_pmd_alloc_kernel;
	pte_free = srmmu_pte_free;
	pte_alloc = srmmu_pte_alloc;
	pmd_free = srmmu_pmd_free;
	pmd_alloc = srmmu_pmd_alloc;
	pgd_free = srmmu_pgd_free;
	pgd_alloc = srmmu_pgd_alloc;

	pte_read = srmmu_pte_read;
	pte_write = srmmu_pte_write;
	pte_exec = srmmu_pte_exec;
	pte_dirty = srmmu_pte_dirty;
	pte_young = srmmu_pte_young;
	pte_cow = srmmu_pte_cow;
	pte_wrprotect = srmmu_pte_wrprotect;
	pte_rdprotect = srmmu_pte_rdprotect;
	pte_exprotect = srmmu_pte_exprotect;
	pte_mkclean = srmmu_pte_mkclean;
	pte_mkold = srmmu_pte_mkold;
	pte_uncow = srmmu_pte_uncow;
	pte_mkwrite = srmmu_pte_mkwrite;
	pte_mkread = srmmu_pte_mkread;
	pte_mkexec = srmmu_pte_mkexec;
	pte_mkdirty = srmmu_pte_mkdirty;
	pte_mkyoung = srmmu_pte_mkyoung;
	pte_mkcow = srmmu_pte_mkcow;

	return;
}

