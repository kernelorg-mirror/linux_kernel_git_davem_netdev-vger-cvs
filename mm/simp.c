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
#include <asm/spinlock.h>

/* The next two defines can be independently enabled for debugging */
/*#define DEBUG*/
/*#define DEAD_BEEF*/

#ifdef DEAD_BEEF
#define DEBUG_BEEF 1
#else
#define DEBUG_BEEF 0
#endif

#ifdef __SMP__
#define NR_PROCESSORS  NR_CPUS
#define GLOBAL_SIZE SIMP_SIZE
#else
#define NR_PROCESSORS  1
#define GLOBAL_SIZE PAGE_SIZE
#endif

#define ORDER 2
#define SIMP_SIZE (PAGE_SIZE*(1<<ORDER))
#define SIMP_BASE(ptr) (struct header*)(((unsigned long)(ptr)) & ~(SIMP_SIZE-1))

#define COLOR_INCREMENT (8*sizeof(void*)) /* should be 1 cache line */
#define ALIGN_CACHE(adr) ((((((unsigned long)adr) - 1) / COLOR_INCREMENT) + 1) * COLOR_INCREMENT)
#define HEADER_SIZE ALIGN_CACHE(sizeof(struct header))
#define ELEM_SIZE ALIGN_CACHE(sizeof(struct elem))
#define FILL_TYPE(name,wrongsize) char name[ALIGN_CACHE(wrongsize)-(wrongsize)]

#define MAX_SIMPS ((GLOBAL_SIZE / sizeof(struct simp)) - 1)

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
#ifdef DEBUG
	/* 2nd cache line */
	char magic[32];
#endif
};

struct anchor {
	/* don't change the order of this */
	struct elem * anchor;
	struct elem * wronglist;
	spinlock_t lock;
	char fill[6*sizeof(void*)-sizeof(spinlock_t)];
	/* fill up to cache line boundary */
	/* so each processor gets it's own cache line, to avoid trashing */
};

struct simp {
	/* 1st cache lines */
	struct anchor anchor[NR_PROCESSORS];
	/* next cache line */
	long elem_offset;
	structor again_ctor;
	long create_offset;
	long color;
	long max_color;
	long real_size;
	structor first_ctor;
	long size;
	/* next cache line */
	structor dtor;
	long limitfree;
	long fill2[6];
	/* next cache line */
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
	spinlock_t lock;
	char fill[(5+8)*sizeof(void*)-sizeof(spinlock_t)];
	/* rest */
	struct simp simps[MAX_SIMPS];
};

static struct global_data * global = NULL;

#ifdef DEBUG
static char global_magic[32] = "SIMP header SdC581oi9rY20051962\n";
#endif

/* Do *not* inline this, it clobbers too many registers... */
static void alloc_header(struct simp * simp, struct anchor * anchor)
{
	struct header * hdr;
	char * ptr;
	long rest;

#ifdef __SMP__
	if(anchor->wronglist) {
		struct elem * new;
		struct elem * old;
		spin_lock(&anchor->lock);
		new = anchor->wronglist;
		anchor->wronglist = NULL;
		spin_unlock(&anchor->lock);
		old = anchor->anchor;
		anchor->anchor = new;
		append_elem(&anchor->anchor, old);
		return;
	}
#endif
	for(;;) {
		hdr = (struct header*)__get_free_pages(GFP_KERNEL, ORDER, 0);
		if(hdr)
			break;
		if(!simp_garbage())
			return;
	}
#ifdef DEBUG
	if(SIMP_BASE(hdr) != hdr)
		panic("simp: bad kernel page alignment");
#endif

	memset(hdr, 0, HEADER_SIZE);
#ifdef DEBUG
	memcpy(hdr->magic, global_magic, sizeof(global_magic));
#endif
	hdr->father = simp;
	hdr->anchor = &anchor->anchor;
	hdr->elem_offset = simp->elem_offset;
	hdr->again_ctor = simp->again_ctor;
	
	ptr = ((char*)hdr) + HEADER_SIZE + simp->color + simp->create_offset;
	simp->color += COLOR_INCREMENT;
	if(simp->color >= simp->max_color)
		simp->color = 0;
	rest = SIMP_SIZE - HEADER_SIZE - simp->real_size;
	while(rest >= 0) {
		struct elem * elem = (struct elem*)ptr;
		append_elem(&anchor->anchor, elem);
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
	spin_lock(&global->lock);
	append_header(&global->global_headers, hdr);
	global->changed_flag = 1;
	spin_unlock(&global->lock);
}

struct simp * simp_create(char * name, long size, long clearable_offset,
			  structor first_ctor, structor again_ctor, structor dtor)
{
	struct simp * simp;
	long fraction;
	int cpu;

	if(!global) {
#ifdef __SMP__
		global = (struct global_data*)__get_free_pages(GFP_KERNEL, ORDER, 0);
		memset(global, 0, SIMP_SIZE);
#else
		global = (struct global_data*)get_free_page(GFP_KERNEL);
#endif
		spin_lock_init(&global->lock);
	}
	spin_lock(&global->lock);
	simp = &global->simps[global->nr_simps++];
	spin_unlock(&global->lock);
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
	if(DEBUG_BEEF || clearable_offset < 0) {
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
	for(cpu = 0; cpu < smp_num_cpus; cpu++) {
		alloc_header(simp, &simp->anchor[cpu]);
		if(!simp->anchor[cpu].anchor) {
			panic("SIMP: no space for initial simp creation");
		}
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
	struct anchor * anchor;
	struct elem * elem;
	struct elem * next;
	struct elem * prev;
	struct header * hdr;
	char * res;

	anchor = &simp->anchor[cpu];
	elem = anchor->anchor;

	hdr = SIMP_BASE(elem);
	hdr->free--;

	next = elem->next;
	if(next == elem) {
		alloc_header(simp, anchor);
		next = elem->next;
		if(next == elem) {
			return NULL;
		}
	}
	prev = elem->prev;
	hdr->mylist = anchor->anchor = next;
	next->prev = prev;
	prev->next = next;

	res = ((char*)elem) - hdr->elem_offset;
	if(elem->ctor)
		elem->ctor(res);
	return res;
}

#ifdef DEBUG
long check_header(struct header * hdr, void * ptr)
{
	struct elem * elem;
	struct elem * test;
	if(!hdr) {
		printk("SIMP: simp_free() with NULL pointer\n");
		return 1;
	}
	if(strncmp(hdr->magic, global_magic, 32)) {
		printk("SIMP: simpe_free() with bad ptr %p, or header corruption\n", ptr);
		return 1;
	}
	/* This is brute force, but I don't want to pay for any
	 * overhead if debugging is not enabled, in particular
	 * no space overhead for keeping hashtables etc. */
	elem = (void*)(((char*)ptr) + hdr->elem_offset);
	test = hdr->mylist;
	while(SIMP_BASE(test) == hdr) {
		if(test == elem) {
			printk("SIMP: trying to simp_free(%p) again\n", ptr);
			return 1;
		}
		test = test->next;
		if(test == hdr->mylist)
			break;
	}
	return 0;
}
#endif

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
#ifdef DEBUG
	if(check_header(hdr, objp))
		return;
#endif
	elem = (void*)(((char*)objp) + hdr->elem_offset);
	
	tmp = hdr->again_ctor;
	anchor = hdr->anchor;
	elem->ctor = tmp;
#ifdef __SMP__
	{
		const long cpu = smp_processor_id();
		if(anchor != &hdr->father->anchor[cpu].anchor) {
			spinlock_t * spin;
			anchor++; /* hack to let it point to wronglist */
			spin = (spinlock_t*)(anchor+1);
			spin_lock(spin);
			append_elem(anchor, elem);
			spin_unlock(spin);
			return;
		}
	}
#endif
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
#ifdef DEAD_BEEF
	{
		unsigned int * ptr = (unsigned int*)objp;
		int count = (hdr->father->real_size - ELEM_SIZE) / sizeof(unsigned int);
		while(count--)
			*ptr++ = 0xdeadbeef;
	}
#endif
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
	spin_lock(&global->lock);
	delinquish = global->global_headers;
	if(delinquish) do {
		struct simp * simp = delinquish->father;
		if(delinquish->free == simp->limitfree) {
			struct elem * ptr;
			struct elem * first;
			struct elem * last;
			remove_header(&global->global_headers, delinquish);
			last = ptr = delinquish->mylist;
			first = last->prev;
			while(SIMP_BASE(ptr) == delinquish) {
				last = ptr;
				ptr = ptr->next;
				if(simp->dtor)
					simp->dtor(((char*)last) - simp->elem_offset);
				if(ptr == delinquish->mylist) {
					global->global_headers = NULL;
					goto done;
				}
			}
			first->next = ptr;
			ptr->prev = first;
		done:
			spin_unlock(&global->lock);
#ifdef DEBUG
			memset(delinquish, 0, SIMP_SIZE);
#endif
			free_pages((unsigned long)delinquish, ORDER);
			return 1;
		}
		delinquish = delinquish->next;
	} while(delinquish != global->global_headers);
	global->changed_flag = 0;
	spin_unlock(&global->lock);
	return 0;
}

