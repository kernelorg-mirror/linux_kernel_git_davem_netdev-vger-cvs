/*
 * include/linux/ghash.h -- generic hashing with fuzzy retrieval
 *
 * (C) 1997 Thomas Schoebel-Theuer
 *
 * The algorithms implemented here seem to be a completely new invention,
 * and I'll publish the fundamentals in a paper.
 */

#ifndef _GHASH_H
#define _GHASH_H

#include <linux/dlists.h>

/* New implementation */

#define DEF_FUZZY_STRUCTS(NAME,HASHSIZE,TYPE,KEYTYPE) \
                                                                              \
DEF_DLIST_LINK(NAME##_hash)                                                   \
DEF_DLIST_LINK(NAME##_sort)                                                   \
                                                                              \
struct NAME##_ptrs {                                                          \
        KEYTYPE key;                                                          \
	struct NAME##_hash_link hashlink;                                     \
	struct NAME##_sort_link sortlink;                                     \
};                                                                            \
                                                                              \
/* this is only used to save space in the hash anchors... */                  \
struct NAME##_hashinfo {                                                      \
        KEYTYPE key;                                                          \
	struct NAME##_hash_link hashlink;                                     \
};                                                                            \
                                                                              \
struct NAME##_table {                                                         \
	struct NAME##_hashinfo hashtable[HASHSIZE];                           \
	struct NAME##_ptrs sort_list;                                         \
	struct NAME##_ptrs max_elem;                                          \
	struct NAME##_ptrs * query_pos;                                       \
	struct NAME##_ptrs * find_pos;                                        \
};

#define DEF_FUZZY(LINKAGE,OPT_IN,OPT_OUT,NAME,HASHSIZE,TYPE,PTRS,KEYTYPE,KEYCMP,HASHFN,KEYINIT_MIN,KEYINIT_MAX,SEARCH_SIZE)\
                                                                              \
DEF_DLIST(NAME##_hash,struct NAME##_ptrs,hashlink,DEL_SAFE_REMOVE)            \
DEF_DLIST(NAME##_sort,struct NAME##_ptrs,sortlink,DEL_SAFE_REMOVE)            \
                                                                              \
extern inline TYPE * __##NAME##_base(struct NAME##_ptrs * ptr)                \
{                                                                             \
	return (TYPE *)(((char*)ptr) -                                        \
			(unsigned long)&(((TYPE*)0)->PTRS));                  \
}                                                                             \
                                                                              \
LINKAGE void init_##NAME##_hash(struct NAME##_table * ini)                    \
{                                                                             \
	int i;                                                                \
        KEYINIT_MAX(ini->max_elem.key);                                       \
	NAME##_hash_init(&ini->max_elem.hashlink);                            \
	NAME##_sort_init(&ini->max_elem.sortlink);                            \
        KEYINIT_MIN(ini->sort_list.key);                                      \
	NAME##_hash_init(&ini->sort_list.hashlink);                           \
	NAME##_hash_insert2(&ini->sort_list.hashlink,                         \
			    &ini->max_elem.hashlink);                         \
	NAME##_sort_init(&ini->sort_list.sortlink);                           \
	NAME##_sort_insert2(&ini->sort_list.sortlink,                         \
			    &ini->max_elem.sortlink);                         \
	ini->query_pos = &ini->sort_list;                                     \
	ini->find_pos = &ini->sort_list;                                      \
	for(i = 0; i < HASHSIZE; i++) {                                       \
		KEYINIT_MIN(ini->hashtable[i].key);                           \
		NAME##_hash_init(&ini->hashtable[i].hashlink);                \
		NAME##_hash_insert2(&ini->hashtable[i].hashlink,              \
				   &ini->max_elem.hashlink);                  \
	}                                                                     \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash(struct NAME##_table * tbl, KEYTYPE pos)     \
{                                                                             \
	int ix = HASHFN(pos);                                                 \
	struct NAME##_ptrs * ptr;                                             \
        ptr = NAME##_hash_base(tbl->hashtable[ix].hashlink.next);             \
	while(KEYCMP(ptr->key, pos))                                          \
		ptr = NAME##_hash_base(ptr->hashlink.next);                   \
	if(ptr == &tbl->max_elem || KEYCMP(pos, ptr->key))                    \
		return NULL;                                                  \
	return __##NAME##_base(ptr);                                          \
}                                                                             \
                                                                              \
extern inline struct NAME##_ptrs *                                            \
__##NAME##_table(struct NAME##_table * tbl, struct NAME##_ptrs * ptr,         \
		KEYTYPE pos, int ix)                                          \
{                                                                             \
	int offset = (SEARCH_SIZE) << 1;                                      \
	struct NAME##_ptrs * next;                                            \
	do {                                                                  \
                int i;                                                        \
	        offset >>= 1;                                                 \
                i = (ix+offset) & ((HASHSIZE)-1);                             \
		next = NAME##_hash_base(tbl->hashtable[i].hashlink.next);     \
		if(KEYCMP(next->key, pos) && KEYCMP(ptr->key, next->key))     \
		        ptr = next;                                           \
	} while(offset);                                                      \
        return ptr;                                                           \
}                                                                             \
                                                                              \
extern inline struct NAME##_ptrs *                                            \
__##NAME##_find(struct NAME##_ptrs * ptr, KEYTYPE pos)                        \
{                                                                             \
	struct NAME##_ptrs * next;                                            \
	for(;;) {                                                             \
		next = NAME##_hash_base(ptr->hashlink.next);                  \
		if(KEYCMP(next->key, pos)) {                                  \
			ptr = next;                                           \
			continue;                                             \
		}                                                             \
		next = NAME##_sort_base(ptr->sortlink.next);                  \
		if(KEYCMP(next->key, pos)) {                                  \
			ptr = next;                                           \
			continue;                                             \
		}                                                             \
		return ptr;                                                   \
	}                                                                     \
}                                                                             \
                                                                              \
extern inline struct NAME##_ptrs *                                            \
__find_##NAME##_fuzzy(struct NAME##_table * tbl, KEYTYPE pos)                 \
{                                                                             \
	struct NAME##_ptrs * ptr;                                             \
        int ix;                                                               \
                                                                              \
        ptr = &tbl->sort_list;                                                \
        if(OPT_OUT && KEYCMP(tbl->find_pos->key, pos)) {                      \
		ptr = tbl->find_pos;                                          \
                if(KEYCMP(pos, NAME##_sort_base(ptr->sortlink.next)->key)) {  \
			return ptr;                                           \
		}                                                             \
	}                                                                     \
                                                                              \
        ix = HASHFN(pos);                                                     \
        ptr = __##NAME##_table(tbl, ptr, pos, ix);                            \
        ptr = __##NAME##_find(ptr, pos);                                      \
        if(OPT_OUT)                                                           \
		tbl->find_pos = ptr;                                          \
        return ptr;                                                           \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_fuzzy(struct NAME##_table * tbl, KEYTYPE pos,    \
				   int greater)                               \
{                                                                             \
	struct NAME##_ptrs * ptr;                                             \
                                                                              \
        ptr = __find_##NAME##_fuzzy(tbl, pos);                                \
        if(greater) {                                                         \
		ptr = NAME##_sort_base(ptr->sortlink.next);                   \
		if(ptr == &tbl->max_elem)                                     \
			return NULL;                                          \
	} else {                                                              \
		if(ptr == &tbl->sort_list)                                    \
			return NULL;                                          \
	}                                                                     \
	return __##NAME##_base(ptr);                                          \
}                                                                             \
                                                                              \
LINKAGE void insert_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix;                                                               \
	struct NAME##_ptrs * ptr;                                             \
	struct NAME##_ptrs * next;                                            \
                                                                              \
        ptr = &tbl->sort_list;                                                \
        if(OPT_IN && KEYCMP(tbl->query_pos->key, elem->PTRS.key))             \
		ptr = tbl->query_pos;                                         \
        next = NAME##_sort_base(ptr->sortlink.next);                          \
        if(KEYCMP(next->key, elem->PTRS.key)) {                               \
                ptr = __##NAME##_find(next, elem->PTRS.key);                  \
	}                                                                     \
	if(OPT_IN)                                                            \
		tbl->query_pos = ptr;                                         \
	NAME##_sort_insert(&ptr->sortlink, &elem->PTRS);                      \
                                                                              \
	ix = HASHFN(elem->PTRS.key);                                          \
        ptr = (struct NAME##_ptrs*) &tbl->hashtable[ix];                      \
        while(next = NAME##_hash_base(ptr->hashlink.next),                    \
	      KEYCMP(next->key, elem->PTRS.key)) {                            \
		ptr = next;                                                   \
	}                                                                     \
	NAME##_hash_insert(&ptr->hashlink, &elem->PTRS);                      \
}                                                                             \
                                                                              \
LINKAGE void remove_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	if(OPT_OUT && tbl->find_pos == &elem->PTRS)                           \
		tbl->find_pos = NAME##_sort_base(elem->PTRS.sortlink.prev);   \
	if(OPT_IN && tbl->query_pos == &elem->PTRS)                           \
		tbl->query_pos = NAME##_sort_base(elem->PTRS.sortlink.prev);  \
	NAME##_hash_remove(&elem->PTRS.hashlink);                             \
	NAME##_sort_remove(&elem->PTRS.sortlink);                             \
}	

/*****************************************************************************/

/* Old implementation, to disappear somewhen */

/* HASHSIZE _must_ be a power of two!!! */

#define DEF_HASH_FUZZY_STRUCTS(NAME,HASHSIZE,TYPE)                            \
                                                                              \
struct NAME##_table {                                                         \
	TYPE * hashtable[HASHSIZE];                                           \
	TYPE * sorted_list;                                                   \
	TYPE * ins_pos;                                                       \
	TYPE * find_pos;                                                      \
	int nr_entries;                                                       \
};                                                                            \
                                                                              \
struct NAME##_ptrs {                                                          \
	TYPE * next_hash;                                                     \
	TYPE * prev_hash;                                                     \
	TYPE * next_sorted;                                                   \
	TYPE * prev_sorted;                                                   \
};

#define DEF_HASH_FUZZY(LINKAGE,OPT_IN,OPT_OUT,NAME,HASHSIZE,TYPE,PTRS,KEYTYPE,KEY,KEYCMP,HASHFN,SEARCH_SIZE)\
                                                                              \
LINKAGE void insert_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix = HASHFN(elem->KEY);                                           \
	TYPE ** base = &tbl->hashtable[ix];                                   \
	TYPE * ptr;                                                           \
	TYPE * prev = NULL;                                                   \
                                                                              \
	tbl->nr_entries++;                                                    \
        if(OPT_IN) {                                                          \
		if(tbl->ins_pos) {                                            \
			int i2 = HASHFN(tbl->ins_pos->KEY);                   \
			if(i2 == ix && KEYCMP(tbl->ins_pos->KEY, elem->KEY)) {\
				prev = tbl->ins_pos;                          \
				base = &prev->PTRS.next_hash;                 \
			}                                                     \
		}                                                             \
	}                                                                     \
	ptr = *base;                                                          \
	for(;;) {                                                             \
	        if(!ptr)                                                      \
			goto end_reached;                                     \
	        if(!KEYCMP(ptr->KEY, elem->KEY))                              \
			break;                                                \
		base = &ptr->PTRS.next_hash;                                  \
		prev = ptr;                                                   \
		ptr = *base;                                                  \
	}                                                                     \
	ptr->PTRS.prev_hash = elem;                                           \
 end_reached:                                                                 \
	elem->PTRS.next_hash = ptr;                                           \
	elem->PTRS.prev_hash = prev;                                          \
	*base = elem;                                                         \
                                                                              \
	if(!prev) {                                                           \
		ptr = tbl->sorted_list;                                       \
		prev = NULL;                                                  \
	} else {                                                              \
	        ptr = prev;                                                   \
		prev = ptr->PTRS.prev_sorted;                                 \
	}                                                                     \
        if(!ptr)                                                              \
		goto end_reached_sorted;                                      \
                                                                              \
        if(OPT_IN) {                                                          \
                if(tbl->ins_pos &&                                            \
                   KEYCMP(ptr->KEY, tbl->ins_pos->KEY) &&                     \
                   KEYCMP(tbl->ins_pos->KEY, elem->KEY)) {                    \
		        ptr = tbl->ins_pos;                                   \
		        prev = ptr->PTRS.prev_sorted;                         \
	        }                                                             \
                tbl->ins_pos = elem;                                          \
	}                                                                     \
                                                                              \
	for(;;) {                                                             \
		TYPE * next = ptr->PTRS.next_hash;                            \
		if(next && KEYCMP(next->KEY, elem->KEY)) {                    \
			prev = ptr;                                           \
			ptr = next;                                           \
		} else if(KEYCMP(ptr->KEY, elem->KEY)) {                      \
			prev = ptr;                                           \
			ptr = ptr->PTRS.next_sorted;                          \
		        if(!ptr)                                              \
				goto end_reached_sorted;                      \
		} else                                                        \
			break;                                                \
	}                                                                     \
	ptr->PTRS.prev_sorted = elem;                                         \
 end_reached_sorted:                                                          \
	elem->PTRS.next_sorted = ptr;                                         \
	elem->PTRS.prev_sorted = prev;                                        \
	if(prev) {                                                            \
		prev->PTRS.next_sorted = elem;                                \
	} else {                                                              \
		tbl->sorted_list = elem;                                      \
	}                                                                     \
}                                                                             \
                                                                              \
LINKAGE void remove_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	TYPE * next = elem->PTRS.next_hash;                                   \
	TYPE * prev = elem->PTRS.prev_hash;                                   \
                                                                              \
	tbl->nr_entries--;                                                    \
        if(OPT_IN && elem == tbl->ins_pos)                                    \
		tbl->ins_pos = prev;                                          \
	if(next)                                                              \
		next->PTRS.prev_hash = prev;                                  \
	if(prev)                                                              \
		prev->PTRS.next_hash = next;                                  \
	else {                                                                \
		int ix = HASHFN(elem->KEY);                                   \
		tbl->hashtable[ix] = next;                                    \
	}                                                                     \
                                                                              \
	next = elem->PTRS.next_sorted;                                        \
	prev = elem->PTRS.prev_sorted;                                        \
        if(OPT_OUT && elem == tbl->find_pos)                                  \
		tbl->find_pos = prev;                                         \
	if(next)                                                              \
		next->PTRS.prev_sorted = prev;                                \
	if(prev)                                                              \
		prev->PTRS.next_sorted = next;                                \
	else                                                                  \
		tbl->sorted_list = next;                                      \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash(struct NAME##_table * tbl, KEYTYPE pos)     \
{                                                                             \
	int ix = HASHFN(pos);                                                 \
	TYPE * ptr = tbl->hashtable[ix];                                      \
	while(ptr && KEYCMP(ptr->KEY, pos))                                   \
		ptr = ptr->PTRS.next_hash;                                    \
	if(ptr && KEYCMP(pos, ptr->KEY))                                      \
		ptr = NULL;                                                   \
	return ptr;                                                           \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash_fuzzy(struct NAME##_table * tbl, KEYTYPE pos)\
{                                                                             \
	TYPE * ptr;                                                           \
	TYPE * next;                                                          \
        int ix;                                                               \
        int offset;                                                           \
                                                                              \
	ptr = tbl->sorted_list;                                               \
	if(!ptr || !KEYCMP(ptr->KEY, pos))                                    \
		return NULL;                                                  \
                                                                              \
        if(OPT_OUT && tbl->find_pos && KEYCMP(tbl->find_pos->KEY, pos))       \
		ptr = tbl->find_pos;                                          \
        ix = HASHFN(pos);                                                     \
	offset = SEARCH_SIZE > HASHSIZE ? HASHSIZE : SEARCH_SIZE;             \
	do {                                                                  \
	        offset >>= 1;                                                 \
		next = tbl->hashtable[(ix+offset) & ((HASHSIZE)-1)];          \
		if(next && KEYCMP(ptr->KEY, next->KEY) &&                     \
                   KEYCMP(next->KEY, pos))                                    \
		        ptr = next;                                           \
	} while(offset);                                                      \
                                                                              \
	for(;;) {                                                             \
		next = ptr->PTRS.next_hash;                                   \
		if(next) {                                                    \
			if(KEYCMP(next->KEY, pos)) {                          \
				ptr = next;                                   \
				continue;                                     \
			}                                                     \
		}                                                             \
		next = ptr->PTRS.next_sorted;                                 \
		if(next && KEYCMP(next->KEY, pos)) {                          \
			ptr = next;                                           \
			continue;                                             \
		}                                                             \
	        if(OPT_OUT)                                                   \
			tbl->find_pos = ptr;                                  \
		return ptr;                                                   \
	}                                                                     \
}

/*************************************************************************/

/* This version is without fuzzy retrieval and is therefore generally
 * faster
 */
#define DEF_HASH_STRUCTS(NAME,HASHSIZE,TYPE)                                  \
                                                                              \
struct NAME##_table {                                                         \
	TYPE * hashtable[HASHSIZE];                                           \
	int nr_entries;                                                       \
};                                                                            \
                                                                              \
struct NAME##_ptrs {                                                          \
	TYPE * next_hash;                                                     \
	TYPE * prev_hash;                                                     \
};

#define DEF_HASH(LINKAGE,NAME,TYPE,PTRS,KEYTYPE,KEY,KEYEQ,HASHFN)             \
                                                                              \
DEF_INSERT(NAME,TYPE,PTRS.next_hash,PTRS.prev_hash)                           \
                                                                              \
LINKAGE void insert_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix = HASHFN(elem->KEY);                                           \
	TYPE ** base = tbl->hashtable + ix;                                   \
                                                                              \
	tbl->nr_entries++;                                                    \
        insert_##NAME(base, elem);                                            \
}                                                                             \
                                                                              \
DEF_REMOVE(NAME,TYPE,PTRS.next_hash,PTRS.prev_hash)                           \
                                                                              \
LINKAGE void remove_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix = HASHFN(elem->KEY);                                           \
	TYPE ** base = tbl->hashtable + ix;                                   \
                                                                              \
	tbl->nr_entries--;                                                    \
        remove_##NAME(base, elem);                                            \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash(struct NAME##_table * tbl, KEYTYPE pos)     \
{                                                                             \
	int ix = HASHFN(pos);                                                 \
	TYPE * ptr = tbl->hashtable[ix];                                      \
        if(ptr) {                                                             \
		TYPE * stop = ptr;                                            \
		do {                                                          \
			if(KEYEQ(ptr->KEY, pos))                              \
				return ptr;                                   \
			ptr = ptr->PTRS.next_hash;                            \
		} while(ptr != stop);                                         \
	}                                                                     \
	return NULL;                                                          \
}

/*************************************************************************/

/* This version may be even faster, but uses doubled space in the
 * hashtable due to blind elements. For large hashtables with low
 * collisions, the former version may be faster due to lower cache
 * pollution, otherwise this version should be faster. 
 * Try it out ;-)
 * Note: while inserts and deletes are faster in this verswion,
 * lookups are generally faster in the first version due to caching
 * effects, so use the former one if lookups dominate over inserts
 * and deletes.
 */
#define DEF_BLIND_HASH_STRUCTS(NAME,HASHSIZE,TYPE)                            \
                                                                              \
DEF_DLIST_LINK(NAME)                                                          \
                                                                              \
struct NAME##_table {                                                         \
	NAME##_anchor hashtable[HASHSIZE];                                    \
	int nr_entries;                                                       \
};

#define DEF_BLIND_HASH(LINKAGE,NAME,HASHSIZE,TYPE,PTRS,KEYTYPE,KEY,KEYEQ,HASHFN)\
                                                                              \
DEF_DLIST(NAME,TYPE,PTRS)                                                     \
                                                                              \
LINKAGE void init_##NAME##_hash(struct NAME##_table * tbl)                    \
{                                                                             \
	int i;                                                                \
	for(i = 0; i < HASHSIZE; i++) {                                       \
		NAME##_init(&tbl->hashtable[i]);                              \
	}                                                                     \
}                                                                             \
                                                                              \
LINKAGE void insert_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix = HASHFN(elem->KEY);                                           \
	NAME##_anchor * base = tbl->hashtable + ix;                           \
                                                                              \
	tbl->nr_entries++;                                                    \
        NAME##_insert(base, elem);                                            \
}                                                                             \
                                                                              \
LINKAGE void remove_##NAME##_hash(TYPE * elem)                                \
{                                                                             \
	tbl->nr_entries--;                                                    \
        remove_##NAME(&elem->PTRS);                                           \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash(struct NAME##_table * tbl, KEYTYPE pos)     \
{                                                                             \
	int ix = HASHFN(pos);                                                 \
	NAME##_anchor * base = tbl->hashtable + ix;                           \
	NAME##_anchor * ptr = base->next;                                     \
	while(ptr != base) {                                                  \
        	TYPE * elem = NAME##_base(ptr);                               \
		if(KEYCMP(elem->KEY, pos))                                    \
			return elem;                                          \
		ptr = ptr->PTRS.next;                                         \
	}                                                                     \
	return NULL;                                                          \
}

#endif
