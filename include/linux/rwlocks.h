/*
 * include/linux/rwlocks.h  -- MP-safe read/write locks
 *                             allowing concurrent reads 
 *
 * In contrast to include/asm/spinlocks.h, locks must not be used
 * by interrupt routines, because they may suspend the calling process.
 * They are intended for long-term locks, such as inode locks during
 * updates etc.
 *
 * (C) Copyright 1997 Thomas Schoebel-Theuer
 */

/* This header file defines the following for external use (all other
 * is internal only or for sophisticated hackers):
 *
 * struct rw_lcok {...}  
 *
 * void get_rw_lock(struct rw_lock * lock, int level) -- obtain the lock,
 *     use either RW_LOCK_READ or RW_LOCK_WRITE for the level 
 *
 * void put_rw_lock(struct rw_lock * lock, int level) -- release the lock,
 *      be sure to use the same level as in the previous get_rw_lock()
 *
 * void get_multiple_rw_locks(0, lock1, level1, lock2, level2[,...], NULL)
 *      -- supply a dummy 0 first, then a list of pointers to locks in
 *      alternation with the respective levels, and finalize the list
 *      with NULL. The locks will be aquired in one single
 *      atomar operation, to avoid deadlocks.
 */

#ifndef RWLOCKS_H
#define RWLOCKS_H

/* The idea is to code the compatibility table for read-write locks
 *
 *                  | r | w |
 *                --+---+---+
 *                r | + | - |
 *                --+---+---+
 *                w | - | - |
 *                --+---+---+
 *
 * into the TABLE parameter. By supplying other tables, you can easily
 * generate other types of locks. For example, an intensional lock
 * has 5 lock modes that can be encoded as a 5*5 table.
 */

#define MAX_DIMEN 5

#include <linux/config.h>
#include <linux/string.h>
#include <asm/atomic.h>

/* Please don't call these routines directly, they are here only
 * because they are used in inline code..
 */
extern void __optimized_busy_wait(atomic_t * mutex);
extern void _lock_wait(struct wait_queue ** wait, atomic_t * mutex);
extern void __get_all_mutex(va_list args);
extern void __put_all_mutex(va_list args);
extern void _lock_wait_all(struct wait_queue ** wait, atomic_t * mutex, va_list others);

extern inline void __get_mutex(atomic_t * mutex)
{
	if(!atomic_dec_and_test(mutex))
		__optimized_busy_wait(mutex);
}

/* This is intended for use in debugging solely, because it adds a lot
 * of overhead.
 */
#ifdef CONFIG_DEBUG_LOCKS
extern void __insert_lock_task(struct generic_lock * lock, int level);
#define INSERT_LOCK_TASK(LOCK,LEVEL) \
        __insert_lock_task((struct generic_lock *)LOCK, LEVEL)
extern void __remove_lock_task(struct generic_lock * lock, int level);
#define REMOVE_LOCK_TASK(LOCK,LEVEL) \
        __remove_lock_task((struct generic_lock *)LOCK, LEVEL)
#else
#define INSERT_LOCK_TASK(LOCK,LEVEL) /*empty*/
#define REMOVE_LOCK_TASK(LOCK,LEVEL) /*empty*/
#endif

/* I first implemented the table as a constant 2-dimensional array,
 * but I noticed that gcc does not recognize constant dereferences to
 * constant memory as a compile-time computable constant, resulting
 * in dead code. So I reimplemented it as bitvector. Sorry.
 */
#define GET_TABLE(DIMEN,TABLE,X,Y) ((TABLE) & (1<<((X)+(Y)*(DIMEN))))
#define INCLUDE_TABLE(DIMEN,TABLE,X,Y) ((TABLE)|(1<<((X)+(Y)*(DIMEN))))
#define SINCL(DIMEN,TABLE,X,Y) INCLUDE_TABLE(DIMEN,INCLUDE_TABLE(DIMEN,TABLE,X,Y),Y,X)

struct __lock_entry {
	struct wait_queue * wait;
	unsigned short count;
	char flag;
};

#define DEFINE_LOCK(NAME,DIMEN) \
struct NAME##_lock {\
	atomic_t  mutex;/* this must remain at the first position */\
	/* Note: I'd like to use semaphores instead, but currently they
	 * have no facility for disjunctive waits. Another alternative
	 * would be test-and-set or locked exchange reg<->mem operations,
	 * if they were available for all architectures. */\
	struct __lock_entry status[DIMEN];\
};\

DEFINE_LOCK(generic,MAX_DIMEN)

#define DEFINE_PUT_LOCK_PROTOTYPE(LINKAGE,NAME) \
LINKAGE \
void put_##NAME##_lock(struct NAME##_lock * lock, int level)

#define DEFINE_PUT_LOCK(LINKAGE,NAME,DIMEN) \
LINKAGE \
void put_##NAME##_lock(struct NAME##_lock * lock, int level)\
{\
	if(level>=DIMEN) {\
		printk("put_lock: bad level\n");\
		return;\
	}\
	REMOVE_LOCK_TASK(lock, level);\
	__get_mutex(&lock->mutex);\
	lock->status[level].count--;\
	if(lock->status[level].flag) {\
		lock->status[level].flag = 0;\
		wake_up(&lock->status[level].wait);\
	}\
	atomic_inc(&lock->mutex);\
}

DEFINE_PUT_LOCK_PROTOTYPE(extern,generic);

/* This looks ugly, but all table lookup tests can be completely optimized
 * away when inlining and level is constant.
 * Look at the assembler output if you don't believe it.
 */
#define UNROLLED_GET_LOOP(ival,DIMEN,TABLE) \
        ptr = &lock->status[ival];\
        if(ival<DIMEN && !GET_TABLE(DIMEN,TABLE,level,ival)\
	   && lock->status[ival].count)\
		goto sleep;

#define DEFINE_LOCKS_BASIC(LINKAGE,NAME,DIMEN,TABLE) \
DEFINE_LOCK(NAME,DIMEN) \
\
extern inline \
void init_##NAME##_lock(struct NAME##_lock * ini)\
{\
	memset((ini)->status, 0, sizeof(ini->status));\
	atomic_set(&((ini)->mutex), 1);\
}\
\
/*never call this directly, it is only here because I cannot hide it*/\
extern inline \
int __get_##NAME##_lock(struct NAME##_lock * lock, int level, va_list others)\
{\
	struct __lock_entry * ptr;\
again:\
	UNROLLED_GET_LOOP(0,DIMEN,TABLE);\
	UNROLLED_GET_LOOP(1,DIMEN,TABLE);\
	UNROLLED_GET_LOOP(2,DIMEN,TABLE);\
	UNROLLED_GET_LOOP(3,DIMEN,TABLE);\
	UNROLLED_GET_LOOP(4,DIMEN,TABLE); /* hope this is enough ;-) */\
	lock->status[level].count++;\
	atomic_inc(&lock->mutex);\
	return 0;\
sleep:\
        ptr->flag++;\
	if(others) {\
		_lock_wait_all(&ptr->wait, &lock->mutex, others);\
		return 1;\
	} else {\
		_lock_wait(&ptr->wait, &lock->mutex);\
		goto again;\
        }\
}\
\
LINKAGE \
void get_##NAME##_lock(struct NAME##_lock * lock, int level)\
{\
	if(level>=DIMEN) {/* this is normally optimized away */\
		printk("get_lock: bad level\n");\
		return;\
	}\
	INSERT_LOCK_TASK(lock, level);\
	__get_mutex(&lock->mutex);\
	__get_##NAME##_lock(lock, level, NULL);\
}\
DEFINE_PUT_LOCK(LINKAGE,NAME,DIMEN)

/* Get multiple locks simulanously in one single atomic operation.
 * Use this to solve the dining philosophers problem ;-)
 *
 * The first dummy argument is to make ANSI C happy. The other parameters
 * must alternate between pointers to the locks
 * and the respective locking level for each lock. The argument list
 * must end with a NULL pointer. 
 */
#define DEFINE_MULTIPLE_LOCKS(LINKAGE,NAME) \
LINKAGE \
void get_multiple_##NAME##_locks(int dummy, ...)\
{\
	va_list args;\
	va_list copy;\
retry:\
	va_start(args, dummy);\
	__get_all_mutex(args);\
	va_end(args);\
	va_start(args, dummy);\
	copy = args;\
	for(;;) {\
		struct NAME##_lock * lock = va_arg(args, void *);\
		int level;\
		if(!lock)\
			break;\
		level = va_arg(args, int);\
		if(__get_##NAME##_lock(lock, level, copy))\
			goto retry;\
	}\
	va_end(args);\
}

#define DEFINE_MULTIPLE_LOCKS_PROTOTYPE(NAME) \
extern void get_multiple_##NAME##_locks(int dummy, ...);

/* Note: Dijkstra's preferred solution for the dining philosophers problem
 * uses *one* global mutex. I did it not that way, because we may have
 * multiple independent tables which may be reorganized dynamically,
 * i.e. the participants of the party show up only in the moment of
 * a call to get_multiple_*_locks(). This is a generalisation of the
 * dining philosophers problem that has been called "Handwerker-Problem"
 * (handicrafters problem) in the less-known German dissertation
 * of Juern Juergens (1973), "Synchronisation paralleler Prozesse
 * anhand von Zustaenden", Technische Universitaet Muenchen, 1973.
 * Using a global mutex would prohibit some parallelism amoung
 * independent cliques of processes. Note also that the
 * vast majority of dynamically created dining tables (cliques) will have
 * only one eater at a time using only one fork for eating (namely the
 * standard case of calling get_*_lock()), so I decided to use
 * private mutexes. I tried to speed up this standard case as much
 * as possible, and gave less priority to the more sophisticated case.
 * Note that the current solution does not solve starvation; I expect
 * that such crude situations will rarely occur in practice. 
 * Note that the combination of read-write (or other) locks with the
 * handicrafters problem is a further generalisation that could be
 * also solved with Brinch Hansen's conditional critical regions, but
 * I expect our less general solution is sufficient for the Linux
 * kernel, is more efficient and provides less opportunity for
 * unintended misuse.
 */


/* Finally, here is the table for rw_lock */
#define RW_TABLE INCLUDE_TABLE(2,0,0,0)

DEFINE_LOCKS_BASIC(extern inline,rw,2,RW_TABLE)
DEFINE_MULTIPLE_LOCKS_PROTOTYPE(rw)

#define RW_LOCK_READ  0
#define RW_LOCK_WRITE 1


/***********************************************************************/

#ifdef NEED_INTENTIONAL_LOCKS /* just for demo */

/* Now a table for intentional locks:
 *
 *         | irl | iwl | riwl |  rl |  wl |
 *     ----+-----+-----+------+-----+-----+
 *     irl |  +  |  +  |  +   |  +  |  -  |
 *     ----+-----+-----+------+-----+-----+
 *     iwl |  +  |  +  |  -   |  -  |  -  |
 *     ----+-----+-----+------+-----+-----+
 *    riwl |  +  |  -  |  -   |  -  |  -  |
 *     ----+-----+-----+------+-----+-----+
 *      rl |  +  |  -  |  -   |  +  |  -  |
 *     ----+-----+-----+------+-----+-----+
 *      wl |  -  |  -  |  -   |  -  |  -  |
 *     ----+-----+-----+------+-----+-----+
 */

#define INT_LOCK_IRL   0
#define INT_LOCK_IWL   1
#define INT_LOCK_RIWL  2
#define INT_LOCK_RL    3
#define INT_LOCK_WL    4

#define INTENTIONAL_TABLE SINCL(5,SINCL(5,SINCL(5,SINCL(5,SINCL(5,SINCL(5,0,3,3),1,1),3,0),2,0),1,0),0,0)

/* making this inline is perhaps not so good.. needs to be optimized */
DEFINE_LOCKS_BASIC(static,intent,5,INTENTIONAL_TABLE)
#endif

#endif
