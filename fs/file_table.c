/*
 *  linux/fs/file_table.c
 *
 *  Copyright (C) 1991, 1992  Linus Torvalds
 */

#include <linux/config.h>
#include <linux/fs.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/slab.h>

static kmem_cache_t *filp_cachep = NULL;

/*
 * first_file points to a doubly linked list of all file structures in
 *            the system.
 * nr_files   holds the length of this list.
 */
struct file * first_file = NULL;
int nr_files = 0;
int nr_files_active = 0;
int max_files = NR_FILE;

/*
 * Insert a new file structure at the head of the list of available ones.
 */
static int construct_file_free(void *ptr, int size, unsigned long flags)
{
	struct file *filp = (struct file *) ptr;

	nr_files++;
	filp->f_count = 0;
	if(first_file) {
		filp->f_next = first_file;
		filp->f_prev = first_file->f_prev;
		filp->f_next->f_prev = filp;
		filp->f_prev->f_next = filp;
		first_file = filp;
	} else {
		filp->f_next = filp->f_prev = first_file = filp;
	}
	return 0;
}

/*
 * Remove a file structure from the list of available ones.
 */
static int deconstruct_file_free(void *ptr, int size, unsigned long flags)
{
	struct file *filp = (struct file *) ptr;

	nr_files--;

	if (first_file == filp)
		first_file = first_file->f_next;
	filp->f_next->f_prev = filp->f_prev;
	filp->f_prev->f_next = filp->f_next;
	filp->f_next = filp->f_prev = NULL;

	return 0;
}

void file_table_init(void)
{
	filp_cachep = kmem_cache_create("filp", sizeof(struct file),
					0, SLAB_DWORD_ALIGN,
				        construct_file_free, deconstruct_file_free);
}

/* Find an unused file structure and return a pointer to it.
 * Returns NULL, if there are no more free file structures or
 * we run out of memory.
 */
struct file * get_empty_filp(void)
{
	struct file * f;
	unsigned long slab_flags = SLAB_KERNEL;

	if (nr_files_active >= max_files && current->euid)
		slab_flags |= SLAB_NO_GROW;

	f = kmem_cache_alloc(filp_cachep, slab_flags);
	if(f) {
		nr_files_active++;

		/* Clear all but f_next and f_prev pointers. */
		memset(f, 0, sizeof(*f)-(sizeof(struct file *) * 2));
		f->f_count = 1;
		f->f_version = ++event;
	}
	return f;
}

void free_filp(struct file *f)
{
	if (!(--(f->f_count))) {
		nr_files_active--;
		kmem_cache_free(filp_cachep, f);
	}
}

#ifdef CONFIG_QUOTA

void add_dquot_ref(kdev_t dev, short type)
{
	struct file *filp;
	int cnt;

	for (filp = first_file, cnt = 0; cnt < nr_files; cnt++, filp = filp->f_next) {
		if (!filp->f_count || !filp->f_inode || filp->f_inode->i_dev != dev)
			continue;
		if (filp->f_mode & FMODE_WRITE && filp->f_inode->i_sb->dq_op) {
			filp->f_inode->i_sb->dq_op->initialize(filp->f_inode, type);
			filp->f_inode->i_flags |= S_WRITE;
		}
	}
}

void reset_dquot_ptrs(kdev_t dev, short type)
{
	struct file *filp;
	int cnt;

	for (filp = first_file, cnt = 0; cnt < nr_files; cnt++, filp = filp->f_next) {
		if (!filp->f_count || !filp->f_inode || filp->f_inode->i_dev != dev)
			continue;
		if (IS_WRITABLE(filp->f_inode)) {
			filp->f_inode->i_dquot[type] = NODQUOT;
			filp->f_inode->i_flags &= ~S_WRITE;
		}
	}
}

#endif
