/* pgtsrmmu.h:  SRMMU page table defines and code.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <asm/page.h>  /* just in case */

#ifndef _SPARC_PGTSRMMU_H
#define _SPARC_PGTSRMMU_H

#define SRMMU_PAGE_TABLE_SIZE 0x100 /* 64 entries, 4 bytes a piece */
#define SRMMU_PMD_TABLE_SIZE  0x100 /* 64 entries, 4 bytes a piece */
#define SRMMU_PGD_TABLE_SIZE  0x400 /* 256 entries, 4 bytes a piece */

/* PMD_SHIFT determines the size of the area a second-level page table can map */
#define SRMMU_PMD_SHIFT       18
#define SRMMU_PMD_SIZE        (1UL << SRMMU_PMD_SHIFT)
#define SRMMU_PMD_MASK        (~(SRMMU_PMD_SIZE-1))
#define SRMMU_PMD_ALIGN(addr) (((addr)+SRMMU_PMD_SIZE-1)&SRMMU_PMD_MASK)

/* PGDIR_SHIFT determines what a third-level page table entry can map */
#define SRMMU_PGDIR_SHIFT       24
#define SRMMU_PGDIR_SIZE        (1UL << SRMMU_PGDIR_SHIFT)
#define SRMMU_PGDIR_MASK        (~(SRMMU_PGDIR_SIZE-1))
#define SRMMU_PGDIR_ALIGN(addr) (((addr)+SRMMU_PGDIR_SIZE-1)&SRMMU_PGDIR_MASK)

/*
 * Just following the i386 lead, because it works on the Sparc sun4c
 * machines.  Two-level, therefore there is no real PMD.
 */

#define SRMMU_PTRS_PER_PTE    64
#define SRMMU_PTRS_PER_PMD    64
#define SRMMU_PTRS_PER_PGD    1024

/* Just any arbitrary offset to the start of the vmalloc VM area: the
 * current 8MB value just means that there will be a 8MB "hole" after the
 * physical memory until the kernel virtual memory starts.  That means that
 * any out-of-bounds memory accesses will hopefully be caught.
 * The vmalloc() routines leaves a hole of 4kB between each vmalloced
 * area for the same reason. ;)
 */
#define SRMMU_VMALLOC_OFFSET  (8*1024*1024)
#define SRMMU_VMALLOC_START ((high_memory + SRMMU_VMALLOC_OFFSET) & ~(SRMMU_VMALLOC_OFFSET-1))

/*
 * Sparc SRMMU page table fields.
 */

#define _SRMMU_PAGE_VALID      (SRMMU_ET_PTE)
#define _SRMMU_PMD_VALID       (SRMMU_ET_PTD)
#define _SRMMU_PGD_VALID       (SRMMU_ET_PTD)
#define _SRMMU_PAGE_WRITE_USR  (SRMMU_ACC_US_RDWR)
#define _SRMMU_PAGE_WRITE_KERN (SRMMU_ACC_S_RDWR)
#define _SRMMU_PAGE_EXEC       (SRMMU_ACC_US_RDEXEC)
#define _SRMMU_PAGE_RDONLY     (SRMMU_ACC_US_RDONLY)
#define _SRMMU_PAGE_NOREAD     (SRMMU_ACC_U_ACCDENIED)
#define _SRMMU_PAGE_NOCACHE    (~SRMMU_PTE_C_MASK)
#define _SRMMU_PAGE_PRIV       (SRMMU_ACC_S_RDWREXEC)
#define _SRMMU_PAGE_REF        (SRMMU_PTE_R_MASK)
#define _SRMMU_PAGE_DIRTY      (SRMMU_PTE_M_MASK)
#define _SRMMU_PAGE_COW        (SRMMU_ACC_U_RDONLY)
#define _SRMMU_PAGE_UNCOW      (SRMMU_ACC_US_RDWR)

/* We want the swapper not to swap out page tables, thus dirty and writable
 * so that the kernel can change the entries as needed. Also valid for
 * obvious reasons.
 */
#define _SRMMU_PAGE_TABLE     (_SRMMU_PAGE_VALID | _SRMMU_PAGE_WRITE_KERN | _SRMMU_PAGE_REF | _SRMMU_PAGE_DIRTY)
#define _SRMMU_PAGE_CHG_MASK  (_SRMMU_PAGE_REF | _SRMMU_PAGE_DIRTY | SRMMU_ET_PTE)
#define _SRMMU_PMD_CHG_MASK   (SRMMU_ET_PTD)
#define _SRMMU_PGD_CHG_MASK   (SRMMU_ET_PTD)

#define SRMMU_PAGE_NONE       __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_REF)
#define SRMMU_PAGE_SHARED     __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_WRITE_USR | _SRMMU_PAGE_REF)
#define SRMMU_PAGE_COPY       __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_REF | _SRMMU_PAGE_COW)
#define SRMMU_PAGE_READONLY   __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_REF | SRMMU_ACC_US_RDONLY)
#define SRMMU_PAGE_KERNEL     __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_PRIV)
#define SRMMU_PAGE_INVALID    __pgprot(SRMMU_ET_INVALID)

#define _SRMMU_PAGE_NORMAL(x) __pgprot(_SRMMU_PAGE_VALID | _SRMMU_PAGE_REF | (x))

#endif /* !(_SPARC_PGTSRMMU_H) */

