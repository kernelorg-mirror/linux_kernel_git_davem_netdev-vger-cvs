/* sun4c.c:  Sun4C specific mm routines.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

/* The SUN4C has an MMU based upon a Translation Lookaside Buffer scheme
 * where only so many translations can be loaded at once.  As Linus said
 * in Boston, this is a broken way of doing things.
 *
 * NOTE:  Free page pool and tables now live in high memory, see
 *        asm-sparc/pgtsun4c.c and asm-sparc/page.h for details.
 */

#include <linux/kernel.h>  /* for printk */
#include <linux/config.h>
#include <linux/sched.h>

#include <asm/processor.h> /* for wp_works_ok */
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/vac-ops.h>
#include <asm/vaddrs.h>
#include <asm/asi.h>
#include <asm/contregs.h>
#include <asm/oplib.h>
#include <asm/idprom.h>
#include <asm/machines.h>
#include <asm/kdebug.h>

unsigned int sun4c_pmd_align(unsigned int addr) { return SUN4C_PMD_ALIGN(addr); }
unsigned int sun4c_pgdir_align(unsigned int addr) { return SUN4C_PGDIR_ALIGN(addr); }

extern int num_segmaps, num_contexts;

unsigned long
sun4c_vmalloc_start(void)
{
	return SUN4C_VMALLOC_START;
}

/* Note that I have 16 page tables per page, thus four less
 * bits of shifting than normal.
 */

unsigned long
sun4c_pte_page(pte_t pte)
{
	unsigned long page;

	page = ((pte_val(pte) & _SUN4C_PFN_MASK) << (PAGE_SHIFT));
	return (page + PAGE_OFFSET);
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

/* Update the root mmu directory on the sun4c mmu. */
void
sun4c_update_rootmmu_dir(struct task_struct *tsk, pgd_t *pgdir)
{
	(tsk)->tss.pgd_ptr = (unsigned long) (pgdir);

	/* May have to do some flushing here. */

	return;
}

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

	if(page & (~PAGE_MASK)) panic("sun4c_mk_pte() called with unaligned page");
	page -= PAGE_OFFSET;
	pte_val(pte) = ((page>>PAGE_SHIFT)&_SUN4C_PFN_MASK);
	pte_val(pte) |= (pgprot_val(pgprot) & _SUN4C_MMU_MASK);
	return pte;
}

void
sun4c_pgd_set(pgd_t * pgdp, pmd_t * pmdp)
{
	pgd_val(*pgdp) = (_SUN4C_PAGE_TABLE & _SUN4C_PGD_MMU_MASK);
	pgd_val(*pgdp) |= (((((unsigned long) pmdp)) >>
			    (_SUN4C_PGD_PAGE_SHIFT)) & _SUN4C_PGD_PFN_MASK);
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
	return ((pgd_t *) (tsk->tss.pgd_ptr)) +
		(address >> SUN4C_PGDIR_SHIFT);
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


/* NOTE: vmalloc() routines are the only place from which this is called.
 *       We could use this to our advantage on both sun4c and sun4m.
 *       Note also that because of this, kmalloc() is guarenteed to be
 *       available, this could be a nice space-saver at some point.
 */
pte_t *
sun4c_pte_alloc_kernel(pmd_t *pmd, unsigned long address)
{
	pte_t *page;


	address = (address >> PAGE_SHIFT) & (SUN4C_PTRS_PER_PTE - 1);
	if (sun4c_pmd_none(*pmd)) {
		/* New scheme, use a whole page */
		page = (pte_t *) get_free_page(GFP_KERNEL);
		if (sun4c_pmd_none(*pmd)) {
			if (page) {
				sun4c_pmd_set(pmd, page);
				mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
				return page + address;
			}
			sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
			return NULL;
		}
		free_page((unsigned long) page);
	}
	if (sun4c_pmd_bad(*pmd)) {
		printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
		sun4c_pmd_set(pmd, (pte_t *) BAD_PAGETABLE);
		return NULL;
	}

	return (pte_t *) sun4c_pmd_page(*pmd) + address;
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

/* This now works, as both our pgd's and pte's have 1024 entries. */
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
	return (pgd_t *) get_free_page(GFP_KERNEL);
}

void
sun4c_invalidate(void)
{
	/* XXX Will need more than this. XXX */
	sun4c_flush_context();
}

void
sun4c_switch_to_context(int context)
{
	__asm__ __volatile__("stba %0, [%1] %2" : :
			     "r" (context),
			     "r" (AC_CONTEXT), "i" (ASI_CONTROL));

	return;
}

int 
sun4c_get_context(void)
{
	register int ctx;

	__asm__ __volatile__("lduba [%1] %2, %0" :
			     "=r" (ctx) :
			     "r" (AC_CONTEXT), "i" (ASI_CONTROL));

	return ctx;
}

/* Low level IO area allocation on the Sun4c MMU.  This function is called
 * for each page of IO area you need.  Kernel code should not call this
 * routine directly, use sparc_alloc_io() instead.
 */
void
sun4c_mapioaddr(unsigned long physaddr, unsigned long virt_addr,
		int bus_type, int rdonly)
{
  unsigned long page_entry;

  page_entry = ((physaddr >> PAGE_SHIFT) & _SUN4C_PFN_MASK);

  if(!rdonly)
	  page_entry |= (PTE_V | PTE_ACC | PTE_NC | PTE_IO);  /* kernel io addr */
  else
	  page_entry |= (PTE_V | PTE_P | PTE_NC | PTE_IO);  /* readonly io addr */

  page_entry &= (~PTE_RESV);

  sun4c_flush_page(virt_addr);
  put_pte(virt_addr, page_entry);

  return;
}

/* These routines are used to lock and unlock tlb entries.  They
 * are used (for instance) when a DVMA/pseudo_DMA transfer is about
 * to be initiated and we need to guarentee the pages will be there
 * throughout the entire transfer.
 */
void
sun4c_lockarea(char *vaddr, unsigned long size)
{
	unsigned int flags, entry;
	unsigned long addr, limit;
	unsigned char pseg;
	volatile unsigned long garbage;

#if 0
	printk("SUN4C: Locking area at %p of size %d...",
	       vaddr, (int) size);
#endif
	save_flags(flags);
	cli();
	/* Add these psegs into the locked pseg table. */
	addr = ((unsigned long) vaddr) & SUN4C_REAL_PGDIR_MASK;
	limit = ((unsigned long) vaddr) + size;
	garbage = *vaddr;
	while(addr < limit) {
		pseg = get_segmap(addr);
		if(pseg != invalid_segment) {
			if(sun4c_pseglocked(pseg)) {
#if 0
				printk("pseg pre-locked..");
#endif
				addr += SUN4C_REAL_PGDIR_SIZE;
				continue;
			}
		}

		if((addr >= ((unsigned long) vaddr)) && (addr < limit))
			garbage = *((char *)addr);
#if 0
		printk("searching pseg_maps for %08lx ", addr);
#endif
		for(entry=0; entry<invalid_segment; entry++) {
#if 0
			printk("<%08lx> ", pseg_maps[entry]);
#endif
			if((pseg_maps[entry]&SUN4C_REAL_PGDIR_MASK) == addr)
				break;
		}
		if(entry==invalid_segment)
			panic("SUN4C: Trying to lock pseg not in used table");

		pseg = psegused[entry];
#if 0
		printk("found pseg<%d>...", pseg);
#endif
		psegused[entry] = invalid_segment;
		pseg_maps[entry] = 0;

		/* Make it such that the tlb reloader does not get
		 * confused.
		 */
		if(psegu_oldest == entry) {
			psegu_oldest = ((psegu_oldest+1) & invalid_segment);
			while(psegused[psegu_oldest]==invalid_segment)
				psegu_oldest = ((psegu_oldest+1) & invalid_segment);
		}

		sun4c_psegadd_locked(pseg, addr);
		addr += SUN4C_REAL_PGDIR_SIZE;
	}
	/* Touch all the pages to load them into the tlb
	 * via ktlb faults.
	 */
	addr = ((unsigned long) vaddr) & PAGE_MASK;
	limit = ((unsigned long) vaddr) + size;
	while(addr < limit) {
		garbage = *((char *) addr);
		addr += PAGE_SIZE;
	}
#if 0
	printk("success\n");
#endif
	restore_flags(flags);
}

void
sun4c_unlockarea(char *vaddr, unsigned long size)
{
	unsigned int flags, entry;
	unsigned long addr, limit;
	unsigned char pseg;

#if 0
	printk("SUN4C: Unlocking area at %p of size %d...",
	       vaddr, (int) size);
#endif

	save_flags(flags);
	cli();
	addr = (((unsigned long) vaddr) & SUN4C_REAL_PGDIR_MASK);
	limit = (((unsigned long) vaddr) + size);
	while(addr < limit) {
		pseg = get_segmap(addr);
#if 0
		printk("pseg<%d>addr<%08lx>", pseg, addr);
#endif
		entry = sun4c_psegdel_locked(pseg, addr);
		addr += SUN4C_REAL_PGDIR_SIZE;
	}

#if 0
	printk("...success\n");
#endif
	restore_flags(flags);
}
/* Patch the inline kernel tlb replacement assembly routine. */
extern unsigned long s4ctlb_patchme1, s4ctlb_patchme2, s4ctlb_patchme3;
extern unsigned long s4ctlb_patchme4, s4ctlb_patchme5, s4ctlb_patchme6;
extern unsigned long s4ctlb_patchme7;
extern unsigned long s4ctlb_pm1big, s4ctlb_pm2big, s4ctlb_pm3big;
extern unsigned long s4ctlb_pm4big, s4ctlb_pm5big, s4ctlb_pm6big;
extern unsigned long s4ctlb_pm7big;
extern unsigned long sun4c_ktlb_loadend;

void
sun4c_patch_ktlbhandler(void)
{
	/* whee.. */
	s4ctlb_patchme1 = s4ctlb_pm1big;
	s4ctlb_patchme2 = s4ctlb_pm2big;
	s4ctlb_patchme3 = s4ctlb_pm3big;
	s4ctlb_patchme4 = s4ctlb_pm4big;
	s4ctlb_patchme5 = s4ctlb_pm5big;
	s4ctlb_patchme6 = s4ctlb_pm6big;
	s4ctlb_patchme7 = s4ctlb_pm7big;
	return;
}
/* Paging initialization on the Sun4c. */
extern unsigned long free_area_init(unsigned long, unsigned long);
extern unsigned long eintstack, intstack;

/* This code was soooo krufty, I have to rewrite this now! XXX
 * Ok, things are cleaning up.  I have now decided that it makes
 * a lot of sense to put the free page pool in upper ram right
 * after the kernel.  We map these free pages to be virtually
 * contiguous, that way we don't get so many reserved pages
 * during mem_init().  I think this will work out nicely.
 */
extern unsigned long start, end;
extern void probe_mmu(void);
extern void probe_vac(void);

static unsigned long mempool;  /* This allows us to work with elf bootloaders */

unsigned long
sun4c_paging_init(unsigned long start_mem, unsigned long end_mem)
{
	unsigned long addr, vaddr, kern_begin, kern_end;
	unsigned long prom_begin, prom_end;
	int phys_seg, i, min_prom_segmap;

	probe_mmu();
	probe_vac();
	mempool = PAGE_ALIGN(start_mem);

	/* 127 on most sun4c's, 255 on SS2 and IPX. */
	invalid_segment = (num_segmaps - 1);
	if(invalid_segment == 255)
		sun4c_patch_ktlbhandler();
	/* Init the pseg tables */
	for(i=0; i<PSEG_ENTRIES; i++) {
		psegused[i] = invalid_segment;
		psegfree[i] = invalid_segment;
		pseglock[i] = invalid_segment;
		pseglock_owners[i] = 0;
		pseg_maps[i] = 0;
	}
	psegu_oldest = 0;

	/* Delete low mapping of the kernel and sanitize invalid segmap. */
	for(vaddr=0; vaddr<(0x1fffffff); vaddr+=SUN4C_REAL_PGDIR_SIZE) 
		put_segmap(vaddr, invalid_segment);
	for(vaddr=0xe0000000; vaddr<(KERNBASE); vaddr+=SUN4C_REAL_PGDIR_SIZE) 
		put_segmap(vaddr, invalid_segment);

	for(vaddr=0; vaddr<(SUN4C_REAL_PGDIR_SIZE); vaddr+=PAGE_SIZE)
		put_pte(vaddr, 0);

	/* Since we keep track of kernel translations internally
	 * for the tlb anyways, no need to waste precious ram with
	 * software copies.  However, kernel translations will be
	 * built for vmalloc() areas though.
	 */
	memset(swapper_pg_dir, 0, PAGE_SIZE);
	memset(pg0, 0, PAGE_SIZE);

	kern_begin = KERNBASE;
	kern_end = ((unsigned long) &end);
	prom_begin = LINUX_OPPROM_BEGVM;
	prom_end = LINUX_OPPROM_ENDVM;

	/* Sanity... */
	if(sp_banks[0].base_addr != 0)
		panic("sun4c_paging_init: First physical address in first "
		      "ram bank is not zero!\n");

	/* Now map the kernel.
	 *
	 * NOTE: The first address of the upper kernel mapping must be
	 *       segment aligned.
	 */
	if(kern_begin & (~SUN4C_REAL_PGDIR_MASK))
		panic("paging_init() Kernel not segmap aligned, halting...");

	/* Mark the segmaps so that our phys_seg allocator doesn't try to
	 * use them for TLB misses.  We take one extra than we need to
	 * allow for dynamic static kernel data allocation during early
	 * boot.
	 */
	addr = kern_begin;
	while(addr <= kern_end) {
		if(get_segmap(addr) == invalid_segment)
			panic("paging_init() AIEEE, Kernel has invalid "
			      "mapping, halting...");

		/* Lock it. */
		phys_seg = get_segmap(addr);
		sun4c_psegadd_locked(phys_seg, addr);

		/* Now fix all the pte's in here */
		vaddr = addr;
		while(vaddr < (addr + SUN4C_REAL_PGDIR_SIZE)) {
			put_pte(vaddr, (get_pte(vaddr) & (~(PTE_NC))) | PTE_P);
			vaddr += PAGE_SIZE;
		}

		addr += SUN4C_REAL_PGDIR_SIZE;
	}

	/* Well we've now got a problem, on the SS2 a cache bug
	 * causes line entries to get severely corrupted if the
	 * trap table is able to be cached.  A sane and simple
	 * workaround, at least for now, is to mark the trap
	 * table page as uncacheable.
	 *
	 * XXX Investigate other possible workarounds and see
	 * XXX if they help performance enough to warrant using
	 * XXX them.                      -- 8/6/95 davem
	 */
	if(idprom->id_machtype == (SM_SUN4C | SM_4C_SS2)) {
		/* Whee.. */
		printk("SS2 cache bug detected, uncaching trap table\n");
		sun4c_flush_page((unsigned int) &start);
		put_pte(((unsigned long) &start),
			(get_pte((unsigned long) &start) | PTE_NC));
	}

	/* Finally map the prom's address space. */
	if(prom_begin & (~SUN4C_REAL_PGDIR_MASK))
		panic("paging_init() Boot PROM not segmap "
		      "aligned, halting...");

	/* I know the prom will eat cheese if we don't lock it's psegs
	 * down, and I imagine kadb will react the same way.
	 */
	min_prom_segmap = 254;
	addr = KADB_DEBUGGER_BEGVM;
	while(addr < prom_end) {
		phys_seg = get_segmap(addr);

		if(phys_seg == invalid_segment) {
			addr += SUN4C_REAL_PGDIR_SIZE;
			continue;
		}
		if(phys_seg < min_prom_segmap)
			min_prom_segmap = phys_seg;

		/* Lock it... */
		sun4c_psegadd_locked(phys_seg, addr);
		sun4c_flush_segment(addr);

		/* Make the prom pages unaccessible from userland.  However, we
		 * don't touch debugger segmaps/ptes.  Also, we now make all
		 * kadb/prom pages non-cacheable.
		 *
		 * XXX Should we?  Need to investigate kadb's mappings on
		 * XXX the sun4c, both for elf and a.out boots.
		 * XXX This could be a security problem...
		 */
		if((addr>=LINUX_OPPROM_BEGVM) && (addr<LINUX_OPPROM_ENDVM)) {
			vaddr = addr;
			while(vaddr < (addr+SUN4C_REAL_PGDIR_SIZE)) {
				if(get_pte(vaddr) & PTE_V)
					put_pte(vaddr, (get_pte(vaddr) | PTE_P));
				vaddr += PAGE_SIZE;
			}
		}
		vaddr = addr;
		while(vaddr < (addr + SUN4C_REAL_PGDIR_SIZE)) {
			if(get_pte(vaddr) & PTE_V)
				put_pte(vaddr, (get_pte(vaddr) | PTE_NC));
			vaddr += PAGE_SIZE;
		}
		addr += SUN4C_REAL_PGDIR_SIZE;
	}

	/* Hard pin down the IO area segmaps */
	phys_seg = (min_prom_segmap - 1);
	addr = IOBASE_VADDR;
	while(addr < (IOBASE_VADDR + IOBASE_LEN)) {
		if(addr & (~SUN4C_REAL_PGDIR_MASK))
			panic("paging_init() IO segment not aligned, halting...");
		/* Lock it... */
		sun4c_psegadd_locked(phys_seg, addr);
		phys_seg -= 1;
		addr += SUN4C_REAL_PGDIR_SIZE;
	}

	/* Hard pin down the DVMA segmaps */
	addr = DVMA_VADDR;
	mempool = PAGE_ALIGN(mempool);
	while(addr < (DVMA_VADDR + DVMA_LEN)) {
		if(addr & (~SUN4C_REAL_PGDIR_MASK))
			panic("paging_init() DVMA segment not aligned");

		/* Lock it... */
		sun4c_psegadd_locked(phys_seg, addr);
		phys_seg -= 1;

		/* map pages in */
		vaddr = addr;
		while(vaddr < (addr + SUN4C_REAL_PGDIR_SIZE)) {
			unsigned long dvmapte = mempool - PAGE_OFFSET;
			mempool += PAGE_SIZE;
			dvmapte = ((dvmapte>>PAGE_SHIFT) & _SUN4C_PFN_MASK);
			dvmapte |= (PTE_V | PTE_ACC | PTE_NC | PTE_RMEM);
			dvmapte &= (~PTE_RESV);
			sun4c_flush_page(vaddr);
			put_pte(vaddr, dvmapte);
			vaddr += PAGE_SIZE;
		}
		addr += SUN4C_REAL_PGDIR_SIZE;
	}

	/* For every segment not allocated so far, unmap and
	 * place in the psegfree table.  We are running with
	 * IRQs off, so this works ok.
	 */
	for(phys_seg=0; phys_seg<invalid_segment; phys_seg++) {
		if(!sun4c_pseglocked(phys_seg)) {
			put_segmap(0x0, phys_seg);
			addr = 0;
			while(addr < SUN4C_REAL_PGDIR_SIZE) {
				vaddr = get_pte(addr);
				if(vaddr & PTE_V) {
					sun4c_flush_page(addr);
					put_pte(addr, 0x0);
				}
				addr += PAGE_SIZE;
			}
			sun4c_psegadd_free(phys_seg);
		}
	}

	/* We now invalidate every tlb entry from the last
	 * locked address up until the end of the free
	 * page pool virtual area.
	 */
	vaddr = SUN4C_REAL_PGDIR_ALIGN(kern_end);
	while(vaddr < IOBASE_VADDR) {
		sun4c_flush_segment(vaddr);
		put_segmap(vaddr, invalid_segment);
		vaddr += SUN4C_REAL_PGDIR_SIZE;
	}

	sun4c_flush_segment(vaddr);
	put_segmap(0x0, invalid_segment);

	/* Tell the user our allocations */
	phys_seg=0;
	for(i=0; i<invalid_segment; i++)
		if(pseglock[i]!=invalid_segment)
			phys_seg++;
		else
			break;
	printk("SUN4C: Hard locked %d psegs\n", phys_seg);

	start_mem = PAGE_ALIGN(mempool);
	start_mem = free_area_init(start_mem, end_mem);
	start_mem = PAGE_ALIGN(start_mem);

	return start_mem;
}

/* Test the WP bit on the sun4c. */
void
sun4c_test_wp(void)
{
	wp_works_ok = -1;

	/* Let it rip... */
	__asm__ __volatile__("st %%g0, [0x0]\n\t": : :"memory");
	put_pte((unsigned long) 0x0, 0x0);
	if (wp_works_ok < 0)
		wp_works_ok = 0;

}

#ifdef CONFIG_SUN4C_TESTTLB
/* Routine to see if a pseg is accounted for somewhere. */
static inline int pseg_accounted_for(unsigned char pseg)
{
	unsigned char entry;
	/* First check the locked list */
	for(entry=0; pseglock[entry]!=invalid_segment; entry++) {
		if(pseglock[entry]==pseg)
			return 1; /* success */
	}
	for(entry=0; psegfree[entry] != invalid_segment; entry++) {
		if(psegfree[entry]==pseg)
			return 1; /* success */
	}
	for(entry=0; entry < invalid_segment; entry++) {
		if(psegused[entry]==pseg)
			return 1; /* success */
	}
	/* Uh-oh... */
	return 0;  /* Disappeared */
}

/* Torture test the tlb replacement routines */
void
sun4c_tlb_torture_test(void)
{
	unsigned long access_addr;
	unsigned char pseg_iter;

	/* We basically make a bunch of user mappings and touch
	 * all the pages.  After every access we do a sanity
	 * check on all the tlb tables, which basically involves
	 * making sure that every pseg is accounted for somewhere.
	 */
	

	for(pseg_iter = 0; pseg_iter < invalid_segment; pseg_iter++) {
		if(!pseg_accounted_for(pseg_iter))
			goto bad;
	}

	return 0; /* success */

bad:
	/* A pseg disappeared during our tests... */
	printk("SUN4C: Physical segment %d disappeared from\n", pseg_iter);
	printk("       the internal pseg tables, this is really\n");
	printk("       bad and should never happen\n");
	panic("sun4ctlb botch");
}

#endif /* CONFIG_SUN4C_TESTTLB */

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
