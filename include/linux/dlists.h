#ifndef DLISTS_H
#define DLISTS_H
/*
 * include/linux/dlists.h - macros for double linked lists
 *
 * Copyright (C) 1997, Thomas Schoebel-Theuer,
 * <schoebel@informatik.uni-stuttgart.de>.
 */

/* Due to better performance of Linus' idea for the if-less dlists
 * with blind elements, I highly recommend to use the last version in this
 * file where possible.
 *
 * However, Linus' lists use two pointers in the blind element anchors,
 * while my casuistic version uses only one normal pointer.
 * There are cases where lots of list heads would waste space and even
 * worsen performance, such as in large arrays of lists (e.g. hash tables
 * consisting of collision lists), especially if such lists tend to have
 * less members (or even tend to be empty very often).
 * It has shown that doubling the working set of the processor cache
 * by using two pointers in the anchors is often more performance critical
 * than the overhead for the ifs in the first version of dlists.
 */

/****************************************************************************/

/* First dlist version:
 * dlists are cyclic ringlists, so the last element cannot be tested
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

#define DEF_GENERIC_INSERT(CHANGE,PREFIX,NAME,TYPE,NEXT,PREV) \
static inline void PREFIX##NAME(TYPE ** anchor, TYPE * elem)\
{\
	TYPE * oldfirst = *anchor;\
	if(!oldfirst) {\
		elem->NEXT = elem->PREV = *anchor = elem;\
	} else {\
		elem->PREV = oldfirst->PREV;\
		elem->NEXT = oldfirst;\
		oldfirst->PREV->NEXT = elem;\
		oldfirst->PREV = elem;\
		if(CHANGE)\
			*anchor = elem;\
	}\
}

/* insert_* is always at the first position */
#define DEF_INSERT(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(1,insert_,NAME,TYPE,NEXT,PREV)

/* append_* is always at the tail  */
#define DEF_APPEND(NAME,TYPE,NEXT,PREV) \
                   DEF_GENERIC_INSERT(0,append_,NAME,TYPE,NEXT,PREV)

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
		elem->NEXT = elem->PREV = NULL;/*leave this during debugging*/\
		if(*anchor == elem)\
			*anchor = next;\
	}\
}


/****************************************************************************/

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


/****************************************************************************/

/* This is yet another doubly linked list version with blind elements,
 * idea by Linus Torvalds, modified to be roughly interface compatible
 * by Thomas Schoebel-Theuer. It should have the same performance than
 * Linus' lists (well, there's a theoretical difference that should be
 * neglectible :-), and it should provide the same functionality,
 * but provide better type safety and catch more programming errors.
 */

/* The MODE for *_remove() influences performance and the permissible
 * operations:
 */
#define DEL_FAST        0 /* Fast, but _removed element_ is neither indicated
			   * by *_empty(), nor must you try to remove it a
			   * second time. The anchor, however, can be tested
			   * with *_emty(). */

#define DEL_DEBUG       1 /* After removal, *_empty() will be correct on both
			   * the anchor and the removed element.
			   * Removing an already removed element will
			   * intentionally lead to a NULL pointer dereference
			   * to aid debugging. */

#define DEL_SAFE_REMOVE 2 /* You may call *_remove() even if it is
			   * already removed. */

/* In contrast to the above variants, the *_links are used for _both_
 * list anchors and links. Because of this, you can use *_insert() at 
 * any list position (not only the anchor), and test any element for
 * inclusion in a list by using *_empty().
 */
#define DEF_DLIST_LINK(NAME)                                                  \
                                                                              \
typedef struct NAME##_link {                                                  \
	struct NAME##_link * next; /* or first */                             \
	struct NAME##_link * prev; /* or last */                              \
} NAME##_link;                                                                \
                                                                              \
/* The *_anchor alias is not meant for type checking, but rather for          \
 * _documentation_ of the _default_ purpose of a declaration / argument.      \
 */                                                                           \
typedef NAME##_link NAME##_anchor;

/* Be sure to use the same NAME in both macros (with different NAMEs for
 * multiple list instances even in the same base TYPE).
 * You will get type safety for different list instances as well as
 * at the conversion to the base type via the NAME_base() function.
 */
#define DEF_DLIST(NAME,TYPE,LINK,MODE)                                        \
                                                                              \
extern inline TYPE * NAME##_base(NAME##_link * anchor)                        \
{                                                                             \
	return (TYPE *)(((char*)anchor) -                                     \
			(unsigned long)&(((TYPE*)0)->LINK.next));             \
}                                                                             \
                                                                              \
/* Use this always for the blind element (anchor), not neccessarily for       \
 * the list elements if you don't use DEL_SAFE_REMOVE, and if the links       \
 * are zeroed instead.                                                        \
 */                                                                           \
extern inline void NAME##_init(NAME##_anchor * anchor)                        \
{                                                                             \
	anchor->prev = anchor->next = anchor;                                 \
}                                                                             \
                                                                              \
/* Here the elem is supplied as base type, for better type checking and       \
 * to prevent inserting blind elements... */                                  \
extern inline void NAME##_insert(NAME##_anchor * anchor, TYPE * elem)         \
{                                                                             \
	NAME##_link * next = anchor->next;                                    \
	next->prev = anchor->next = &elem->LINK;                              \
	elem->LINK.next = next;                                               \
	elem->LINK.prev = anchor;                                             \
}                                                                             \
                                                                              \
extern inline void NAME##_insert2(NAME##_anchor * anchor, NAME##_link * elem) \
{                                                                             \
	NAME##_link * next = anchor->next;                                    \
	next->prev = anchor->next = elem;                                     \
	elem->next = next;                                                    \
	elem->prev = anchor;                                                  \
}                                                                             \
                                                                              \
/* *_append() is in reality a *prepend* before the anchor */                  \
extern inline void NAME##_append(NAME##_anchor * anchor, TYPE * elem)         \
{                                                                             \
	NAME##_link * prev = anchor->prev;                                    \
	prev->next = anchor->prev = &elem->LINK;                              \
	elem->LINK.prev = prev;                                               \
	elem->LINK.next = anchor;                                             \
}                                                                             \
                                                                              \
extern inline void NAME##_append2(NAME##_anchor * anchor, NAME##_link * elem) \
{                                                                             \
	NAME##_link * prev = anchor->prev;                                    \
	prev->next = anchor->prev = elem;                                     \
	elem->prev = prev;                                                    \
	elem->next = anchor;                                                  \
}                                                                             \
                                                                              \
/* this need not be type safe */                                              \
extern inline void NAME##_remove(NAME##_link * elem)                          \
{                                                                             \
	NAME##_link * next = elem->next;                                      \
	NAME##_link * prev = elem->prev;                                      \
	next->prev = prev;                                                    \
	prev->next = next;                                                    \
        if(MODE == DEL_DEBUG)                                                 \
		elem->prev = elem->next = NULL;                               \
        else if(MODE == DEL_SAFE_REMOVE)                                      \
		elem->prev = elem->next = elem;                               \
}                                                                             \
                                                                              \
extern inline void NAME##_split(NAME##_link * first, NAME##_link * last)      \
{                                                                             \
	NAME##_link * next = last->next;                                      \
	NAME##_link * prev = first->prev;                                     \
	next->prev = prev;                                                    \
	prev->next = next;                                                    \
        last->next = first;                                                   \
	first->prev = last;                                                   \
}                                                                             \
                                                                              \
extern inline void NAME##_merge(NAME##_anchor * result,                       \
				NAME##_link * first, NAME##_link * last)      \
{                                                                             \
	NAME##_link * next = result->next;                                    \
	next->prev = last;                                                    \
	result->next = first;                                                 \
	last->next = next;                                                    \
	first->prev = result;                                                 \
}                                                                             \
                                                                              \
extern inline void NAME##_merge2(NAME##_link * first1, NAME##_link * last1,   \
				 NAME##_link * first2, NAME##_link * last2)   \
{                                                                             \
	last1->next = first2;                                                 \
	first2->prev = last1;                                                 \
	last2->next = first1;                                                 \
	first1->prev = last2;                                                 \
}                                                                             \
                                                                              \
extern inline int NAME##_empty(NAME##_anchor * anchor)                        \
{                                                                             \
        if(MODE == DEL_DEBUG)                                                 \
	        return !anchor->next || anchor->next == anchor;               \
        else                                                                  \
	        return anchor->next == anchor;                                \
}                                                                             \
                                                                              \
extern inline void NAME##_merge3(NAME##_anchor * result, NAME##_anchor * del) \
{                                                                             \
	NAME##_link * next = del->next;                                       \
	NAME##_link * prev = del->prev;                                       \
	NAME##_link * oldfirst;                                               \
        if(MODE == DEL_DEBUG)                                                 \
		del->prev = del->next = NULL;                                 \
        else if(MODE == DEL_SAFE_REMOVE)                                      \
		del->prev = del->next = del;                                  \
        oldfirst = result->next;                                              \
	result->next = next;                                                  \
	next->prev = result;                                                  \
	prev->next = oldfirst;                                                \
        oldfirst->prev = prev;                                                \
}

/* Use this for _static_ initization of links or anchors */
#define LINK_INIT(SELF)   {(SELF), (SELF)}

#endif
