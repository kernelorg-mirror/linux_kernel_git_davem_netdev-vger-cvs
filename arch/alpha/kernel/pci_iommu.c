/*
 *	linux/arch/alpha/kernel/pci_iommu.c
 */

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/pci.h>
#include <linux/slab.h>
#include <linux/bootmem.h>

#include <asm/io.h>
#include <asm/hwrpb.h>

#include "proto.h"
#include "pci_impl.h"


#define DEBUG_ALLOC 0

#if DEBUG_ALLOC
# define DBGA(args)	printk args
#else
# define DBGA(args)
#endif


static inline unsigned long
mk_iommu_pte(unsigned long paddr)
{
	return (paddr >> (PAGE_SHIFT-1)) | 1;
}

static inline long
calc_npages(long bytes)
{
	return (bytes + PAGE_SIZE - 1) >> PAGE_SHIFT;
}

struct pci_iommu_arena *
iommu_arena_new(dma_addr_t base, unsigned long window_size,
		unsigned long align)
{
	unsigned long entries, mem_size, mem_pages;
	struct pci_iommu_arena *arena;

	entries = window_size >> PAGE_SHIFT;
	mem_size = entries * sizeof(unsigned long);
	mem_pages = calc_npages(mem_size);

	arena = alloc_bootmem(sizeof(*arena));
	arena->ptes = __alloc_bootmem(mem_pages * PAGE_SIZE, align, 0);

	spin_lock_init(&arena->lock);
	arena->dma_base = base;
	arena->size = window_size;
	arena->alloc_hint = 0;

	return arena;
}

long
iommu_arena_alloc(struct pci_iommu_arena *arena, long n)
{
	unsigned long flags;
	unsigned long *beg, *p, *end;
	long i;

	spin_lock_irqsave(&arena->lock, flags);

	/* Search forward for the first sequence of N empty ptes.  */
	beg = arena->ptes;
	end = beg + (arena->size >> PAGE_SHIFT);
	p = beg + arena->alloc_hint;
	i = 0;
	while (i < n && p < end)
		i = (*p++ == 0 ? i + 1 : 0);

	if (p >= end) {
		/* Failure.  Assume the hint was wrong and go back to
		   search from the beginning.  */
		p = beg;
		i = 0;
		while (i < n && p < end)
			i = (*p++ == 0 ? i + 1 : 0);

		if (p >= end) {
			spin_unlock_irqrestore(&arena->lock, flags);
			return -1;
		}
	}

	/* Success.  Mark them all in use, ie not zero.  Typically
	   bit zero is the valid bit, so write ~1 into everything.
	   The chip specific bits will fill this in with something
	   kosher when we return.  */
	for (p = p - n, i = 0; i < n; ++i)
		p[i] = ~1UL;

	arena->alloc_hint = p - beg + n;
	spin_unlock_irqrestore(&arena->lock, flags);

	return p - beg;
}

static void
iommu_arena_free(struct pci_iommu_arena *arena, long ofs, long n)
{
	unsigned long *p;
	long i;

	p = arena->ptes + ofs;
	for (i = 0; i < n; ++i)
		p[i] = 0;
	arena->alloc_hint = ofs;
}

/* Map a single buffer of the indicate size for PCI DMA in streaming
   mode.  The 32-bit PCI bus mastering address to use is returned.
   Once the device is given the dma address, the device owns this memory
   until either pci_unmap_single or pci_sync_single is performed.  */

dma_addr_t
pci_map_single(struct pci_dev *pdev, void *cpu_addr, long size)
{
	struct pci_controler *hose = pdev ? pdev->sysdata : pci_isa_hose;
	dma_addr_t max_dma = pdev ? pdev->dma_mask : 0x00ffffff;
	struct pci_iommu_arena *arena;
	long npages, dma_ofs, i;
	unsigned long paddr;
	dma_addr_t ret;

	paddr = virt_to_phys(cpu_addr);

	/* First check to see if we can use the direct map window.  */
	if (paddr + size + __direct_map_base - 1 <= max_dma
	    && paddr + size <= __direct_map_size) {
		ret = paddr + __direct_map_base;

		DBGA(("pci_map_single: [%p,%lx] -> direct %x from %p\n",
		      cpu_addr, size, ret, __builtin_return_address(0)));

		return ret;
	}

	/* If the machine doesn't define a pci_tbi routine, we have to
	   assume it doesn't support sg mapping.  */
	if (! alpha_mv.mv_pci_tbi)
	  return 0;
		
	arena = hose->sg_pci;
	if (!arena || arena->dma_base + arena->size > max_dma)
		arena = hose->sg_isa;

	npages = calc_npages((paddr & ~PAGE_MASK) + size);
	dma_ofs = iommu_arena_alloc(arena, npages);
	if (dma_ofs < 0)
		return 0;
		
	paddr &= PAGE_MASK;
	for (i = 0; i < npages; ++i, paddr += PAGE_SIZE)
		arena->ptes[i + dma_ofs] = mk_iommu_pte(paddr);

	ret = arena->dma_base + dma_ofs * PAGE_SIZE;
	ret += (unsigned long)cpu_addr & ~PAGE_MASK;

	/* ??? This shouldn't have been needed, since the entries
	   we've just modified were not in the iommu tlb.  */
	alpha_mv.mv_pci_tbi(hose, ret, ret + size - 1);

	DBGA(("pci_map_single: [%p,%lx] np %ld -> sg %x from %p\n",
	      cpu_addr, size, npages, ret, __builtin_return_address(0)));

	return ret;
}


/* Unmap a single streaming mode DMA translation.  The DMA_ADDR and
   SIZE must match what was provided for in a previous pci_map_single
   call.  All other usages are undefined.  After this call, reads by
   the cpu to the buffer are guarenteed to see whatever the device
   wrote there.  */

void
pci_unmap_single(struct pci_dev *pdev, dma_addr_t dma_addr, long size)
{
	struct pci_controler *hose = pdev ? pdev->sysdata : pci_isa_hose;
	struct pci_iommu_arena *arena;
	long dma_ofs, npages;


	if (dma_addr >= __direct_map_base
	    && dma_addr < __direct_map_base + __direct_map_size) {
		/* Nothing to do.  */

		DBGA(("pci_unmap_single: direct [%x,%lx] from %p\n",
		      dma_addr, size, __builtin_return_address(0)));

		return;
	}

	arena = hose->sg_pci;
	if (!arena || dma_addr < arena->dma_base)
		arena = hose->sg_isa;

	dma_ofs = (dma_addr - arena->dma_base) >> PAGE_SHIFT;
	if (dma_ofs * PAGE_SIZE >= arena->size) {
		printk(KERN_ERR "Bogus pci_unmap_single: dma_addr %x "
		       " base %x size %x\n", dma_addr, arena->dma_base,
		       arena->size);
		return;
		BUG();
	}

	npages = calc_npages((dma_addr & ~PAGE_MASK) + size);
	iommu_arena_free(arena, dma_ofs, npages);
	alpha_mv.mv_pci_tbi(hose, dma_addr, dma_addr + size - 1);

	DBGA(("pci_unmap_single: sg [%x,%lx] np %ld from %p\n",
	      dma_addr, size, npages, __builtin_return_address(0)));
}


/* Allocate and map kernel buffer using consistent mode DMA for PCI
   device.  Returns non-NULL cpu-view pointer to the buffer if
   successful and sets *DMA_ADDRP to the pci side dma address as well,
   else DMA_ADDRP is undefined.  */

void *
pci_alloc_consistent(struct pci_dev *pdev, long size, dma_addr_t *dma_addrp)
{
	void *cpu_addr;

	cpu_addr = kmalloc(size, GFP_ATOMIC);
	if (! cpu_addr) {
		printk("dma_alloc_consistent: kmalloc failed from %p\n",
			__builtin_return_address(0));
		/* ??? Really atomic allocation?  Otherwise we could play
		   with vmalloc and sg if we can't find contiguous memory.  */
		return NULL;
	}
	memset(cpu_addr, 0, size);

	*dma_addrp = pci_map_single(pdev, cpu_addr, size);
	if (*dma_addrp == 0) {
		kfree_s(cpu_addr, size);
		return NULL;
	}
		
	DBGA(("dma_alloc_consistent: %lx -> [%p,%x] from %p\n",
	      size, cpu_addr, *dma_addrp, __builtin_return_address(0)));

	return cpu_addr;
}


/* Free and unmap a consistent DMA buffer.  CPU_ADDR and DMA_ADDR must
   be values that were returned from pci_alloc_consistent.  SIZE must
   be the same as what as passed into pci_alloc_consistent.
   References to the memory and mappings assosciated with CPU_ADDR or
   DMA_ADDR past this call are illegal.  */

void
pci_free_consistent(struct pci_dev *pdev, long size, void *cpu_addr,
		    dma_addr_t dma_addr)
{
	pci_unmap_single(pdev, dma_addr, size);
	kfree_s(cpu_addr, size);

	DBGA(("dma_free_consistent: [%x,%lx] from %p\n",
	      dma_addr, size, __builtin_return_address(0)));
}


/* Map a set of buffers described by scatterlist in streaming mode for
   PCI DMA.  This is the scather-gather version of the above
   pci_map_single interface.  Here the scatter gather list elements
   are each tagged with the appropriate PCI dma address and length.
   They are obtained via sg_dma_{address,length}(SG).  */

static inline unsigned long
sg_prepare(struct scatterlist *sg_orig, int nents, int *pdma_nents)
{
	struct scatterlist *sg, *dma_sg;
	long next_vaddr;
	dma_addr_t dent_addr, dent_len;

	sg = dma_sg = sg_orig;

	next_vaddr = (unsigned long)sg->address + sg->length;	
	dent_addr = (unsigned long)sg->address & ~PAGE_MASK;
	dent_len = sg->length;

	for (sg++; --nents >= 0; ++sg) {
		unsigned long addr;
		addr = (unsigned long) sg->address;

		/* For the purposes of DMA, we can combine if the
		   two addresses are virtually contiguous, or if they
		   both are on a page boundary.  */
		if (! (next_vaddr == addr
		       || ((next_vaddr | addr) & ~PAGE_MASK) == 0)) {
			/* Can't combine.  */
			dma_sg->dma_address = dent_addr;
			dma_sg->dma_length = dent_len;
			dma_sg++;

			/* Round up the displacement to the next page.  */
			dent_addr = (dent_addr + dent_len + PAGE_SIZE - 1);
			dent_addr &= PAGE_MASK;
			dent_len = 0;
		}
		dent_len += sg->length;
		next_vaddr = addr + sg->length;
	}
	dma_sg->dma_address = dent_addr;
	dma_sg->dma_length = dent_len;
	dma_sg++;

	*pdma_nents = dma_sg - sg_orig;

	return (dent_addr + dent_len + PAGE_SIZE - 1) >> PAGE_SHIFT;
}

static inline unsigned long *
sg_fill_span(unsigned long *pte, unsigned long start, unsigned long end)
{
	while (start < end) {
		*pte++ = mk_iommu_pte(start);
		start += PAGE_SIZE;
	}

	return pte;
}

static inline unsigned long *
sg_fill(unsigned long *pte, struct scatterlist *sg, int nents)
{
	unsigned long paddr, next_paddr;

	paddr = virt_to_phys(sg->address);
	next_paddr = paddr + sg->length;
	paddr &= PAGE_MASK;

	for (++sg; --nents >= 0; ++sg) {
		unsigned long addr = virt_to_phys(sg->address);

		if (next_paddr != addr) {
			pte = sg_fill_span(pte, paddr, next_paddr);
			paddr = addr & PAGE_MASK;
		}
		next_paddr = addr + sg->length;
	}

	return sg_fill_span(pte, paddr, next_paddr);
}

/* TODO: Only use the iommu when it helps.  Non-mergable scatterlist
   entries might as well use direct mappings.  */

int
pci_map_sg(struct pci_dev *pdev, struct scatterlist *sg, int nents)
{
	struct pci_controler *hose;
	struct pci_iommu_arena *arena;
	dma_addr_t max_dma, dma_addr;
	long npages, dma_ofs, i;
	unsigned long *end_pte;
	int dma_nents;

	if (! alpha_mv.mv_pci_tbi) {
		for (i = 0; i < nents; ++i) {
			sg[i].dma_address = virt_to_bus(sg[i].address);
			sg[i].dma_length = sg[i].length;
		}
		return nents;
	}

	/* Fast path single entry scatterlists.  */
	if (nents == 1) {
		sg->dma_length = sg->length;
		sg->dma_address
		  = pci_map_single(pdev, sg->address, sg->length);
		return sg->dma_address != 0;
	}

	/* First, find out how many iommu page table entries we'll 
	   consume.  Also set up zero-biased offsets into the dma
	   region we'll be allocating.  */

	npages = sg_prepare(sg, nents, &dma_nents);

	/* Second, allocate the iommu ptes.  */

	hose = pdev ? pdev->sysdata : pci_isa_hose;
	max_dma = pdev ? pdev->dma_mask : 0x00ffffff;

	arena = hose->sg_pci;
	if (!arena || arena->dma_base + arena->size > max_dma)
		arena = hose->sg_isa;

	dma_ofs = iommu_arena_alloc(arena, npages);
	if (dma_ofs < 0)
		return 0;
	dma_addr = arena->dma_base + dma_ofs * PAGE_SIZE;

	/* Third, normalize the sg dma addresses.  */

	for (i = 0; i < dma_nents; ++i)
		sg[i].dma_address += dma_addr;

	/* Fourth, fill in the iommu ptes.  */

	end_pte = sg_fill(arena->ptes + dma_ofs, sg, nents);
	if (end_pte - (arena->ptes - dma_ofs) != npages)
		BUG();

	/* ??? This shouldn't have been needed, since the entries
	   we've just modified were not in the iommu tlb.  */
	alpha_mv.mv_pci_tbi(hose, dma_addr, dma_addr + npages*PAGE_SIZE - 1);

	DBGA(("pci_map_sg: ne %d np %ld -> [%x,%d]\n",
	      nents, npages, dma_addr, dma_nents));

	return dma_nents;
}


/* Unmap a set of streaming mode DMA translations.  Again, cpu read
   rules concerning calls here are the same as for pci_unmap_single()
   above.  */

void
pci_unmap_sg(struct pci_dev *pdev, struct scatterlist *sg, int nents)
{
	long size, i;

	if (! alpha_mv.mv_pci_tbi)
		return;

	for (i = size = 0; i < nents; ++i)
		size += (sg[i].dma_length + PAGE_SIZE - 1) & PAGE_MASK;

	DBGA(("pci_unmap_sg: [%x,%d] np %ld\n",
	      (dma_addr_t) (sg[0].dma_address & PAGE_MASK),
	      nents, calc_npages(size)));

	pci_unmap_single(pdev, sg[0].dma_address, size);
}
