/* linux/mm/udma.c, Robert Kaiser (rkaiser@sysgo.de)
 * Copyright (c) 1997 by Robert Kaiser.
 *
 * This is a set of routines to support scatter/gather DMA directly
 * from/to buffers in user-space memory.
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 *
 */


#include <linux/stat.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <linux/mm.h>
#include <linux/shm.h>
#include <linux/errno.h>
#include <linux/mman.h>
#include <linux/string.h>
#include <linux/malloc.h>

#include <linux/udma.h>

#include <asm/segment.h>
#include <asm/system.h>
#include <asm/pgtable.h>

extern int do_mlock(unsigned long start, size_t len, int on);

/*
**********************************************************************
* Convert a given user space address to a physical address           *
* Many thanks to Marc Lefranc (Marc.Lefranc@univ-lille1.fr)          *
* who in turn got it from Ingo Molnar                                *
**********************************************************************
*/

static inline void *usr_to_phys(volatile void *address)
{
    pgd_t * pgd;
    pmd_t * pmd;
    pte_t * pte;

    pgd = pgd_offset(current->mm, (unsigned long)address);
    pmd = pmd_offset(pgd, (unsigned long)address);
    pte = pte_offset(pmd, (unsigned long)address);

    return((void *) ( ( pte_page(*pte) +
          (((unsigned long)address)&(PAGE_SIZE-1))) & ~PAGE_OFFSET));
}


/*
**********************************************************************
* Lock user buffer into memory to prevent it from being swapped out  *
**********************************************************************
*/
int udma_lock(
	void *user_address, /* user-space buffer given by address.. */
	size_t size)		/* .. and size                          */
{
	unsigned long start;
	unsigned long page_offset;

	/* do_mlock() wants page-aligned address and size: */
	page_offset = (unsigned long)user_address % PAGE_SIZE;
	start       = (unsigned long)user_address - page_offset;
	size       += page_offset;
	if(size < PAGE_SIZE)
		size = PAGE_SIZE;

	return(do_mlock(start, size, 1));
}


/*
**********************************************************************
* Unlock a user buffer previously locked with udma_lock()            *
**********************************************************************
*/
int udma_unlock(
	void *user_address, /* user-space buffer given by address.. */
	size_t size)		/* .. and size                          */
{
	unsigned long start;
	unsigned long page_offset;

	page_offset = (unsigned long)user_address % PAGE_SIZE;
	start       = (unsigned long)user_address - page_offset;
	size       += page_offset;
	if(size < PAGE_SIZE)
		size = PAGE_SIZE;

	return(do_mlock(start, size, 0));
}


/*
**********************************************************************
* Build a scatter/gather list for DMA access to a given user-space   *
* buffer.                                                            *
**********************************************************************
*/
int udma_build_sglist(
	void *user_address,           /* user-space buffer given by address.. */
	size_t size,                  /* .. and size                          */
	int sglist_length,            /* size (number of entries) of sglist   */
	struct udma_sglist *sglist,   /* ptr to caller's S/G list buffer      */
	size_t *pbytes_mapped)        /* number of bytes actually mapped is   */
{                                 /* stored here                          */
	int           used_entries;
	unsigned int  chunk_size;
	size_t        bytes_mapped = 0;
	void          *phys_address;

	for(used_entries = 0; used_entries < sglist_length && size != 0;) {
		/*
		** convert current user virtual address into a physical address;
		** chunk size defaults to one page less page offset:
		*/
		phys_address = usr_to_phys(user_address);
		chunk_size   = PAGE_SIZE - ((unsigned long)phys_address & (PAGE_SIZE-1));
		/*
		** If chunk size is bigger than the total amount
		** of bytes remaining to be mapped, adjust it accordingly:
		*/
		if(chunk_size > size)
			chunk_size = size;

		if(used_entries > 0 && (char*)(sglist-1)->address + 
		                        (sglist-1)->size == (char*)phys_address) {
			/*
			** if the (virtually adjacent) pages happen to be physically
			** adjacent too, combine them in a single S/G list entry:
			*/
			(sglist-1)->size += chunk_size;
		}
		else { /* otherwise, fill a new S/G list entry: */
			sglist->address = phys_address;
			sglist->size    = chunk_size;
			++sglist;
			++used_entries;
		}
		/*
		** advance user-space address to next page boundary and
		** keep track of the amount of bytes remaining to be mapped
		** and of the total amount of bytes mapped so far
		*/
		user_address = (void*)((char*)user_address + chunk_size);
		size         -= chunk_size;
		bytes_mapped += chunk_size;
	}
	/*
	** Store number of bytes actually mapped to caller's variable
	** (caller may pass a NULL pointer to suppress this)
	** Note: Unless the given S/G list was too small, bytes_mapped
	**       will always be identical to the size of the buffer.
	*/
	if(pbytes_mapped)
		*pbytes_mapped = bytes_mapped;
	/* return the number of valid entries in S/G list: */
	return(used_entries);
}
