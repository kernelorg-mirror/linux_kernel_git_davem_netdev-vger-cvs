/*
 *  linux/mm/page_alloc.c
 *
 *  Copyright (C) 1991, 1992, 1993, 1994  Linus Torvalds
 *  Swap reorganised 29.12.95, Stephen Tweedie
 */

#include <linux/config.h>
#include <linux/mm.h>
#include <linux/pagemap.h>
#include <linux/sched.h>
#include <linux/head.h>
#include <linux/kernel.h>
#include <linux/kernel_stat.h>
#include <linux/errno.h>
#include <linux/string.h>
#include <linux/stat.h>
#include <linux/swap.h>
#include <linux/fs.h>
#include <linux/swapctl.h>
#include <linux/interrupt.h>
#include <linux/init.h>

#include <asm/dma.h>
#include <asm/system.h> /* for cli()/sti() */
#include <asm/uaccess.h> /* for copy_to/from_user */
#include <asm/bitops.h>
#include <asm/pgtable.h>
#include <asm/spinlock.h>

int nr_swap_pages = 0;
int nr_free_pages = 0;

/*
 * Free area management
 *
 * The free_area_list arrays point to the queue heads of the free areas
 * of different sizes
 */

#if	defined(L2_CACHE_COLOURING)
unsigned int anonpage_colour_counter = 0;
#endif

#if CONFIG_AP1000
/* the AP+ needs to allocate 8MB contiguous, aligned chunks of ram
   for the ring buffers */
#define NR_MEM_LISTS 12
#else
#define NR_MEM_LISTS 6
#endif

/* The start of this MUST match the start of "struct page" */
typedef struct free_area_s {
	struct page *fa_first;
	unsigned int *fa_map;
#if	defined(L2_CACHE_COLOURING)
	struct page *fa_colour[L2_COLOUR_NUM];
#endif	/* L2_CACHE_COLOURING */
} free_area_t;

static struct dummy_page_s {
	struct page	*dummy_next;
	struct page	*dummy_prev;
#if	defined(L2_CACHE_COLOURING)
	unsigned long	 dummy;
	struct page	**dummy_pprev_hash;
	struct page	*dummy_next_hash;
#endif	/* L2_CACHE_COLOURING */
} dummy_page;
#define	memory_dummy	((struct page *)(&dummy_page))

static free_area_t free_area[NR_MEM_LISTS];

static inline void
init_dummy_page(void)
{
	dummy_page.dummy_next = memory_dummy;
	dummy_page.dummy_prev = memory_dummy;
#if	defined(L2_CACHE_COLOURING)
	dummy_page.dummy_next_hash = memory_dummy;
	dummy_page.dummy_pprev_hash = &dummy_page.dummy_next_hash;
#endif	/* L2_CACHE_COLOURING */
}

static inline void
init_mem_queue(free_area_t *head)
{
	head->fa_first = memory_dummy;
#if	defined(L2_CACHE_COLOURING)
	{
		unsigned int	i = L2_COLOUR_NUM;
		do {
			i--;
			head->fa_colour[i] = memory_dummy;
		} while (i);
	}
#endif	/* L2_CACHE_COLOURING */
}

static inline void
add_mem_queue(free_area_t *head, unsigned int order, struct page *entry)
{
	struct page *next = head->fa_first;

	/* First, add to free list for order. */
	entry->prev = memory_dummy;
	entry->next = next;
	next->prev = entry;
	head->fa_first = entry;

#if	defined(L2_CACHE_COLOURING)
	/* Now link into colour lists for the order. */
	order = (1<<order);
	do {
		struct page **p;
		p = &head->fa_colour[entry->map_nr & (L2_COLOUR_NUM-1)];

		entry->next_hash = *p;
		(*p)->pprev_hash = &entry->next_hash;
		*p = entry;
		entry->pprev_hash = p;
		entry++;
	} while (--order);
#endif	/* L2_CACHE_COLOURING */
}

static inline void
remove_mem_queue(free_area_t *head, unsigned int order, struct page *entry)
{
	struct page *next = entry->next;
	struct page *prev = entry->prev;

	next->prev = prev;
	prev->next = next;
	if (head->fa_first == entry)	/* Wobble, wobble...ahhhh! -  XXXX */
		head->fa_first = next;

#if	defined(L2_CACHE_COLOURING)
	order = (1<<order);
	do {
		struct page **pprev = entry->pprev_hash;

		next = entry->next_hash;
		next->pprev_hash = pprev;
		*pprev = next;
		entry++;
	} while (--order);
#endif	/* L2_CACHE_COLOURING */
}

/*
 * Free_page() adds the page to the free lists. This is optimized for
 * fast normal cases (no error jumps taken normally).
 *
 * The way to optimize jumps for gcc-2.2.2 is to:
 *  - select the "normal" case and put it inside the if () { XXX }
 *  - no else-statements if you can avoid them
 *
 * With the above two rules, you get a straight-line execution path
 * for the normal case, giving better asm-code.
 */

/*
 * Buddy system. Hairy. You really aren't expected to understand this
 *
 * Hint: -mask = 1+~mask
 */
#ifdef __SMP__
static spinlock_t page_alloc_lock;
#endif

static inline void
free_pages_ok(unsigned long map_nr, unsigned long order)
{
	free_area_t	*area = free_area + order;
	unsigned long	 index = map_nr >> (1 + order);
	unsigned long	 mask = (~0UL) << order;
	unsigned long	 flags;

	spin_lock_irqsave(&page_alloc_lock, flags);

#define list(x) (mem_map+(x))

	map_nr &= mask;
	nr_free_pages -= mask;
	while (mask + (1 << (NR_MEM_LISTS-1))) {
		if (!test_and_change_bit(index, area->fa_map))
			break;
		remove_mem_queue(area, area-free_area, list(map_nr ^ -mask));
		mask <<= 1;
		area++;
		index >>= 1;
		map_nr &= mask;
	}
	add_mem_queue(area, area-free_area, list(map_nr));

#undef list

	spin_unlock_irqrestore(&page_alloc_lock, flags);
}

void
__free_page(struct page *page)
{
	if (!PageReserved(page) && atomic_dec_and_test(&page->count)) {
		delete_from_swap_cache(page);
		free_pages_ok(page->map_nr, 0);
	}
}

void
free_pages(unsigned long addr, unsigned long order)
{
	unsigned long	map_nr = MAP_NR(addr);

	if (map_nr < max_mapnr) {
		mem_map_t	*map = mem_map + map_nr;

		if (PageReserved(map))
			return;
		if (atomic_dec_and_test(&map->count)) {
			delete_from_swap_cache(map);
			free_pages_ok(map_nr, order);
			return;
		}
	}
}

static inline struct page *
rmqueue(unsigned long order, int dma)
{
	struct page	*ret;
	free_area_t	*area = free_area+order;
	unsigned long	 new_order = order;

	do {
		ret = area->fa_first;
		while (ret != memory_dummy) {
			if (!dma || PageDMA(ret))
				goto found;
			ret = ret->next;
		}
		new_order++; area++;
	} while (new_order < NR_MEM_LISTS);
	ret = NULL;
	goto finished;
found:
	{
		unsigned long map_nr = ret->map_nr;
		unsigned long size = 1 << new_order;

		remove_mem_queue(area, new_order, ret);
		change_bit(map_nr >> (1+new_order), area->fa_map);
		nr_free_pages -= (1<<order);
		while (new_order > order) {
			area--; new_order--;
			change_bit(map_nr >> (1+new_order), area->fa_map);
			add_mem_queue(area, new_order, ret);
			size >>= 1;
			map_nr += size;
			ret += size;
		}
		atomic_set(&ret->count, 1);
		ret->age = PAGE_INITIAL_AGE;
	}
finished:
	return ret;
}

#if	defined(L2_CACHE_COLOURING)
static struct page *
rmqueue_colour(unsigned int required)
{
	struct page	*ret, *first;
	free_area_t	*area = free_area;
	unsigned int	 new_order = 0;

	ret = NULL;
	do {
		if (area->fa_colour[required] != memory_dummy)
			goto found;
		new_order++; area++;
	} while (new_order < NR_MEM_LISTS);
	goto out;
found:
	ret = area->fa_colour[required];
	first = mem_map + (ret->map_nr & ~((1<<new_order)-1));
	change_bit(first->map_nr >> (1+new_order), area->fa_map);
	remove_mem_queue(area, new_order, first);
	nr_free_pages--;

	if (!new_order) {
finished:
		atomic_set(&ret->count, 1);
		ret->age = PAGE_INITIAL_AGE;
out:
		return ret;
	}
	/* Need to split the node. */
	{
		unsigned long		 diff;
		struct page		*last_node;

		last_node = first + (1<<new_order);

		/* Shrink the LHS */
		while (ret!=first) {
			diff = ret->map_nr - first->map_nr;
			new_order = 0;
			do {
				new_order++;
			} while ((1<<new_order) <= diff);
			new_order--;

			change_bit(first->map_nr >> (new_order+1), (free_area+new_order)->fa_map);
			add_mem_queue(free_area+new_order, new_order, first);
			first += (1<<new_order);
		}
	

		/* Shrink the RHS */
		diff = (last_node-1)->map_nr - first->map_nr;	/* Note: first==ret */
		while (diff) {
			new_order = 0;
			do {
				new_order++;
			} while (diff >= ((1<<new_order)));
			new_order--;
			last_node -= (1<<new_order);
			diff -= (1<<new_order);
			change_bit(last_node->map_nr >> (new_order+1), (free_area+new_order)->fa_map);
			add_mem_queue(free_area+new_order, new_order, last_node);
		}
	}
	goto finished;
}

unsigned long
get_coloured_page(unsigned int *counter)
{
	unsigned long		flags;

	if (in_interrupt())
		goto interrupt;

repeat:
	spin_lock_irqsave(&page_alloc_lock, flags);

	if (nr_free_pages > min_free_pages) {
		struct page	*page;

		/* Be _very_ careful with this magic prime.  It must
		 * work it's way through the entire set of colors
		 * perfectly given any L2_COLOR_NUM value, 2039
		 * has that very property.
		 */
		*counter = (*counter+2039) & (L2_COLOUR_NUM-1);
		page = rmqueue_colour(*counter);
		spin_unlock_irqrestore(&page_alloc_lock, flags);
		if (page)
			return page_address(page);
		goto repeat;
	}

	/* Forget the coloring, we're low on memory. */
	spin_unlock_irqrestore(&page_alloc_lock, flags);

	return __get_free_pages(GFP_KERNEL, 0, 0);

interrupt:
	printk("gcp called nonatomically from interrupt %p\n",
		__builtin_return_address(0));
	return 0;
}
#endif	/* L2_CACHE_COLOURING */

unsigned long
__get_free_pages(int priority, unsigned long order, int dma)
{
	unsigned long flags;
	int reserved_pages;

	if (order >= NR_MEM_LISTS)
		return 0;

	if (in_interrupt() && priority != GFP_ATOMIC) {
		static int count = 0;
		if (++count < 5) {
			printk("gfp called nonatomically from interrupt %p\n",
				__builtin_return_address(0));
			priority = GFP_ATOMIC;
		}
	}

	reserved_pages = 5;
	if (priority != GFP_NFS)
		reserved_pages = min_free_pages;
repeat:
	spin_lock_irqsave(&page_alloc_lock, flags);
	if ((priority==GFP_ATOMIC) || nr_free_pages > reserved_pages) {
		struct page	*page;

		page = rmqueue(order, dma);
		spin_unlock_irqrestore(&page_alloc_lock, flags);
		if (page)
			return page_address(page);
		if(priority != GFP_ATOMIC)
			goto try_to_free;
		return 0;
	}
	spin_unlock_irqrestore(&page_alloc_lock, flags);

try_to_free:
	if (priority != GFP_BUFFER && try_to_free_page(priority, dma, 1))
		goto repeat;
	return 0;
}

/*
 * Show free area list (used inside shift_scroll-lock stuff)
 * We also calculate the percentage fragmentation. We do this by counting the
 * memory on each free list with the exception of the first item on the list.
 */
void
show_free_areas(void)
{
 	unsigned long order, flags;
 	unsigned long total = 0;

	printk("Free pages:      %6dkB\n ( ",nr_free_pages<<(PAGE_SHIFT-10));
	spin_lock_irqsave(&page_alloc_lock, flags);
 	for (order=0 ; order < NR_MEM_LISTS; order++) {
		struct page * tmp;
		unsigned long nr = 0;
		for (tmp = free_area[order].fa_first;
		     tmp != memory_dummy;
		     tmp = tmp->next)
			nr++;
		total += nr * ((PAGE_SIZE>>10) << order);
		printk("%lu*%lukB ", nr, (unsigned long)((PAGE_SIZE>>10) << order));
	}
	spin_unlock_irqrestore(&page_alloc_lock, flags);
	printk("= %lukB)\n", total);
#ifdef SWAP_CACHE_INFO
	show_swap_cache_info();
#endif	
}

int
get_colourinfo(char *buf)
{
#if	defined(L2_CACHE_COLOURING)
	return sprintf(buf, "cache-colour: %d\n", L2_COLOUR_NUM);
#else
	return sprintf(buf, "cache-colour: none\n");
#endif	/* L2_CACHE_COLOURING */
}

#define LONG_ALIGN(x) (((x)+(sizeof(long))-1)&~((sizeof(long))-1))

/*
 * set up the free-area data structures:
 *   - mark all pages reserved
 *   - mark all memory queues empty
 *   - clear the memory bitmaps
 */
__initfunc(unsigned long free_area_init(unsigned long start_mem, unsigned long end_mem))
{
	mem_map_t * p;
	unsigned long mask = PAGE_MASK;
	int i;

	/*
	 * select nr of pages we try to keep free for important stuff
	 * with a minimum of 48 pages. This is totally arbitrary
	 */
	i = (end_mem - PAGE_OFFSET) >> (PAGE_SHIFT+7);
	if (i < 48)
		i = 48;
	min_free_pages = i;
	free_pages_low = i + (i>>1);
	free_pages_high = i + i;
	mem_map = (mem_map_t *) LONG_ALIGN(start_mem);
	p = mem_map + MAP_NR(end_mem);
	start_mem = LONG_ALIGN((unsigned long) p);
	memset(mem_map, 0, start_mem - (unsigned long) mem_map);
	do {
		--p;
		atomic_set(&p->count, 0);
		p->flags = (1 << PG_DMA) | (1 << PG_reserved);
		p->map_nr = p - mem_map;
	} while (p > mem_map);

	init_dummy_page();

	for (i = 0 ; i < NR_MEM_LISTS ; i++) {
		unsigned long bitmap_size;
		init_mem_queue(free_area+i);
		mask += mask;
		end_mem = (end_mem + ~mask) & mask;
		bitmap_size = (end_mem - PAGE_OFFSET) >> (PAGE_SHIFT + i);
		bitmap_size = (bitmap_size + 7) >> 3;
		bitmap_size = LONG_ALIGN(bitmap_size);
		free_area[i].fa_map = (unsigned int *) start_mem;
		memset((void *) start_mem, 0, bitmap_size);
		start_mem += bitmap_size;
	}
	return start_mem;
}

/*
 * The tests may look silly, but it essentially makes sure that
 * no other process did a swap-in on us just as we were waiting.
 *
 * Also, don't bother to add to the swap cache if this page-in
 * was due to a write access.
 */
void
swap_in(struct task_struct * tsk, struct vm_area_struct * vma,
	pte_t * page_table, unsigned long entry, int write_access)
{
	unsigned long page;

	page = get_coloured_page(&anonpage_colour_counter);

	if (pte_val(*page_table) != entry) {
		free_page(page);
		return;
	}
	if (!page) {
		set_pte(page_table, BAD_PAGE);
		swap_free(entry);
		oom(tsk);
		return;
	}
	read_swap_page(entry, (char *) page);
	if (pte_val(*page_table) != entry) {
		free_page(page);
		return;
	}
	vma->vm_mm->rss++;
	tsk->maj_flt++;
	if (!write_access && add_to_swap_cache(&mem_map[MAP_NR(page)], entry)) {
		/* keep swap page allocated for the moment (swap cache) */
		set_pte(page_table, mk_pte(page, vma->vm_page_prot));
		return;
	}
	set_pte(page_table, pte_mkwrite(pte_mkdirty(mk_pte(page, vma->vm_page_prot))));
  	swap_free(entry);
  	return;
}
