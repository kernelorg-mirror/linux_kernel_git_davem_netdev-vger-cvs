/*
 * linux/mm/slab.c
 *
 * Copyright (C) 1996 Mark Hemment
 */

/*
 * This is an implementation of the Slab Allocator as described in outline in;
 *	UNIX Internals: The New Frontiers by Uresh Vahalia
 *	Pub: Prentice Hall	ISBN 0-13-101908-2
 * and with a bit more detail in;
 *	The Slab Allocator: An Object-Caching Kernel Memory Allocator
 *	Jeff Bonwick (Sun Microsystems)
 *	Presented at: USENIX Summer 1994 Technical Conference
 */

#include	<linux/mm.h>
#include	<linux/interrupt.h>
#include	<linux/kernel.h>
#include	<linux/slab.h>
#include	<asm/system.h>
#include	<asm/atomic.h>

/*
 * Magic numbers for when red zoning is in use (SLAB_RED_ZONE)
 * These are placed at the end of each object.
 * By using different magics, double frees can be detected.
 *	SLAB_RED_MAGIC1		for when object active
 *	SLAB_RED_MAGIC2		for when object inactive
 */
#define	SLAB_RED_MAGIC1		0x5A2CF071UL
#define	SLAB_RED_MAGIC2		0x170FC2A5UL

/*
 * Magic number for kmem_slab_s structure.  Used
 * as a quick check of an object's slab ptr upon
 * release in kmem_cache_free().
 */
#define	SLAB_MAGIC_ALLOC		0xA5C32F2BUL
#define	SLAB_MAGIC_UNALLOC		0xB2F23C5AUL

/* Used to test for end of slab chain */
#define	kmem_slab_end(x)	((kmem_slab_t*)&((x)->c_firstp))

/* forward referenced internal functions */
static int kmem_cache_ctor(void *, int, unsigned long);
static int kmem_slab_ctor(void *, int, unsigned long);
static int kmem_hash_ctor(void *, int, unsigned long);

/* Place maintainer for page reaping */
static	kmem_cache_t	*clock_searchp = NULL;

extern kmem_cache_t	cache_slab;	/* forward ref */
extern kmem_cache_t	cache_bufctl;	/* forward ref */
extern kmem_cache_t	cache_hash;	/* forward ref */


#define	KMEM_HASH_SIZE	64	/* Size of hash tables */

/*
 * Hash table struct (internal object)
 * Used for slabs which have off-slab bufctls (SLAB_BUFCTL)
 */
typedef struct kmem_hash_s {
	kmem_bufctl_t	*bufp[KMEM_HASH_SIZE];
} kmem_hash_t;

/*
 * Our own internal cache of 'cache description objects'.
 */
static	kmem_cache_t	cache_cache = {
	/* c_freep */		kmem_slab_end(&cache_cache),
	/* c_nextp */		&cache_slab,
	/* c_flags */		SLAB_KERNEL,
	/* c_offset */		sizeof(kmem_cache_t),
	/* c_numslabs */	0U,
	/* c_activeslabs */	0U,
	/* c_align */		sizeof(unsigned long)*2,
	/* c_num */		0U,
	/* c_gfporder */	0U,
	/* c_firstp */		kmem_slab_end(&cache_cache),
	/* c_lastp */		kmem_slab_end(&cache_cache),
	/* c_hashp */		NULL,
	/* c_colour */		0U,
	/* c_colour_next */	0U,
	/* c_org_size */	sizeof(kmem_cache_t),
	/* c_ctor */		kmem_cache_ctor,
	/* c_dtor */		NULL,
	/* c_name */		"kmem_cache"
};


/*
 * Our own internal cache of slab management structures (kmem_slab_t)
 * Used when the slab managenment is off-slab
 */
static	kmem_cache_t	cache_slab = {
	/* c_freep */		kmem_slab_end(&cache_slab),
	/* c_nextp */		&cache_bufctl,
	/* c_flags */		0UL,
	/* c_offset */		sizeof(kmem_slab_t),
	/* c_numslabs */	0U,
	/* c_activeslabs */	0U,
	/* c_align */		sizeof(unsigned long)*2,
	/* c_num */		0U,
	/* c_gfporder */	0U,
	/* c_firstp */		kmem_slab_end(&cache_slab),
	/* c_lastp */		kmem_slab_end(&cache_slab),
	/* c_hashp */		NULL,
	/* c_colour */		0U,
	/* c_colour_next */	0U,
	/* c_org_size */	sizeof(kmem_slab_t),
	/* c_ctor */		kmem_slab_ctor,
	/* c_dtor */		NULL,
	/* c_name */		"slab_cache"
};


/*
 * Our own internal cache of freelist management structures
 * Used when the bufctl ptrs are off-slab
 */
static	kmem_cache_t	cache_bufctl = {
	/* c_freep */		kmem_slab_end(&cache_bufctl),
	/* c_nextp */		&cache_hash,
	/* c_flags */		0UL,
	/* c_offset */		sizeof(kmem_bufctl_t),
	/* c_numslabs */	0U,
	/* c_activeslabs */	0U,
	/* c_align */		sizeof(unsigned long),
	/* c_num */		0U,
	/* c_gfporder */	0U,
	/* c_firstp */		kmem_slab_end(&cache_bufctl),
	/* c_lastp */		kmem_slab_end(&cache_bufctl),
	/* c_hashp */		NULL,
	/* c_colour */		0U,
	/* c_colour_next */	0U,
	/* c_org_size */	sizeof(kmem_bufctl_t),
	/* c_ctor */		NULL,
	/* c_dtor */		NULL,
	/* c_name */		"bufctl_cache"
};


/*
 * Our own internal cache of hash list structures
 * Used when bufctls are off-slab
 */
static	kmem_cache_t	cache_hash = {
	/* c_freep */		kmem_slab_end(&cache_hash),
	/* c_nextp */		&cache_cache,
	/* c_flags */		0UL,
	/* c_offset */		sizeof(kmem_hash_t),
	/* c_numslabs */	0U,
	/* c_activeslabs */	0U,
	/* c_align */		sizeof(unsigned long),
	/* c_num */		0U,
	/* c_gfporder */	0U,
	/* c_firstp */		kmem_slab_end(&cache_hash),
	/* c_lastp */		kmem_slab_end(&cache_hash),
	/* c_hashp */		NULL,
	/* c_colour */		0U,
	/* c_colour_next */	0U,
	/* c_org_size */	sizeof(kmem_hash_t),
	/* c_ctor */		kmem_hash_ctor,
	/* c_dtor */		NULL,
	/* c_name */		"hash_cache"
};


/*
 * Initialise an internal cache
 */
static void
kmem_own_cache_init(kmem_cache_t *cachep)
{
	int	size;
	unsigned int i;

	i = (cachep->c_offset + sizeof(kmem_bufctl_t *)) % (sizeof(unsigned long)*2);
	if (i)
		cachep->c_offset += ((sizeof(unsigned long)*2) - i);
	size = cachep->c_offset + sizeof(kmem_bufctl_t *);

	i = ((PAGE_SIZE<<cachep->c_gfporder)-sizeof(kmem_slab_t));
	/* Number of objects per slab */
	cachep->c_num = i / size;

	/* Calculate cache colouring range */
	cachep->c_colour = (i-(cachep->c_num*size))/cachep->c_align;
	cachep->c_colour++;
	cachep->c_colour *= cachep->c_align;
}/*own_cache_init*/


/* Initialisation, set up all internal caches. */
void kmem_cache_init(void)
{
	printk("Linux Slab Allocator v1.0, written by Mark Hemment.\n");
	kmem_own_cache_init(&cache_cache);
	kmem_own_cache_init(&cache_slab);
	kmem_own_cache_init(&cache_bufctl);
	kmem_own_cache_init(&cache_hash);
}

/*
 * Interface to system's page allocator.
 * May add the ability to log page allocations on a
 * per-cache basis in future.
 */
static inline void *
kmem_getpages(kmem_cache_t *cachep, unsigned long flags)
{
	return (void *) __get_free_pages(flags & SLAB_LEVEL_MASK, cachep->c_gfporder, flags & SLAB_DMA); 
}/*kmem_getpages*/


/*
 * Interface to system's page release
 * May add the ability to log page releasing on a
 * per-cache basis in future.
 */
static inline void
kmem_freepages(kmem_cache_t *cachep, void *addr)
{
	free_pages((unsigned long)addr, cachep->c_gfporder); 
}/*kmem_freepages*/


/*
 * Hashing function only needed for caches that use off-slab bufctls.
 * Maps an object's address into an integer, which identifies
 * the row in the cache's hash table.
 * The hash function only uses the page address of the object.   Combining
 * this with the object's offset would produce a better results, but;
 *	1) Objects can have different offsets in different slabs (due
 *	   to the colouring).  (but, the the alignment should be less
 *	   than an object's size -- think...XXX),
 *	2) An object can lay across several pages - this makes the offset
 *	   useless - XXX
 * Anyway, caches that use hash tables have largish objects which won't fit
 * many objects to a page.
 */
static inline int
kmem_hash(kmem_cache_t *cachep, void *objp)
{
	return ((((unsigned long)objp & PAGE_MASK) >> PAGE_SHIFT) & (KMEM_HASH_SIZE-1));
}/*kmem_hash*/


/*
 * Link the given bufctl into a hash queue, for
 * the given cache.  Used during object allocation for
 * caches that have off-slab bufctls.
 * Must be called with interrupts disabled
 */
static inline void
kmem_add_to_hash(kmem_cache_t *cachep, kmem_bufctl_t *bufp)
{
	int hash = kmem_hash(cachep, bufp->buf_objp);

	bufp->buf_hnextp = cachep->c_hashp->bufp[hash];
	cachep->c_hashp->bufp[hash] = bufp;
}/*kmem_add_to_hash*/


/*
 * Find the bufcntl related to the given object, and unlink
 * it.  Used during object release, for caches that have off-slab
 * bufctls.
 * An idea of leaving some bufctl's linked into a hash queue, ready
 * for quick re-use by the allocation routine, almost worked.
 * It proved difficult to keep the hash queue's short enough for
 * search efficiency, without adding extra overhead to the free
 * routine.
 * Must be called with interrupts disabled
 */
static inline kmem_bufctl_t *
kmem_remove_from_hash(kmem_cache_t *cachep, void *objp)
{
	kmem_bufctl_t	**bufpp;
	kmem_bufctl_t	*bufp = NULL;

	/* Get hash table row */
	bufpp = &(cachep->c_hashp->bufp[kmem_hash(cachep, objp)]);

	/* search row... */
	for (;*bufpp != NULL; bufpp = &((*bufpp)->buf_hnextp)) {
		if ((*bufpp)->buf_objp != objp)
			continue;
		/* Unlink */
		bufp = *bufpp;
		*bufpp = (*bufpp)->buf_hnextp;
		break;
	}

	return bufp;
}/*kmem_remove_from_hash*/


/*
 * Constructor for our own internal cache of 'cache description objects'.
 *
 * This can be safely interrupted as the chain of 'cache
 * des objects' cannot be modified udring an interrupt.
 *
 * Note: flags are ignored here - there is no support for
 * debugging our own cache objects (although this
 * could easily be added if needed)
 */
static int
kmem_cache_ctor(void *ptr, int size, unsigned long flags)
{
	kmem_cache_t	*cachep = (kmem_cache_t *) ptr;

	/*
	 * Initialise the pointers to show there
	 * are no slabs for this object
	 */
	cachep->c_firstp = kmem_slab_end(cachep);
	cachep->c_lastp = kmem_slab_end(cachep);
	cachep->c_freep = NULL;
	cachep->c_activeslabs = 0;
	cachep->c_numslabs = 0;

	return 0;	/* we always succeed */
}/*kmem_cache_ctor*/


/*
 * Constructor for objects in the 'cache of slab management
 * structures'.
 * This cache is only used when the slab management is not
 * stored in the slab itself.
 */
static int
kmem_slab_ctor(void *ptr, int size, unsigned long flags)
{
	kmem_slab_t	*slabp = (kmem_slab_t *) ptr;

	slabp->s_num = slabp->s_inuse = 0;
	slabp->s_magic = SLAB_MAGIC_UNALLOC;

	return 0;
}/*kmem_slab_ctor*/


/*
 * Constructor for objects in the hash table cache.
 */
static int
kmem_hash_ctor(void *ptr, int size, unsigned long flags)
{
	kmem_hash_t	*hashp = (kmem_hash_t *) ptr;
	int		 i;

	/* Zero hash rows - memset() faster??? XXX */
	for (i=0; i < KMEM_HASH_SIZE; i++)
		hashp->bufp[i] = NULL;
	
	return 0;
}/*kmem_hash_ctor*/


/*
 * Called to create a new cache.
 * Returns a handle for the cache on success,
 * or NULL on failure.
 *
 * The caller provides;
 *	name	- cache name
 *	size	- size of objects in cache
 *	align	- alignment of objects
 *	flags	- to use for getting pages and debugging
 *	ctor	- constructor func for objects
 *	dtor	- deconstructor func for objects
 *
 * This function _cannot_ be called within a interrupt, but
 * it can safely be interrupted.
 *
 * NOTE: The 'name' is assumed to be memory that is _not_ going to go away (we ptr to it)
 */
kmem_cache_t *
kmem_cache_create(const char *name, int size, int align, unsigned long flags, int (*ctor)(void*, int, unsigned long), int (*dtor)(void*, int, unsigned long))
{
	static char *func_nm="cache_create: ";
	kmem_cache_t	*searchp;
	kmem_cache_t	*cachep;
	unsigned int	words;
	unsigned int	 i;
	unsigned int	 j;

	/*
	 * Long list of sanity checks
	 */
	if (!name) {
		printk("%sNULL ptr\n", func_nm);
		return NULL;
	}

	if (intr_count) {
		/*
		 * Called during an interrupt
		 * Messing with the cache chain during an int
		 * is dangerious (we might be in the middle of a
		 * reap()), so this we don't go any further
		 */
		printk("%sCalled during int - %s\n", func_nm, name);
		return NULL;
	}

	if (size <= sizeof(kmem_bufctl_t *)) {
		/*
		 * Size must be at least a word...
		 */
		printk("%sSize weired %d - %s\n", func_nm, size, name);
		return NULL;
	}

	if (align < 0 || align >= size) {
		/* Given alignment is weird */
		printk("%sAlign weired %d - %s\n", func_nm, align, name);
		align = 0;
	}

	if (flags & ~SLAB_C_MASK) {
		/* Illegal flags */
		printk("%sIllgl flg %lX - %s\n", func_nm, flags, name);
		flags &= SLAB_C_MASK;
	}

	if ((flags & SLAB_DEBUG_INITIAL) && !ctor) {
		/* No constructor given, but inital state check requested */
		printk("%sNo con, but init state check requested - %s\n", func_nm, name);
		flags &= ~SLAB_DEBUG_INITIAL;
	}

	if (dtor && !ctor) {
		/* Desconstructor, but not constructor - doesn't make sense */
		printk("%sDecon but no con - %s\n", func_nm, name);
		return NULL;
	}

	/* Get a cache description object */
	cachep = (kmem_cache_t *) kmem_cache_alloc(&cache_cache, SLAB_KERNEL);
	if (!cachep) {
		/* This can be serious for the caller */
		goto opps;
	}

	cachep->c_org_size = size;

	/*
	 * Do we need a word for red zone checking?
	 * (any alignment?? XXX)
	 */
	if (flags & SLAB_RED_ZONE)
		size += sizeof(unsigned long);

	/*
	 * OK.  Make some guess regarding if
	 * the slab management structure, and/or bufctls
	 * appear on or off the slab
	 */
	if (size < (PAGE_SIZE>>3)) {
		/*
		 * Size is less than a page/8.  Use
		 * format for which bufctl size per
		 * object is low, and the slab management
		 * structure appears on the slab.
		 */
		if (!ctor && !dtor && !(flags & SLAB_RED_ZONE)) {
			/*
			 * The objects in this cache have no
			 * state - can store freelist linkage
			 * ptr within object.
			 * NOTE: A red zone counts as a state.
			 */
			flags |= SLAB_PTR_IN_OBJ;
		} else {
			/* Need space after obj for linkage ptr */
			size += sizeof(kmem_bufctl_t *);
		}
	} else {
		/*
		 * Object is large, so guess that it is best to
		 * have the slab management structure off-slab (should
		 * allow better packing of large objs).
		 */
		flags |= SLAB_OFF_SLAB;
		if (!(size % (PAGE_SIZE>>3))) {
			/*
			 * Size is multiple of page/8.
			 * To avoid wastage, the bufctl needs to be off-slab.
			 */
			flags |= SLAB_BUFCTL;
			/* Get hash table for this cache */
			cachep->c_hashp = kmem_cache_alloc(&cache_hash, SLAB_KERNEL);
			if (cachep->c_hashp == NULL) {
				kmem_cache_free(&cache_cache, cachep);
				goto opps;
			}
		} else {
			/*
			 * Slab management is off-slab, but
			 * free list ptr's are on the slab.
			 */
			size += sizeof(kmem_bufctl_t *);
		}
	}

	/*
	 * Check that the space reserved for each object will
	 * cause it to align correctly.
	 * Always force objects to start on a word boundary,
	 * but caller may specify double-word boundaries.
	 * This is slightly different to the 'align' argument.
	 * Objects may be needed to start on double-word boundaries
	 * (as that is how the members of the object have been organised
	 * for efficiency), but the 'align' may be quite high (say 64) as
	 * the first 64 bytes are commonly accessed.  Alternatively, it
	 * is possible to have double-word alignment but a zero 'align'.
	 * The 'align' is the slab colouring.
	 * NOTE: SLAB_DWORD_ALIGN should _really_ be SLAB_HWCACHE_LINE_ALIGN,
	 * as that is what is wanted.  Will need to known line sizes of different
	 * archs (does the size vary from L1 to L2? XXXX).
	 */
	words = sizeof(unsigned long);
	if (flags & SLAB_DWORD_ALIGN)
		words += words;
	i = size % words;
	if (i)
		size += (words - i);
	i = align % words;
	if (i) {
		/*
		 * Call has asked for the objects to
		 * start on a double word boundary, but
		 * the alignment is not a factor of the boundary.
		 * Fix-up (silently)
		 */
		align += (words - i);
	}

	cachep->c_flags = flags;
	cachep->c_ctor = ctor;
	cachep->c_dtor = dtor;

	/* Simply point to the given name */
	cachep->c_name = name;

	/*
	 * Calc number of objects per slab.
	 * There must be at _least_ one object, keep increasing
	 * the slab size until this happens.
	 * XXX: This needs to be made more intelligent.  Trying different
	 * packing; with slab management in slab, with slab mgmt off slab in an
	 * object cache, and with off-slab freelist ptrs. XXX
	 * Perhaps the caller could give a _hint_ on object usage vary
	 * the flags (short lifetime, high number of objs will be required), the
	 * packing could then be modified to suit the usage. XXX
	 */
	cachep->c_gfporder = 0;
	i = PAGE_SIZE;
	do {
		/*
		 * Calc num of objs (inc ptrs if required)
		 * possible in a slab
		 */
		j = i;
		if (!(flags & SLAB_OFF_SLAB))
			j -= sizeof(kmem_slab_t);
		cachep->c_num = j / size;
		j -= cachep->c_num * size;	/* bytes left over */

		if (flags & SLAB_PTR_IN_OBJ) {
			/*
			 * when the ptr to the slab is stored within
			 * the objects (ie. no construct state), then
			 * to be able to cal. slab address only one
			 * page per slab can be used.
			 */
			break;
		}

		/*
		 * Increase the size of slabs than have
		 * few objects, but avoid making unnecessary
		 * large (ie. 4 page) slabs.
		 */
		if (cachep->c_num > 4 || cachep->c_gfporder) {
			if (i >= (j*8)) {
				/*
				 * acceptable internal wastage
				 * XXX this doesn't take everyhting
				 * into account XXX
				 */
				break;
			}
		}
		i <<= 1;
		cachep->c_gfporder++;
	} while (1);

	/*
	 * We try our best with the given alignment, but will
	 * reduce it if that will allow at least some alignment words
	 * (Perhaps we should guarantee - when a flag is given - that
	 * there will be the request alignment XXX).
	 */
	if (j < align)
		align = (j / words) * words;

#if	0
	printk("Size:%d Left:%d Align %d Pages:%d - %s\n", size, j, align, 1<<cachep->c_gfporder, name);
	if (flags & SLAB_PTR_IN_OBJ)
		printk("No State\n");
	if (flags & SLAB_OFF_SLAB)
		printk("OFF SLAB\n");
	if (flags & SLAB_BUFCTL)
		printk("BUFCTL PTRS\n");
#endif

	if (!(cachep->c_flags & SLAB_BUFCTL))
		size -= sizeof(kmem_bufctl_t *);
	cachep->c_offset = size;

	cachep->c_align = align;
	cachep->c_colour = 1;
	if (align) 
		cachep->c_colour = ((j/align)+1) * align;
	cachep->c_colour_next = 0;

	/*
	 * Warn on duplicate cache names.  The name is only used
	 * for error/stats reporting, but duplication can cause
	 * extereme user confusion.
	 * XXX Should spaces be disallowed in the name? They can
	 * cause problems when parsing the output of /proc/slabinfo.
	 */
	searchp = &cache_cache;
	do {
		if (!strcmp(searchp->c_name, cachep->c_name))
			goto bad_name;
		searchp = searchp->c_nextp;
	} while (searchp != &cache_cache);
	goto good_name;
bad_name:
	/* Duplicate name */
	printk("%sDup name - %s\n", func_nm, searchp->c_name);
good_name:

	/*
	 * Now needs to be chained into the cache list.
	 * The object description cache chain is not allowed
	 * to be modified during an interrupt, so it is safe
	 * to leave ints enabled here.
	 */
	cachep->c_freep = kmem_slab_end(cachep);	/* Active free (list to empty) */

	cachep->c_nextp = cache_cache.c_nextp;
	cache_cache.c_nextp = cachep;

	return cachep;
opps:
	printk("%sOut of mem creating cache %s\n", func_nm, name);
	return NULL;
}/*kmem_cache_create*/


/*
 * Deconstruct all the objects within a slab, and release the
 * all the memory associated with the slab back to the system's
 * page management.
 * Before this function is called, the slab must be unlinked from
 * it's chain.  This allows this function to operate without disabling
 * interrupts.
 * If a descontructor fails, an attempt is made to release all the
 * remaining objects within the slab.  However, the free-list linkage
 * for the 'failed' objects is maintained (I hope - this hasn't been
 * tested).
 */
static int
kmem_cache_slab_destroy
(
	kmem_cache_t	*cachep,
	kmem_slab_t	*slabp,
	unsigned long	flags
)
{
	kmem_bufctl_t	**bufpp;
	kmem_bufctl_t	*bufp;
	void		*objp;
	unsigned int	 bufctl;
	int (*dtor)(void *, int, unsigned long);

	dtor = cachep->c_dtor;
	bufctl = cachep->c_flags & SLAB_BUFCTL;
	if (!dtor && !bufctl) {
		/*
		 * No deconstructor to call, and no bufctl's that
		 * need to be relesed.
		 * Go straight to freeing the slab's memory.
		 */
		slabp->s_num = 0;
		goto free_slab;
	}

	/* for each object in the slab... */
	bufpp = &slabp->s_freep;
	while (*bufpp != NULL) {
		bufp = *bufpp;
		if (dtor) {
			/*
			 * The objects have a desconstructor that
			 * must be called.
			 * Need the address of the object associated
			 * with the current bufctl.
			 */
			if (bufctl)
				objp = bufp->buf_objp;
			else
				objp = ((void*)bufp)-cachep->c_offset;
			if ((dtor)(objp, cachep->c_org_size, flags)) {
				/*
				 * The desconstructor has failed.  Maybe it
				 * can't sleep to release a resource...
				 * Anyway, whatever happened, leave the object
				 * in the slab's freelist and move onto the
				 * next.
				 */
				bufpp = &bufp->buf_nextp;
				continue;
			}
		}
		slabp->s_num--;
		/* Unlink bufctl */
		*bufpp = bufp->buf_nextp;
		if (bufctl)
			kmem_cache_free(&cache_bufctl, bufp);
	}/*while*/

	if (slabp->s_num == 0) {
		/*
		 * Were able to deconstruct all the objects in the slab.
		 * Finish off by release the remainer of the memory
		 * associated with the slab.
		 */
free_slab:
		slabp->s_magic = SLAB_MAGIC_UNALLOC;
		kmem_freepages(cachep, slabp->s_mem);
		if (cachep->c_flags & SLAB_OFF_SLAB)
			kmem_cache_free(&cache_slab, slabp);
		return 0;
	}

	/*
	 * Unable to deconstruct all objects in the
	 * slab.  It is up to the call to re-link this
	 * slab into the cache's freelist.
	 */
	return 1;	/* unable to release slab */
}/*kmem_cache_slab_destroy*/


/*
 * Function to remove a cache, and all it's associated
 * memory.
 *
 * All objects in the cache should be inactive (ie. freed
 * by calling kmem_cache_free()) before this is called.
 *
 * Before entering the main 'destroying' loop, it is
 * possible to test that the cache really does contain
 * no active objects.  Instead, active objects are checked
 * within the loop - which fails when it finds one.  This is
 * to allow for a future extension, where the caller can
 * can pass a flag in to say; 'remove unused slabs'.  This
 * will allow an object consumer to have limited control over the
 * management of a cache.
 * If the desctruction of the cache fails (due to active objects,
 * or a failed desconstructor) the cache is re-instated and a
 * non-zero value is returned (2 for active objects, 1 for failed
 * deconstructor).  The caller can then 'try-again' (perhaps after
 * sleeping to allow resources to become unlocked).
 *
 * When this function is called, it is assumed the allocation/free
 * routines will not be called during an interrupt for the cache
 * being destroyed.  Any such race-conditions are _not_ trapped
 * (perhaps they should be?).  However, after this function completes
 * calls to allocate/free objects from this cache are trapped by
 * the zeroing of the c_freep and the magic number with the slabs.
 * This testing is only valid until these internal objects are
 * re-used.
 *
 * NOTE: This function has had _no_ testing.  Call at your own risk!!!!
 */
int
kmem_cache_destroy(kmem_cache_t *cachep, unsigned long flags)
{
	kmem_cache_t	**searchp;
	kmem_slab_t	*slabp;
	kmem_slab_t	*c_freep;
	kmem_slab_t	*prevp;
	int		exit_code=0;

	if (!cachep) {
		printk("cache_remove: NULL ptr\n");
		return 1;
	}

	if (intr_count) {
		printk("cache_remove: Called during int - %s\n", cachep->c_name);
		return 1;
	}

	/*
	 * Need to unlink the cache from the chain of
	 * active cache description objects.
	 * First find the cache's elder.  This is a
	 * linear search, but is not needed v. often
	 * (hardly at all) so performance is not a
	 * problem.
	 * Note: As this chain cannot be modified during an
	 * interrupt, we do not need to disable ints.
	 */
	searchp = &(cache_cache.c_nextp);
	while (*searchp != &cache_cache) {
		if (*searchp == cachep)
			goto good_cache;
		searchp = &((*searchp)->c_nextp);
	}
	printk("cache_remove: Invalid cache addr %p\n", cachep);
	return 1;

good_cache:
	*searchp = cachep->c_nextp;	/* remove from cache chain */

	/*
	 * To allow `some' trapping of allocation/free attempts
	 * from a destroyed cache, the ptr to the first free slab
	 * is cleared
	 */
	c_freep = cachep->c_freep;
	cachep->c_freep = NULL;

	if (cachep == clock_searchp)
		clock_searchp = NULL;

	/*
	 * Now release all the slabs associated with this
	 * cache.
	 */
	slabp = cachep->c_lastp;
	for (;slabp != kmem_slab_end(cachep); slabp = prevp) {
		if (slabp->s_inuse)
			goto slab_inuse;

		/* Unlink slab */
		prevp = slabp->s_prevp;
		slabp->s_prevp->s_nextp = slabp->s_nextp;
		slabp->s_nextp->s_prevp = slabp->s_prevp;

		if (kmem_cache_slab_destroy(cachep, slabp, 0UL)) {
			/*
			 * Need to link slab back into the cache's
			 * slab list.  We place it at the end of the
			 * list, so that it will hopefully be the first
			 * one released (again) from this cache.
			 */
			slabp->s_prevp = cachep->c_lastp;
			slabp->s_nextp = kmem_slab_end(cachep);
			slabp->s_prevp->s_nextp = slabp;
			slabp->s_nextp->s_prevp = slabp;
			goto cannot_decon;
		}
		cachep->c_numslabs--;
	}/*while*/

	if (cachep->c_flags & SLAB_BUFCTL)
		kmem_cache_free(&cache_hash, cachep->c_hashp);
	/*
	 * The cache is in it's 'inital' state;
	 * free slab ptr is NULL, first slab and last slab ptrs
	 * will be at kmem_slab_end(x)).  The numslabs must also be
	 * be zero, along with the number of activeslabs.
	 * So we can easily make it ready for quick re-use.
	 */
	kmem_cache_free(&cache_cache, cachep);

	return 0;

slab_inuse:
	/*
	 * This slab has active objects.
	 * NOTE: We re-enable this cache on this error!
	 */
	printk("cache_remove: %s has active objs\n", cachep->c_name);
	exit_code++;
cannot_decon:
	exit_code++;
	/*
	 * Link description cache object back
	 * into cache chain.
	 */
	cachep->c_nextp = cache_cache.c_nextp;
	cache_cache.c_nextp = cachep;

	/*
	 * Reset the free slab ptr.
	 */
	cachep->c_freep = c_freep;

	return exit_code;
}/*kmem_cache_destroy*/


/*
 * Grow (by 1) the number of slabs within a cache.
 * This is called by kmem_cache_alloc() when there are no
 * inactive objects left in a cache.
 *
 * This function is re-entrant - even for the same cache
 */
static int
kmem_cache_grow(kmem_cache_t *cachep, unsigned long flags)
{
	kmem_slab_t	*slabp;
	void		*objp=NULL;
	kmem_bufctl_t	**bufpp;
	unsigned int	 bufctl;
	unsigned int	 offset;
	unsigned int	 red_zone;
	unsigned long	 ctor_flags;
	unsigned long	 local_flags;
	unsigned long	 save_flags;
	int (*ctor)(void *, int, unsigned long);

	/*
	 * Does the caller want us to grow?
	 * Allows some control over the number of objects, espically
	 * if the object cache has a constructor/deconstructor function
	 * that maintains a count of available objects.
	 */
	if (flags & SLAB_NO_GROW)
		return 1;

	/*
	 * The test for missing atomic flag is performed here, rather
	 * than the more obvious place kmem_cache_alloc() simply to
	 * reduce the critical path length in kmem_cache_alloc().
	 * If a caller is 'mis-behaving', it will _eventually_ be
	 * trapped here.
	 */
	if (intr_count && (flags & SLAB_LEVEL_MASK) != SLAB_ATOMIC) {
		static int count = 0;

		if (++count < 5)
			printk("cache_alloc: Called nonatomically from interrupt %p - %s\n",
		    		__builtin_return_address(0), cachep->c_name);
		/* Should we force ATOMIC, or simply fail? XXX */
		flags &= ~SLAB_LEVEL_MASK;
		flags |= SLAB_ATOMIC;
	}

	/* get memory for the slab */
	if (!(objp = kmem_getpages(cachep, flags)))
		goto opps;

	local_flags = SLAB_KERNEL;	/* For any internal allocations */
	ctor_flags = 0UL;
	if ((flags & SLAB_LEVEL_MASK) == SLAB_ATOMIC) {
		/*
		 * Not allowed to sleep.
		 * Need to tell a constructor about this - it
		 * might need to know....
		 */
		ctor_flags = SLAB_CTOR_ATOMIC;
		local_flags = SLAB_ATOMIC;
	}

	/* Does this cache use off-slab bufctls? */
	bufctl = (flags & SLAB_BUFCTL);

	red_zone = 0;
	if (flags & SLAB_RED_ZONE)
		red_zone = cachep->c_org_size;

	if (flags & SLAB_OFF_SLAB) {
		/*
		 * slab management structure comes from
		 * off-slab.  Need memory for it.
		 * s_num & s_inuse will already be zeroed.
		 */
		slabp = kmem_cache_alloc(&cache_slab, local_flags);
		if (!slabp)
			goto opps1;
	} else {
		/* slab management at end of slab */
		slabp = objp + (PAGE_SIZE << cachep->c_gfporder);
		slabp--;
		slabp->s_num = slabp->s_inuse = 0;
	}

	/*
	 * Get the colour for this slab, and calculate
	 * the value for the next one...
	 * Between the xchg()s, an alloc could occur from
	 * an interrupt routine.  This would cause another
	 * slab to be allocated, which would get the colouring
	 * of 0.  I don't consider this a major problem.
	 * This is the correct use of xchg()??? XXX
	 */
	offset = 0;
	offset = xchg(&cachep->c_colour_next, offset);
	offset += cachep->c_align;
	offset %= cachep->c_colour;
	xchg(&cachep->c_colour_next, offset);
	
	slabp->s_mem = objp;
	objp += offset;		/* Address of first object */

	/*
	 * For on-slab bufctls, this is the distance between
	 * the start of an object and it's related bufctl.
	 * For off-slab bufctls, this is the distance between
	 * objects on the slab.
	 * NOTE: Reasons for bufctl at end of object (when on slab), as
	 *       opposed to the front;
	 *	o If stored within the object (obj has no construct state),
	 *	  and the obj is 'used' after it has become freed (naughty)
	 *	  then (normally) most activity occurs at the beginning of
	 *	  the object.  By keeping the freelist ptr away from the front,
	 *	  should reduce the chance of the freelist becoming corrupted.
	 *	o To me, it just makes more sense.
	 */
	offset = cachep->c_offset;

	ctor = cachep->c_ctor;
	/* Initialise the slab's objects */
	bufpp = &slabp->s_freep;
	do {
		if (bufctl) {
			/* bufctl comes from off-slab */
			*bufpp = kmem_cache_alloc(&cache_bufctl, local_flags);
			if (!*bufpp)
				break;
			(*bufpp)->buf_slabp = slabp;
			(*bufpp)->buf_objp = objp;
		} else
			*bufpp = objp+offset;
		(*bufpp)->buf_nextp = NULL;

		/* call the constructor */
		if (ctor && ctor(objp, cachep->c_org_size, ctor_flags)) {
			/*
			 * Constructor couldn't init object - the ctor
			 * should have reported the error.
			 * Assume the system is out of some resource, and
			 * do not try to construct any more.
			 */
			if (bufctl)
				kmem_cache_free(&cache_bufctl, *bufpp);
			*bufpp = NULL;
			if (!slabp->s_num) {
				/* Were unable to initialise any objects */
				goto no_objs;
			}
			break;
		}

		if (red_zone)
			*((unsigned long*)(objp+red_zone)) = SLAB_RED_MAGIC1;

		if (++slabp->s_num == cachep->c_num)
			break;

		bufpp = &(*bufpp)->buf_nextp;
		objp += offset;
		if (!bufctl)
			objp += sizeof(kmem_bufctl_t *);
	} while (1);

	/* This slab is about to become active - set its magic */
	slabp->s_magic = SLAB_MAGIC_ALLOC;

	save_flags(save_flags);
	cli();
	/* Link slab into end of cache */
	slabp->s_prevp = cachep->c_lastp;
	slabp->s_nextp = kmem_slab_end(cachep);
	slabp->s_prevp->s_nextp = slabp;
	slabp->s_nextp->s_prevp = slabp;

	/*
	 * During allocating/initialising this slab, an object may have
	 * been freed within an interrupt, or an allocation made from an
	 * int which caused this cache to grow.  These will result in a
	 * partly active slab - which c_freep will now point to.
	 * Fully free slabs appear after partial ones, so
	 * don't mess with the free list pointer.
	 */
	if (cachep->c_freep == kmem_slab_end(cachep))
		cachep->c_freep = slabp;
	cachep->c_numslabs++;
	restore_flags(save_flags);

	return 0;

no_objs:
	kmem_freepages(cachep, slabp->s_mem); 
	if (flags & SLAB_OFF_SLAB)
		kmem_cache_free(&cache_slab, slabp);
	return 1;

opps1:
	kmem_freepages(cachep, objp); 
opps:
	printk("cache_alloc: Out of mem - %s\n", cachep->c_name);
	return 1;
}/*kmem_cache_grow*/


/*
 * Returns a pointer to a new object in the given cache
 * The object is in the initial state (if there is one).
 *
 * flags are the priority to allocate at (plus DMA - same
 * as for kmalloc())
 *
 * This function is re-entrant - even for the same cache
 * (I hope - haven't tested XXX)
 */
void *
kmem_cache_alloc(kmem_cache_t *cachep, unsigned long flags)
{
	kmem_slab_t	*slabp;
	kmem_bufctl_t	*bufp;
	void		*objp;
	unsigned long	save_flags;

	/* Quick sanity checks */
	if (!cachep)
		goto nul_ptr;

	save_flags(save_flags);
try_again:
	cli();
	/* Get slab allocation is to come from */
	slabp = cachep->c_freep;

	/* sanity check */
	if (slabp == NULL)
		goto not_active;

	if (slabp == kmem_slab_end(cachep))
		goto alloc_new_slab;

	bufp = slabp->s_freep;

	/* Unlink object from freelist */
	if (!(slabp->s_freep = bufp->buf_nextp)) {
		/*
		 * The current slab is empty.  It is already in the correct position in the
		 * partially ordered list of slabs (we always allocate from the first
		 * slab which has a free object).
		 * If there is another slab after this one (which will be either partily
		 * or fully free), this will set the cache's free ptr to it.  Otherwise, the ptr
		 * will be set to kmem_slab_end(), which will be trapped on the next alloc()
		 */
		cachep->c_freep = slabp->s_nextp;
	}

	/* See if this slab has just become active */
	if (slabp->s_inuse++ == 0)
		cachep->c_activeslabs++;

	if (cachep->c_flags & SLAB_BUFCTL)
		goto hash_chain;

	restore_flags(save_flags);

	/* Set free ptr to point to slab data - needed for free */
	bufp->buf_nextp = (kmem_bufctl_t *) slabp;

	objp = ((void*)bufp) - cachep->c_offset;

	if (cachep->c_flags & SLAB_RED_ZONE)
		goto red_zone;

	/* return address of object */
	return objp;

hash_chain:
	/* Need to link into head of a hash chain */
	kmem_add_to_hash(cachep, bufp);

	restore_flags(save_flags);

	objp = bufp->buf_objp;

	if (cachep->c_flags & SLAB_RED_ZONE)
		goto red_zone;

	/* return address of object */
	return objp;

red_zone:
	/* Set the allocation red-zone-magic, and check the old one */
	if (xchg((unsigned long *)(objp+cachep->c_org_size), SLAB_RED_MAGIC2) != SLAB_RED_MAGIC1)
		printk("kmem_alloc: Bad red zone, obj %p - %s\n", objp, cachep->c_name);

	/* return address of object */
	return objp;


alloc_new_slab:
	/* Out of objects - need a new slab */
	restore_flags(save_flags);

	/*
	 * We are lazy, and only check for valid flags
	 * here (keeping it out of the critical path above)
	 */
	if (flags & ~(SLAB_LEVEL_MASK|SLAB_DMA|SLAB_NO_GROW))
		goto bad_flags;

	if (kmem_cache_grow(cachep, cachep->c_flags|flags))
		return NULL;

	goto try_again;

bad_flags:
	printk("cache_alloc: Illegal flgs %lX\n", flags);
	return NULL;

nul_ptr:
	printk("cache_alloc: NULL ptr\n");
	return NULL;

not_active:
	restore_flags(save_flags);
	printk("cache_alloc: Cache is not active!\n");
	return NULL;

}/*kmem_cache_alloc*/

/*
 * Release an active object back to the cache.
 * If the object has a constructed state, it should be
 * in this state _before_ it is released.
 * XXX Not sure about this - free() returns a status
 * indicating that it succeed.  Should this only be done
 * when this module is compiled with a debug flag???
 */
int
kmem_cache_free(kmem_cache_t *cachep, void *objp)
{
	kmem_slab_t	*slabp;
	kmem_bufctl_t	*bufp;
	unsigned long	flags;
	unsigned long	save_flags;

	/* Basic sanity checks */
	if (!cachep)
		goto nul_cache;

	if (!objp)
		goto nul_obj;

	flags = cachep->c_flags;
	if (flags & SLAB_DEBUG_INITIAL)
		goto init_state_check;

passed_initial:
	save_flags(save_flags);
	if (flags & SLAB_BUFCTL)
		goto bufctl;

	/* Get ptr to bufctl */
	bufp = (kmem_bufctl_t *)(objp+cachep->c_offset);

	/* Get slab for this object */
	slabp = (kmem_slab_t *) bufp->buf_nextp;
	if (!(flags & SLAB_PTR_IN_OBJ))
		goto test_magic;

	/* Cal. slab addr from object's addr - slab is only one page in size */
	slabp = (kmem_slab_t *) ((unsigned long) objp & ~(PAGE_SIZE-1));
	slabp = (PAGE_SIZE-sizeof(kmem_slab_t)) + (void*)slabp;

test_magic:
	/* Sanity check on slab */
	if (slabp->s_magic != SLAB_MAGIC_ALLOC)
		goto bad_obj;

	cli();
	if (flags & SLAB_DEBUG_FREE)
		goto extra_checks;
passed_extra:
	/* Link into head of free list for this slab */
	bufp->buf_nextp = slabp->s_freep;
	slabp->s_freep = bufp;

	/* sanity check */
	if (!slabp->s_inuse)
		goto too_many;

	/* May now need to move this slab - shouldn't happen very often */
	if (!--slabp->s_inuse)
		goto full_free;

	if (!bufp->buf_nextp)
		goto one_free;

finished:
	if (flags & SLAB_RED_ZONE)
		goto red_zone;

	restore_flags(save_flags);

	return 0;

red_zone:
	if (xchg((unsigned long *)(objp+cachep->c_org_size), SLAB_RED_MAGIC1) != SLAB_RED_MAGIC2) {
		/*
		 * Either has written past end of the object, or
		 * this is a double free.
		 */
		printk("kmem_free: Bad red zone, obj %p - %s\n", objp, cachep->c_name);
	}
	return 0;

bufctl:
	/*
	 * Cache uses off-slab bufctls.
	 * Need to search hash-table to get bufctl
	 * (and hence the correct slab).
	 */
	cli();
	bufp = kmem_remove_from_hash(cachep, objp);
	restore_flags(save_flags);
	if (bufp == NULL)
		goto bad_buf_obj;
	slabp = bufp->buf_slabp;
	goto test_magic;

one_free:
	/*
	 * Freeing the current object has caused this
	 * slab to have one free obj.  To maintain correct
	 * slab ordering within the cache, this
	 * needs to be moved to be the first free slab.
	 */
	/* Unlink */
	slabp->s_prevp->s_nextp = slabp->s_nextp;
	slabp->s_nextp->s_prevp = slabp->s_prevp;

	/* Now link */
	slabp->s_nextp = cachep->c_freep;
	slabp->s_prevp = cachep->c_freep->s_prevp;
	cachep->c_freep = slabp;
	slabp->s_prevp->s_nextp = slabp;
	slabp->s_nextp->s_prevp = slabp;

	goto finished;

full_free:
	/* Gone from partly active to fully free - add to the end */
	cachep->c_activeslabs--;
	if (cachep->c_freep == slabp) {
		/* This is already the first free slab */
		if (cachep->c_freep->s_nextp == kmem_slab_end(cachep)) {
			/*
			 * Slab is already at end of chain.
			 * This condition happens frequently enough with
			 * some object usage patterns that it is worth making
			 * it a special case.
			 */
			goto finished;
		}
		/* As this slab is being moved, need to update the free ptr */
		cachep->c_freep = slabp->s_nextp;
	}

	/* Unlink */
	slabp->s_prevp->s_nextp = slabp->s_nextp;
	slabp->s_nextp->s_prevp = slabp->s_prevp;

	/* Now link onto end */
	slabp->s_prevp = cachep->c_lastp;
	slabp->s_nextp = cachep->c_lastp->s_nextp;
	slabp->s_prevp->s_nextp = slabp;
	slabp->s_nextp->s_prevp = slabp;

	goto finished;

bad_obj:
	/*
	 * The cal. address for the slab doesn't contain the correct
	 * magic number.  For some slab layouts, it is difficult to
	 * work out the reason why..
	 * XXX these tests havn't been tested.
	 */
	if (slabp->s_magic == SLAB_MAGIC_UNALLOC) {
		/* Magic number indicates this is an unallocated slab */
		printk("kmem_free: obj %p from unalloc slab - %s\n", objp, cachep->c_name);
	} else if (!(flags & (SLAB_PTR_IN_OBJ|SLAB_BUFCTL))) {
		/* Address came from a ptr - not calculated */
		if (objp >= slabp->s_mem && objp < (slabp->s_mem + (PAGE_SIZE << cachep->c_gfporder))) {
			/*
			 * Given address lies within the indicated slab.
			 * Possibily a double free.
			 * (Difficult to check address against the possible start of an
			 * object because of slab colouring...)
			 */
			printk("kmem_free: Possible double free of obj %p - %s\n", objp, cachep->c_name);
		} else
			printk("kmem_free: Bad obj %p - %s\n", objp, cachep->c_name);
	} else
		goto bad_buf_obj;
	return 1;
too_many:
	printk("kmem_free: Obj free for slab with no active objs - %s\n", cachep->c_name);
	return 1;
bad_buf_obj:
	printk("kmem_free: Either bad obj addr %p or double free - %s\n", objp, cachep->c_name);
	return 1;
nul_obj:
	printk("kmem_free: NULL obj - %s\n", cachep->c_name);
	return 1;
nul_cache:
	printk("kmem_free: NULL cache ptr\n");
	return 1;

init_state_check:
	/*
	 * Need to call the slab's constructor so that
	 * the caller can perform a verify of its state.
	 * This a debugging feature that allows cache users
	 * to check that they are releasing objects in their
	 * constructed state.
	 */
	if (cachep->c_ctor(objp, cachep->c_org_size, SLAB_CTOR_VERIFY))
		return 1;

	goto passed_initial;

extra_checks:
	/*
	 * Need to perform extra 'freeing' checks.
	 * Currently, this check is only for slabs that use
	 * bufctl structures within the slab.
	 * Slab's which use bufctl's from our internal cache have
	 * a reasonable check performed when the address of the
	 * object is searched for in a hash-table.
	 */
	if (flags & SLAB_BUFCTL)
		goto passed_extra;

	/*
	 * Check along the slab's free list, to see if this
	 * object is already there.  (Ints are currently disabled,
	 * so this is safe).
	 * NOTE: Code hasn't been tested!!!! XXXXX
	 */
	{
		int	limit = cachep->c_num;
		kmem_bufctl_t *search_bufp = slabp->s_freep;

		for (; search_bufp != NULL; search_bufp = search_bufp->buf_nextp, limit--) {
			if (!limit) {
				printk("kmem_free: Loop limit reached - %s\n", cachep->c_name);
				goto extra_failed;
			}
			if (search_bufp != bufp)
				continue;
			printk("kmem_free: Double free detected during checking %p - %s\n", objp, cachep->c_name);
extra_failed:
			restore_flags(save_flags);
			return 1;
		}/*for*/
	}
	
	goto passed_extra;
}/*kmem_cache_free*/


/*
 * 
 * Called from try_to_free_page().
 *
 * This needs a _serious_ re-write - but it works.
 * The ideal solution would have a weight for each cache, based on;
 *	o The number of fully free slabs
 *	o If the objects have a constructor/deconstructor
 *	o The number of pages in a slab?? XXX
 *	o The length of time slabs have been fully free (ie. a decay fucntion).
 *
 * This function _cannot_ be called within a interrupt, but it
 * can safely be interrupted.
 */
int
kmem_cache_reap(int pri, int wait)
{
	static int	 hit = 0;
	kmem_cache_t	*searchp;
	kmem_slab_t	*slabp;
	unsigned long	 dtor_flags;
	unsigned long	 save_flags;

	if (clock_searchp == NULL)
		clock_searchp = cache_cache.c_nextp;

	pri = 7 - pri;

	dtor_flags = 0x0L;
	if (!wait) {
		/* Not allowed to wait */
		dtor_flags = SLAB_DTOR_ATOMIC;
	}

	save_flags(save_flags);
	for (searchp = clock_searchp; 1; searchp = searchp->c_nextp) {
		if (searchp == &cache_cache)
			continue;

		if (pri-- == 0)
			break;	/* reached our checking limit */

		cli();
		wait = searchp->c_numslabs - searchp->c_activeslabs;
		if (!wait)
			goto next_cache;	/* no free slabs */

		if (wait == 1 && pri) {
			/*
			 * The cache only has one free slab,
			 * and 'pri' indicates this is not
			 * our last chance to free.  So
			 * we let this slab live another day.
			 */
			goto next_cache;
		}

		/* The last slab *is* fully inactive free */
		slabp = searchp->c_lastp;

		/* unlink slab */
		slabp->s_prevp->s_nextp = slabp->s_nextp;
		slabp->s_nextp->s_prevp = slabp->s_prevp;
		searchp->c_numslabs--;

		if (slabp == searchp->c_freep)
			searchp->c_freep = kmem_slab_end(searchp);

		/* Do we hit this slab next time? */
		if (wait < searchp->c_activeslabs || hit++ > 5) {
			/*
			 * Less than half the slabs are active,
			 * we'll move onto the next cache
			 */
			hit = 0;
		}
		restore_flags(save_flags);

		/*
		 * There's a desconstrutor that needs to be called XXX wrong comment
		 * The slab is unlinked, so safe do this with ints enabled
		 */
		if (kmem_cache_slab_destroy(searchp, slabp, dtor_flags) == 0) {
			clock_searchp = searchp;
			if (!hit)
				clock_searchp = clock_searchp->c_nextp;
			return 1;	/* successfully released a slab! */
		}

		/*
		 * Desconstructor must have failed,
		 * this slab is 'fully' inactive and so is
		 * linked onto the end of the slab chain.
		 * By placing it at the end, we ensure it
		 * has a good chance of trying to be freed
		 * next time.
		 */
		cli();
		searchp->c_numslabs++;
		slabp->s_prevp = searchp->c_lastp;
		slabp->s_nextp = kmem_slab_end(searchp);
		slabp->s_prevp->s_nextp = slabp;
		slabp->s_nextp->s_prevp = slabp;

		if (searchp->c_freep == kmem_slab_end(searchp))
			searchp->c_freep = slabp;
next_cache:
		restore_flags(save_flags);
	}/*for*/

	/*
	 * Couldn't find anything to free
	 * before running out of cycles
	 */
	hit = 0;
	clock_searchp = searchp;

	return 0;
}/*kmem_cache_reap*/


/*
 * /proc/slabinfo
 * Each line;
 *	cache-name num-active-objs total-avail-objs-in-slabs failed-con-decon-objs \
 *		total-num-of-slabs num-of-slabs-with-active-objs next-colouring-to-use
 *
 * 'next-colouring-to-use' is so that I can see colouring is working - will be removed.
 * Note: This probably spends too much time with ints disabled.  Maybe all the above info
 *	 isn't useful, so
 */
int
get_slabinfo(char *buf)
{
	kmem_cache_t	*cachep;
	kmem_slab_t	*slabp;
	int		len=0;
	int		total_objs;
	int		active_objs;
	int		failed_objs;
	int		active_slabs;
	int		num_slabs;
	unsigned long	save_flags;

	save_flags(save_flags);
	cachep = &cache_cache;
	do {
		total_objs = 0;
		active_objs = 0;
		failed_objs = 0;
		cli();
		for (slabp = cachep->c_firstp; slabp != kmem_slab_end(cachep); slabp = slabp->s_nextp) {
			active_objs += slabp->s_inuse;
			total_objs += cachep->c_num;
			failed_objs += (cachep->c_num - slabp->s_num);
		}
		active_slabs = cachep->c_activeslabs;
		num_slabs = cachep->c_numslabs;
		restore_flags(save_flags);
		len += sprintf(buf+len, "%-20s%d %d %d %d %d %d\n", cachep->c_name, active_objs, total_objs, failed_objs, num_slabs, active_slabs, cachep->c_colour_next);
		cachep = cachep->c_nextp;
	} while (cachep != &cache_cache);

	return len;
}/*get_kmeminfo*/
