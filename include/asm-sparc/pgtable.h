#ifndef _SPARC_PGTABLE_H
#define _SPARC_PGTABLE_H

/*  asm-sparc/pgtable.h:  Defines and functions used to work
 *                        with Sparc page tables.
 *
 *  Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/mm.h>
#include <asm/asi.h>
#include <asm/pgtsun4c.h>
#include <asm/pgtsrmmu.h>
#include <asm/vac-ops.h>
#include <asm/oplib.h>

extern void load_mmu(void);

extern unsigned int pmd_shift;
extern unsigned int pmd_size;
extern unsigned int pmd_mask;
extern unsigned int (*pmd_align)(unsigned int);

extern unsigned int pgdir_shift;
extern unsigned int pgdir_size;
extern unsigned int pgdir_mask;
extern unsigned int (*pgdir_align)(unsigned int);

extern unsigned int ptrs_per_pte;
extern unsigned int ptrs_per_pmd;
extern unsigned int ptrs_per_pgd;

extern unsigned int ptrs_per_page;

extern unsigned long (*(vmalloc_start))(void);

#define VMALLOC_VMADDR(x) ((unsigned long)(x))
#define VMALLOC_START vmalloc_start()

extern pgprot_t page_none;
extern pgprot_t page_shared;
extern pgprot_t page_copy;
extern pgprot_t page_readonly;
extern pgprot_t page_kernel;
extern pgprot_t page_invalid;

#define PMD_SHIFT      (pmd_shift)
#define PMD_SIZE       (pmd_size)
#define PMD_MASK       (pmd_mask)
#define PMD_ALIGN      (pmd_align)
#define PGDIR_SHIFT    (pgdir_shift)
#define PGDIR_SIZE     (pgdir_size)
#define PGDIR_MASK     (pgdir_mask)
#define PGDIR_ALIGN    (pgdir_align)
#define PTRS_PER_PTE   (ptrs_per_pte)
#define PTRS_PER_PMD   (ptrs_per_pmd)
#define PTRS_PER_PGD   (ptrs_per_pgd)

#define PAGE_NONE      (page_none)
#define PAGE_SHARED    (page_shared)
#define PAGE_COPY      (page_copy)
#define PAGE_READONLY  (page_readonly)
#define PAGE_KERNEL    (page_kernel)
#define PAGE_INVALID   (page_invalid)

/* Top-level page directory */
extern pgd_t swapper_pg_dir[1024];

/* Page table for 0-4MB for everybody, on the Sparc this
 * holds the same as on the i386.
 */
extern unsigned long pg0[1024];

extern unsigned long ptr_in_current_pgd;

/* the no. of pointers that fit on a page: this will go away */
#define PTRS_PER_PAGE   (PAGE_SIZE/sizeof(void*))

/* Here is a trick, since mmap.c need the initializer elements for
 * protection_map[] to be constant at compile time, I set the following
 * to all zeros.  I set it to the real values after I link in the
 * appropriate MMU page table routines at boot time.
 */
#define __P000  0
#define __P001  0
#define __P010  0
#define __P011  0
#define __P100  0
#define __P101  0
#define __P110  0
#define __P111  0

#define __S000	0
#define __S001	0
#define __S010	0
#define __S011	0
#define __S100	0
#define __S101	0
#define __S110	0
#define __S111	0

/* Contexts on the Sparc. */
#define MAX_CTXS 256
#define NO_CTX   0xffff     /* In tss.context means task has no context currently */
extern struct task_struct * ctx_tasks[MAX_CTXS];
extern int ctx_tasks_last_frd;

extern int num_contexts;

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
#define BITS_PER_PTR      (8*sizeof(unsigned long))

/* to align the pointer to a pointer address */
#define PTR_MASK          (~(sizeof(void*)-1))


#define SIZEOF_PTR_LOG2   2

extern unsigned long (*pte_page)(pte_t);
extern unsigned long (*pmd_page)(pmd_t);
extern unsigned long (*pgd_page)(pgd_t);

/* to set the page-dir
 *
 * On the Sparc the page segments hold 64 pte's which means 256k/segment.
 * Therefore there is no global idea of 'the' page directory, although we
 * make a virtual one in kernel memory so that we can keep the stats on
 * all the pages since not all can be loaded at once in the mmu.
 *
 * Actually on the SRMMU things do work exactly like the i386, the
 * page tables live in real physical ram, no funky TLB buisness.  But
 * we have to do lots of flushing. And we have to update the root level
 * page table pointer for this process if it has a context.
 */

extern void (*sparc_update_rootmmu_dir)(struct task_struct *, pgd_t *pgdir);

#define SET_PAGE_DIR(tsk,pgdir) \
do { sparc_update_rootmmu_dir(tsk, pgdir); } while (0)
       
/* to find an entry in a page-table */
#define PAGE_PTR(address) \
((unsigned long)(address)>>(PAGE_SHIFT-SIZEOF_PTR_LOG2)&PTR_MASK&~PAGE_MASK)

extern unsigned long high_memory;

extern int (*pte_none)(pte_t);
extern int (*pte_present)(pte_t);
extern int (*pte_inuse)(pte_t *);
extern void (*pte_clear)(pte_t *);
extern void (*pte_reuse)(pte_t *);

extern int (*pmd_none)(pmd_t);
extern int (*pmd_bad)(pmd_t);
extern int (*pmd_present)(pmd_t);
extern int (*pmd_inuse)(pmd_t *);
extern void (*pmd_clear)(pmd_t *);
extern void (*pmd_reuse)(pmd_t *);

extern int (*pgd_none)(pgd_t);
extern int (*pgd_bad)(pgd_t);
extern int (*pgd_present)(pgd_t);
extern int (*pgd_inuse)(pgd_t *);
extern void (*pgd_clear)(pgd_t *);
extern void (*pgd_reuse)(pgd_t *);

/*
 * The following only work if pte_present() is true.
 * Undefined behaviour if not..
 */
extern int (*pte_read)(pte_t);
extern int (*pte_write)(pte_t);
extern int (*pte_exec)(pte_t);
extern int (*pte_dirty)(pte_t);
extern int (*pte_young)(pte_t);
extern int (*pte_cow)(pte_t);

extern pte_t (*pte_wrprotect)(pte_t);
extern pte_t (*pte_rdprotect)(pte_t);
extern pte_t (*pte_exprotect)(pte_t);
extern pte_t (*pte_mkclean)(pte_t);
extern pte_t (*pte_mkold)(pte_t);
extern pte_t (*pte_uncow)(pte_t);
extern pte_t (*pte_mkwrite)(pte_t);
extern pte_t (*pte_mkread)(pte_t);
extern pte_t (*pte_mkexec)(pte_t);
extern pte_t (*pte_mkdirty)(pte_t);
extern pte_t (*pte_mkyoung)(pte_t);
extern pte_t (*pte_mkcow)(pte_t);

/*
 * Conversion functions: convert a page and protection to a page entry,
 * and a page entry and page directory to the page they refer to.
 */
extern pte_t (*mk_pte)(unsigned long, pgprot_t);

extern void (*pgd_set)(pgd_t *, pmd_t *);

extern pte_t (*pte_modify)(pte_t, pgprot_t);

/* to find an entry in a page-table-directory */
extern pgd_t * (*pgd_offset)(struct task_struct *, unsigned long);

/* Find an entry in the second-level page table.. */
extern pmd_t * (*pmd_offset)(pgd_t *, unsigned long);

/* Find an entry in the third-level page table.. */ 
extern pte_t * (*pte_offset)(pmd_t *, unsigned long);

/*
 * Allocate and free page tables. The xxx_kernel() versions are
 * used to allocate a kernel page table - this turns on ASN bits
 * if any, and marks the page tables reserved.
 */
extern void (*pte_free_kernel)(pte_t *);

extern pte_t * (*pte_alloc_kernel)(pmd_t *, unsigned long);

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
extern void (*pmd_free_kernel)(pmd_t *);

extern pmd_t * (*pmd_alloc_kernel)(pgd_t *, unsigned long);

extern void (*pte_free)(pte_t *);

extern pte_t * (*pte_alloc)(pmd_t *, unsigned long);

/*
 * allocating and freeing a pmd is trivial: the 1-entry pmd is
 * inside the pgd, so has no extra memory associated with it.
 */
extern void (*pmd_free)(pmd_t *);

extern pmd_t * (*pmd_alloc)(pgd_t *, unsigned long);

extern void (*pgd_free)(pgd_t *);

/* A page directory on the sun4c needs 16k, thus we request an order of
 * two.
 *
 * I need 16k for a sun4c page table, so I use kmalloc since kmalloc_init()
 * is called before pgd_alloc ever is (I think).
 */

extern pgd_t * (*pgd_alloc)(void);

/* Provide translation from a virtual address to a physical address
 * and the other way around.
 */
extern unsigned long (*sparc_virt_to_phys)(unsigned long virt_addr);
extern unsigned long (*sparc_phys_to_virt)(unsigned long phys_addr);

extern int invalid_segment;

/* pseg allocation helper routines */
extern inline void sun4c_psegadd_free(unsigned char pseg)
{
	unsigned char entry = 0;

	while((psegfree[entry]!=invalid_segment) && (entry < invalid_segment))
		entry++;

	if(entry == invalid_segment)
		panic("sun4ctlb: Could not add to free list");

	psegfree[entry] = pseg;
}

extern inline void sun4c_psegadd_locked(unsigned char pseg, unsigned long vaddr)
{
	unsigned char entry = 0;

	for(entry=0; entry<invalid_segment; entry++) {
		if(pseglock[entry] == pseg) {
			pseglock_owners[entry]++;
			return;
		}
	}

	entry=0;
	while((pseglock[entry]!=invalid_segment) && (entry < invalid_segment))
		entry++;

	if(entry == invalid_segment)
		panic("sun4ctlb: Could not add to locked list");

	pseglock[entry]=pseg;
	pseglock_owners[entry]++;

	/* Distribute to every context. */
	for(entry=0; entry<num_contexts; entry++)
		prom_putsegment(entry, vaddr, pseg);
}

extern inline unsigned char sun4c_psegdel_locked(unsigned char pseg, unsigned long vaddr)
{
	unsigned long addr, limit;
	unsigned char entry = 0;
	int this_context, citr;

	while((pseglock[entry] != pseg) && (entry < invalid_segment))
		entry++;

	if(entry == invalid_segment)
		panic("sun4ctlb: Count not delete from locked list");

	pseglock_owners[entry]--;

	if(pseglock_owners[entry]==0) {
		unsigned char eitr;

#if 0
		printk("entry<%d>epseg<%d>", entry, pseglock[entry]);
#endif
		/* Update locked table */
		pseglock[entry] = invalid_segment;
		for(eitr=entry; pseglock[eitr+1] != invalid_segment; eitr++)
			pseglock[eitr] = pseglock[eitr+1];

		/* Unmap in every context. */
		this_context = get_context();
		for(citr=0; citr < num_contexts; citr++) {
			sun4c_flush_context();
			set_context(citr);

#if 0
			printk("c<%d>\n", citr);
#endif
			/* Avoid VAC flush bombings later on */
			sun4c_flush_segment(vaddr);

			addr = vaddr;
			limit = vaddr + SUN4C_REAL_PGDIR_SIZE;
			while(addr < limit) {
				put_pte(addr, 0x0);
				addr += PAGE_SIZE;
			}
			put_segmap(vaddr, invalid_segment);
		}
		sun4c_flush_context();
		set_context(this_context);
#if 0
		printk("tc<%d>", this_context);
#endif

		/* Each hardware pseg has to be accounted
		 * for _somewhere_, this is very important
		 * since if this rule is not abided by,
		 * pseg's will start to disappear and thus
		 * confuse the pseg allocate/deallocate
		 * routines to no end.  Add to free table.
		 */
		sun4c_psegadd_free(pseg);
	}
	return entry;
}

/* 1=locked 0=nope */
extern inline int sun4c_pseglocked(unsigned char pseg)
{
	unsigned char entry;

	for(entry=0; entry<invalid_segment; entry++) {
		if(pseglock[entry]==pseg) {
			return 1;
		} else if(pseglock[entry]==invalid_segment) {
			return 0;
		}
	}
	return 0;
}

/* Sun4c specific routines.  They can stay inlined. */
extern inline int alloc_sun4c_pseg(unsigned long address)
{
	unsigned char pitr, pseg, this_ctx, jmp_ctx;

	this_ctx = get_context();
	/* Check free pseg table first */
	if(psegfree[0]!=invalid_segment) {
		/* This is the easy case. */
		pseg = psegfree[0];
		pitr=0;
		do {
			psegfree[pitr] = psegfree[pitr+1];
		} while(psegfree[pitr+1] != invalid_segment);
		/* Add to used list */
		pitr=0;
		while(psegused[pitr]!=invalid_segment)
			pitr++;
		psegused[pitr]=pseg;
		pseg_maps[pitr]= (address&PSMAP_VADDR_MASK) |
			(this_ctx&PSMAP_CTX_MASK);
		return pseg;
	}

	/* Oh well, have to take one out of used list */
	pseg = psegused[psegu_oldest];
	jmp_ctx = (pseg_maps[psegu_oldest] & PSMAP_CTX_MASK);

	/* Go to where the pseg is mapped. */
	sun4c_flush_context();
	set_context(jmp_ctx);

	/* Flush and take away mapping */
	sun4c_flush_segment((pseg_maps[psegu_oldest]&PSMAP_VADDR_MASK));
	put_segmap((pseg_maps[psegu_oldest]&PSMAP_VADDR_MASK),
		   invalid_segment);

	/* Return to origional context */
	sun4c_flush_context();
	set_context(this_ctx);

	/* Make new pseg_map entry */
	pseg_maps[psegu_oldest] = (address & PSMAP_VADDR_MASK) |
		(this_ctx & PSMAP_CTX_MASK);
	psegu_oldest=((psegu_oldest+1)&invalid_segment);
	while(psegused[psegu_oldest]==invalid_segment)
		psegu_oldest=((psegu_oldest+1)&invalid_segment);

	return pseg;
}

/*
 * This is only ever called when the sun4c page fault routines run
 * so we can keep this here as the srmmu code will never get to it.
 */
extern inline void update_mmu_cache(struct vm_area_struct * vma,
	unsigned long address, pte_t pte)
{
  unsigned long clr_addr;
  int segmap;

  segmap = (int) get_segmap(address & SUN4C_REAL_PGDIR_MASK);
  if(segmap == invalid_segment) {
	  segmap = alloc_sun4c_pseg(address);
	  /* We got a segmap, clear all the pte's in it. */
	  clr_addr=(address&SUN4C_REAL_PGDIR_MASK);
	  while(clr_addr<((address&SUN4C_REAL_PGDIR_MASK)+SUN4C_REAL_PGDIR_SIZE)) {
		  put_pte(clr_addr, 0);
		  clr_addr+=PAGE_SIZE;
	  }
  }

  /* If this is the first time we are faulting for a vmmap area,
   * update tlb_vmmap for the low-level tlb replacement routine.
   */
  if(address > SUN4C_VMALLOC_START) {
	  tlb_vmmap[((address - SUN4C_VMALLOC_START) & 255)] =
		  (pte_val(pte) & 0xffff);
  }

  /* Finally, load the pte */
  put_pte((address & PAGE_MASK), pte_val(pte));
  return;

}

#define SWP_TYPE(entry) (((entry) >> 1) & 0x7f)
#define SWP_OFFSET(entry) ((entry) >> 8)
#define SWP_ENTRY(type,offset) (((type) << 1) | ((offset) << 8))

#endif /* !(_SPARC_PGTABLE_H) */
