#include <linux/string.h>
#include <linux/types.h>
#include <linux/ptrace.h>
#include <linux/mman.h>
#include <linux/signal.h>
#include <linux/mm.h>

#include <asm/system.h>
#include <asm/segment.h>
#include <asm/openprom.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/memreg.h>

extern unsigned long pg0[1024];		/* page table for 0-4MB for everybody */
extern struct sparc_phys_banks sp_banks[14];

extern void die_if_kernel(char *,struct pt_regs *,long);

struct linux_romvec *romvec;

/* foo */

int tbase_needs_unmapping;

/* At boot time we determine these two values necessary for setting
 * up the segment maps and page table entries (pte's).
 */

int num_segmaps, num_contexts;
int invalid_segment;

/* various Virtual Address Cache parameters we find at boot time... */

int vac_size, vac_linesize, vac_do_hw_vac_flushes;
int vac_entries_per_context, vac_entries_per_segment;
int vac_entries_per_page;

/*
 * Define this if things work differently on a i386 and a i486:
 * it will (on a i486) warn about kernel memory accesses that are
 * done without a 'verify_area(VERIFY_WRITE,..)'
 */
#undef CONFIG_TEST_VERIFY_AREA

/* Traverse the memory lists in the prom to see how much physical we
 * have.
 */

unsigned long
probe_memory(void)
{
  register struct linux_romvec *lprom;
  register struct linux_mlist_v0 *mlist;
  register unsigned long bytes, base_paddr, tally;
  register int i;

  bytes = tally = 0;
  base_paddr = 0;
  i=0;
  lprom = romvec;
  switch(lprom->pv_romvers)
    {
    case 0:
      mlist=(*(lprom->pv_v0mem.v0_totphys));
      bytes = tally = mlist->num_bytes;
      base_paddr = (unsigned long) mlist->start_adr;

      sp_banks[0].base_addr = base_paddr;
      sp_banks[0].num_bytes = bytes;

      if(mlist->theres_more != (void *)0) {
	  i++;
	  mlist=mlist->theres_more;
	  bytes=mlist->num_bytes;
	  tally += bytes;
	  sp_banks[i].base_addr = (unsigned long) mlist->start_adr;
	  sp_banks[i].num_bytes = mlist->num_bytes;
	}
      break;
    case 2:
      printk("no v2 memory probe support yet.\n");
      (*(lprom->pv_halt))();
      break;
    }

  i++;
  sp_banks[i].base_addr = 0xdeadbeef;
  sp_banks[i].num_bytes = 0;

  return tally;
}

/* Sparc routine to reserve the mapping of the open boot prom */

/* uncomment this for FAME and FORTUNE! */
/* #define DEBUG_MAP_PROM */

int
map_the_prom(int curr_num_segs)
{
  register unsigned long prom_va_begin;
  register unsigned long prom_va_end;
  register int segmap_entry, i;

  prom_va_begin = LINUX_OPPROM_BEGVM;
  prom_va_end   = LINUX_OPPROM_ENDVM;

#ifdef DEBUG_MAP_PROM
  printk("\ncurr_num_segs = 0x%x\n", curr_num_segs);
#endif

  while( prom_va_begin < prom_va_end)
    {
      segmap_entry=get_segmap(prom_va_begin);

      curr_num_segs = ((segmap_entry<curr_num_segs) 
		       ? segmap_entry : curr_num_segs);

      for(i = num_contexts; --i > 0;)
	  (*romvec->pv_setctxt)(i, (char *) prom_va_begin,
				segmap_entry);

      if(segmap_entry == invalid_segment)
	{

#ifdef DEBUG_MAP_PROM
	  printk("invalid_segments, virt_addr 0x%x\n", prom_va_begin);
#endif

	  prom_va_begin += 0x40000;  /* num bytes per segment entry */
	  continue;
	}

      /* DUH, prom maps itself so that users can access it. This is
       * broken.
       */

#ifdef DEBUG_MAP_PROM
      printk("making segmap for prom privileged, va = 0x%x\n",
	     prom_va_begin);
#endif

      for(i = 0x40; --i >= 0; prom_va_begin+=4096)
	{
	  put_pte(prom_va_begin, get_pte(prom_va_begin) | 0x20000000);
	}

    }

  printk("Mapped the PROM in all contexts...\n");

#ifdef DEBUG_MAP_PROM
  printk("curr_num_segs = 0x%x\n", curr_num_segs);
#endif

  return curr_num_segs;

}

asmlinkage void sparc_txtmem_error(int type, unsigned long sync_err_reg,
				   unsigned long sync_vaddr,
				   unsigned long async_err_reg,
				   unsigned long async_vaddr)
{
  printk("Aieee, sparc text page access error, halting\n");
  printk("type = %d  sync_err_reg = 0x%x  sync_vaddr = 0x%x\n",
	 type, (unsigned int) sync_err_reg, (unsigned int) sync_vaddr);
  printk("async_err_reg = 0x%x  async_vaddr = 0x%x\n",
	 (unsigned int) async_err_reg, (unsigned int) async_vaddr);
  halt();
}

asmlinkage void sparc_text_access_fault(int type, unsigned long sync_err_reg,
					unsigned long sync_vaddr,
					unsigned long pc, unsigned long psr,
					struct pt_regs *regs)
{
  struct vm_area_struct *vma;
  unsigned long address;
  unsigned long page;

  address = sync_vaddr;
  vma = find_vma(current, address);
  if(!vma) {
    goto bad_area;
  }
  if(vma->vm_start <= address)
    goto good_area;
  goto bad_area;

/*
 * Ok, we have a good vm_area for this memory access, so
 * we can handle it..
 */
good_area:
  handle_mm_fault(vma, address, 0);
  return;

/*
 * Something tried to access memory that isn't in our memory map..
 * Fix it, but check if it's kernel or user first..
 */
bad_area:
  if((unsigned long) address < PAGE_SIZE) {
    printk(KERN_ALERT "Unable to handle kernel NULL pointer dereference");
  } else
    printk(KERN_ALERT "Unable to handle kernel paging request");
  printk(" at virtual address %08lx\n",address);
  printk(KERN_ALERT "curren->tss.pgd_ptr = %08lx\n",
	 (unsigned long) current->tss.pgd_ptr);
  page = current->tss.pgd_ptr;
  page = ((unsigned long *) page)[address >> PGDIR_SHIFT];
  printk(KERN_ALERT "*pde = %08lx\n", page);

}

asmlinkage void sparc_datamem_error(int type, unsigned long sync_err_reg,
				    unsigned long sync_vaddr,
				    unsigned long async_err_reg,
				    unsigned long async_vaddr)
{
  printk("Aieee, sparc data page access error, halting\n");
  printk("type = %d  sync_err_reg = 0x%x  sync_vaddr = 0x%x\n",
	 type, (unsigned int) sync_err_reg, (unsigned int) sync_vaddr);
  printk("async_err_reg = 0x%x  async_vaddr = 0x%x\n",
	 (unsigned int) async_err_reg, (unsigned int) async_vaddr);
  halt();
}

asmlinkage void sparc_data_access_fault(int type, unsigned long sync_err_reg,
					unsigned long sync_vaddr,
					unsigned long pc, unsigned long psr,
					struct pt_regs *regs)
{
  struct vm_area_struct *vma;
  unsigned long address;
  unsigned long page;
  int error_code;

  address = sync_vaddr;
  vma = find_vma(current, address);
  if(!vma) {
    goto bad_area;
  }
  if(vma->vm_start <= address)
    goto good_area;

  if(!(vma->vm_flags & VM_GROWSDOWN)) {
    goto bad_area;
  }
  if(vma->vm_end - address > current->rlim[RLIMIT_STACK].rlim_cur) {
    goto bad_area;
  }

  vma->vm_offset -= vma->vm_start - (address & PAGE_MASK);
  vma->vm_start = (address & PAGE_MASK);

/*
 * Ok, we have a good vm_area for this memory access, so
 * we can handle it..
 */
good_area:
  if(sync_err_reg & SUN4C_SYNC_BADWRITE) {
    if(!(vma->vm_flags & VM_WRITE)) {
      goto bad_area;
    }
  } else {
    if(sync_err_reg & SUN4C_SYNC_PROT) {
      goto bad_area;
    }
    if(!(vma->vm_flags & (VM_READ | VM_EXEC))) {
      goto bad_area;
    }
  }

  if(sync_err_reg & SUN4C_SYNC_BADWRITE)
    error_code = 0x2;
  else
    error_code = 0x0;

  handle_mm_fault(vma, address, error_code);
  return;

/*
 * Something tried to access memory that isn't in our memory map..
 * Fix it, but check if it's kernel or user first..
 */
bad_area:
  if((unsigned long) address < PAGE_SIZE) {
    printk(KERN_ALERT "Unable to handle kernel NULL pointer dereference");
  } else
    printk(KERN_ALERT "Unable to handle kernel paging request");
  printk(" at virtual address %08lx\n",address);
  printk(KERN_ALERT "current->tss.pgd_ptr = %08lx\n",
	 (unsigned long) current->tss.pgd_ptr);
  page = current->tss.pgd_ptr;
  page = ((unsigned long *) page)[address >> PGDIR_SHIFT];
  printk(KERN_ALERT "*pde = %08lx\n", page);
  halt();

}

