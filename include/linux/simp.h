/*
 * include/linux/simp.h  -- simple allocator for cached objects
 *
 * This is meant as a faster and simpler (not full-featured) replacement
 * for SLAB, thus the name "simp" :-)
 * Use this in all places where you don't need the full features of SLAB.
 * I don't want to compomize simplicity by features, so continue to
 * use SLAB if you really need it's features.
 *
 * (C) 1997 Thomas Schoebel-Theuer
 */

#ifndef SIMP_H
#define SIMP_H

#include <linux/mm.h>

/* The next two defines can be independently enabled for debugging */
/*#define SIMP_DEBUG*/
/*#define DEAD_BEEF*/

/* Setting this number is a tradeoff between speed of allocation
 * vs. space reclaiming. The CHUNK_SIZE is intentionally a global
 * define, to get quick access to the header information via CHUNK_BASE.
 * Because we cannot adjust it individually for each object type,
 * pools consisting of many small objects will have many of them
 * in a chunk, so there are good chances that some of them remain
 * allocated and simp_garbage() cannot reclaim the whole chunk because
 * of that.
 * You can improve this by lowering SIMP_ORDER, but you will loose
 * some performance then.
 * Best strategy is anyway to let your pools not grow too large, and
 * to avoid memory stealing at all, because it is a broken concept
 * to let different pools steal memory from each other.
 */
#define SIMP_ORDER 2

/* used for constructors / destructors */
typedef void (*structor)(void *);

/********************************************************************/
/* for internal use in inline fcuntions, this is not really public! */

#define POSTBUFFER_SIZE 63
#define CHUNK_SIZE (PAGE_SIZE*(1<<SIMP_ORDER))
#define CHUNK_BASE(ptr) (struct simp_header*)(((unsigned long)(ptr)) & ~(CHUNK_SIZE-1))

struct per_processor {
	void ** buffer_pos;
	void * postbuffer[POSTBUFFER_SIZE];
};

struct simp_header {
	/* 1st cache line */
	struct simp * father; /* this _must_ remain the first member */
	void ** index;
	void ** fresh;
	void ** emptypos;
	struct simp_header * next;
	structor again_ctor;
	structor first_ctor;
	void * fill[1];
#ifdef SIMP_DEBUG
	/* 2nd cache line */
	char magic[32];
#endif
};

/********************************************************************/

/* create an object cache */
/* positive clearable_offset means the next two pointers at that offset
 * can be internally used for freelist pointers when the object is
 * deallocated / not in use;
 * if there is no space inside the element that can be reused for
 * this purpose, supply -1. Using positive offsets is essential for
 * saving space with very small-sized objects.
 *
 * Note for big-sized objects in the range of whole pages, use
 * the fast Linux page allocator instead, directly.
 */
extern struct simp * simp_create(char * name, long size,
				 structor first_ctor, 
				 structor again_ctor, 
				 structor dtor);

/* alloc / dealloc routines */
extern void * simp_alloc(struct simp * simp);
extern void simp_free(void * objp);

/* garbage collection */
extern long simp_garbage(void);


/* Inline versions.
 * For those who want to clobber their local register set :-)
 *
 * Note: at least on Intel, using the inline version is not always
 * advantageous, because it may lead to register trashing (loading /
 * unloading of dirty registers to stack). 
 * Try it out; if you use the __simp_{alloc,free}() versions at places
 * where less registers are alive (such as the very beginning or
 * ending of your routine), you have good chances to
 * get another speedup over the non-underscore versions ;-)
 */
extern inline void * __simp_alloc(struct simp * simp)
{
	extern void ** bunch_alloc(struct simp * simp, void ** buffer);

	struct per_processor * priv = (struct per_processor*)simp;
	void ** buffer_pos;
	void * res;

#ifdef __SMP__
	priv += smp_processor_id();
#endif

	buffer_pos = priv->buffer_pos;
	if(buffer_pos == priv->postbuffer) {
		buffer_pos = bunch_alloc(simp, buffer_pos);
	}
	buffer_pos--;
	res = *buffer_pos;
	priv->buffer_pos = buffer_pos;
#ifdef DEAD_BEEF
	{
		struct simp_header * hdr = CHUNK_BASE(res);
		if(hdr->first_ctor)
			hdr->first_ctor(res);
	}
#endif
	return res;
}

extern inline void __simp_free(void * objp)
{
	struct simp_header * hdr;
	void ** buffer_pos;
	struct per_processor * private;

	extern long check_simp_header(struct simp_header * hdr, void * ptr);
	extern void ** bunch_free(struct simp * simp, void ** buffer);
	extern void make_dead_beef(void * objp);

	hdr = CHUNK_BASE(objp);
#ifdef SIMP_DEBUG
	if(check_simp_header(hdr, objp))
		return;
#endif

	if(hdr->again_ctor)
		hdr->again_ctor(objp);

	private = (struct per_processor*)hdr->father;
#ifdef __SMP__
	private += smp_processor_id();
#endif
	buffer_pos = private->buffer_pos;
	if(buffer_pos >= private->postbuffer+POSTBUFFER_SIZE) {
		buffer_pos = bunch_free(*(struct simp**)hdr, buffer_pos);
	}

	*buffer_pos++ = objp;
	private->buffer_pos = buffer_pos;

#ifdef DEAD_BEEF
	make_dead_beef(objp);
#endif
}

/* Versions for use in interrupt routines
 */
extern void * simp_alloc_irq(struct simp * simp);

extern inline void * __simp_alloc_irq(struct simp * simp)
{
	int flags;
	void * res;
	save_flags(flags);
	cli();
	res = __simp_alloc(simp);
	restore_flags(flags);
	return res;
}

extern void simp_free_irq(void * objp);

extern inline void __simp_free_irq(void * objp)
{
	int flags;
	save_flags(flags);
	cli();
	__simp_free(objp);
	restore_flags(flags);
}

#endif
