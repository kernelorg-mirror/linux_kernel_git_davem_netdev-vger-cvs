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

#define DEF_HASH_FUZZY(LINKAGE,OPTIMIZE,NAME,HASHSIZE,TYPE,PTRS,KEYTYPE,KEY,KEYCMP,KEYEQ,HASHFN)\
                                                                              \
LINKAGE void insert_##NAME##_hash(struct NAME##_table * tbl, TYPE * elem)     \
{                                                                             \
	int ix = HASHFN(elem->KEY);                                           \
	TYPE ** base = &tbl->hashtable[ix];                                   \
	TYPE * ptr = *base;                                                   \
	TYPE * prev = NULL;                                                   \
                                                                              \
	tbl->nr_entries++;                                                    \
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
        if(OPTIMIZE) {                                                        \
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
        if(OPTIMIZE && elem == tbl->ins_pos)                                  \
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
        if(OPTIMIZE && elem == tbl->find_pos)                                 \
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
	int ix = hashfn(pos);                                                 \
	TYPE * ptr = tbl->hashtable[ix];                                      \
	while(ptr && KEYCMP(ptr->KEY, pos))                                   \
		ptr = ptr->PTRS.next_hash;                                    \
	if(ptr && !KEYEQ(ptr->KEY, pos))                                      \
		ptr = NULL;                                                   \
	return ptr;                                                           \
}                                                                             \
                                                                              \
LINKAGE TYPE * find_##NAME##_hash_fuzzy(struct NAME##_table * tbl, KEYTYPE pos)\
{                                                                             \
	TYPE * ptr;                                                           \
	TYPE * next;                                                          \
                                                                              \
	ptr = tbl->sorted_list;                                               \
	if(!ptr || KEYCMP(pos, ptr->KEY))                                     \
		return NULL;                                                  \
                                                                              \
        if(OPTIMIZE && tbl->find_pos && KEYCMP(tbl->find_pos->KEY, pos)) {    \
		ptr = tbl->find_pos;                                          \
	} else {                                                              \
	        int ix = HASHFN(pos);                                         \
	        int offset = HASHSIZE;                                        \
	        do {                                                          \
		        offset >>= 1;                                         \
		        next = tbl->hashtable[(ix+offset) & ((HASHSIZE)-1)];  \
		        if(next && KEYCMP(ptr->KEY, next->KEY) &&             \
                          (KEYCMP(next->KEY, pos) || KEYEQ(next->KEY, pos)))  \
			        ptr = next;                                   \
	        } while(offset);                                              \
        }                                                                     \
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
	        if(OPTIMIZE)                                                  \
			tbl->find_pos = ptr;                                  \
		return ptr;                                                   \
	}                                                                     \
	return NULL;                                                          \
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
