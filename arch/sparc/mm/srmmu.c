/* $Id: srmmu.c,v 1.27 1996-01-14 00:05:26 davem Exp $
 * srmmu.c:  SRMMU specific routines for memory management.
 *
 * Copyright (C) 1995 David S. Miller  (davem@caip.rutgers.edu)
 * Copyright (C) 1995 Peter A. Zaitcev (zaitcev@lab.ipmce.su)
 */

#include <linux/kernel.h>

#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/kdebug.h>
#include <asm/vaddrs.h>
#include <asm/traps.h>
#include <asm/mp.h>
#include <asm/mbus.h>
#include <asm/cache.h>
#include <asm/oplib.h>

/* Now the cpu specific definitions. */
#include <asm/viking.h>
#include <asm/ross.h>
#include <asm/tsunami.h>

enum mbus_module srmmu_modtype;
unsigned int hwbug_bitmask;

ctxd_t *srmmu_context_table;

/* In general all page table modifications should use the V8 swap
 * instruction.  This insures the mmu and the cpu are in sync.
 */
static inline unsigned long srmmu_swap(unsigned long *addr, unsigned long value)
{
	__asm__ __volatile__("swap [%1], %0\n\t" :
			     "=&r" (value), "=&r" (addr) :
			     "0" (value), "1" (addr));
	return value;
}
#define srmmu_set_entry(ptr, newentry) \
        srmmu_swap((unsigned long *) (ptr), (newentry))

unsigned long (*srmmu_read_physical)(unsigned long paddr);
void (*srmmu_write_physical)(unsigned long paddr, unsigned long word);

static unsigned long gensrmmu_read_physical(unsigned long paddr)
{
	unsigned long word;

	__asm__ __volatile__("lda [%1] %2, %0\n\t" :
			     "=r" (word) :
			     "r" (paddr), "i" (ASI_M_BYPASS) :
			     "memory");
	return word;
}

static unsigned long msparc_read_physical(unsigned long paddr)
{
	unsigned long word, flags;

	save_flags(flags); cli();
	__asm__ __volatile__("lda [%%g0] %3, %%g1\n\t"
			     "or  %%g1, %4, %%g2\n\t"
			     "sta %%g2, [%%g0] %3\n\t"
			     "lda [%1] %2, %0\n\t"
			     "sta %%g1, [%%g0] %3\n\t" :
			     "=r" (word) :
			     "r" (paddr), "i" (ASI_M_BYPASS),
			     "i" (ASI_M_MMUREGS), "r" (VIKING_ACENABLE) :
			     "g1", "g2", "memory");
	restore_flags(flags);
	return word;
}

static void gensrmmu_write_physical(unsigned long paddr, unsigned long word)
{
	__asm__ __volatile__("sta %0, [%1] %2\n\t" : :
			     "r" (word), "r" (paddr), "i" (ASI_M_BYPASS) :
			     "memory");
}

static void msparc_write_physical(unsigned long paddr, unsigned long word)
{
	unsigned long flags;

	save_flags(flags); cli();
	__asm__ __volatile__("lda [%%g0] %3, %%g1\n\t"
			     "or  %%g1, %4, %%g2\n\t"
			     "sta %%g2, [%%g0] %3\n\t"
			     "sta %0, [%1] %2\n\t"
			     "sta %%g1, [%%g0] %3\n\t" : :
			     "r" (word), "r" (paddr), "i" (ASI_M_BYPASS),
			     "i" (ASI_M_MMUREGS), "r" (VIKING_ACENABLE) :
			     "g1", "g2", "memory");
	restore_flags(flags);
}

static unsigned int srmmu_pmd_align(unsigned int addr) { return SRMMU_PMD_ALIGN(addr); }
static unsigned int srmmu_pgdir_align(unsigned int addr) { return SRMMU_PGDIR_ALIGN(addr); }

static unsigned long srmmu_vmalloc_start(void)
{
	return SRMMU_VMALLOC_START;
}

static unsigned long srmmu_pgd_page(pgd_t pgd)
{ return PAGE_OFFSET + ((pgd_val(pgd) & SRMMU_PTD_PMASK) << 4); }

static unsigned long srmmu_pmd_page(pmd_t pmd)
{ return PAGE_OFFSET + ((pmd_val(pmd) & SRMMU_PTD_PMASK) << 4); }

static unsigned long srmmu_pte_page(pte_t pte)
{ return PAGE_OFFSET + ((pte_val(pte) & SRMMU_PTE_PMASK) << 4); }

static int srmmu_pte_none(pte_t pte)          { return !pte_val(pte); }
static int srmmu_pte_present(pte_t pte)
{ return ((pte_val(pte) & SRMMU_ET_MASK) == SRMMU_ET_PTE); }

static int srmmu_pte_inuse(pte_t *ptep)
{ return mem_map[MAP_NR(ptep)].reserved || mem_map[MAP_NR(ptep)].count != 1; }

static void srmmu_pte_clear(pte_t *ptep)      { pte_val(*ptep) = 0; }
static void srmmu_pte_reuse(pte_t *ptep)
{ if(!mem_map[MAP_NR(ptep)].reserved) mem_map[MAP_NR(ptep)].count++; }

static int srmmu_pmd_none(pmd_t pmd)          { return !pmd_val(pmd); }
static int srmmu_pmd_bad(pmd_t pmd)
{
	return ((pmd_val(pmd) & SRMMU_ET_MASK) != SRMMU_ET_PTD) ||
		(srmmu_pmd_page(pmd) > high_memory);
}

static int srmmu_pmd_present(pmd_t pmd)
{ return ((pmd_val(pmd) & SRMMU_ET_MASK) == SRMMU_ET_PTD); }

static int srmmu_pmd_inuse(pmd_t *pmdp)
{ return mem_map[MAP_NR(pmdp)].reserved || mem_map[MAP_NR(pmdp)].count != 1; }

static void srmmu_pmd_clear(pmd_t *pmdp)      { pmd_val(*pmdp) = 0; }
static void srmmu_pmd_reuse(pmd_t * pmdp)
{ if (!mem_map[MAP_NR(pmdp)].reserved) mem_map[MAP_NR(pmdp)].count++; }

static int srmmu_pgd_none(pgd_t pgd)          { return !pgd_val(pgd); }
static int srmmu_pgd_bad(pgd_t pgd)
{
	return ((pgd_val(pgd) & SRMMU_ET_MASK) != SRMMU_ET_PTD) ||
		(srmmu_pgd_page(pgd) > high_memory);
}

static int srmmu_pgd_present(pgd_t pgd)
{ return ((pgd_val(pgd) & SRMMU_ET_MASK) == SRMMU_ET_PTD); }

static int srmmu_pgd_inuse(pgd_t *pgdp)       { return mem_map[MAP_NR(pgdp)].reserved; }
static void srmmu_pgd_clear(pgd_t * pgdp)     { pgd_val(*pgdp) = 0; }
static void srmmu_pgd_reuse(pgd_t *pgdp)
{ if (!mem_map[MAP_NR(pgdp)].reserved) mem_map[MAP_NR(pgdp)].count++; }

static int srmmu_pte_write(pte_t pte)         { return pte_val(pte) & SRMMU_WRITE; }
static int srmmu_pte_dirty(pte_t pte)         { return pte_val(pte) & SRMMU_DIRTY; }
static int srmmu_pte_young(pte_t pte)         { return pte_val(pte) & SRMMU_REF; }
static int srmmu_pte_cow(pte_t pte)           { return 1; } /* XXX */

static pte_t srmmu_pte_wrprotect(pte_t pte)   { pte_val(pte) &= ~SRMMU_WRITE; return pte;}
static pte_t srmmu_pte_mkclean(pte_t pte)     { pte_val(pte) &= ~SRMMU_DIRTY; return pte; }
static pte_t srmmu_pte_mkold(pte_t pte)       { pte_val(pte) &= ~SRMMU_REF; return pte; }
static pte_t srmmu_pte_mkwrite(pte_t pte)     { pte_val(pte) |= SRMMU_WRITE; return pte; }
static pte_t srmmu_pte_mkdirty(pte_t pte)     { pte_val(pte) |= SRMMU_DIRTY; return pte; }
static pte_t srmmu_pte_mkyoung(pte_t pte)     { pte_val(pte) |= SRMMU_REF; return pte; }

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
static pte_t srmmu_mk_pte(unsigned long page, pgprot_t pgprot)
{ pte_t pte; pte_val(pte) = ((page - PAGE_OFFSET) >> 4) | pgprot_val(pgprot); return pte; }

static void srmmu_ctxd_set(ctxd_t *ctxp, pgd_t *pgdp)
{ srmmu_set_entry(ctxp, (SRMMU_ET_PTD | ((((unsigned long) pgdp) - PAGE_OFFSET) << 4))); }

static void srmmu_pgd_set(pgd_t * pgdp, pmd_t * pmdp)
{ srmmu_set_entry(pgdp, (SRMMU_ET_PTD | ((((unsigned long) pmdp) - PAGE_OFFSET) << 4))); }

static void srmmu_pmd_set(pmd_t * pmdp, pte_t * ptep)
{ srmmu_set_entry(pmdp, (SRMMU_ET_PTD | ((((unsigned long) ptep) - PAGE_OFFSET) << 4))); }

static pte_t srmmu_pte_modify(pte_t pte, pgprot_t newprot)
{ pte_val(pte) = (pte_val(pte) & ~0x1f) | pgprot_val(newprot); return pte; }

/* to find an entry in a top-level page table... */
static pgd_t *srmmu_pgd_offset(struct mm_struct * mm, unsigned long address)
{
	return mm->pgd + ((address >> SRMMU_PGDIR_SHIFT) & (SRMMU_PTRS_PER_PGD - 1));
}

/* Find an entry in the second-level page table.. */
static pmd_t *srmmu_pmd_offset(pgd_t * dir, unsigned long address)
{
	return (pmd_t *) pgd_page(*dir) + ((address >> SRMMU_PMD_SHIFT) & (SRMMU_PTRS_PER_PMD - 1));
}

/* Find an entry in the third-level page table.. */ 
static pte_t *srmmu_pte_offset(pmd_t * dir, unsigned long address)
{
	return (pte_t *) pmd_page(*dir) + ((address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1));
}

/* This must update the context register for this process. */
static void srmmu_update_rootmmu_dir(struct task_struct *tsk, pgd_t *pgdp) 
{
	if(tsk->mm->context != NO_CONTEXT)
		srmmu_ctxd_set(&srmmu_context_table[tsk->mm->context], pgdp);
}

/*
 * Allocate and free page tables. The xxx_kernel() versions are
 * used to allocate a kernel page table - this turns on ASN bits
 * if any, and marks the page tables reserved.
 */
static void srmmu_pte_free_kernel(pte_t *pte)
{
	mem_map[MAP_NR(pte)].reserved = 0;
	free_page((unsigned long) pte);
}

static pte_t *srmmu_pte_alloc_kernel(pmd_t *pmd, unsigned long address)
{
	address = (address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1);
	if(srmmu_pmd_none(*pmd)) {
		pte_t *page = (pte_t *) get_free_page(GFP_KERNEL);
		if(srmmu_pmd_none(*pmd)) {
			if(page) {
				srmmu_pmd_set(pmd, page);
				mem_map[MAP_NR(page)].reserved = 1;
				return page + address;
			}
			srmmu_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if(srmmu_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc: %08lx\n", pmd_val(*pmd));
		srmmu_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
		return NULL;
	}
	return (pte_t *) srmmu_pmd_page(*pmd) + address;
}

static void srmmu_pmd_free_kernel(pmd_t *pmd)
{
	mem_map[MAP_NR(pmd)].reserved = 0;
	free_page((unsigned long) pmd);
}

static pmd_t *srmmu_pmd_alloc_kernel(pgd_t *pgd, unsigned long address)
{
	address = (address >> PMD_SHIFT) & (SRMMU_PTRS_PER_PMD - 1);
	if(srmmu_pgd_none(*pgd)) {
		pmd_t *page = (pmd_t *) get_free_page(GFP_KERNEL);
		if(srmmu_pgd_none(*pgd)) {
			if(page) {
				srmmu_pgd_set(pgd, page);
				mem_map[MAP_NR(page)].reserved = 1;
				return page + address;
			}
			srmmu_pgd_set(pgd, (pmd_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if(srmmu_pgd_bad(*pgd)) {
		printk("Bad pgd in pmd_alloc: %08lx\n", pgd_val(*pgd));
		srmmu_pgd_set(pgd, (pmd_t *) BAD_PAGETABLE);
		return NULL;
	}
	return (pmd_t *) pgd_page(*pgd) + address;
}

static void srmmu_pte_free(pte_t *pte)
{
	free_page((unsigned long) pte);
}

static pte_t *srmmu_pte_alloc(pmd_t * pmd, unsigned long address)
{
	address = (address >> PAGE_SHIFT) & (SRMMU_PTRS_PER_PTE - 1);
	if(srmmu_pmd_none(*pmd)) {
		pte_t *page = (pte_t *) get_free_page(GFP_KERNEL);
		if(srmmu_pmd_none(*pmd)) {
			if(page) {
				srmmu_pmd_set(pmd, page);
				return page + address;
			}
			srmmu_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if(srmmu_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc: %08lx\n", pmd_val(*pmd));
		srmmu_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
		return NULL;
	}
	return (pte_t *) pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
static void srmmu_pmd_free(pmd_t * pmd)
{
	free_page((unsigned long) pmd);
}

static pmd_t *srmmu_pmd_alloc(pgd_t * pgd, unsigned long address)
{
	address = (address >> PMD_SHIFT) & (SRMMU_PTRS_PER_PMD - 1);
	if(srmmu_pgd_none(*pgd)) {
		pmd_t *page = (pmd_t *) get_free_page(GFP_KERNEL);
		if(srmmu_pgd_none(*pgd)) {
			if(page) {
				srmmu_pgd_set(pgd, page);
				return page + address;
			}
			srmmu_pgd_set(pgd, (pmd_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if(srmmu_pgd_bad(*pgd)) {
		printk("Bad pgd in pmd_alloc: %08lx\n", pgd_val(*pgd));
		srmmu_pgd_set(pgd, (pmd_t *) BAD_PAGETABLE);
		return NULL;
	}
	return (pmd_t *) srmmu_pgd_page(*pgd) + address;
}

static void srmmu_pgd_free(pgd_t *pgd)
{
	free_page((unsigned long) pgd);
}

static pgd_t *srmmu_pgd_alloc(void)
{
	return (pgd_t *) get_free_page(GFP_KERNEL);
}

/* Tsunami invalidates.  It's page level tlb invalidation is not very
 * useful at all, you must be in the context that page exists in to
 * get a match.  It might be worthwhile to try someday though...
 */
static void tsunami_invalidate_all(void)
{
	tsunami_invalidate_icache();
	tsunami_invalidate_dcache();
	srmmu_flush_whole_tlb();
}
static void tsunami_invalidate_mm(struct mm_struct *mm)
{ tsunami_invalidate_all(); }
static void tsunami_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end)
{ tsunami_invalidate_all(); }
static void tsunami_invalidate_page(struct vm_area_struct *vmp, unsigned long page)
{ tsunami_invalidate_all(); }

/* Swift invalidates. */
static inline void swift_invalidate_all(void) { }
static void swift_invalidate_mm(struct mm_struct *mm) { }
static void swift_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end) { }
static void swift_invalidate_page(struct vm_area_struct *vmp, unsigned long page) { }

/* Viking invalidates. */
static inline void viking_invalidate_all(void) { }
static void viking_invalidate_mm(struct mm_struct *mm) { }
static void viking_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end) { }
static void viking_invalidate_page(struct vm_area_struct *vmp, unsigned long page) { }

/* Cypress invalidates. */
static inline void cypress_invalidate_all(void) { }
static void cypress_invalidate_mm(struct mm_struct *mm) { }
static void cypress_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end) { }
static void cypress_invalidate_page(struct vm_area_struct *vmp, unsigned long page) { }

/* Hypersparc invalidates. */
static inline void hypersparc_invalidate_all(void) { }
static void hypersparc_invalidate_mm(struct mm_struct *mm) { }
static void hypersparc_invalidate_range(struct mm_struct *mm, unsigned long start, unsigned long end) { }
static void hypersparc_invalidate_page(struct vm_area_struct *vmp, unsigned long page) { }

static void srmmu_set_pte(pte_t *ptep, pte_t pteval)
{
	*ptep = pteval;
}

static void srmmu_switch_to_context(struct task_struct *tsk)
{
}

/* Low level IO area allocation on the SRMMU. */
void srmmu_mapioaddr(unsigned long physaddr, unsigned long virt_addr, int bus_type, int rdonly)
{
	pgd_t *pgdp;
	pmd_t *pmdp;
	pte_t *ptep;

	physaddr &= PAGE_MASK;
	pgdp = srmmu_pgd_offset(init_task.mm, virt_addr);
	pmdp = srmmu_pmd_offset(pgdp, virt_addr);
	ptep = srmmu_pte_offset(pmdp, virt_addr);
	pte_val(*ptep) = (physaddr >> 4) | SRMMU_ET_PTE;
	if(rdonly)
		pte_val(*ptep) |= SRMMU_PRIV_RDONLY;
	else
		pte_val(*ptep) |= SRMMU_PRIV;

}

static char *srmmu_lockarea(char *vaddr, unsigned long len)
{
	return vaddr;
}

static void srmmu_unlockarea(char *vaddr, unsigned long len)
{
}

static char *srmmu_get_scsi_buffer(char *vaddr, unsigned long len)
{
	return vaddr;
}

static void srmmu_release_scsi_buffer(char *vaddr, unsigned long len)
{
}

static unsigned long mempool;

/* Allocate a block of RAM which is aligned to its size.
 * This procedure can be used until the call to mem_init().
 *
 * To get around the elf bootloader nastyness we have a
 * early-on page table pool allocation area starting at
 * C_LABEL(pg0) which is 256k, this should be enough for now.
 */
static void *srmmu_init_alloc(unsigned long *kbrk, unsigned size)
{
	register unsigned mask = size - 1;
	register unsigned long ret;

	if(size==0) return 0x0;
	if(size & mask) {
		prom_printf("panic: srmmu_init_alloc botch\n");
		prom_halt();
	}
	ret = (*kbrk + mask) & ~mask;
	*kbrk = ret + size;
	memset((void*) ret, 0, size);
	return (void*) ret;
}

static inline void srmmu_allocate_ptable_skeleton(unsigned long start, unsigned long end)
{
	pgd_t *pgdp;
	pmd_t *pmdp;
	pte_t *ptep;

	while(start < end) {
		pgdp = srmmu_pgd_offset(init_task.mm, start);
		if(srmmu_pgd_none(*pgdp)) {
			pmdp = srmmu_init_alloc(&mempool, SRMMU_PMD_TABLE_SIZE);
			srmmu_pgd_set(pgdp, pmdp);
		}
		pmdp = srmmu_pmd_offset(pgdp, start);
		if(srmmu_pmd_none(*pmdp)) {
			ptep = srmmu_init_alloc(&mempool, SRMMU_PTE_TABLE_SIZE);
			srmmu_pmd_set(pmdp, ptep);
		}
		start += SRMMU_PMD_SIZE;
	}
}

static inline void srmmu_inherit_prom_mappings(void)
{
}

/* Paging initialization on the Sparc Reference MMU. */
extern unsigned long free_area_init(unsigned long, unsigned long);
extern unsigned long sparc_context_init(unsigned long, int);

unsigned long srmmu_paging_init(unsigned long start_mem, unsigned long end_mem)
{
	unsigned long vaddr;
	pgd_t *pgdp;
	int i;

	mempool = start_mem;
	memset(swapper_pg_dir, 0, PAGE_SIZE);
	for(vaddr = KERNBASE; vaddr < end_mem; vaddr += SRMMU_PGDIR_SIZE) {
		pgdp = srmmu_pgd_offset(init_task.mm, vaddr);
		pgd_val(*pgdp) = pte_val(srmmu_mk_pte(vaddr, SRMMU_PAGE_KERNEL));
	}
	srmmu_allocate_ptable_skeleton(IOBASE_VADDR, IOBASE_END);
	srmmu_allocate_ptable_skeleton(DVMA_VADDR, DVMA_END);
	srmmu_inherit_prom_mappings();
	srmmu_context_table = srmmu_init_alloc(&mempool, num_contexts*sizeof(pgd_t *));
	for(i = 0; i < num_contexts; i++)
		srmmu_ctxd_set(&srmmu_context_table[i], swapper_pg_dir);

	prom_printf("Taking over MMU from PROM.\n");
	srmmu_flush_whole_tlb();
	srmmu_set_ctable_ptr(((unsigned)srmmu_context_table) - PAGE_OFFSET);
	srmmu_flush_whole_tlb();

	start_mem = PAGE_ALIGN(mempool);
	sparc_context_init(start_mem, num_contexts);
	start_mem = free_area_init(start_mem, end_mem);

	prom_printf("survived...\n");
	prom_halt();
	return PAGE_ALIGN(start_mem);
}

/* Test the WP bit on the Sparc Reference MMU. */
void srmmu_test_wp(void)
{
	pgd_t *pgdp;
	
	wp_works_ok = -1;
	/* We mapped page zero as a read-only page in paging_init()
	 * So fire up the test, then invalidate the pgd for page zero.
	 * It is no longer needed.
	 */

	/* Let it rip... */
	__asm__ __volatile__("st %%g0, [0x0]\n\t": : :"memory");
	if (wp_works_ok < 0)
		wp_works_ok = 0;

	pgdp = srmmu_pgd_offset(init_task.mm, 0x0);
	pgd_val(*pgdp) = 0x0;
}

static void srmmu_update_mmu_cache(struct vm_area_struct * vma, unsigned long address, pte_t pte)
{
	printk("WHOOPS, update_mmu_cache called on a SRMMU!\n");
	panic("SRMMU bolixed...");
}

/* Get fault information on an SRMMU. */
static int srmmu_get_fault_info(unsigned long *address, unsigned long *error_code, unsigned long from_user)
{
	unsigned long fsr = srmmu_get_fstatus();
	unsigned long far = srmmu_get_faddr();
	unsigned long fcode = 0;

	if(fsr & 0x80)
		fcode |= FAULT_CODE_WRITE;
	if(fsr & 0x04)
		fcode |= FAULT_CODE_PROT;
	fcode |= from_user;
	*address = far;
	*error_code = fcode;
	return 0;
}

static void srmmu_exit_hook(void)
{
}

static void
srmmu_flush_hook(void)
{
}

/* Init various srmmu chip types. */
void srmmu_is_bad(void)
{
	prom_printf("Could not determine SRMMU chip type.\n");
	prom_halt();
}

void init_hypersparc(void)
{
	unsigned long mreg = srmmu_get_mmureg();

	prom_printf("HyperSparc MMU detected.\n");
	srmmu_modtype = HyperSparc;
	hwbug_bitmask |= HWBUG_VACFLUSH_BITROT;
	/* Keep things sane for now, cache in write-through mode. */
	mreg &= ~(HYPERSPARC_CWENABLE | HYPERSPARC_CMODE | HYPERSPARC_WBENABLE);
	mreg |= HYPERSPARC_CENABLE;
	srmmu_set_mmureg(mreg);
	flush_whole_icache();
	invalidate_all = hypersparc_invalidate_all;
	invalidate_mm = hypersparc_invalidate_mm;
	invalidate_page = hypersparc_invalidate_page;
	invalidate_range = hypersparc_invalidate_range;
}

void init_cypress_common(void)
{
	unsigned long mreg = srmmu_get_mmureg();

	mreg &= ~CYPRESS_CMODE;
	mreg |= CYPRESS_CENABLE;
	srmmu_set_mmureg(mreg);
	invalidate_all = cypress_invalidate_all;
	invalidate_mm = cypress_invalidate_mm;
	invalidate_page = cypress_invalidate_page;
	invalidate_range = cypress_invalidate_range;
}

void init_cypress_604(void)
{
	prom_printf("Cypress 604 MMU detected.\n");
	srmmu_modtype = Cypress;
	init_cypress_common();
}

void init_cypress_605(unsigned long mrev)
{
	prom_printf("Cypress 605 MMU detected.\n");
	if(mrev == 0xe) {
		srmmu_modtype = Cypress_vE;
		hwbug_bitmask |= HWBUG_COPYBACK_BROKEN;
	} else {
		if(mrev == 0xd) {
			srmmu_modtype = Cypress_vD;
			hwbug_bitmask |= HWBUG_ASIFLUSH_BROKEN;
		} else {
			srmmu_modtype = Cypress;
		}
	}
	init_cypress_common();
}

#define SWIFT_REVISION_ADDR  0x10003000
void init_swift(void)
{
	unsigned long swift_rev;

	prom_printf("Swift MMU detected.\n");
	__asm__ __volatile__("lda [%1] %2, %0\n\t"
			     "srl %0, 0x18, %0\n\t" :
			     "=r" (swift_rev) :
			     "r" (SWIFT_REVISION_ADDR), "i" (0x20));
	switch(swift_rev) {
	case 0x11:
	case 0x20:
	case 0x23:
	case 0x30:
		srmmu_modtype = Swift_lots_o_bugs;
		hwbug_bitmask |= (HWBUG_KERN_ACCBROKEN | HWBUG_KERN_CBITBROKEN);
		break;
	case 0x25:
	case 0x31:
		srmmu_modtype = Swift_bad_c;
		hwbug_bitmask |= HWBUG_KERN_CBITBROKEN;
		break;
	default:
		srmmu_modtype = Swift_ok;
		break;
	};
	/* We leave the mmu-reg alone on the swift. */
	invalidate_all = swift_invalidate_all;
	invalidate_mm = swift_invalidate_mm;
	invalidate_page = swift_invalidate_page;
	invalidate_range = swift_invalidate_range;
}

void init_tsunami(unsigned long mreg)
{
	prom_printf("Tsunami MMU detected.\n");
	srmmu_modtype = Tsunami;
	tsunami_invalidate_icache();
	tsunami_invalidate_dcache();
	mreg &= ~TSUNAMI_ITD;
	mreg |= (TSUNAMI_IENAB | TSUNAMI_DENAB);
	srmmu_set_mmureg(mreg);
	invalidate_all = tsunami_invalidate_all;
	invalidate_mm = tsunami_invalidate_mm;
	invalidate_page = tsunami_invalidate_page;
	invalidate_range = tsunami_invalidate_range;
}

void init_viking(unsigned long psr_vers, unsigned long mod_rev)
{
	unsigned long mreg = srmmu_get_mmureg();

	prom_printf("Viking MMU detected.\n");
	if(!psr_vers && ! mod_rev) {
		srmmu_modtype = Viking_12;
		hwbug_bitmask |= (HWBUG_MODIFIED_BITROT | HWBUG_PC_BADFAULT_ADDR);
	} else {
		if(psr_vers) {
			srmmu_modtype = Viking_2x;
			hwbug_bitmask |= HWBUG_PC_BADFAULT_ADDR;
		} else {
			if(mod_rev == 1) {
				srmmu_modtype = Viking_30;
				hwbug_bitmask |= HWBUG_PACINIT_BITROT;
			} else {
				if(mod_rev < 8)
					srmmu_modtype = Viking_35;
				else
					srmmu_modtype = Viking_new;
			}
		}
	}
	mreg |= (VIKING_DCENABLE | VIKING_ICENABLE | VIKING_SBENABLE |
		 VIKING_TCENABLE | VIKING_DPENABLE);
	srmmu_set_mmureg(mreg);
	invalidate_all = viking_invalidate_all;
	invalidate_mm = viking_invalidate_mm;
	invalidate_page = viking_invalidate_page;
	invalidate_range = viking_invalidate_range;
}

/* Probe for the srmmu chip version. */
static void get_srmmu_type(void)
{
	unsigned long mreg, psr;
	unsigned long mod_typ, mod_rev, psr_typ, psr_vers;

	srmmu_modtype = SRMMU_INVAL_MOD;
	hwbug_bitmask = 0;

	mreg = srmmu_get_mmureg(); psr = get_psr();
	mod_typ = (mreg & 0xf0000000) >> 28;
	mod_rev = (mreg & 0x0f000000) >> 24;
	psr_typ = (psr >> 28) & 0xf;
	psr_vers = (psr >> 24) & 0xf;

	/* First, check for HyperSparc or Cypress. */
	if(mod_typ == 1) {
		switch(mod_rev) {
		case 7:
			/* UP or MP Hypersparc */
			init_hypersparc();
			break;
		case 0:
			/* Uniprocessor Cypress */
			init_cypress_604();
			break;
		case 13:
		case 14:
		case 15:
			/* MP Cypress mmu/cache-controller */
			init_cypress_605(mod_rev);
			break;
		default:
			srmmu_is_bad();
			break;
		};
		return;
	}

	/* Next check for Fujitsu Swift. */
	if(psr_typ == 0 && psr_vers == 4) {
		init_swift();
		return;
	}

	/* Now the Viking family of srmmu. */
	if(psr_typ == 4 &&
	   ((psr_vers == 0) ||
	    ((psr_vers == 1) && (mod_typ == 0) && (mod_rev == 0)))) {
		init_viking(psr_vers, mod_rev);
		return;
	}

	/* Finally the Tsunami. */
	if(psr_typ == 4 && psr_vers == 1 && (mod_typ || mod_rev)) {
		init_tsunami(mreg);
		return;
	}

	/* Oh well */
	srmmu_is_bad();
}

/* Load up routines and constants for sun4m mmu */
void ld_mmu_srmmu(void)
{
	prom_printf("Loading srmmu MMU routines\n");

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
	page_readonly = SRMMU_PAGE_RDONLY;
	page_kernel = SRMMU_PAGE_KERNEL;
	
	/* Functions */
	set_pte = srmmu_set_pte;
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
	pgd_set = srmmu_pgd_set;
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

	pte_write = srmmu_pte_write;
	pte_dirty = srmmu_pte_dirty;
	pte_young = srmmu_pte_young;
	pte_cow = srmmu_pte_cow;
	pte_wrprotect = srmmu_pte_wrprotect;
	pte_mkclean = srmmu_pte_mkclean;
	pte_mkold = srmmu_pte_mkold;
	pte_mkwrite = srmmu_pte_mkwrite;
	pte_mkdirty = srmmu_pte_mkdirty;
	pte_mkyoung = srmmu_pte_mkyoung;
	get_fault_info = srmmu_get_fault_info;
	update_mmu_cache = srmmu_update_mmu_cache;
	mmu_exit_hook = srmmu_exit_hook;
	mmu_flush_hook = srmmu_flush_hook;
	mmu_lockarea = srmmu_lockarea;
	mmu_unlockarea = srmmu_unlockarea;
	mmu_get_scsi_buffer = srmmu_get_scsi_buffer;
	mmu_release_scsi_buffer = srmmu_release_scsi_buffer;

	get_srmmu_type();
	if(!(srmmu_get_mmureg() & 0x800)) {
		srmmu_read_physical = msparc_read_physical;
		srmmu_write_physical = msparc_write_physical;
	} else {
		srmmu_read_physical = gensrmmu_read_physical;
		srmmu_write_physical = gensrmmu_write_physical;
	}
}
