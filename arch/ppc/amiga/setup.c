#include "../../m68k/kernel/setup.c"

extern unsigned long amiga_model;
extern unsigned decrementer_count;	/* count value for 1e6/HZ microseconds */
extern unsigned count_period_num;	/* 1 decrementer count equals */
extern unsigned count_period_den;	/* count_period_num / count_period_den us */

#include <asm/amigappc.h>

void apus_calibrate_decr(void)
{
	int freq, divisor;
	unsigned char c = *(unsigned char*)ZTWO_VADDR(0xf00011);

	switch (c)
	{
	case 'A':
	case 'B':
		if (amiga_model == AMI_1200 || amiga_model == AMI_2000){
			freq = 1;
		} else {
			freq = 0;
		}
		break;
	case 'C':
		if (amiga_model == AMI_1200 || amiga_model == AMI_2000){
			freq = 0;
		} else {
			freq = 1;
		}
		break;
	case 'D':
		freq = 1;
		break;
	default:
		freq = 0;
		printk (" *Unknown CPU speed ID ('%c')* ", c);
		break;
	}

	{
		int speed;
		switch (freq)
		{
		case 0:
			freq = 15000000;
			speed = 60;
			
			/* Use status of left mouse button to select
			   RAM speed. */
			if (!(ciaa.pra & 0x40))
			{
				APUS_WRITE (APUS_REG_WAITSTATE, 
					    REGWAITSTATE_SETRESET
					    |REGWAITSTATE_PPCR
					    |REGWAITSTATE_PPCW);
				printk (" [RAM R/W waitstate removed. "
					"(expecting 60ns RAM).] ");
			}
			break;
		case 1:
			freq = 16500000;
			speed = 66;
			break;
		}
		printk ("PowerUp Bus Speed: %dMHz\n", speed);
	}

	freq *= 60;	/* try to make freq/1e6 an integer */
        divisor = 60;
        printk("time_init: decrementer frequency = %d/%d\n", freq, divisor);
        decrementer_count = freq / HZ / divisor;
        count_period_num = divisor;
        count_period_den = freq / 1000000;
}

int mm_end_of_chunk (unsigned long addr, int len)
{
	if (m68k_memory[0].addr + m68k_memory[0].size == addr + len)
		return 1;
	return 0;
}

extern void
map_page(struct task_struct *tsk, unsigned long va,
	 unsigned long pa, int flags);

#define KMAP_MAX 8
static unsigned long kmap_chunks[KMAP_MAX*3];
static int kmap_chunk_count = 0;

/* Based on arch/ppc/mm/init.c:ioremap() which maps the address range
   to the same virtual address as the physical address - which may
   cause problems since Z3 IO space is not the same as PCI/ISA.
   This should be rewritten to something more like the m68k version. */
unsigned long kernel_map (unsigned long phys_addr, unsigned long size,
			  int cacheflag, unsigned long *memavailp)
{
	unsigned long v_ret, end;
	/* Remap to 0x90000000. Related comment in ppc/mm/init.c. */
	static unsigned long virt = 0x90000000;
	v_ret = virt;

	if (kmap_chunk_count == KMAP_MAX*3)
		panic ("kernel_map: Can only map %d chunks.\n",
		       KMAP_MAX);

	kmap_chunks[kmap_chunk_count++] = phys_addr;
	kmap_chunks[kmap_chunk_count++] = size;
	kmap_chunks[kmap_chunk_count++] = v_ret;

	for (end = phys_addr + size ; phys_addr < end; 
	     phys_addr += PAGE_SIZE, virt += PAGE_SIZE) {
		map_page(&init_task, virt, phys_addr,
			 pgprot_val(PAGE_KERNEL_CI) | _PAGE_GUARDED);
	}
	return v_ret;
}
		
unsigned long mm_ptov (unsigned long paddr)
{
	unsigned long ret;
	if (paddr < 16*1024*1024)
		ret = ZTWO_VADDR(paddr);
	else {
		int i;

		for (i = 0; i < kmap_chunk_count;){
			unsigned long virt = kmap_chunks[i++];
			unsigned long size = kmap_chunks[i++];
			unsigned long phys = kmap_chunks[i++];
			if (paddr >= phys
			    && paddr < (phys + size)){
				ret = virt + paddr - phys;
				goto exit;
			}
		}
		
		ret = (unsigned long) __va(paddr);
	}
exit:
#ifdef DEBUGPV
	printk ("PTOV(%lx)=%lx\n", paddr, ret);
#endif
	return ret;
}

#define L1_CACHE_BYTES 32
#define MAX_CACHE_SIZE 8192

void cache_push(__u32 addr, int length)
{
	addr = mm_ptov(addr);

	if (MAX_CACHE_SIZE < length)
		length = MAX_CACHE_SIZE;

	while(length > 0){
		__asm ("dcbf 0,%0\n\t"
		       : : "r" (addr));
		addr += L1_CACHE_BYTES;
		length -= L1_CACHE_BYTES;
	}
	/* Also flush trailing block */
	__asm ("dcbf 0,%0\n\t"
	       "sync \n\t"
	       : : "r" (addr));
}
void cache_clear(__u32 addr, int length)
{
	if (MAX_CACHE_SIZE < length)
		length = MAX_CACHE_SIZE;

	addr = mm_ptov(addr);

	__asm ("dcbf 0,%0\n\t"
	       "sync \n\t"
	       "icbi 0,%0 \n\t"
	       "isync \n\t"
	       : : "r" (addr));
	
	addr += L1_CACHE_BYTES;
	length -= L1_CACHE_BYTES;

	while(length > 0){
		__asm ("dcbf 0,%0\n\t"
		       "sync \n\t"
		       "icbi 0,%0 \n\t"
		       "isync \n\t"
		       : : "r" (addr));
		addr += L1_CACHE_BYTES;
		length -= L1_CACHE_BYTES;
	}

	__asm ("dcbf 0,%0\n\t"
	       "sync \n\t"
	       "icbi 0,%0 \n\t"
	       "isync \n\t"
	       : : "r" (addr));
}
