/* $Id: sun4.c,v 1.1 1998-01-30 10:58:52 jj Exp $
 * sun4.c: This file is a bunch of dummies for sun4 compiles, 
 *         so that it does not need srmmu and avoid ifdefs.
 *
 * Copyright (C) 1998 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/init.h>
#include <asm/mbus.h>

enum mbus_module srmmu_modtype;

__initfunc(static void should_not_happen(void))
{
	prom_printf("SUN4 kernel calls srmmu?\n");
	prom_halt();
}

__initfunc(void srmmu_frob_mem_map(unsigned long start_mem))
{
	should_not_happen();
}

__initfunc(unsigned long srmmu_paging_init(unsigned long start_mem, unsigned long end_mem))
{
	should_not_happen();
	return 0;
}

__initfunc(void ld_mmu_srmmu(void))
{
	should_not_happen();
}

void srmmu_mapioaddr(unsigned long physaddr, unsigned long virt_addr, int bus_type, int rdonly)
{
}

void srmmu_unmapioaddr(unsigned long virt_addr)
{
}

unsigned long srmmu_endmem_fixup(unsigned long mem_end_now)
{
	return 0;
}
