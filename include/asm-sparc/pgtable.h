#ifndef _SPARC_PGTABLE_H
#define _SPARC_PGTABLE_H

/*  asm-sparc/pgtable.h:  Defines and functions used to work
 *                        with Sparc page tables.
 *
 *  Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/mm.h>

#define PAGE_TABLE_SIZE 0x100   /* 64 entries, 4 bytes a piece */

/* PMD_SHIFT determines the size of the area a second-level page table can map */
#define PMD_SHIFT       18
#define PMD_SIZE        (1UL << PMD_SHIFT)
#define PMD_MASK        (~(PMD_SIZE-1))
#define PMD_ALIGN       (((addr)+PMD_SIZE-1)&PMD_MASK)

/* PGDIR_SHIFT determines what a third-level page table entry can map */
#define PGDIR_SHIFT       18
#define PGDIR_SIZE        (1UL << PGDIR_SHIFT)
#define PGDIR_MASK        (~(PGDIR_SIZE-1))
#define PGDIR_ALIGN(addr) (((addr)+PGDIR_SIZE-1)&PGDIR_MASK)

/*
 * Just following the i386 lead, because it works on the Sparc sun4c
 * machines.  Two-level, therefore there is no real PMD.
 */

#define PTRS_PER_PTE    64
#define PTRS_PER_PMD    1
#define PTRS_PER_PGD    4096

/* the no. of pointers that fit on a page: this will go away */
#define PTRS_PER_PAGE   (PAGE_SIZE/sizeof(void*))

/* Just any arbitrary offset to the start of the vmalloc VM area: the
 * current 8MB value just means that there will be a 8MB "hole" after the
 * physical memory until the kernel virtual memory starts.  That means that
 * any out-of-bounds memory accesses will hopefully be caught.
 * The vmalloc() routines leaves a hole of 4kB between each vmalloced
 * area for the same reason. ;)
 */
#if 1
#define VMALLOC_OFFSET  (8*1024*1024)
#define VMALLOC_START ((high_memory + VMALLOC_OFFSET) & ~(VMALLOC_OFFSET-1))
#define VMALLOC_VMADDR(x) (TASK_SIZE + (unsigned long)(x))
#else
#define VMALLOC_START      (0x10000000)
/* #define VMALLOC_OFFSET  (36*1024*1024) */
/* #define VMALLOC_START ((TASK_SIZE + VMALLOC_OFFSET) & ~(VMALLOC_OFFSET-1)) */
#define VMALLOC_VMADDR(x)  ((unsigned long)(x))
#endif

/*
 * Sparc page table fields. (for now, basically the same as the i386)
 */

#define _PAGE_VALID     0x80000000   /* valid page */
#define _PAGE_WRITE     0x40000000   /* can be written to */
#define _PAGE_USER      0x00000000   /* User page */
#define _PAGE_NOCACHE   0x10000000   /* non-cacheable page */
#define _PAGE_PRIV      0x20000000   /* bit to signify privileged page */
#define _PAGE_REF       0x02000000   /* Page has been accessed/referenced */
#define _PAGE_DIRTY     0x01000000   /* Page has been modified, is dirty */
#define _PAGE_COW       0x00800000   /* COW page */


/* Sparc sun4c mmu has only a writable bit. Thus if a page is valid it can be
 * read in a load, and executed as code automatically. Although, the memory 
 * fault hardware does make a distinction between data-read faults and 
 * insn-read faults which is determined by which trap happened plus magic
 * sync/async fault register values which must be checked in the actual
 * fault handler.
 */

#define _PFN_MASK       0x0000ffff    /* just the page frame number */
#define _MMU_MASK       0xffff0000    /* just the non-page pte bits */

/* The following are for pgd/pmd's */
#define _PGD_PFN_MASK   0x000fffff    /* bits to hold page tables address */
#define _PGD_MMU_MASK   0xfff00000    /* pgd/pfn protection bits          */
#define _PGD_PAGE_SHIFT 8             /* bits to shift to obtain address  */

/* We want the swapper not to swap out page tables, thus dirty and writable
 * so that the kernel can change the entries as needed. Also valid for
 * obvious reasons.
 */
#define _PAGE_TABLE     (_PAGE_VALID | _PAGE_WRITE | _PAGE_REF | _PAGE_DIRTY)
#define _PAGE_CHG_MASK  (_PAGE_REF | _PAGE_DIRTY | _PFN_MASK)
#define _PGD_CHG_MASK   (_PAGE_REF | _PAGE_DIRTY | _PGD_PFN_MASK)

#define PAGE_NONE       __pgprot(_PAGE_VALID | _PAGE_REF)
#define PAGE_SHARED     __pgprot(_PAGE_VALID | _PAGE_WRITE | _PAGE_REF)
#define PAGE_COPY       __pgprot(_PAGE_VALID | _PAGE_REF | _PAGE_COW)
#define PAGE_READONLY   __pgprot(_PAGE_VALID | _PAGE_REF)
#define PAGE_KERNEL     __pgprot(_PAGE_VALID | _PAGE_WRITE | _PAGE_PRIV | _PAGE_REF | _PAGE_DIRTY)
#define PAGE_INVALID    __pgprot(0)

#define _PAGE_NORMAL(x) __pgprot(_PAGE_VALID | _PAGE_REF | (x))

/* I define these like the i386 does because the check for text or data fault
 * is done at trap time by the low level handler. Maybe I can set these bits
 * then once determined. I leave them like this for now though.
 */
#define __P000  PAGE_NONE
#define __P001  PAGE_READONLY
#define __P010  PAGE_COPY
#define __P011  PAGE_COPY
#define __P100  PAGE_READONLY
#define __P101  PAGE_READONLY
#define __P110  PAGE_COPY
#define __P111  PAGE_COPY

#define __S000	PAGE_NONE
#define __S001	PAGE_READONLY
#define __S010	PAGE_SHARED
#define __S011	PAGE_SHARED
#define __S100	PAGE_READONLY
#define __S101	PAGE_READONLY
#define __S110	PAGE_SHARED
#define __S111	PAGE_SHARED

/* Top-level page directory */
extern pgd_t swapper_pg_dir[1024];

/* Page table for 0-4MB for everybody, on the Sparc this
 * actually holds 16 page tables as there are 64 entries
 * per table.
 */
extern unsigned long pg0[1024];

extern unsigned long ptr_in_current_pgd;

/* The Sun4c mmu physical segment map allocation data structure.
 * For each physical segmap available on the mmu we have one entry,
 * 127 on the sun4c and 512 on the sun4.  Each segmap can be in
 * various stages of allocation.
 */
#define PSEG_ENTRIES  513     /* We allocate 513 entries for simplicity */
extern unsigned int phys_seg_map[PSEG_ENTRIES];
extern unsigned int phys_seg_life[PSEG_ENTRIES];

/* for phys_seg_map entries */
#define PSEG_AVL      0x0     /* Physical segment is available/free */
#define PSEG_USED     0x1     /* A segmap currently being used */
#define PSEG_RSV      0x2     /* This segmap is reserved (used for proms addr space) */
#define PSEG_KERNEL   0x3     /* This is a kernel hard segment, cannot deallocate */

/* for phys_seg_life entries */
/* The idea is, every call to update_mmu_cache we increment all the life
 * counters.  When we re-allocate or allocate a physical segment for the
 * first time we set the phys_seg_life entry to PSEG_BORN.  Also, when we
 * fill a pte for a segment already loaded we *decrease* the life count
 * by two for that segment.  We'll see how this works.
 */
#define PSEG_BORN     0x00     /* Just allocated */

/* Contexts on the SUN4C. */
#define MAX_CTXS 256
#define NO_CTX   0xffff     /* In tss.context means task has no context currently */
extern struct task_struct * ctx_tasks[MAX_CTXS];
extern int ctx_tasks_last_frd;

/* This routine allocates a new context.  And 'p' must not be 'current'! */
extern inline int alloc_mmu_ctx(struct task_struct *p)
{
	int i;

	for(i=0; i<num_contexts; i++)
		if(ctx_tasks[i] == NULL) break;

	if(i<num_contexts) {
		p->tss.context = i;
		ctx_tasks[i] = p;
		return i;
	}

	/* Have to free one up */
	ctx_tasks_last_frd++;
	if(ctx_tasks_last_frd >= num_contexts) ctx_tasks_last_frd=0;
	/* Right here is where we invalidate the user mappings that were
	 * present.  TODO
	 */
        ctx_tasks[ctx_tasks_last_frd]->tss.context = NO_CTX;
	ctx_tasks[ctx_tasks_last_frd] = p;
	p->tss.context = ctx_tasks_last_frd;
	return ctx_tasks_last_frd;
}

/*
 * BAD_PAGETABLE is used when we need a bogus page-table, while
 * BAD_PAGE is used for a bogus page.
 *
 * ZERO_PAGE is a global shared page that is always zero: used
 * for zero-mapped memory areas etc..
 */
extern pte_t __bad_page(void);
extern pte_t * __bad_pagetable(void);

extern unsigned long __zero_page(void);


#define BAD_PAGETABLE __bad_pagetable()
#define BAD_PAGE __bad_page()
#define ZERO_PAGE __zero_page()

/* number of bits that fit into a memory pointer */
#define BITS_PER_PTR      (8*sizeof(unsigned long))   /* better check this stuff */

/* to align the pointer to a pointer address */
#define PTR_MASK          (~(sizeof(void*)-1))


#define SIZEOF_PTR_LOG2   2

/* Note that I have 16 page tables per page, thus four less
 * bits of shifting than normal.
 */

extern inline unsigned long pte_page(pte_t pte) {
  return ((pte_val(pte) & _PFN_MASK) << (PAGE_SHIFT));
}

extern inline unsigned long pmd_page(pmd_t pmd) {
  return ((pmd_val(pmd) & _PGD_PFN_MASK) << (_PGD_PAGE_SHIFT));
}

extern inline unsigned long pgd_page(pgd_t pgd)	{
  return ((pgd_val(pgd) & _PGD_PFN_MASK) << (_PGD_PAGE_SHIFT));
}

/* to set the page-dir
 *
 * On the Sparc the page segments hold 64 pte's which means 256k/segment.
 * Therefore there is no global idea of 'the' page directory, although we
 * make a virtual one in kernel memory so that we can keep the stats on
 * all the pages since not all can be loaded at once in the mmu.
 */

#define SET_PAGE_DIR(tsk,pgdir) \
do { (tsk)->tss.pgd_ptr = (unsigned long) (pgdir); } while (0)
       

/* to find an entry in a page-table */
#define PAGE_PTR(address) \
((unsigned long)(address)>>(PAGE_SHIFT-SIZEOF_PTR_LOG2)&PTR_MASK&~PAGE_MASK)

extern unsigned long high_memory;

extern inline int pte_none(pte_t pte)		{ return !pte_val(pte); }
extern inline int pte_present(pte_t pte)	{ return pte_val(pte) & _PAGE_VALID; }
extern inline int pte_inuse(pte_t *ptep)        { return mem_map[MAP_NR(ptep)] != 1; }
extern inline void pte_clear(pte_t *ptep)	{ pte_val(*ptep) = 0; }
extern inline void pte_reuse(pte_t *ptep)
{
  if(!(mem_map[MAP_NR(ptep)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(ptep)]++;
}

extern inline int pmd_none(pmd_t pmd)		{ return !pmd_val(pmd); }
extern inline int pmd_bad(pmd_t pmd)		{ return (pmd_val(pmd) & _PGD_MMU_MASK) != _PAGE_TABLE || pmd_page(pmd) > high_memory; }
extern inline int pmd_present(pmd_t pmd)	{ return pmd_val(pmd) & _PAGE_VALID; }
extern inline int pmd_inuse(pmd_t *pmdp)        { return 0; }
extern inline void pmd_clear(pmd_t *pmdp)	{ pmd_val(*pmdp) = 0; }
extern inline void pmd_reuse(pmd_t * pmdp)      { }

extern inline int pgd_none(pgd_t pgd)		{ return 0; }
extern inline int pgd_bad(pgd_t pgd)		{ return 0; }
extern inline int pgd_present(pgd_t pgd)	{ return 1; }
extern inline int pgd_inuse(pgd_t *pgdp)        { return mem_map[MAP_NR(pgdp)] != 1; }
extern inline void pgd_clear(pgd_t * pgdp)	{ }
extern inline void pgd_reuse(pgd_t *pgdp)
{
  if (!(mem_map[MAP_NR(pgdp)] & MAP_PAGE_RESERVED))
    mem_map[MAP_NR(pgdp)]++;
}
/*
 * The following only work if pte_present() is true.
 * Undefined behaviour if not..
 */
extern inline int pte_read(pte_t pte)		{ return pte_val(pte) & _PAGE_VALID; }
extern inline int pte_write(pte_t pte)		{ return pte_val(pte) & _PAGE_WRITE; }
extern inline int pte_exec(pte_t pte)		{ return pte_val(pte) & _PAGE_VALID; }
extern inline int pte_dirty(pte_t pte)		{ return pte_val(pte) & _PAGE_DIRTY; }
extern inline int pte_young(pte_t pte)		{ return pte_val(pte) & _PAGE_REF; }
extern inline int pte_cow(pte_t pte)		{ return pte_val(pte) & _PAGE_COW; }

extern inline pte_t pte_wrprotect(pte_t pte)	{ pte_val(pte) &= ~_PAGE_WRITE; return pte; }
extern inline pte_t pte_rdprotect(pte_t pte)	{ pte_val(pte) |= _PAGE_PRIV; return pte; }
extern inline pte_t pte_exprotect(pte_t pte)	{ pte_val(pte) |= _PAGE_PRIV; return pte; }
extern inline pte_t pte_mkclean(pte_t pte)	{ pte_val(pte) &= ~_PAGE_DIRTY; return pte; }
extern inline pte_t pte_mkold(pte_t pte)	{ pte_val(pte) &= ~_PAGE_REF; return pte; }
extern inline pte_t pte_uncow(pte_t pte)	{ pte_val(pte) &= ~_PAGE_COW; return pte; }
extern inline pte_t pte_mkwrite(pte_t pte)	{ pte_val(pte) |= _PAGE_WRITE; return pte; }
extern inline pte_t pte_mkread(pte_t pte)	{ pte_val(pte) &= ~_PAGE_PRIV; return pte; }
extern inline pte_t pte_mkexec(pte_t pte)	{ pte_val(pte) &= ~_PAGE_PRIV; return pte; }
extern inline pte_t pte_mkdirty(pte_t pte)	{ pte_val(pte) |= _PAGE_DIRTY; return pte; }
extern inline pte_t pte_mkyoung(pte_t pte)	{ pte_val(pte) |= _PAGE_REF; return pte; }
extern inline pte_t pte_mkcow(pte_t pte)	{ pte_val(pte) |= _PAGE_COW; return pte; }

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
extern inline pte_t mk_pte(unsigned long page, pgprot_t pgprot) {
pte_t pte;
pte_val(pte) = ((page>>PAGE_SHIFT)&_PFN_MASK) | pgprot_val(pgprot);
return pte;
}

extern inline void pgd_set(pgd_t * pgdp, pte_t * ptep) {
  pgd_val(*pgdp) = _PAGE_TABLE | 
    ((((unsigned long) ptep) >> (_PGD_PAGE_SHIFT))&_PGD_PFN_MASK);
}

extern inline pte_t pte_modify(pte_t pte, pgprot_t newprot) {
pte_val(pte) = (pte_val(pte) & _PAGE_CHG_MASK) | pgprot_val(newprot);
return pte;
}

/* to find an entry in a page-table-directory */
extern inline pgd_t * pgd_offset(struct task_struct * tsk, unsigned long address)
{
  return (pgd_t *) (tsk)->tss.pgd_ptr + (address >> PGDIR_SHIFT);
}

/* Find an entry in the second-level page table.. */
extern inline pmd_t * pmd_offset(pgd_t * dir, unsigned long address)
{
  return (pmd_t *) dir;
}

/* Find an entry in the third-level page table.. */ 
extern inline pte_t * pte_offset(pmd_t * dir, unsigned long address)
{
	return (pte_t *) pmd_page(*dir) + ((address >> PAGE_SHIFT) & (PTRS_PER_PTE - 1));
}


/*
 * Allocate and free page tables. The xxx_kernel() versions are
 * used to allocate a kernel page table - this turns on ASN bits
 * if any, and marks the page tables reserved.
 */
extern inline void pte_free_kernel(pte_t *pte)
{
  mem_map[MAP_NR(pte)] = 1;
  free_page((unsigned long) pte);
}

extern inline pte_t *pte_alloc_kernel(pmd_t *pmd, unsigned long address)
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
	  (((((unsigned long) page) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK));
	mem_map[MAP_NR(page)] = MAP_PAGE_RESERVED;
	return page + address;
      }
      pmd_val(*pmd) = _PAGE_TABLE | 
	(((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK));
      return NULL;
    }
    free_page((unsigned long) page);
  }
  if (pmd_bad(*pmd)) {
    printk("Bad pmd in pte_alloc_kernel: %08lx\n", pmd_val(*pmd));
    pmd_val(*pmd) = _PAGE_TABLE |
      (((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK));
    return NULL;
  }
  return (pte_t *) pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
extern inline void pmd_free_kernel(pmd_t *pmd)
{
  return;
}

extern inline pmd_t *pmd_alloc_kernel(pgd_t *pgd, unsigned long address)
{
  return (pmd_t *) pgd;
}

extern inline void pte_free(pte_t *pte)
{
  free_page((unsigned long) pte);
}

extern inline pte_t * pte_alloc(pmd_t * pmd, unsigned long address)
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
	  (((((unsigned long) page) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK));
	return page + address;
      }
      pmd_val(*pmd) = _PAGE_TABLE |
	(((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK));
      return NULL;
    }
    free_page((unsigned long) page);
  }
  if (pmd_bad(*pmd)) {
    printk("Bad pmd in pte_alloc: %08lx\n", pmd_val(*pmd));
    pmd_val(*pmd) = _PAGE_TABLE |
      ((((unsigned long) BAD_PAGETABLE) >> _PGD_PAGE_SHIFT)&_PGD_PFN_MASK);
    halt();
    return NULL;
  }
  return (pte_t *) pmd_page(*pmd) + address;
}

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
extern inline void pmd_free(pmd_t * pmd)
{
  return;
}

extern inline pmd_t * pmd_alloc(pgd_t * pgd, unsigned long address)
{
  return (pmd_t *) pgd;
}

extern inline void pgd_free(pgd_t *pgd)
{
  free_page((unsigned long) pgd);
}

/* A page directory on the sun4c needs 16k, thus we request an order of
 * two.
 *
 * I need 16k for a sun4c page table, so I use kmalloc since kmalloc_init()
 * is called before pgd_alloc ever is (I think).
 */

extern inline pgd_t *pgd_alloc(void)
{
  return (pgd_t *) __get_free_pages(GFP_KERNEL, 2);
}

extern int invalid_segment;

extern inline int alloc_sun4c_pseg(void)
{
	int oldseg, i;
	/* First see if any are free already */
	for(i=0; i<PSEG_ENTRIES; i++)
		if(phys_seg_map[i]==PSEG_AVL) return i;

	/* Uh-oh, gotta unallocate a TLB pseg */
	oldseg=0;
	for(i=0; i<PSEG_ENTRIES; i++) {
		/* Can not touch PSEG_KERNEL and PSEG_RSV segmaps */
		if(phys_seg_map[i]!=PSEG_USED) continue;
		/* Ok, take a look at it's lifespan */
		oldseg = (phys_seg_life[i]>oldseg) ? phys_seg_life[i] : oldseg;
	}
	phys_seg_life[oldseg]=PSEG_BORN;
	return oldseg;
}

/* Age all psegs except pseg_skip */
extern inline void age_sun4c_psegs(int pseg_skip)
{
	int i;

	for(i=0; i<pseg_skip; i++) phys_seg_life[i]++;
	i++;
	while(i<PSEG_ENTRIES) phys_seg_life[i++]++;
	return;
}

/*#define DEBUG_UPDATE_CACHE */
/*
 * Compile dammit!
 */
extern inline void update_mmu_cache(struct vm_area_struct * vma,
	unsigned long address, pte_t pte)
{
  unsigned long clr_addr;
  int segmap;

  segmap = (int) get_segmap(address & PGDIR_MASK);
#ifdef DEBUG_UPDATE_CACHE
  printk("segmap = %d\n", (int) segmap);
#endif
  if(segmap == invalid_segment) {
    segmap = alloc_sun4c_pseg();
#ifdef DEBUG_UPDATE_CACHE
    printk("found segmap %d\n", (int) segmap);
#endif
    put_segmap((address & PGDIR_MASK), segmap);
    phys_seg_map[segmap] = PSEG_USED;

    /* We got a segmap, clear all the pte's in it. */
    for(clr_addr=(address&PGDIR_MASK); clr_addr<((address&PGDIR_MASK) + PGDIR_SIZE); 
	clr_addr+=PAGE_SIZE)
	    put_pte(clr_addr, 0);
  }

  /* Do aging */
  age_sun4c_psegs(segmap);

#ifdef DEBUG_UPDATE_CACHE
  printk("calling putpte(0x%x, 0x%x)\n",
	 (unsigned int) (address & PAGE_MASK),
	 (unsigned int) pte_val(pte));
#endif

#if 0
  printk("address=%08lx aligned=%08lx pte=%08lx\n",
	 (unsigned long) address,
	 (unsigned long) (address&PAGE_MASK),
	 (unsigned long) pte_val(pte));
  /* The funny "\r \b" sequence is to ensure the zs fifo drains. */
  printk("next four pte's  %08lx %08lx %08lx %08lx\n\r \b",
	 (unsigned long) get_pte(address+PAGE_SIZE),
	 (unsigned long) get_pte(address+(PAGE_SIZE*2)),
	 (unsigned long) get_pte(address+(PAGE_SIZE*3)),
	 (unsigned long) get_pte(address+(PAGE_SIZE*4)));
#endif

  put_pte((address & PAGE_MASK), pte_val(pte));
  return;

}

#endif /* !(_SPARC_PGTABLE_H) */
