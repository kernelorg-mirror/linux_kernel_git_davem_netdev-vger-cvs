/*
 * fs/dcache.c
 *
 * Complete reimplementation
 * (C) 1997 Thomas Schoebel-Theuer
 */

/* The new dcache is exclusively called from the VFS, not from
 * the specific fs'es any more. Despite having the same name as in the
 * old code, it has less to do with it.
 *
 * It serves many purposes:
 *
 *  1) Any inode that has been retrieved with lookup() and is in use
 *     (i_count>0), has access to its full absolute path name, by going
 *     to inode->i_dentry and then recursively following the entry->d_parent
 *     chain. Use d_path() as predefined method for that.
 *     You may find out the corresponding inode belonging to
 *     a dentry by calling d_inode(). This can be used as an easy way for
 *     determining .. and its absolute pathname, an old UNIX problem that
 *     deserved a solution for a long time.
 *     Note that hardlinked inodes may have multiple dentries assigned to
 *     (via the d_next chain), reflecting multiple alias pathnames.
 *
 *  2) If not disabled by filesystem types specifying FS_MINIMAL_DCACHE,
 *     the dentries of unused (aged) inodes are retained for speeding up
 *     lookup()s, by allowing hashed inquiry starting from the dentry of
 *     the parent directory.
 *
 *  3) It can remeber so-called "negative entries", that is dentries for
 *     pathnames that are known to *not* exist, so unneccessary repeated
 *     lookup()s for non-existant names can be saved.
 *
 *  4) It provides a means for keeping deleted files (inode->i_nlink==0)
 *     accessible in the so-called *basket*. Inodes in the basket have been
 *     removed with unlink() while being in use (i_count>0), so they would
 *     normally use up space on the disk and be accessile through their
 *     filedescriptor, but would not be accessible for lookup() any more.
 *     The basket simply keeps such files in the dcache (for potential
 *     dcache lookup) until they are either eventually removed completely,
 *     or transferred to the second-level basket, the so-called *ibasket*.
 *     The ibasket is implemented in the new inode code, on request of
 *     filesystem types that have the flag FS_IBASKET set, and proliferates
 *     the unlinked files when i_count has gone to zero, at least as long
 *     as there is space on the disk and enough inodes remain available
 *     and no umount() has started.
 *
 *  5) Preliminary dentries can be added by readdir(). While normal dentries
 *     directly point to the inode via u.d_inode only the inode number is
 *     known from readdir(), but not more. They can be converted to
 *     normal dentries by using d_inode().
 */

/*
 * Notes on the allocation strategy:
 *
 * The dcache is a full slave cache of the inodes. Whenever an inode
 * is cleared, all the dentries associated with it will recursively
 * disappear. dentries have no own reference counting; this has to
 * be obeyed for SMP.
 * If directories could go out of inode cache while
 * successors are alive, this would interrupt the d_parent chain of
 * the live successors. To prevent this without using zombies, all
 * directories are thus prevented from __iput() as long as successors
 * are alive.
 */

#include <linux/config.h>
#include <linux/string.h>
#include <linux/mm.h>
#include <linux/fs.h>
#include <linux/dalloc.h>
#include <linux/dlists.h>
#include <linux/malloc.h>
#include <linux/simp.h>

/* this should be removed after the beta phase */
/*#define DEBUG*/
/*#undef DEBUG*/
/*#define DEBUG_DDIR_COUNT*/

/* use this for comparative benchmarks... */
/*#define BENCHMARK*/
#define ALLOCATOR SLAB /* one of {KMALLOC,SLAB,SIMP} */
#define KMALLOC 0
#define SLAB 1
#define SIMP 2
static char * allocname[] = {"kmalloc", "slab", "simp"};

#define D_HASHSIZE   64

/* local flags for d_flag */
#define D_DIR          32
#define D_HASHED       64
#define D_ZOMBIE      128
#define D_PRELIMINARY 256
#define D_INC_DDIR    512

/* local flags for d_del() */
#define D_RECURSIVE 4
#define D_NO_FREE   8

/* This is only used for directory dentries. Think of it as an extension
 * of the dentry.
 * It is defined as separate struct, so it uses up space only
 * where necessary.
 */
struct ddir {
	/* 1st cacheline */
	unsigned short dd_hashed;  /* # of entries in hashtable */
	unsigned short dd_true_hashed; /* # non-preliminaries in hashtable */
	unsigned short dd_negs; /* # of negative entries */
	unsigned short dd_fill;
	struct dentry * dd_neglist;
	struct dentry * dd_basketlist;
	/* 2nd */
	struct dentry * dd_zombielist;
	void * fill[3];
	/* rest */
	struct dentry * dd_hashtable[D_HASHSIZE];
};

DEF_INSERT(alias,struct dentry,d_next,d_prev)
DEF_REMOVE(alias,struct dentry,d_next,d_prev)

DEF_INSERT(hash,struct dentry,d_hash_next,d_hash_prev)
DEF_REMOVE(hash,struct dentry,d_hash_next,d_hash_prev)

DEF_INSERT(basket,struct dentry,d_basket_next,d_basket_prev)
DEF_REMOVE(basket,struct dentry,d_basket_next,d_basket_prev)

struct dentry * the_root = NULL;

#define NR_STR_SIZES 4 /* must be a power of 2 */
const int size_table[NR_STR_SIZES] = {16, 32, 256, 1024};

#define UNROLLED_LOOP \
if(mask) { \
	if(shifted_table[res | mask] <= len) \
		res |= mask; \
	mask >>= 1; \
}

static /*inline*/ int size_index(int len)
{
	const int * shifted_table = size_table - 1;
	int mask = NR_STR_SIZES / 2;
	int res = 0;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	UNROLLED_LOOP;
	return res;
}

#if ALLOCATOR == SLAB
static kmem_cache_t * normal_pool = NULL;
static kmem_cache_t * dir_pool;
static kmem_cache_t * str_pool[NR_STR_SIZES];
#endif
#if ALLOCATOR == SIMP
static struct simp * normal_pool = NULL;
static struct simp * dir_pool;
static struct simp * str_pool[NR_STR_SIZES];
#endif

unsigned long name_cache_init(unsigned long mem_start, unsigned long mem_end)
{
	return mem_start;
}

#ifdef DEBUG
/* throw this away after the beta phase */
/*************************************************************************/
extern void xcheck(char * txt, struct inode * p);

static int x_alloc = 0;
static int x_freed = 0;
static int x_free = 0;

#ifdef DEBUG_DDIR_COUNT
static struct ddir * d_dir(struct dentry * entry);
void recursive_test(struct dentry * entry)
{
	int i;
	struct ddir * ddir = d_dir(entry);
	int sons = 0;

	if(ddir->dd_zombielist)
		sons++;
	for(i=0; i < D_HASHSIZE; i++) {
		struct dentry ** base = &ddir->dd_hashtable[i];
		struct dentry * tmp = *base;
		if(tmp) do {
			if(!(tmp->d_flag & D_HASHED)) {
				printk("VFS: dcache entry not hashed!\n");
				printpath(*base); printk("\n");
				printpath(tmp);
			}
			if(!(tmp->d_flag & D_PRELIMINARY))
				sons++;
			if(tmp->d_flag & D_DIR)
				recursive_test(tmp);
			tmp = tmp->d_hash_next;
		} while(tmp && tmp != *base);
	}
	if(!sons && !(entry->d_flag & D_PRELIMINARY) && entry->u.d_inode) {
		struct inode * inode = entry->u.d_inode;
		if(!atomic_read(&inode->i_count)) {
			if(!(inode->i_status & 1/*ST_AGED*/)) {
				printpath(entry);
				printk(" is not aged!\n");
			}
			if(inode->i_ddir_count) {
				printpath(entry);
				printk(" has ddir_count blockage!\n");
			}
		}
	}
}
#else
#define recursive_test(e) /*nothing*/
#endif
#else
#define xcheck(t,i) /*nothing*/
#define recursive_test(e) /*nothing*/
/*****************************************************************************/
#endif

void printpath(struct dentry * entry)
{
	if(!IS_ROOT(entry))
		printpath(entry->d_parent);
	printk("/%s", entry->d_name.name);
}

static inline long has_sons(struct ddir * ddir)
{
	/* negs and basket entries are always hashed, so dd_hashed suffices */
	return ddir->dd_hashed | (long)ddir->dd_zombielist;
}

static inline int has_true_sons(struct ddir * ddir)
{
	return ddir->dd_true_hashed;
}

/* Only hold the i_ddir_count pseudo refcount when neccessary (i.e. when
 * they have true_sons), to prevent keeping too much dir inodes in use.
 */
static inline void inc_ddir(struct dentry * entry, struct inode * inode)
{
	if(!(entry->d_flag & D_INC_DDIR)) {
		entry->d_flag |= D_INC_DDIR;
#ifdef DEBUG
		if(inode->i_ddir_count) {
			printpath(entry);
			printk(" ddir_count=%d\n", inode->i_ddir_count);
		}
#endif
		inode->i_ddir_count++;
		_get_inode(inode);
	}
}

static inline blocking void dec_ddir(struct dentry * entry, struct inode * inode)
{
	if(entry->d_flag & D_INC_DDIR) {
		entry->d_flag &= ~D_INC_DDIR;
		inode->i_ddir_count--;
		if(!inode->i_ddir_count)
			__iput(inode);
	}
}

/* Do not inline this many times. */
static void d_panic(void)
{
	panic("VFS: dcache directory corruption");
}

/*
 * IF this is a directory, the ddir has been allocated right
 * after the dentry.
 */
static inline struct ddir * d_dir(struct dentry * entry)
{
	if(!(entry->d_flag & D_DIR))
		d_panic();
	return (struct ddir *) (entry+1);
}

#define NAME_ALLOC_LEN(len)	((len+16) & ~15)

struct dentry * d_alloc(struct dentry * parent, int len, int isdir)
{
	struct dentry * res;
	int flag = 0;
#if ALLOCATOR == KMALLOC
	int size = sizeof(struct dentry);
#endif
#if ALLOCATOR == SLAB
	kmem_cache_t * cache = normal_pool;
	if(!cache) {
		int i;
		normal_pool = cache = kmem_cache_create("dcache", sizeof(struct dentry), 0, SLAB_HWCACHE_ALIGN, NULL, NULL);
		dir_pool = kmem_cache_create("dcache_dirs", sizeof(struct dentry)+sizeof(struct ddir), 0, SLAB_HWCACHE_ALIGN, NULL, NULL);
		for(i = 0; i < NR_STR_SIZES; i++) {
			static char name[NR_STR_SIZES][16];
			sprintf(name[i], "ds%d", size_table[i]);
			str_pool[i] = kmem_cache_create(name[i], size_table[i], 0, SLAB_HWCACHE_ALIGN, NULL, NULL);
		}
	}
#endif
#if ALLOCATOR == SIMP
	struct simp * cache = normal_pool;
	if(!cache) {
		int i;
		normal_pool = cache = simp_create("dcache", sizeof(struct dentry), 0, NULL, NULL, NULL);
		dir_pool = simp_create("dcache_dirs", sizeof(struct dentry)+sizeof(struct ddir), 0, NULL, NULL, NULL);
		for(i = 0; i < NR_STR_SIZES; i++) {
			static char name[16];
			sprintf(name, "ds%d", size_table[i]);
			str_pool[i] = simp_create(name, size_table[i], 0, NULL, NULL, NULL);
		}
	}
#endif
	if (isdir) {
		flag = D_DIR;
#if (ALLOCATOR == SLAB) || (ALLOCATOR == SIMP)
		cache = dir_pool;
#else
		size += sizeof(struct ddir);
#endif
	}
#if ALLOCATOR == KMALLOC
	res = kmalloc(size, GFP_KERNEL);
#endif
#if ALLOCATOR == SLAB
	res = kmem_cache_alloc(cache, SLAB_KERNEL);
#endif
#if ALLOCATOR == SIMP
	res = simp_alloc(cache);
#endif
	if (!res)
		return NULL;
#if 0 /* not neccessary to clear all */
	memset(res, 0, size);
#else
	res->u.d_inode = 0;
	if(isdir)
		memset(res+1, 0, sizeof(struct ddir));
#endif
	res->d_flag = flag;

#if ALLOCATOR == KMALLOC
	res->d_name.name = kmalloc(NAME_ALLOC_LEN(len), GFP_KERNEL);
#endif
#if ALLOCATOR == SLAB
	res->d_name.name = kmem_cache_alloc(str_pool[size_index(len)], SLAB_KERNEL);
#endif
#if ALLOCATOR == SIMP
	res->d_name.name = simp_alloc(str_pool[size_index(len)]);
#endif
	if (!res->d_name.name) {
#if ALLOCATOR == KMALLOC
		kfree(res);
#endif
#if ALLOCATOR == SLAB
		kmem_cache_free(cache, res);
#endif
#if ALLOCATOR == SIMP
		simp_free(res);
#endif
		return NULL;
	}
	
	res->d_name.len = len;
	res->d_parent = parent;
#ifdef DEBUG
	x_alloc++;
#endif
	return res;
}

extern blocking struct dentry * d_alloc_root(struct inode * root_inode)
{
	struct dentry * res = the_root;

	if(res) {
		d_del(res, D_NO_CLEAR_INODE); /* invalidate everything beyond */
	} else {
		struct ddir * ddir;

		the_root = res = d_alloc(NULL, 0, 1);
		res->d_parent = res;
		res->d_name.name[0]='\0';
		ddir = d_dir(res);
	}
	insert_alias(&root_inode->i_dentry, res);
	root_inode->i_dent_count++;
	root_inode->i_ddir_count++;
	res->u.d_inode = root_inode;
#ifdef BENCHMARK
#define TABMAX 2048
	{
		int start = jiffies;
		int diff;
		int i, j;
		static struct dentry * ntable[TABMAX];
		static struct dentry * dtable[TABMAX];
		for(i=0; i<1000; i++) {
			for(j=0; j<TABMAX; j++) {
				ntable[j] = d_alloc(the_root, j/4+1, 0);
				dtable[j] = d_alloc(the_root, j/4+1, 1);
			}
			for(j=0; j<TABMAX; j++) {
				d_del(ntable[j], 0);
				d_del(dtable[j], 0);
			}
		}
		diff = jiffies - start;
		printk("ALLOC benchmark: %d jiffies (%s)\n",
		       diff, allocname[ALLOCATOR]);

		start = jiffies;
		for(i=0; i<500; i++) {
			for(j=0; j<TABMAX; j++) {
				ntable[j] = d_alloc(the_root, j/4+1, 0);
				dtable[j] = d_alloc(the_root, j/4+1, 1);
				d_del(d_alloc(the_root, j/4+1, 0), 0);
				d_del(d_alloc(the_root, j/4+1, 1), 0);
			}
			for(j=0; j<TABMAX; j++) {
				d_del(ntable[j], 0);
				d_del(dtable[j], 0);
			}
		}
		diff = jiffies - start;
		printk("OSCILLATING benchmark: %d jiffies (%s)\n",
		       diff, allocname[ALLOCATOR]);
	}
#endif
	return res;
}

static inline unsigned long d_hash(char first, char last)
{
	return ((unsigned long)first ^ ((unsigned long)last << 4)) & (D_HASHSIZE-1);
}

static inline struct dentry ** d_base_entry(struct ddir * pdir, struct dentry * entry)
{
	return &pdir->dd_hashtable[d_hash(entry->d_name.name[0],
					  entry->d_name.name[entry->d_name.len-1])];
}

static inline struct dentry ** d_base_qstr(struct ddir * pdir,
					   struct qstr * s1,
					   struct qstr * s2)
{
	if(!s2 || !s2->len)
		s2 = s1;
	return &pdir->dd_hashtable[d_hash(s1->name[0], s2->name[s2->len-1])];
}


static /*inline*/ blocking void _d_remove_from_parent(struct dentry * entry,
						      struct ddir * pdir,
						      struct inode * inode,
						      int flags)
{
	if(entry->d_flag & D_HASHED) {
		struct dentry ** base = d_base_entry(pdir, entry);

		remove_hash(base, entry);
		entry->d_flag &= ~D_HASHED;
		pdir->dd_hashed--;
		if(!(entry->d_flag & D_PRELIMINARY)) {
			pdir->dd_true_hashed--;
			if(!inode) {
#ifdef DEBUG
				if(!entry->d_next || !entry->d_prev) {
					printpath(entry);
					printk(" flags=%x d_flag=%x negs=%d "
					       "hashed=%d\n", flags, entry->d_flag,
					       pdir->dd_negs, pdir->dd_hashed);
				}
#endif
				remove_alias(&pdir->dd_neglist, entry);
				pdir->dd_negs--;
			}
		}
	} 
	if(entry->d_flag & D_BASKET) {
		remove_basket(&pdir->dd_basketlist, entry);
		entry->d_flag &= ~D_BASKET;
	}
}

/* Theoretically, zombies should never or extremely seldom appear,
 * so this code is nearly superfluous.
 * A way to get zombies is while using inodes (i_count>0), unlink()
 * them as well as rmdir() the parent dir => the parent dir becomes a zombie.
 * Zombies are *not* in the hashtable, because somebody could re-creat()
 * that filename in it's parent dir again.
 * Besides coding errors during beta phase, when forcing an umount()
 * (e.g. at shutdown time), inodes could be in use such that the parent
 * dir is cleared, resulting also in zombies.
 */
static /*inline*/ void _d_handle_zombie(struct dentry * entry,
					struct ddir * ddir,
					struct ddir * pdir)
{
	if(entry->d_flag & D_DIR) {
		if(entry->d_flag & D_ZOMBIE) {
			if(!has_sons(ddir)) {
				entry->d_flag &= ~D_ZOMBIE;
				remove_hash(&pdir->dd_zombielist, entry);
				if(!pdir->dd_zombielist &&
				   (entry->d_parent->d_flag & D_ZOMBIE)) {
					d_del(entry->d_parent, D_NORMAL);
				}
			}
		} else if(has_sons(ddir)) {
			entry->d_flag |= D_ZOMBIE;
			insert_hash(&pdir->dd_zombielist, entry);

			/* This condition is no longer a bug, with the removal
			 * of recursive_clear() this happens naturally during
			 * an unmount attempt of a filesystem which is busy.
			 */
#if 0
			/* Not sure when this message should show up... */
			if(!IS_ROOT(entry)) {
				printk("VFS: clearing dcache directory "
				       "with successors\n");
#ifdef DEBUG
				printpath(entry);
				printk(" d_flag=%x negs=%d hashed=%d "
				       "basket=%p zombies=%p\n",
				       entry->d_flag,
				       ddir->dd_negs, ddir->dd_hashed,
				       ddir->dd_basketlist, ddir->dd_zombielist);
#endif
			}
#endif
		}
	}
}

static /*inline*/ blocking void _d_del(struct dentry * entry,
				       int flags)
{
	struct ddir * ddir = NULL;
	struct ddir * pdir;
	struct inode * inode = entry->d_flag & D_PRELIMINARY ? NULL : entry->u.d_inode;

#ifdef DEBUG
	if(inode)
		xcheck("_d_del", inode);
#endif
	if(!entry->d_parent) {
		printk("VFS: dcache parent is NULL\n");
		return;
	}
	pdir = d_dir(entry->d_parent);
	if(!IS_ROOT(entry))
		_d_remove_from_parent(entry, pdir, inode, flags);

	/* This may block, be careful! _d_remove_from_parent() is
	 * thus called before.
	 */
	if(entry->d_flag & D_DIR)
		ddir = d_dir(entry);
	if(IS_ROOT(entry))
		return;

	if(flags & D_NO_FREE) {
		/* Make it re-d_add()able */
		entry->d_flag &= D_DIR;
	} else
		_d_handle_zombie(entry, ddir, pdir);

	/* This dec_ddir() must occur after zombie handling. */
	if(!has_true_sons(pdir))
		dec_ddir(entry->d_parent, entry->d_parent->u.d_inode);

	entry->u.d_inode = NULL;
	if(inode) {
		remove_alias(&inode->i_dentry, entry);
		inode->i_dent_count--;
		if (entry->d_flag & D_DIR)
			dec_ddir(entry, inode);

		if(!(flags & D_NO_CLEAR_INODE) &&
		   !(atomic_read(&inode->i_count) +
		     inode->i_ddir_count +
		     inode->i_dent_count)) {
#ifdef DEBUG
			printk("#");
#endif
			/* This may block also. */
			_clear_inode(inode, 0, 0);
		}
	}
	if(!(flags & D_NO_FREE) && !(entry->d_flag & D_ZOMBIE)) {
#if ALLOCATOR == KMALLOC
		kfree(entry->d_name.name);
		kfree(entry);
#endif
#if ALLOCATOR == SLAB
		kmem_cache_free(str_pool[size_index(entry->d_name.len)], entry->d_name.name);
		kmem_cache_free((entry->d_flag & D_DIR) ? dir_pool : normal_pool, entry);

#endif
#if ALLOCATOR == SIMP
		simp_free(entry->d_name.name);
		simp_free(entry);

#endif
#ifdef DEBUG
		x_freed++;
#endif
	}
#ifdef DEBUG
	x_free++;
#endif
}

blocking void d_del(struct dentry * entry, int flags)
{
	if(!entry)
		return;
	_d_del(entry, flags);
}

static inline struct dentry * __dlookup(struct dentry ** base,
					struct qstr * name,
					struct qstr * appendix)
{
	struct dentry * tmp = *base;

	if(tmp && name->len) {
		int totallen = name->len;

		if(appendix)
			totallen += appendix->len;
		do {
			if(tmp->d_name.len == totallen			&&
			   !strncmp(tmp->d_name.name, name->name, name->len)	&&
			   (!appendix || !strncmp(tmp->d_name.name+name->len,
						  appendix->name, appendix->len)))
				return tmp;
			tmp = tmp->d_hash_next;
		} while(tmp != *base);
	}
	return NULL;
}

struct dentry * d_lookup(struct inode * dir,
			 struct qstr * name,
			 struct qstr * appendix)
{
	if(dir->i_dentry) {
		struct ddir * ddir = d_dir(dir->i_dentry);
		struct dentry ** base = d_base_qstr(ddir, name, appendix);

		return __dlookup(base, name, appendix);
	}
	return NULL;
}

static /*inline*/ blocking void _d_insert_to_parent(struct dentry * entry,
						    struct ddir * pdir,
						    struct inode * inode,
						    struct qstr * ininame,
						    int flags)
{
	struct dentry ** base;
	struct dentry * parent = entry->d_parent;

	base = d_base_qstr(pdir, ininame, NULL);
	if(!(flags & D_NOCHECKDUP) && __dlookup(base, ininame, NULL)) {
		d_del(entry, D_NO_CLEAR_INODE);
		return;
	}
	if(entry->d_flag & D_HASHED) {
		printk("VFS: dcache entry is already hashed\n");
		return;
	}
	if(!(flags & D_PRELIMINARY))
		pdir->dd_true_hashed++;
	pdir->dd_hashed++;
	insert_hash(base, entry);
	entry->d_flag |= D_HASHED;
	if(flags & D_BASKET)
		insert_basket(&pdir->dd_basketlist, entry);

#ifdef DEBUG
	if(inode && inode->i_dentry && (entry->d_flag & D_DIR)) {
		struct dentry * tmp = inode->i_dentry;
		printk("Auweia inode=%p entry=%p (%p %p %s)\n",
		       inode, entry, parent->u.d_inode, parent, parent->d_name.name);
		printk("entry path="); printpath(entry); printk("\n");
		do {
			printk("alias path="); printpath(tmp); printk("\n");
			tmp = tmp->d_next;
		} while(tmp != inode->i_dentry);
		printk("\n");
	}
#endif
	if(has_true_sons(pdir))
		inc_ddir(parent, parent->u.d_inode);
	if(!inode && !(flags & D_PRELIMINARY)) {
		insert_alias(&pdir->dd_neglist, entry);
		pdir->dd_negs++;

		/* Don't allow the negative list to grow too much ... */
		while(pdir->dd_negs > (pdir->dd_true_hashed >> 1) + 5)
			d_del(pdir->dd_neglist->d_prev, D_REMOVE);
	}
}

blocking void d_add(struct dentry * entry, struct inode * inode,
		    struct qstr * ininame, int flags)
{
	struct dentry * parent = entry->d_parent;
	struct qstr dummy;
	struct ddir * pdir;

#ifdef DEBUG
	if(inode)
		xcheck("d_add", inode);
	if(IS_ROOT(entry)) {
		printk("VFS: d_add for root dentry ");
		printpath(entry);
		printk(" -> ");
		if(ininame)
			printk("%s", ininame->name);
		printk("\n");
		return;
	}
	if(!parent)
		panic("d_add with parent==NULL");
#endif
	if(ininame) {
		if(ininame->len != entry->d_name.len) {
			printk("VFS: d_add with wrong string length");
			entry->d_name.len = ininame->len; /* kludge */
		}
		memcpy(entry->d_name.name, ininame->name, ininame->len);
		entry->d_name.name[ininame->len] = '\0';
	} else {
		dummy.name = entry->d_name.name;
		dummy.len = entry->d_name.len;
		ininame = &dummy;
	}
        if(entry->d_flag & D_HASHED)
		printk("VFS: d_add of already added dcache entry\n");

	pdir = d_dir(parent);
	_d_insert_to_parent(entry, pdir, inode, ininame, flags);
	entry->d_flag |= flags;
	if(inode && !(flags & D_PRELIMINARY)) {
		if(entry->d_flag & D_DIR) {
			if(inode->i_dentry) {
				printk("VFS: creating dcache directory alias\n");
				return;
			}
		}
		insert_alias(&inode->i_dentry, entry);
		inode->i_dent_count++;
	}
	entry->u.d_inode = inode;
}

blocking struct dentry * d_entry(struct dentry * parent,
				 struct qstr * name,
				 struct inode * inode)
{
	struct ddir * pdir = d_dir(parent);
	struct dentry ** base = d_base_qstr(pdir, name, NULL);
	struct dentry * found = __dlookup(base, name, NULL);

	if(!found) {
		int isdir = (inode && S_ISDIR(inode->i_mode));

		found = d_alloc(parent, name->len, isdir);
		if(found) {
			d_add(found, inode, name,
			      isdir ? (D_DIR|D_NOCHECKDUP) : D_NOCHECKDUP);
		} else
			printk("VFS: problem with d_alloc\n");
	}
	return found;
}

blocking struct dentry * d_entry_basket(struct dentry * parent,
					char * type_name,
					struct inode * inode)
{
	char dummyname[32];
	struct qstr dummy = { dummyname, 0 };
	struct dentry * new;
	if(!parent)
		return NULL;
	sprintf(dummyname, "%s-%06lud", type_name, inode->i_ino);
	dummy.len = strlen(dummyname);
	vfs_lock();
	new = d_alloc(parent, dummy.len, 0);
	if(new)
		d_add(new, inode, &dummy, D_BASKET);
	vfs_unlock();
	return new;
}

blocking void d_entry_preliminary(struct dentry * parent,
				  struct qstr * name,
				  unsigned long ino)
{
	struct ddir * pdir = d_dir(parent);
	struct dentry ** base = d_base_qstr(pdir, name, NULL);
	struct dentry * found = __dlookup(base, name, NULL);

	if(!found && ino) {
		struct dentry * new = d_alloc(parent, name->len, 0);

		if(new) {
			d_add(new, NULL, name, D_PRELIMINARY|D_NOCHECKDUP);
			new->u.d_ino = ino;
		} else
			printk("VFS: problem with d_alloc\n");
	}
}

static inline void alloc_new_name(struct dentry * entry, int len)
{
	int alloc_len;
	char *name;

#if ALLOCATOR == KMALLOC
	alloc_len = NAME_ALLOC_LEN(len);
	if (alloc_len == NAME_ALLOC_LEN(entry->d_name.len))
		return;
	name = kmalloc(alloc_len, GFP_KERNEL);
#endif
#if (ALLOCATOR == SLAB) || (ALLOCATOR == SIMP)
	alloc_len = size_index(len);
	if (alloc_len == size_index(entry->d_name.len))
		return;
#endif
#if ALLOCATOR == SLAB
	name = kmem_cache_alloc(str_pool[alloc_len], SLAB_KERNEL);
#endif
#if ALLOCATOR == SIMP
	name = simp_alloc(str_pool[alloc_len]);
#endif
	if (!name)
		printk("out of memory for dcache\n");
#if ALLOCATOR == KMALLOC
	kfree(entry->d_name.name);
#endif
#if ALLOCATOR == SLAB
	kmem_cache_free(str_pool[size_index(entry->d_name.len)], entry->d_name.name);
#endif
#if ALLOCATOR == SIMP
	simp_free(entry->d_name.name);
#endif
	entry->d_name.name = name;
}

static inline void d_remove_old_parent(struct dentry * entry)
{
	struct ddir * pdir;
	struct inode * inode;

	pdir = d_dir(entry->d_parent);
	inode = entry->u.d_inode;
	_d_remove_from_parent(entry, pdir, inode, D_NO_CLEAR_INODE);
}

static inline void d_add_new_parent(struct dentry * entry, struct inode * new_parent)
{
	struct ddir * pdir;
	struct inode * inode;

	pdir = d_dir(entry->d_parent = new_parent->i_dentry);
	inode = entry->u.d_inode;

	_d_insert_to_parent(entry, pdir, inode, &entry->d_name, entry->d_flag);
}


blocking void d_move(struct dentry * entry, struct inode * newdir, 
		     struct qstr * newname, struct qstr * newapp)
{
	struct inode * inode;
	int len;
	int flags;

	if(!entry)
		return;
	inode = entry->u.d_inode;
	flags = entry->d_flag;
	if((flags & D_PRELIMINARY) || !inode) {
		if(!(flags & D_PRELIMINARY))
			printk("VFS: trying to move negative dcache entry\n");
		d_del(entry, D_NO_CLEAR_INODE);
		return;
	}
#if 0
printk("d_move %p '%s' -> '%s%s' dent_count=%d\n", inode, entry->d_name.name,
       newname->name, newapp ? newapp->name : "", inode->i_dent_count);
#endif
	if(flags & D_ZOMBIE) {
		printk("VFS: moving zombie entry\n");
	}

	d_remove_old_parent(entry);

	len = newname->len;
	if(newapp) {
		len += newapp->len;
		flags |= D_BASKET;
	} else
		flags &= ~D_BASKET;
	alloc_new_name(entry, len);
	memcpy(entry->d_name.name, newname->name, newname->len);
	if(newapp)
		memcpy(entry->d_name.name+newname->len, newapp->name, newapp->len);
	entry->d_name.name[len] = '\0';
	entry->d_name.len = len;

	d_add_new_parent(entry, newdir);
}

int d_path(struct dentry * entry, struct inode * chroot, char * buf)
{
	if(IS_ROOT(entry) || (chroot && entry->u.d_inode == chroot &&
			      !(entry->d_flag & D_PRELIMINARY))) {
		*buf = '/';
		return 1;
	} else {
		int len = d_path(entry->d_parent, chroot, buf);

		buf += len;
		if(len > 1) {
			*buf++ = '/';
			len++;
		}
		memcpy(buf, entry->d_name.name, entry->d_name.len);
		return len + entry->d_name.len;
	}
}

struct dentry * d_basket(struct dentry * dir_entry)
{
	if(dir_entry && (dir_entry->d_flag & D_DIR)) {
		struct ddir * ddir = d_dir(dir_entry);

		return ddir->dd_basketlist;
	} else
		return NULL;
}

int d_isbasket(struct dentry * entry)
{
	return entry->d_flag & D_BASKET;
}

blocking struct inode * d_inode(struct dentry ** changing_entry)
{
	struct dentry * entry = *changing_entry;
	struct inode * inode;

#ifdef CONFIG_DCACHE_PRELOAD
	if(entry->d_flag & D_PRELIMINARY) {
		struct qstr name = { entry->d_name.name, entry->d_name.len };
		struct ddir * pdir = d_dir(entry->d_parent);
		struct dentry ** base = d_base_qstr(pdir, &name, NULL);
		struct dentry * found;
		unsigned long ino;
		struct inode * dir = entry->d_parent->u.d_inode;
		ino = entry->u.d_ino;
		if(!dir)
			d_panic();

		/* Prevent concurrent d_lookup()s or d_inode()s before
		 * giving up vfs_lock. This just removes from the parent,
		 * but does not deallocate it.
		 */

		/* !!!!!!! Aiee, here is an unresolved race if somebody
		 * unlink()s the inode during the iget(). The problem is
		 * that we need to synchronize externally. Proposed solution:
		 * put a rw_lock (read-mode) on the parent dir for each
		 * iget(), lookup() and so on, and a write-mode lock for
		 * everything that changes the dir (e.g. unlink()), and do
		 * this consistently everywhere in the generic VFS (not in
		 * the concrete filesystems). This should kill similar
		 * races everywhere, with a single clean concept.
		 * Later, the synchronization stuff can be cleaned out
		 * of the concrete fs'es.
		 */
		d_del(entry, D_NO_CLEAR_INODE|D_NO_FREE);
		vfs_unlock();

		/* This circumvents the normal lookup() of pathnames.
		 * Therefore,  preliminary entries must not be used
		 * (see FS_MINIMAL_DCACHE and FS_NO_PRELIM) if the fs does not
		 * permit fetching *valid* inodes with plain iget().
		 */
		inode = __iget(dir->i_sb, ino, 0);
		vfs_lock();
		if(!inode) {
			printk("VFS: preliminary dcache entry was invalid\n");
			*changing_entry = NULL;
			return NULL;
		}
		xcheck("d_inode iget()", inode);
		if((found = __dlookup(base, &name, NULL))) {
			d_del(entry, D_NO_CLEAR_INODE);
			*changing_entry = found;
		} else if(S_ISDIR(inode->i_mode)) {
			struct dentry * new = d_alloc(entry->d_parent, entry->d_name.len, 1);
			if(new)
				d_add(new, inode, &name, D_DIR);
			*changing_entry = new;

			/* Finally deallocate old entry. */
			d_del(entry, D_NO_CLEAR_INODE);
		} else {
			/* Re-insert to the parent, but now as normal dentry. */
			d_add(entry, inode, NULL, 0);
		}
		return inode;
	}
#endif
	inode = entry->u.d_inode;
	if(inode) {
#ifdef DEBUG
		xcheck("d_inode", inode);
#endif
		iinc_zero(inode);
	}
	return inode;
}
