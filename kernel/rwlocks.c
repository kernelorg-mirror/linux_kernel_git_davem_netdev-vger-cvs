/*
 * kernel/rwlocks.c  -- read/write locks allowing concurrent reads 
 *
 * (C) Copyright 1997 Thomas Schoebel-Theuer
 */

#include <linux/config.h>
#include <linux/sched.h>
#include <linux/rwlocks.h>

void __optimized_busy_wait(atomic_t * mutex)
{
	int cycle;
	atomic_inc(mutex);
#ifdef __SMP__
	/* Do not call schedule() at the first failure,
	 * because it has high overhead and the spinlock held
	 * by another processor is usually so short that it's worth trying
	 * again for some time... */
	cycle = 10;
#else
	cycle = 0;
#endif
	while(!atomic_dec_and_test(mutex)) {
		atomic_inc(mutex);
		if(cycle) {
			int i;
			cycle--;
			/* A silly form of saving traffic on the mutex,
			 * by estimating some number of machine instructions
			 * after which there's a chance that the spinlock
			 * has gone away... */
			for(i=0; i<10; i++)
				i = i & 255; /* fool gcc to _not_ optimize this away :-) */
		} else {
			schedule();
		}
	}
}

void _lock_wait(struct wait_queue ** wait, atomic_t * mutex)
{
	struct task_struct * task = current;
	struct wait_queue w = { task, NULL };
	task->state = TASK_UNINTERRUPTIBLE;
	add_wait_queue(wait, &w);
	atomic_inc(mutex);
	schedule();
	task->state = TASK_RUNNING;
	__get_mutex(mutex);
	remove_wait_queue(wait, &w);
}

void __get_all_mutex(va_list args)
{
	va_list copy;
restart:
	copy = args;
	for(;;) {
		atomic_t ** pmutex = va_arg(copy, atomic_t **);
		if(!pmutex)
			break;
		if(!atomic_dec_and_test(*pmutex)) {
			va_list copy = args;
			for(;;) {
				atomic_t ** old = va_arg(copy, atomic_t **);
				if(!old)
					panic("internal mutex error");
				atomic_inc(*old);
				if(old == pmutex)
					break;
				(void)va_arg(copy, int);
			}
			schedule();
			goto restart;
		}
		(void)va_arg(copy, int);
	}
}

void __put_all_mutex(va_list args)
{
	for(;;) {
		atomic_t ** mutex = va_arg(args, atomic_t **);
		if(!mutex)
			break;
		atomic_inc(*mutex);
		(void)va_arg(args, int);
	}
}

void _lock_wait_all(struct wait_queue ** wait, atomic_t * mutex, va_list others)
{
	struct task_struct * task = current;
	struct wait_queue w = { task, NULL };
	task->state = TASK_UNINTERRUPTIBLE;
	add_wait_queue(wait, &w);
	__put_all_mutex(others);
	schedule();
	task->state = TASK_RUNNING;
	__get_mutex(mutex);
	remove_wait_queue(wait, &w);
	atomic_inc(mutex);
}

DEFINE_MULTIPLE_LOCKS(,rw)

DEFINE_PUT_LOCK(,generic,MAX_DIMEN)

#ifdef CONFIG_DEBUG_LOCKS

void __insert_lock_task(struct generic_lock * lock, int level)
{
	int i;
	int empty = -1;
	for(i = 0; i < MAX_LOCKS_PER_TASK; i++) {
		if(!current->lock_table[i])
			empty = i;
		else if(current->lock_table[i] == lock) {
			printk("LOCKS: attempting to reget lock %p\n", lock);
		}
	}
	if(empty >=0) {
		current->lock_table[empty] = lock;
		current->lock_level[empty] = level;
	} else {
		printk("LOCKS: too much locks requested for pid %d\n", current->pid);
	}
}

void __remove_lock_task(struct generic_lock * lock, int level)
{
	int i;
	int found = -1;
	for(i = 0; i < MAX_LOCKS_PER_TASK; i++)
		if(current->lock_table[i] == (struct generic_lock *)LOCK) {
			found = i;
			break;
		}
	if(found >= 0) {
		if(current->lock_level[found] != level) {
			printk("LOCKS: task %d frees lock %p with "
			       "wrong level %d instead of %d\n",
			       current->pid, lock, level, current->lock_level[found]);
		}
		current->lock_table[found] = NULL;
	} else {
		printk("LOCKS: task %d tries to free unheld lock %p\n",
		       current->pid, lock);
	}
}

#endif
