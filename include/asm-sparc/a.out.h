#ifndef __SPARC_A_OUT_H__
#define __SPARC_A_OUT_H__

#define SPARC_PGSIZE    0x2000        /* Thanks to the sun4 architecture... */
#define SEGMENT_SIZE    SPARC_PGSIZE  /* whee... */

struct exec {
	unsigned char a_dynamic:1;      /* has a __DYNAMIC in image */
	unsigned char a_toolversion:7;  /* XXX more Sun magic... XXX */
	unsigned char a_machtype;       /* Meaning defined via M_* macros */
	unsigned short a_info;		/* Use macros N_MAGIC, etc for access */
	unsigned long a_text;		/* length of text, in bytes */
	unsigned long a_data;		/* length of data, in bytes */
	unsigned long a_bss;		/* length of uninitialized data area for file, in bytes */
	unsigned long a_syms;		/* length of symbol table data in file, in bytes */
	unsigned long a_entry;		/* start address */
	unsigned long a_trsize;		/* length of relocation info for text, in bytes */
	unsigned long a_drsize;		/* length of relocation info for data, in bytes */
};

/* What type of a.out executable/library is this? */
#define N_MAGIC(exec) ((exec).a_info)

/* To test if this is an acceptable a.out file. */
#define N_BADMAG(x)	  (N_MAGIC(x) != OMAGIC		\
			&& N_MAGIC(x) != NMAGIC		\
  			&& N_MAGIC(x) != ZMAGIC)

/* Where in the file does the text information begin? */
#define N_TXTOFF(x)     (N_MAGIC(x) == ZMAGIC ? 0 : sizeof (struct exec))

/* Where do the Symbols start? */
#define N_SYMOFF(x)     \
        (N_TXTOFF(x) + (x).a_text + (x).a_data + (x).a_trsize + (x).a_drsize)

/* Where does text segment go in memory after being loaded? */
#define N_TXTADDR(x)    \
        ((N_MAGIC(x) == ZMAGIC) && ((x).a_entry < SPARC_PGSIZE) ? 0 : SPARC_PGSIZE)

/* And same for the data segment.. */
#define N_DATADDR(x) \
    (N_MAGIC(x)==OMAGIC? (N_TXTADDR(x) + (x).a_text) \
     : (_N_SEGMENT_ROUND (_N_TXTENDADDR(x))))

/* Bss too... */
#define N_BSSADDR(x) (N_DATADDR(x) + (x).a_data)

#define N_TRSIZE(a)	((a).a_trsize)
#define N_DRSIZE(a)	((a).a_drsize)
#define N_SYMSIZE(a)	((a).a_syms)

/* n_type stuff... */
#define	N_UNDF       0x0
#define	N_ABS        0x2
#define	N_TEXT       0x4
#define	N_DATA       0x6
#define	N_BSS        0x8
#define	N_COMM       0x12
#define	N_FN         0x1e
#define	N_EXT        0x01
#define	N_TYPE       0x1e
#define	N_STAB       0xe0

#ifdef __KERNEL__

#define STACK_TOP	TASK_SIZE

#endif

#endif /* __A_OUT_GNU_H__ */
