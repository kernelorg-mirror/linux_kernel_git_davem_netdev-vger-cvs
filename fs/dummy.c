/* linux/fs/dummy.c
 * dummy replacement for the filesystem-specific old dcache.c routines.
 */

/* When the old fs/inode.c implementation is removed, this
 * file can be removed as well as all calls to it from everywhere.
 */

int dcache_lookup(struct inode * dir, const char * name, int len, unsigned long * ino)
{
	return 0;
}

void dcache_add(struct inode * dir, const char * name, int len, unsigned long ino)
{
}

