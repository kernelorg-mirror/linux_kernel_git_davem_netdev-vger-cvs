/* sun4c.c:  Sun4C specific mm routines.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>  /* for printk */

#include <asm/page.h>
#include <asm/pgtable.h>

void
sun4c_vmalloc_start(void)
{
	return ((high_memory + SUN4C_VMALLOC_OFFSET) & ~(SUN4C_VMALLOC_OFFSET-1));
}

/* Note that I have 16 page tables per page, thus four less
 * bits of shifting than normal.
 */

unsigned long 
sun4c_pmd_page(pmd_t pmd)
{
	return ((pmd_val(pmd) & _PGD_PFN_MASK) << (_PGD_PAGE_SHIFT));
}

unsigned long
sun4c_pgd_page(pgd_t pgd)
{
	return ((pgd_val(pgd) & _PGD_PFN_MASK) << (_PGD_PAGE_SHIFT));
}

/* This is a nop on the sun4c. */
void
sun4c_update_rootmmu_dir(struct task_struct *tsk, pgd_t pgdir) { return; }

int sun4c_pte_none(pte_t pte)		{ return !pte_val(pte); }
int sun4c_pte_present(pte_t pte)	{ return pte_val(pte) & _PAGE_VALID; }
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
	return (pmd_val(pmd) & _PGD_MMU_MASK) != _PAGE_TABLE || 
		pmd_page(pmd) > high_memory;
}

int sun4c_pmd_present(pmd_t pmd)	{ return pmd_val(pmd) & _PAGE_VALID; }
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
int sun4c_pte_read(pte_t pte)		{ return pte_val(pte) & _PAGE_VALID; }
int sun4c_pte_write(pte_t pte)		{ return pte_val(pte) & _PAGE_WRITE; }
int sun4c_pte_exec(pte_t pte)		{ return pte_val(pte) & _PAGE_VALID; }
int sun4c_pte_dirty(pte_t pte)		{ return pte_val(pte) & _PAGE_DIRTY; }
int sun4c_pte_young(pte_t pte)		{ return pte_val(pte) & _PAGE_REF; }
int sun4c_pte_cow(pte_t pte)		{ return pte_val(pte) & _PAGE_COW; }

pte_t sun4c_pte_wrprotect(pte_t pte)	{ pte_val(pte) &= ~_PAGE_WRITE; return pte; }
pte_t sun4c_pte_rdprotect(pte_t pte)	{ pte_val(pte) |= _PAGE_PRIV; return pte; }
pte_t sun4c_pte_exprotect(pte_t pte)	{ pte_val(pte) |= _PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkclean(pte_t pte)	{ pte_val(pte) &= ~_PAGE_DIRTY; return pte; }
pte_t sun4c_pte_mkold(pte_t pte)	{ pte_val(pte) &= ~_PAGE_REF; return pte; }
pte_t sun4c_pte_uncow(pte_t pte)	{ pte_val(pte) &= ~_PAGE_COW; return pte; }
pte_t sun4c_pte_mkwrite(pte_t pte)	{ pte_val(pte) |= _PAGE_WRITE; return pte; }
pte_t sun4c_pte_mkread(pte_t pte)	{ pte_val(pte) &= ~_PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkexec(pte_t pte)	{ pte_val(pte) &= ~_PAGE_PRIV; return pte; }
pte_t sun4c_pte_mkdirty(pte_t pte)	{ pte_val(pte) |= _PAGE_DIRTY; return pte; }
pte_t sun4c_pte_mkyoung(pte_t pte)	{ pte_val(pte) |= _PAGE_REF; return pte; }
pte_t sun4c_pte_mkcow(pte_t pte)	{ pte_val(pte) |= _PAGE_COW; return pte; }

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
pte_t
sun4c_mk_pte(unsigned long page, pgprot_t pgprot)
{
	pte_t pte;
	pte_val(pte) = ((page>>PAGE_SHIFT)&_PFN_MASK) | pgprot_val(pgprot);
	return pte;
}

void
sun4c_pgd_set(pgd_t * pgdp, pte_t * ptep)
{
	pgd_val(*pgdp) = _PAGE_TABLE | 
		((((unsigned long) ptep) >> (_PGD_PAGE_SHIFT))&_PGD_PFN_MASK);
}

pte_t
sun4c_pte_modify(pte_t pte, pgprot_t newprot)
{
	pte_val(pte) = (pte_val(pte) & _PAGE_CHG_MASK) | pgprot_val(newprot);
	return pte;
}

/* to find an entry in a page-table-directory */
pgd_t *
sun4c_pgd_offset(struct task_struct * tsk, unsigned long address)
{
	return (pgd_t *) (tsk)->tss.pgd_ptr + (address >> SUN4C_PGDIR_SHIFT);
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
	return (pte_t *) pmd_page(*dir) +
		((address >> PAGE_SHIFT) & (SUN4C_PTRS_PER_PTE - 1));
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

pte_t *
sun4c_pte_alloc_kernel(pmd_t *pmd, unsigned long address)
{
	pte_t *page;

	address = (address >> PAGE_SHIFT) & (PTRS_PER_PTE - 1);
	if (pmd_none(*pmd)) {
		/* I hope this works like I intend it to */
		if((ptr_in_current_pgd&~PAGE_MASK) != 0) {
			page = (pte_t *) ptr_in_current_pgd;
			ptr_in_current_pgd += PAGE_TABLE_SIZE;
		} else {
			page = (pte_t *) get_free_page(GFP_KERNEL);
			ptr_in_current_pgd = ((unsigned long) page) + PAGE_TABLE_SIZE;
		}
		if (pmd_none(*pmd)) {
			if (page) {
				pmd_val(*pmd) = _PAGE_TABLE |
					(((((unsigned long) page) >> _PGD_PAGE_SHIFT) &
					  _PGD_PFN_MASK));
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			pmd_val(*pmd) = _PAGE_TABLE | 
				(((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT) &
				  _PGD_PFN_MASK));
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
		pmd_val(*pmd) = _PAGE_TABLE |
			(((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT) &
			  _PGD_PFN_MASK));
		return NULL;
	}
	return (pte_t *) pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
void
sun4c_pmd_free_kernel(pmd_t *pmd)
{
	return;
}

pmd_t *
sun4c_pmd_alloc_kernel(pgd_t *pgd, unsigned long address)
{
	return (pmd_t *) pgd;
}

void
sun4c_pte_free(pte_t *pte)
{
	free_page((unsigned long) pte);
}

pte_t *
sun4c_pte_alloc(pmd_t * pmd, unsigned long address)
{
	pte_t *page;

	address = (address >> PAGE_SHIFT) & (PTRS_PER_PTE - 1);
	if (pmd_none(*pmd)) {
		/* I hope this works like I intend it to */
		if((ptr_in_current_pgd&~PAGE_MASK) != 0) {
			page = (pte_t *) ptr_in_current_pgd;
			ptr_in_current_pgd += PAGE_TABLE_SIZE;
		} else {
			page = (pte_t *) get_free_page(GFP_KERNEL);
			ptr_in_current_pgd = ((unsigned long) page) + PAGE_TABLE_SIZE;
		}
		if (pmd_none(*pmd)) {
			if (page) {
				pmd_val(*pmd) = _PAGE_TABLE |
					(((((unsigned long) page) >> _PGD_PAGE_SHIFT) &
					  _PGD_PFN_MASK));
				return page + address;
			}
			pmd_val(*pmd) = _PAGE_TABLE |
				(((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT) &
				  _PGD_PFN_MASK));
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc: %08lx\n", pmd_val(*pmd));
		pmd_val(*pmd) = _PAGE_TABLE |
			((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT) &
			 _PGD_PFN_MASK);
		halt();
		return NULL;
	}
	return (pte_t *) pmd_page(*pmd) + address;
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

/* A page directory on the sun4c needs 16k, thus we request an order of
 * two.
 *
 * I need 16k for a sun4c page table, so I use kmalloc since kmalloc_init()
 * is called before pgd_alloc ever is (I think).
 */

pgd_t *
sun4c_pgd_alloc(void)
{
	return (pgd_t *) __get_free_pages(GFP_KERNEL, 2);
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
	pmd_align = SUN4C_PMD_ALIGN;
	pgdir_shift = SUN4C_PGDIR_SHIFT;
	pgdir_size = SUN4C_PGDIR_SIZE;
	pgdir_mask = SUN4C_PGDIR_MASK;
	pgdir_align = SUN4C_PGDIR_ALIGN;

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
