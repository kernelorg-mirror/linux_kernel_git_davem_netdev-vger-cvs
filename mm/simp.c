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

#define DEBUG

#ifdef __SMP__
#define NR_PROCESSORS  NR_CPUS
#else
#define NR_PROCESSORS  1
#endif

#define ORDER 2
#define SIMP_SIZE (PAGE_SIZE*(1<<ORDER))
#define SIMP_BASE(ptr) (struct header*)(((unsigned long)(ptr)) & ~(SIMP_SIZE-1))

#define COLOR_INCREMENT (4*sizeof(void*)) /* should be 1 cache line */
#define ALIGN_CACHE(adr) ((((((unsigned long)adr) - 1) / COLOR_INCREMENT) + 1) * COLOR_INCREMENT)
#define HEADER_SIZE ALIGN_CACHE(sizeof(struct header))
#define ELEM_SIZE ALIGN_CACHE(sizeof(struct elem))

#define MAX_SIMPS ((PAGE_SIZE / sizeof(struct simp)) - 1)

struct header { /* this is at the beginning of each memory region */
	struct elem * usablelist;
	struct elem * emptylist;
	int free;
	int limitfree;
	struct simp * father;
	struct anchors * anchor;
	struct header * next;
	struct header * prev;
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
	char name[16];
	int size;
	int real_size;
	int base_offset;
	int elem_offset;
	structor first_ctor;
	structor again_ctor;
	structor dtor;
	short color, max_color;
	struct anchors anchor[NR_PROCESSORS];
};

DEF_APPEND(header,struct header,next,prev)
DEF_REMOVE(header,struct header,next,prev)

struct elem { /* for administration of each object */
	struct elem * next;
	struct elem * prev;
};

DEF_INSERT(elem,struct elem,next,prev)
DEF_REMOVE(elem,struct elem,next,prev)

struct global_data {
	struct simp simps[MAX_SIMPS];
	int nr_simps;
	struct header * global_free;
};

static struct global_data * global = NULL;

#ifdef GLOBAL
DEF_INSERT(global,struct header,global_next,global_prev)
DEF_REMOVE(global,struct header,global_next,global_prev)
#endif

struct simp * simp_create(char * name, int size, int clearable_offset,
			  structor first_ctor, structor again_ctor, structor dtor)
{
	struct simp * simp;
	if(!global)
		global = (struct global_data *)get_free_page(GFP_KERNEL);
	simp = &global->simps[global->nr_simps++];
	if(global->nr_simps >= MAX_SIMPS) {
		printk("SIMP: too many simps allocated\n");
		return NULL;
	}
	memset(simp, 0, sizeof(struct simp));
	strncpy(simp->name, name, 15);
	simp->size = size;
	simp->real_size = ALIGN_CACHE(size);
	if(clearable_offset < 0) {
		simp->base_offset = ELEM_SIZE;
		simp->elem_offset = -ELEM_SIZE;
		simp->real_size = ALIGN_CACHE(size + ELEM_SIZE);
	} else {
		simp->elem_offset = clearable_offset;
		simp->base_offset = 0;
	}
	simp->first_ctor = first_ctor;
	simp->again_ctor = again_ctor;
	simp->dtor = dtor;
	simp->max_color = (SIMP_SIZE - HEADER_SIZE) % simp->real_size;
	return simp;
}

static struct header * alloc_header(struct simp * simp, struct anchors * anchor)
{
	struct header * res = (struct header*)__get_free_pages(GFP_KERNEL, ORDER, 0);
	char * ptr = ((char*)res) + HEADER_SIZE + simp->color;
	int rest = SIMP_SIZE - HEADER_SIZE;

#ifdef DEBUG
	if(SIMP_BASE(res) != res)
		panic("simp: bad kernel page alignment");
#endif
	simp->color += COLOR_INCREMENT;
	if(simp->color >= simp->max_color)
		simp->color = 0;
	memset(res, 0, sizeof(struct header));
	res->father = simp;
	res->anchor = anchor;
	res->next = res->prev = res;
	while(rest >= simp->real_size) {
		struct elem * elem = (struct elem *)(((char *)ptr) + simp->base_offset + simp->elem_offset);
		insert_elem(&res->emptylist, elem);
		res->free++;
		ptr += simp->real_size;
		rest -= simp->real_size;
		/* note: constructors are not called here in bunch but
		 * instead at each single simp_alloc(), in order to maximize
		 * chances that the cache will be polluted after a
		 * simp_alloc() anyway, and not here. */
	}
	res->limitfree = res->free - 1;
	return res;
}

static inline
void move(struct header ** from, struct header ** to, struct header * what)
{
	remove_header(from, what);
	append_header(to, what);
}

void * simp_alloc(struct simp * simp)
{
#ifdef __SMP__
	const int cpu = smp_processor_id();
#else
	const int cpu = 0;
#endif
	struct anchors * anchor = &simp->anchor[cpu];
	struct elem ** base;
	struct elem * elem;
	char * res;
	struct header ** phdr = &anchor->type[AN_PARTIAL];
	struct header * hdr = *phdr;
	structor todo;

	if(!hdr) 
		goto get_free_hdr;
	if(!--hdr->free)
		goto do_move;
 resume:
	base = &hdr->usablelist;
	todo = simp->again_ctor;
	if(!*base) {
		/* ... this is not the streamlined default case ... */
		base = &hdr->emptylist;
		todo = simp->first_ctor;
	}
	elem = *base;
	remove_elem(base, elem);
	res = ((char*)elem) - simp->elem_offset;
	if(todo)
		todo(res);
	return res;

 get_free_hdr:
	/* note this branch is executed very seldom */
	phdr--; /* = &anchor->type[AN_FREE]; */
	hdr = *phdr;
	if(hdr) {
#ifdef GLOBAL
		remove_global(&global->global_free, hdr);
#endif
	} else {
		*phdr = hdr = alloc_header(simp, anchor);
	}
	hdr->free--;
 do_move:	/* This should not occur very often ... */
	move(phdr, phdr+1, hdr);
	goto resume;
}

void simp_free(struct simp * simp, void * objp)
{
	struct elem * elem = (void*)(((char*)objp) + simp->elem_offset);
	struct header * hdr = SIMP_BASE(elem);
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
			insert_global(&global->global_free, hdr);
#endif
			phdr--;
		}
		move(phdr, phdr-1, hdr);
	}
	hdr->free++;
}

#ifdef GLOBAL
int simp_garbage(void)
{
	struct simp * simp;
	struct anchors * anchor;
	struct header * delinquish = global->global_free;
	if(!delinquish)
		return 0;
	anchor = delinquish->anchor;
	remove_global(&alobal->global_free, delinquish);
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
}
#endif
