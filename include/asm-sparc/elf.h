/* $Id: elf.h,v 1.4 1996-05-29 13:42:46 ecd Exp $ */
#ifndef __ASMSPARC_ELF_H
#define __ASMSPARC_ELF_H

/*
 * ELF register definitions..
 */

#include <asm/ptrace.h>

typedef unsigned long elf_greg_t;

#define ELF_NGREG (sizeof (struct pt_regs) / sizeof(elf_greg_t))
typedef elf_greg_t elf_gregset_t[ELF_NGREG];

typedef unsigned long elf_fpregset_t;

#define elf_check_arch(x) ((x) == EM_SPARC)
#define ELF_ARCH EM_SPARC

#endif /* !(__ASMSPARC_ELF_H) */
