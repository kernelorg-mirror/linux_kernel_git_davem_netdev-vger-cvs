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
#define GLOBAL_SIZE CHUNK_SIZE
#else
#define NR_PROCESSORS  1
#define GLOBAL_SIZE PAGE_SIZE
#endif

#define POSTBUFFER_SIZE 31
#define ORDER 2
#define CHUNK_SIZE (PAGE_SIZE*(1<<ORDER))
#define CHUNK_BASE(ptr) (struct header*)(((unsigned long)(ptr)) & ~(CHUNK_SIZE-1))

#define COLOR_INCREMENT (8*sizeof(void*)) /* should be 1 cache line */
#define ALIGN_CACHE(adr) ((((((unsigned long)adr) - 1) / COLOR_INCREMENT) + 1) * COLOR_INCREMENT)
#define HEADER_SIZE ALIGN_CACHE(sizeof(struct header))
#define ELEM_SIZE ALIGN_CACHE(sizeof(struct elem))
#define FILL_TYPE(name,wrongsize) char name[ALIGN_CACHE(wrongsize)-(wrongsize)]

#define MAX_SIMPS ((GLOBAL_SIZE / sizeof(struct simp)) - 1)

DEF_BLIND_STRUCTS(elem,struct elem)

struct elem { /* for administration of each object */
	struct elem * next;
	structor ctor;
};

DEF_BLIND_STRUCTS(header,struct header)

struct header { /* this is at the beginning of each memory region */
	/* 1st cache line */
	struct elem * mylist;
	long elem_offset;
	long used_count;
	struct simp * father;
	structor again_ctor;
	struct header_ptrs ptrs;
	void * fill[1];
#ifdef DEBUG
	/* 2nd cache line */
	char magic[32];
#endif
};

struct per_processor {
	struct elem ** buffer_pos;
	struct elem * postbuffer[POSTBUFFER_SIZE];
};

struct simp {
	/* 1st cache lines */
	struct per_processor private[NR_PROCESSORS];
	/* next cache line */
	struct elem * anchor;
	long elem_offset;
	spinlock_t lock;
	char fill[sizeof(void*) - sizeof(spinlock_t)];
	long real_size;
	structor again_ctor;
	structor first_ctor;
	structor dtor;
	long create_offset;
	/* next cache line */
	long color;
	long max_color;
	long size;
	long fill2[5];
	/* next cache line */
	char name[32];
};

DEF_BLIND(header,struct header,ptrs)

struct global_data {
	/* 1st cache line */
	struct header_anchor global_headers;
	long changed_flag;
	long nr_simps;
	spinlock_t lock;
	char fill[(4+8)*sizeof(void*)-sizeof(spinlock_t)];
	/* rest */
	struct simp simps[MAX_SIMPS];
};

static struct global_data * global = NULL;

#ifdef DEBUG
static char global_magic[32] = "SIMP header SdC581oi9rY20051962\n";
#endif

struct simp * simp_create(char * name, long size, long clearable_offset,
			  structor first_ctor, structor again_ctor, structor dtor)
{
	struct simp * simp;
	long fraction;
	int cpu;

	if(!global) {
#ifdef __SMP__
		global = (struct global_data*)__get_free_pages(GFP_KERNEL, ORDER, 0);
		memset(global, 0, CHUNK_SIZE);
#else
		global = (struct global_data*)get_free_page(GFP_KERNEL);
#endif
		init_header_anchor(&global->global_headers);
		spin_lock_init(&global->lock);
	}

	spin_lock(&global->lock);
	simp = &global->simps[global->nr_simps++];
	spin_unlock(&global->lock);

	if(global->nr_simps >= MAX_SIMPS) {
		printk("SIMP: too many simps allocated\n");
		return NULL;
	}
	memset(simp, 0, sizeof(struct simp));
	spin_lock_init(&simp->lock);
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
	simp->max_color = (CHUNK_SIZE - HEADER_SIZE) % simp->real_size;
	for(cpu = 0; cpu < NR_PROCESSORS; cpu++) {
		struct per_processor * private = &simp->private[cpu];
		private->buffer_pos = private->postbuffer;
	}
	return simp;
}

/* Do *not* inline this, it clobbers too many registers... */
static void alloc_header(struct simp * simp)
{
	struct header * hdr;
	char * ptr;
	long rest;

	for(;;) {
		hdr = (struct header*)__get_free_pages(GFP_KERNEL, ORDER, 0);
		if(hdr)
			break;
		if(!simp_garbage())
			return;
	}
#ifdef DEBUG
	if(CHUNK_BASE(hdr) != hdr)
		panic("simp: bad kernel page alignment");
#endif

	memset(hdr, 0, HEADER_SIZE);
#ifdef DEBUG
	memcpy(hdr->magic, global_magic, sizeof(global_magic));
#endif
	hdr->father = simp;
	hdr->elem_offset = simp->elem_offset;
	hdr->again_ctor = simp->again_ctor;
	
	ptr = ((char*)hdr) + HEADER_SIZE + simp->color + simp->create_offset;
	rest = CHUNK_SIZE - HEADER_SIZE - simp->real_size;

	spin_lock(&simp->lock);
	simp->color += COLOR_INCREMENT;
	if(simp->color >= simp->max_color)
		simp->color = 0;
	while(rest >= 0) {
		struct elem * elem = (struct elem*)ptr;
		rest -= simp->real_size;
		elem->next = simp->anchor;
		elem->ctor = simp->first_ctor;
		simp->anchor = elem;
		ptr += simp->real_size;
		/* note: constructors are not called here in bunch but
		 * instead at each single simp_alloc(), in order
		 * to maximize chances that the cache will be
		 * polluted after a simp_alloc() anyway,
		 * and not here. */
	}
	spin_unlock(&simp->lock);

	spin_lock(&global->lock);
	append_header(&global->global_headers, hdr);
	global->changed_flag = 1;
	spin_unlock(&global->lock);
}

static struct elem ** bunch_alloc(struct simp * simp, struct elem ** buffer)
{
	struct elem * elem;
	struct elem * next;
	struct header * hdr;
	int count;

	spin_lock(&simp->lock);
	elem = simp->anchor;
	if(!elem) {
		alloc_header(simp);
		elem = simp->anchor;
		if(!elem) {
			spin_unlock(&simp->lock);
			*buffer++ = NULL;
			return buffer;
		}
	}

	hdr = CHUNK_BASE(elem);
	count = 0;
	goto start;

	/* sorry for the gotos, I had to eliminate some unnescceary
	 * intermediate jumps gcc was producing ;-) */
 loop:
	elem = next;
 start:
	/* loop unrolling "by hand */
	next = elem->next;
	buffer[count++] = elem;
	/* note this test is also true for the blind element */
	if(hdr != CHUNK_BASE(next))
		goto clear;

	elem = next;
	next = next->next;
	buffer[count++] = elem;
	if(hdr != CHUNK_BASE(next))
		goto clear;

	elem = next;
	next = next->next;
	buffer[count++] = elem;
	if(hdr != CHUNK_BASE(next))
		goto clear;

	elem = next;
	next = next->next;
	buffer[count++] = elem;
	if(hdr != CHUNK_BASE(next))
		goto clear;

	if(count <= POSTBUFFER_SIZE/2)
		goto loop;
	hdr->mylist = next;
	goto finish;
 clear:
	/* treat anchor as blind element */
	hdr->mylist = (struct elem*)(((char*)&simp->anchor) - (unsigned long)&((struct elem*)NULL)->next);
 finish:
	simp->anchor = next;
	hdr->used_count += count;

	spin_unlock(&simp->lock);
	return buffer+count;
}

void * simp_alloc(struct simp * simp)
{
#ifdef __SMP__
	const long cpu = smp_processor_id();
#else
	const long cpu = 0;
#endif
	struct per_processor * private = &simp->private[cpu];
	struct elem ** buffer_pos = private->buffer_pos;
	struct elem * elem;
	char * res;

	if(buffer_pos == private->postbuffer) {
		buffer_pos = bunch_alloc(simp, buffer_pos);
	}
	buffer_pos--;
	private->buffer_pos = buffer_pos;
	elem = *buffer_pos;
	res = ((char*)elem) - simp->elem_offset;;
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
	while(CHUNK_BASE(test) == hdr) {
		if(test == elem) {
			printk("SIMP: trying to simp_free(%p) again\n", ptr);
			return 1;
		}
		test = test->ptrs.next;
		if(test == hdr->mylist)
			break;
	}
	return 0;
}
#endif

static struct elem ** bunch_free(struct simp * simp, struct elem ** buffer)
{
	struct elem * elem;
	struct elem * oldelem;
	struct elem ** stop = buffer + POSTBUFFER_SIZE/2;

	buffer += POSTBUFFER_SIZE;
	spin_lock(&simp->lock);
	if(!simp->anchor) {
		struct header * hdr;
		elem = *--buffer;
		hdr = CHUNK_BASE(elem);
		hdr->mylist = simp->anchor = elem;
		elem->next = NULL;
	}
	while(buffer > stop) {
		struct header * hdr;
		/* loop unrolling "by hand */
		elem = buffer[-1];
		hdr = CHUNK_BASE(elem);
		oldelem = hdr->mylist;
		hdr->mylist = elem;
		hdr->used_count--;
		elem->next = oldelem->next;
		oldelem->next = elem;

		elem = buffer[-2];
		hdr = CHUNK_BASE(elem);
		oldelem = hdr->mylist;
		hdr->mylist = elem;
		hdr->used_count--;
		elem->next = oldelem->next;
		oldelem->next = elem;

		elem = buffer[-3];
		hdr = CHUNK_BASE(elem);
		oldelem = hdr->mylist;
		hdr->mylist = elem;
		hdr->used_count--;
		elem->next = oldelem->next;
		oldelem->next = elem;

		buffer -= 4;
		elem = *buffer;
		hdr = CHUNK_BASE(elem);
		oldelem = hdr->mylist;
		hdr->mylist = elem;
		hdr->used_count--;
		elem->next = oldelem->next;
		oldelem->next = elem;
	}
	spin_unlock(&simp->lock);
	return buffer;
}

void simp_free(void * objp)
{
	struct header * hdr;
	struct elem * elem;
	struct per_processor * private;
	struct elem ** buffer_pos;
#ifdef __SMP__
	const long cpu = smp_processor_id();
#else
	const long cpu = 0;
#endif

	hdr = CHUNK_BASE(objp);
#ifdef DEBUG
	if(check_header(hdr, objp))
		return;
#endif
	private = &hdr->father->private[cpu];
	buffer_pos = private->buffer_pos;
	if(buffer_pos >= private->postbuffer+POSTBUFFER_SIZE) {
		buffer_pos = bunch_free(hdr->father, private->postbuffer);
	}

	elem = (void*)(((char*)objp) + hdr->elem_offset);
	*buffer_pos++ = elem;
	elem->ctor = hdr->again_ctor;
	private->buffer_pos = buffer_pos;

#ifdef DEAD_BEEF
	{
		unsigned int * ptr = (unsigned int*)objp;
		int count = (hdr->father->real_size - ELEM_SIZE) / sizeof(unsigned int);
		while(count--)
			*ptr++ = 0xdeadbeef;
	}
#endif
}

long simp_garbage(void)
{
	struct header * delinquish;
	struct header * blind;

	if(!global->changed_flag)
		return 0; /* shortcut */
	/* Note: costs do not matter here. Any heavy thrashing of
	 * simp chunks that could be caused by pools stealing each
	 * other's memory has to be considered a BUG :-)
	 * Simply avoid memory shortages by conservative allocating
	 * policies.
	 */
	spin_lock(&global->lock);
	delinquish = global->global_headers.first;
	blind = delinquish->ptrs.prev;
	while(delinquish != blind) {
		struct simp * simp = delinquish->father;
		if(!delinquish->used_count) {
			struct elem * ptr;
			remove_header(delinquish);
			spin_unlock(&global->lock);

			spin_lock(&simp->lock);
			ptr = delinquish->mylist;
			while(CHUNK_BASE(ptr) == delinquish) {
				if(simp->dtor)
					simp->dtor(((char*)ptr) - simp->elem_offset);
				ptr = ptr->next;
			}
			if(delinquish->mylist == simp->anchor) {
				simp->anchor = ptr;
			} else {
				struct elem * last = simp->anchor;
				while(last->next != delinquish->mylist)
					last = last->next;
				last->next = ptr;
			}
			spin_unlock(&simp->lock);
#ifdef DEBUG
			memset(delinquish, 0, CHUNK_SIZE);
#endif
			free_pages((unsigned long)delinquish, ORDER);
			return 1;
		}
		delinquish = delinquish->ptrs.next;
	}
	global->changed_flag = 0;
	spin_unlock(&global->lock);
	return 0;
}

