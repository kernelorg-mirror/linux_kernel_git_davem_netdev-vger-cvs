#ifndef __SPARC_A_OUT_H__
#define __SPARC_A_OUT_H__

#undef linux
#define linux

struct exec {
	unsigned char a_dynamic:1;      /* has a __DYNAMIC in image */
	unsigned char a_toolversion:7;  /* XXX more Sun magic... XXX */
	unsigned char a_machtype;       /* Meaning defined via M_* macros */
	unsigned long a_info;		/* Use macros N_MAGIC, etc for access */
	unsigned a_text;		/* length of text, in bytes */
	unsigned a_data;		/* length of data, in bytes */
	unsigned a_bss;		/* length of uninitialized data area for file, in bytes */
	unsigned a_syms;		/* length of symbol table data in file, in bytes */
	unsigned a_entry;		/* start address */
	unsigned a_trsize;		/* length of relocation info for text, in bytes */
	unsigned a_drsize;		/* length of relocation info for data, in bytes */
};

#define N_TRSIZE(a)	((a).a_trsize)
#define N_DRSIZE(a)	((a).a_drsize)
#define N_SYMSIZE(a)	((a).a_syms)

#ifdef __KERNEL__

#define STACK_TOP	TASK_SIZE

#endif

#endif /* __A_OUT_GNU_H__ */
