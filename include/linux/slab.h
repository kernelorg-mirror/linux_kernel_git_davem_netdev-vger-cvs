/*
 * linux/mm/slab.h
 *
 * Copyright (C) 1996 Mark Hemment
 */

#if	!defined(_LINUX_SLAB_H)
#define	_LINUX_SLAB_H

#if	defined(__KERNEL__)

/*
 * XXX These structures should be moved into mm/slab.c - nothing else
 * should care about them.
 */

/*
 * Used for linking objects within a slab.
 * If the bufctl appears on the slab, only the first member (buf_nextp) is used (memory
 * is not need, and therefore not wasted for the other members).  The buf_nextp is used
 * to ptr to its slab when the object is active.
 * If off-slab (ie. from the bufctl internal object cache), then all members are used.
 */
typedef struct kmem_bufctl_s {
	struct kmem_bufctl_s	*buf_nextp;	/* next free object */
	struct kmem_slab_s	*buf_slabp;	/* this objs slab */
	void 			*buf_objp;	/* start of obj */
	struct kmem_bufctl_s	*buf_hnextp;	/* hash-chain linkage */
} kmem_bufctl_t;

/*
 * Slab management structure.
 * This manages the objects with it's slab.
 * It is either placed at the end of the memory allocated for the slab, or comes
 * from its own internal object cache (SLAB_OFF_SLAB)
 *
 * Within an object cache, slab are chain into a partly sorted, doubly linked list.  Fully active
 * slabs at the beginning, partially active slabs in the middle, and fully free slabs
 * at the end.  This helps in slab (and hence object) re-use, and in reclaiming free pages.
 *
 * NOTE: For chaining, the linking ptrs must appear first in the structure!
 */
typedef struct kmem_slab_s {
	struct kmem_slab_s *s_nextp;	/* ptr to next slab */
	struct kmem_slab_s *s_prevp;	/* ptr to previous slab */
	kmem_bufctl_t	   *s_freep;	/* ptr to first inactive object in slab */
	unsigned int	    s_inuse;	/* num of objects active in slab */
	unsigned int	    s_magic;	/* for testing of an objects slab ptr on free */
	unsigned int	    s_num;	/* num of objects in slab */
	void		   *s_mem;	/* address of memory allocated for slab */
} kmem_slab_t;

/*
 * Object cache structure.
 * This manages the object's cache.
 *
 * NOTE: c_lastp must appear immediately after c_firstp!
 */
typedef struct kmem_cache_s {
	kmem_slab_t	*c_freep;	/* ptr to first slab with an inactive object */
	struct kmem_cache_s *c_nextp;	/* next cache */
	unsigned long	 c_flags;	/* flags - XXX */
	unsigned int	 c_offset;	/* distance from object start to bufctl (if on-slab) */
	unsigned int	 c_numslabs;	/* number of slabs allocated */
	unsigned int	 c_activeslabs;	/* number of slabs that have active objs */
	unsigned int	 c_align;	/* alignment of objects - used for cache colouring */
	unsigned int	 c_num;		/* max number of objects per slab */
	unsigned int	 c_gfporder;	/* order number of pages required */
	kmem_slab_t	*c_firstp;	/* ptr to first slab for this object */
	kmem_slab_t	*c_lastp;	/* ptr to last slab for this object */
	struct kmem_hash_s   *c_hashp;	/* hash-table ptr for off-slab bufctls */
	unsigned int	 c_colour;	/* cache colouring range */
	unsigned int	 c_colour_next;	/* next cache colouring value to use */
	unsigned int	 c_org_size;	/* given size of objects */
	int (*c_ctor)(void *, int, unsigned long);	/* constructor function */
	int (*c_dtor)(void *, int, unsigned long);	/* de-constructor function */
	const char  *c_name;		/* cache's name */
} kmem_cache_t;

/* Flags for kmem_cache_t */
#define	SLAB_BUFFER		GFP_BUFFER
#define	SLAB_ATOMIC		GFP_ATOMIC
#define	SLAB_USER		GFP_USER
#define	SLAB_KERNEL		GFP_KERNEL
#define	SLAB_NOBUFFER		GFP_NOBUFFER
#define	SLAB_NFS		GFP_NFS
#define	SLAB_DMA		GFP_DMA

#define	SLAB_DEBUG_FREE		0x80000000UL	/* Peform time consuming ptr checks on free */
#define	SLAB_DEBUG_INITIAL	0x40000000UL	/* Call verfiy function upon free */
#define	SLAB_NO_GROW		0x20000000UL	/* Don't add another slab during an alloc */
#define	SLAB_DWORD_ALIGN	0x10000000UL
#define	SLAB_RED_ZONE		0x08000000UL

#define	SLAB_PTR_IN_OBJ		0x00080000UL
#define	SLAB_OFF_SLAB		0x00040000UL
#define	SLAB_BUFCTL		0x00020000UL

#define SLAB_CTOR_ATOMIC	0x01UL		/* Flag to tell constructor its atomic */
#define	SLAB_CTOR_VERIFY	0x02UL		/* Flag to ask constructor to verify object */

#define	SLAB_DTOR_ATOMIC	0x01UL		/* Flag to tell deconstructor object is active */

#define	SLAB_LEVEL_MASK		GFP_LEVEL_MASK
#define	SLAB_DEBUG_MASK		(SLAB_DEBUG_FREE|SLAB_DEBUG_INITIAL)

/* Mask for flags that can be past in during a cache create */
#define	SLAB_C_MASK		(SLAB_DEBUG_FREE|SLAB_DEBUG_INITIAL|SLAB_DWORD_ALIGN|SLAB_RED_ZONE)

/* prototypes */
extern long kmem_cache_init(long, long);
extern kmem_cache_t *kmem_cache_create(const char *, int, int, unsigned long, int (*)(void *, int, unsigned long), int (*)(void *, int, unsigned long));
extern int kmem_cache_destroy(kmem_cache_t *, unsigned long);
extern void *kmem_cache_alloc(kmem_cache_t *, unsigned long);
extern int kmem_cache_free(kmem_cache_t *, void *);
extern int kmem_cache_reap(int, int);
extern int get_slabinfo(char *);

#endif	/* __KERNEL__ */

#endif	/* _LINUX_SLAB_H */
