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
#define FILL_TYPE(name,wrongsize) char name[ALIGN_CACHE(wrongsize)-(wrongsize)]

#define MAX_SIMPS ((PAGE_SIZE / sizeof(struct simp)) - 1)

struct elem { /* for administration of each object */
	struct elem * next;
	struct elem * prev;
	structor ctor;
	void * fill;
};

struct header { /* this is at the beginning of each memory region */
	/* 1st cache line */
	struct elem * mylist;
	long free;
	long elem_offset;
	structor again_ctor;
	struct elem ** anchor;
	struct simp * father;
	struct header * next;
	struct header * prev;
};

struct simp {
	/* 1st cache line */
	long elem_offset;
	structor again_ctor;
	struct header * empty_headers;
	struct elem * anchor[NR_PROCESSORS];
	void * fill[8-3-NR_PROCESSORS];
	/* 2nd cache line */
	long create_offset;
	long color;
	long max_color;
	structor first_ctor;
	long real_size;
	long size;
	structor dtor;
	long limitfree;
	/* 3rd */
	char name[32];
};

DEF_APPEND(header,struct header,next,prev)
DEF_REMOVE(header,struct header,next,prev)

DEF_INSERT(elem,struct elem,next,prev)
DEF_APPEND(elem,struct elem,next,prev)
DEF_REMFIRST(elem,struct elem,next,prev)

struct global_data {
	/* 1st cache line */
	struct header * global_headers;
	long changed_flag;
	long nr_simps;
	void * fill[5];
	/* rest */
	struct simp simps[MAX_SIMPS];
};

static struct global_data * global = NULL;

/* Do *not* inline this, it clobbers too many registers... */
static void alloc_header(struct simp * simp, struct elem ** anchor)
{
	struct header * hdr = (struct header*)__get_free_pages(GFP_KERNEL, ORDER, 0);
	char * ptr;
	long rest;

	if(!hdr)
		return;
#ifdef DEBUG
	if(SIMP_BASE(hdr) != hdr)
		panic("simp: bad kernel page alignment");
#endif

	memset(hdr, 0, HEADER_SIZE);
	hdr->father = simp;
	hdr->anchor = anchor;
	hdr->elem_offset = simp->elem_offset;
	hdr->again_ctor = simp->again_ctor;
	
	ptr = ((char*)hdr) + HEADER_SIZE + simp->color + simp->create_offset;
	simp->color += COLOR_INCREMENT;
	if(simp->color >= simp->max_color)
		simp->color = 0;
	rest = SIMP_SIZE - HEADER_SIZE - simp->real_size;
	while(rest >= 0) {
		struct elem * elem = (struct elem*)ptr;
		append_elem(anchor, elem);
		elem->ctor = simp->first_ctor;
		hdr->free++;
		ptr += simp->real_size;
		rest -= simp->real_size;
		/* note: constructors are not called here in bunch but
		 * instead at each single simp_alloc(), in order
		 * to maximize chances that the cache will be
		 * polluted after a simp_alloc() anyway,
		 * and not here. */
	}
	append_header(&global->global_headers, hdr);
	global->changed_flag = 1;
}

struct simp * simp_create(char * name, long size, long clearable_offset,
			  structor first_ctor, structor again_ctor, structor dtor)
{
	struct simp * simp;
	long fraction;
	int cpu;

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
		simp->elem_offset = -((long)ELEM_SIZE);
		simp->real_size = ALIGN_CACHE(size + ELEM_SIZE);
	} else {
		simp->create_offset = simp->elem_offset = clearable_offset;
	}
	simp->first_ctor = first_ctor;
	simp->again_ctor = again_ctor;
	simp->dtor = dtor;
	simp->limitfree = (SIMP_SIZE - HEADER_SIZE) / simp->real_size;
	simp->max_color = (SIMP_SIZE - HEADER_SIZE) % simp->real_size;
	for(cpu = 0; cpu < NR_PROCESSORS; cpu++) {
		alloc_header(simp, &simp->anchor[cpu]);
	}
	return simp;
}

void * simp_alloc(struct simp * simp)
{
#ifdef __SMP__
	const long cpu = smp_processor_id();
#else
	const long cpu = 0;
#endif
	struct elem ** anchor;
	struct elem * elem;
	struct elem * next;
	struct elem * prev;
	struct header * hdr;
	char * res;

	anchor = &simp->anchor[cpu];
	elem = *anchor;

	hdr = SIMP_BASE(elem);
	hdr->free--;

	next = elem->next;
	if(next == elem) {
		alloc_header(simp, anchor);
		next = elem->next;
	}
	prev = elem->prev;
	hdr->mylist = *anchor = next;
	next->prev = prev;
	prev->next = next;

	res = ((char*)elem) - hdr->elem_offset;
	if(elem->ctor)
		elem->ctor(res);
	return res;
}

void simp_free(void * objp)
{
	struct header * hdr;
	struct elem ** anchor;
	struct elem * elem;
	struct elem * prev;
	struct elem * myoldelem;
	structor tmp;
	long free;

	hdr = SIMP_BASE(objp);
	elem = (void*)(((char*)objp) + hdr->elem_offset);
	
	tmp = hdr->again_ctor;
	anchor = hdr->anchor;
	elem->ctor = tmp;
	free = hdr->free;
	if(!free)
		goto use_anchor;
	free++;
	myoldelem = hdr->mylist;
	hdr->free = free;
	if(*anchor == myoldelem) {
		*anchor = elem;
	}
 resume:
	hdr->mylist = elem;
	prev = myoldelem->prev;
	elem->next = myoldelem;
	myoldelem->prev = elem;
	elem->prev = prev;
	prev->next = elem;
	return;

 use_anchor:
	hdr->free = 1;
	myoldelem = *anchor;
	goto resume;
}

long simp_garbage(void)
{
	struct header * delinquish;

	if(!global->changed_flag)
		return 0; /* shortcut */
	delinquish = global->global_headers;
	if(delinquish) do {
		struct simp * simp = delinquish->father;
		if(delinquish->free == simp->limitfree) {
			remove_header(&global->global_headers, delinquish);
			if(simp->dtor) {
				struct elem * ptr = delinquish->mylist;
				while(SIMP_BASE(ptr) == delinquish) {
					simp->dtor(((char*)ptr) - simp->elem_offset);
					ptr = ptr->next;
					if(ptr == delinquish->mylist)
						break;
				}
			}
			return 1;
		}
		delinquish = delinquish->next;
	} while(delinquish != global->global_headers);
	global->changed_flag = 0;
	return 0;
}

