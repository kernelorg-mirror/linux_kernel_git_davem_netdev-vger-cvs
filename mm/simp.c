#define NULL 0
/*
 * mm/simp.c  -- simple allocator for cached objects
 *
 * (C) 1997 Thomas Schoebel-Theuer
 */

#include <linux/simp.h>
#include <linux/smp.h>
#include <linux/mm.h>
#include <linux/dlists.h>

/* Most of these flags are experimental and should finally disappear,
 * giving clearer code ... ;-)
 */
/*#define DEBUG*/
/*#define GLOBAL*/
/*#define C_DEC*/
#define LAZY
/*#define HANDBUILD*/

#ifdef __SMP__
#define NR_PROCESSORS  NR_CPUS
#else
#define NR_PROCESSORS  1
#endif

#define ORDER 2
#define SIMP_SIZE (PAGE_SIZE*(1<<ORDER))
#define SIMP_BASE(ptr) (struct header*)(((unsigned long)(ptr)) & ~(SIMP_SIZE-1))

#define COLOR_INCREMENT (8*sizeof(void*)) /* should be 1 cache line */
#define ALIGN_CACHE(adr) ((((((unsigned long)adr) - 1) / COLOR_INCREMENT) + 1) * COLOR_INCREMENT)
#define HEADER_SIZE ALIGN_CACHE(sizeof(struct header))
#define ELEM_SIZE ALIGN_CACHE(sizeof(struct elem))

#define MAX_SIMPS ((PAGE_SIZE / sizeof(struct simp)) - 1)

struct header { /* this is at the beginning of each memory region */
	/* 1st cache line */
	struct elem * usablelist;
#ifdef LAZY
	char * next_elem;
#else
	struct elem * emptylist;
#endif
	int free;
	int limitfree;
	/* 2nd */
	struct header * next;
	struct header * prev;
	struct simp * father;
	struct anchors * anchor;
#ifdef GLOBAL
	struct header * global_next;
	struct header * global_prev;
#endif
};

/* don't change the order of this */
#define AN_FREE    0
#define AN_PARTIAL 1
#define AN_FULL    2

struct anchors {
	struct header * type[3];
	void * fill; /* align to next cache line */
};

struct simp {
	/* 1st cache line */
	structor again_ctor;
	structor first_ctor;
	int elem_offset;
	int create_offset;
	/* 2nd cache line */
	int size;
	int real_size;
	structor dtor;
	short color, max_color;
	/* rest */
	struct anchors anchor[NR_PROCESSORS];
	char name[16];
};

DEF_APPEND(header,struct header,next,prev)
DEF_REMOVE(header,struct header,next,prev)

struct elem { /* for administration of each object */
	struct elem * next;
	struct elem * prev;
};

DEF_INSERT(elem,struct elem,next,prev)
DEF_REMFIRST(elem,struct elem,next,prev)

struct global_data {
	/* 1st cache line */
	struct header * global_free;
	int nr_free;
	int nr_simps;
	void * fill[5];
	/* rest */
	struct simp simps[MAX_SIMPS];
};

static struct global_data * global = NULL;

#ifdef GLOBAL
DEF_APPEND(global,struct header,global_next,global_prev)
DEF_REMOVE(global,struct header,global_next,global_prev)
#endif

struct simp * simp_create(char * name, int size, int clearable_offset,
			  structor first_ctor, structor again_ctor, structor dtor)
{
	struct simp * simp;
	int fraction;
	if(!global)
		global = (struct global_data*)get_free_page(GFP_KERNEL);
	simp = &global->simps[global->nr_simps++];
	if(global->nr_simps >= MAX_SIMPS) {
		printk("SIMP: too many simps allocated\n");
		return NULL;
	}
	strncpy(simp->name, name, 15);
	simp->size = size;
	simp->real_size = ALIGN_CACHE(size);
	/* allow aggregation of very small objects in 2-power fractions of
	 * cachelines */
	fraction = COLOR_INCREMENT / 2;
	while(size <= fraction && fraction >= sizeof(struct elem)) {
		simp->real_size = fraction;
		fraction >>= 1;
	}
	if(clearable_offset < 0) {
		simp->create_offset = 0;
		simp->elem_offset = -((int)ELEM_SIZE);
		simp->real_size = ALIGN_CACHE(size + ELEM_SIZE);
	} else {
		simp->create_offset = simp->elem_offset = clearable_offset;
	}
	simp->first_ctor = first_ctor;
	simp->again_ctor = again_ctor;
	simp->dtor = dtor;
	simp->max_color = (SIMP_SIZE - HEADER_SIZE) % simp->real_size;
	return simp;
}

/* Do *not* inline this, it clobbers too many registers... */
static struct header * alloc_header(struct simp * simp, struct anchors * anchor)
{
	struct header * res = (struct header*)__get_free_pages(GFP_KERNEL, ORDER, 0);
	if(res) {
		char * ptr;
#ifndef LAZY
		int rest;
#endif
#ifdef HANDBUILD
		struct elem * oldelem;
#endif
#ifdef DEBUG
		if(SIMP_BASE(res) != res)
			panic("simp: bad kernel page alignment");
#endif

#if 1
		/* You can't believe it, this is faster!!!
		 * My theory is that Intel architecture need not
		 * prefetch the cachelines, but directy can write to it
		 * without prior fetching. Interesting is also that
		 * using HEADER_SIZE (aligned to cachelines) is better
		 * than using unaligned sizeof(struct header).
		 */
		memset(res, 0, HEADER_SIZE);
#else
		res->emptylist = res->usablelist = NULL;
		res->free = 0;
#endif
		res->father = simp;
		res->anchor = anchor;

		ptr = ((char*)res) + HEADER_SIZE + simp->color
#ifndef LAZY
			+ simp->create_offset
#endif
			;
		simp->color += COLOR_INCREMENT;
		if(simp->color >= simp->max_color)
			simp->color = 0;
#ifdef LAZY
		res->next_elem = ptr;
		res->free = res->limitfree = (SIMP_SIZE - HEADER_SIZE) / simp->real_size - 1;
#else
#ifdef HANDBUILD
		res->emptylist = oldelem = (struct elem*)ptr;
		ptr += simp->real_size;
		rest = SIMP_SIZE - HEADER_SIZE - (simp->real_size * 2);
#else
		res->free--;
		rest = SIMP_SIZE - HEADER_SIZE - simp->real_size;
#endif
		while(rest >= 0) {
			struct elem * elem = (struct elem*)ptr;
#ifdef HANDBUILD
			oldelem->next = elem;
			elem->prev = oldelem;
			oldelem = elem;
#else
			insert_elem(&res->emptylist, elem);
#endif
			res->free++;
			ptr += simp->real_size;
			rest -= simp->real_size;
			/* note: constructors are not called here in bunch but
			 * instead at each single simp_alloc(), in order
			 * to maximize chances that the cache will be
			 * polluted after a simp_alloc() anyway,
			 * and not here. */
		}
		res->limitfree = res->free;
#ifdef HANDBUILD
		/* close cycle by hand ... */
		oldelem->next = res->emptylist;
		res->emptylist->prev = oldelem;
#endif
#endif
	}
	return res;
}

void * simp_alloc(struct simp * simp)
{
#ifdef __SMP__
	const int cpu = smp_processor_id();
#else
	const int cpu = 0;
#endif
	struct anchors * anchor = &simp->anchor[cpu];
	struct header ** phdr = &anchor->type[AN_PARTIAL];
	struct header * hdr = *phdr;

	if(!hdr) 
		goto get_free_hdr;
#ifdef C_DEC
	if(!--hdr->free)
		goto do_move;
#else
	{       /* assist compiler in used variable analysis */
		register int free = hdr->free - 1;
		if(!free)
			goto do_move;
		hdr->free = free;
	}
#endif
 resume:
	{
		register struct elem ** base;
		register struct elem * elem;
		register structor todo;
		register char * res;

		base = &hdr->usablelist;
#ifndef LAZY
		todo = simp->again_ctor;
#endif
		if(!*base) {
#ifdef LAZY
			goto null;
#else
			/* ... this is not the streamlined default case ... */
			base = &hdr->emptylist;
			todo = simp->first_ctor;
#endif
		}
		elem = remfirst_elem(base);
		res = ((char*)elem) - simp->elem_offset;
#ifdef LAZY
		todo = simp->again_ctor;
	doit:
#endif
		if(todo)
			todo(res);
		return res;
#ifdef LAZY
	null:
		res = hdr->next_elem;
		hdr->next_elem = res + simp->real_size;
#if 1
		todo = simp->first_ctor;
		goto doit;
#else
		if(simp->first_ctor)
			simp->first_ctor(res);
		return res;
#endif
#endif
	}

 get_free_hdr:
	/* note this branch is executed very seldom */
	phdr--; /* = &anchor->type[AN_FREE]; */
	hdr = *phdr;
	if(!hdr) {
		hdr = alloc_header(simp, anchor);
		goto do_append;
	}
#ifdef GLOBAL
	remove_global(&global->global_free, hdr);
#else
	global->nr_free--;
#endif
#ifndef C_DEC
 do_move:	/* This should not occur very often ... */
#endif
	hdr->free--;
#ifdef C_DEC
 do_move:
#endif
	remove_header(phdr, hdr);
 do_append:
	phdr++;
	append_header(phdr, hdr);
	goto resume;
}

void simp_free(struct simp * simp, void * objp)
{
	struct header * hdr = SIMP_BASE(objp);
	struct elem * elem = (void*)(((char*)objp) + simp->elem_offset);
	insert_elem(&hdr->usablelist, elem);
	if(!hdr->free || hdr->free >= hdr->limitfree) {
		/* note this branch is executed very seldom */
#ifdef __SMP__
		const int cpu = smp_processor_id();
#else
		const int cpu = 0;
#endif
		struct anchors * anchor = &simp->anchor[cpu];
		struct header ** phdr = &anchor->type[AN_FULL];
		if(hdr->free) {
#ifdef GLOBAL
			append_global(&global->global_free, hdr);
#else
			global->nr_free++;
#endif
			phdr--;
		}
		remove_header(phdr, hdr);
		phdr--;
		append_header(phdr, hdr);
	}
	hdr->free++;
}

int simp_garbage(void)
{
	struct simp * simp;
	struct anchors * anchor;
	struct header * delinquish;
#ifdef GLOBAL
	delinquish = global->global_free;
	if(!delinquish)
		return 0;
	anchor = delinquish->anchor;
	remove_global(&global->global_free, delinquish);
	remove_header(&anchor->type[AN_FREE], delinquish);
	simp = delinquish->father;
	if(simp->dtor) {
		struct elem * ptr = delinquish->usablelist;
		if(ptr) do {
			simp->dtor(((char*)ptr) - simp->elem_offset);
			ptr = ptr->next;
		} while(ptr != delinquish->usablelist);
	}
	return 1;
#else
	int i;
	if(!global->nr_free)
		return 0; /* shortcut */
	for(i = 0; i < global->nr_simps; i++) {
		int j;
		simp = &global->simps[i];
		for(j = 0; j < NR_CPUS; j++) {
			anchor = &simp->anchor[j];
			delinquish = anchor->type[AN_FREE];
			if(!delinquish)
				continue;
			remove_header(&anchor->type[AN_FREE], delinquish);
			global->nr_free--;
			if(simp->dtor) {
				struct elem * ptr = delinquish->usablelist;
				if(ptr) do {
					simp->dtor(((char*)ptr) - simp->elem_offset);
					ptr = ptr->next;
				} while(ptr != delinquish->usablelist);
			}
			return 1;
		}
	}
	return 0;
#endif
}
