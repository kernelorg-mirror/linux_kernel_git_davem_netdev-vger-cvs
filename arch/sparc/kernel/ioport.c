/* ioport.c:  Simple io mapping allocator.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 * Copyright (C) 1995 Miguel de Icaza (miguel@nuclecu.unam.mx)
 */

#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/types.h>
#include <linux/ioport.h>
#include <asm/io.h>
#include <asm/vaddrs.h>

/* This points to the next to use virtual memory for io mappings */
static long next_free_region = IOBASE_VADDR;

/*
 * sparc_alloc_dev:
 * Map and allocates an obio device.
 * Implements a simple linear allocator, you can force the function
 * to use your own mapping, but in practice this should not be used.
 *
 * Input:
 *  address: the obio address to map
 *  virtual: if non zero, specifies a fixed virtual address where
 *           the mapping should take place.
 *  len:     the length of the mapping
 *
 * Returns:
 *  The virtual address where the mapping actually took place.
 */
/* #define DEBUG_SPARC_ALLOC_IO */
void *sparc_alloc_io (void *address, void *virtual, int len, char *name)
{
	unsigned long vaddr, base_address;
	unsigned long addr = (unsigned long) address;

#ifdef DEBUG_SPARC_ALLOC_IO
	printk("sparc_alloc_io: address %p virtual %p len %d name %s\n",
	       address, virtual, len, name);
#endif

	if (virtual){
#ifdef DEBUG_SPARC_ALLOC_IO
		printk ("HARD CODED: ");
#endif
		vaddr = (unsigned long) virtual;
	} else {
		vaddr = next_free_region;
	}
#ifdef DEBUG_SPARC_ALLOC_IO
	printk ("Mapping obio %p at virtual %p\n", address, vaddr);
#endif
	
	if (((unsigned long) virtual + len) > (IOBASE_VADDR + IOBASE_LEN)){
		printk ("alloc_io: warning mapping ouside IOBASE area\n");
		prom_halt ();
	}
	if (check_region (vaddr, len)){
		printk ("alloc_io: 0x%lx is already in use\n", vaddr);
		prom_halt ();
	}

	/* Tell Linux resource manager about the mapping */
	request_region (vaddr, len, name);

	base_address = vaddr;
	/* Do the actual mapping */
	for (; len > 0; len -= PAGE_SIZE){
		mapioaddr (addr, vaddr);
		vaddr += PAGE_SIZE;
		addr  += PAGE_SIZE;
		if (!virtual)
			next_free_region += PAGE_SIZE;
	}
	return (void *) base_address;
}
