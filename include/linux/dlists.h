#ifndef DLISTS_H
#define DLISTS_H
/*
 * include/linux/dlists.h - macros for double linked lists
 *
 * Copyright (C) 1997, Thomas Schoebel-Theuer,
 * <schoebel@informatik.uni-stuttgart.de>.
 */

#ifdef DEBUG
#define __OPTIONAL(txt) txt
#else
#define __OPTIONAL(txt) /*nothing*/
#endif
/* dlists are cyclic ringlists, so the last element cannot be tested
 * for NULL. Use the following construct for traversing cyclic lists:
 * ptr = anchor;
 * if(ptr) do {
 *      ...
 *      ptr = ptr->{something}_{next,prev};
 * } while(ptr != anchor);
 * The effort here is paid off with much simpler inserts/removes.
 * Examples for usage of these macros can be found in fs/ninode.c.
 * To access the last element in constant time, simply use
 * anchor->{something}_prev.
 */

#define DEF_GENERIC_INSERT(CHANGE,TEST,PREFIX,NAME,TYPE,NEXT,PREV) \
static inline void PREFIX##NAME(TYPE ** anchor, TYPE * elem)\
{\
	TYPE * oldfirst = *anchor;\
	if(TEST && !oldfirst) {\
		elem->NEXT = elem->PREV = *anchor = elem;\
	} else {\
		TYPE * prev;\
		if(CHANGE)\
			*anchor = elem;\
		prev = oldfirst->PREV;\
		elem->NEXT = oldfirst;\
		oldfirst->PREV = elem;\
		elem->PREV = prev;\
		prev->NEXT = elem;\
	}\
}

/* insert_* is always at the first position */
#define DEF_INSERT(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(1,1,insert_,NAME,TYPE,NEXT,PREV)

/* append_* is always at the tail  */
#define DEF_APPEND(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(0,1,append_,NAME,TYPE,NEXT,PREV)


/* same, but always with non-empty lists */
#define DEF_NONEMPTY_INSERT(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(1,0,insert_nonempty_,NAME,TYPE,NEXT,PREV)

#define DEF_NONEMPTY_APPEND(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(0,0,append_nonempty_,NAME,TYPE,NEXT,PREV)


/* use this to insert _before_ oldelem somewhere in the middle of the list.
 * the list must not be empty, and oldelem must be already a member.*/
#define DEF_INSERT_MIDDLE(NAME,TYPE) \
static inline void insert_middle_##NAME(TYPE ** anchor, TYPE * oldelem, TYPE * elem)\
{\
	int status = (oldelem == *anchor);\
	insert_##NAME(&oldelem, elem);\
	if(status)\
		*anchor = oldelem;\
}

/* remove can be done with any element in the list */
#define DEF_REMOVE(NAME,TYPE,NEXT,PREV) \
static inline void remove_##NAME(TYPE ** anchor, TYPE * elem)\
{\
	TYPE * next = elem->NEXT;\
	if(next == elem) {\
		*anchor = NULL;\
	} else {\
		TYPE * prev = elem->PREV;\
		prev->NEXT = next;\
		next->PREV = prev;\
		__OPTIONAL(elem->NEXT = elem->PREV = NULL);/*leave this during debugging*/\
		if(*anchor == elem)\
			*anchor = next;\
	}\
}

/* remfirst removes the first element of the list; be sure it exists! */
#define DEF_REMFIRST(NAME,TYPE,NEXT,PREV) \
static inline TYPE * remfirst_##NAME(TYPE ** anchor)\
{\
	TYPE * elem = *anchor;\
	TYPE * next = elem->NEXT;\
	if(next == elem) {\
		*anchor = NULL;\
	} else {\
		TYPE * prev = elem->PREV;\
	        *anchor = next;\
		prev->NEXT = next;\
		next->PREV = prev;\
		__OPTIONAL(elem->NEXT = elem->PREV = NULL);/*leave this during debugging*/\
	}\
        return elem;\
}

/* same, but assume the _result list_ will we always nonempty */
#define DEF_NONEMPTY_REMFIRST(NAME,TYPE,NEXT,PREV) \
static inline TYPE * remfirst_nonempty_##NAME(TYPE ** anchor)\
{\
	TYPE * elem = *anchor;\
	TYPE * next = elem->NEXT;\
        TYPE * prev = elem->PREV;\
	*anchor = next;\
	prev->NEXT = next;\
	next->PREV = prev;\
	__OPTIONAL(elem->NEXT = elem->PREV = NULL);/*leave this during debugging*/\
        return elem;\
}


/* According to ideas from David S. Miller, here is a slightly
 * more efficient plug-in compatible version using non-cyclic lists,
 * but allowing neither backward traversals nor constant time access
 * to the last element.
 * Note that although the interface is the same, the PPREV pointer must be
 * declared doubly indirect and the test for end-of-list is different. */

/* as above, this inserts always at the head */
#define DEF_LIN_INSERT(NAME,TYPE,NEXT,PPREV) \
static inline void insert_##NAME(TYPE ** anchor, TYPE * elem)\
{\
	TYPE * first;\
	if((elem->NEXT = first = *anchor))\
		first->PPREV = &elem->NEXT;\
	*anchor = elem;\
	elem->PPREV = anchor;\
}

/* as above, this works with any list element */
#define DEF_LIN_REMOVE(NAME,TYPE,NEXT,PPREV) \
static inline void remove_##NAME(TYPE ** anchor, TYPE * elem)\
{\
	TYPE * pprev;\
	if((pprev = elem->PPREV)) {\
		TYPE * next;\
		if((next = elem->NEXT))\
			next->PPREV = pprev;\
		*pprev = next;\
		elem->PPREV = elem->NEXT = NULL; /*leave this for debugging*/\
	}\
}

/* This is yet another doubly linked list version with blind elements,
 * idea by Linus Torvalds, modified to be roughly interface compatible
 * by Thomas Schoebel-Theuer
 */

#define DEF_BLIND_STRUCTS(NAME,TYPE) \
\
struct NAME##_anchor {\
	TYPE * first;\
	TYPE * last;\
};\
\
struct NAME##_ptrs {\
	TYPE * next;\
	TYPE * prev;\
};

#define DEF_BLIND(NAME,TYPE,PTRS) \
\
static inline TYPE * blind_##NAME(struct NAME##_anchor * anchor)\
{\
	return (TYPE *)(((char*)anchor) - (unsigned long)&(((TYPE*)0)->PTRS.next));\
}\
\
static inline void init_##NAME##_anchor(struct NAME##_anchor * anchor)\
{\
	anchor->first = anchor->last = blind_##NAME(anchor);\
}\
\
static inline int NAME##_isempty(struct NAME##_anchor * anchor)\
{\
	return anchor->first == anchor->last;\
}\
\
static inline void insert_##NAME(struct NAME##_anchor * anchor, TYPE * elem)\
{\
	TYPE * next = anchor->first;\
	TYPE * prev = next->PTRS.prev;\
	elem->PTRS.next = next;\
	elem->PTRS.prev = prev;\
	next->PTRS.prev = elem;\
	prev->PTRS.next = elem;\
}\
\
static inline void insert_at_##NAME(TYPE * next, TYPE * elem)\
{\
	TYPE * prev = next->PTRS.prev;\
	elem->PTRS.next = next;\
	elem->PTRS.prev = prev;\
	next->PTRS.prev = elem;\
	prev->PTRS.next = elem;\
}\
\
static inline void insert_after_##NAME(TYPE * prev, TYPE * elem)\
{\
	TYPE * next = prev->PTRS.next;\
	elem->PTRS.next = next;\
	elem->PTRS.prev = prev;\
	next->PTRS.prev = elem;\
	prev->PTRS.next = elem;\
}\
\
static inline void insert_sublist_at_##NAME(TYPE * next, TYPE * first, TYPE * last)\
{\
	TYPE * prev = next->PTRS.prev;\
	last->PTRS.next = next;\
	first->PTRS.prev = prev;\
	next->PTRS.prev = last;\
	prev->PTRS.next = first;\
}\
\
static inline void append_##NAME(struct NAME##_anchor * anchor, TYPE * elem)\
{\
	TYPE * prev = anchor->last;\
	TYPE * next = prev->PTRS.next;\
	elem->PTRS.next = next;\
	elem->PTRS.prev = prev;\
	next->PTRS.prev = elem;\
	prev->PTRS.next = elem;\
}\
\
static inline void remove_##NAME(TYPE * elem)\
{\
	TYPE * next = elem->PTRS.next;\
	TYPE * prev = elem->PTRS.prev;\
	next->PTRS.prev = prev;\
	prev->PTRS.next = next;\
}\
\
static inline void remove_sublist_##NAME(TYPE * first, TYPE * last)\
{\
	TYPE * next = last->PTRS.next;\
	TYPE * prev = first->PTRS.prev;\
	next->PTRS.prev = prev;\
	prev->PTRS.next = next;\
}

#endif
