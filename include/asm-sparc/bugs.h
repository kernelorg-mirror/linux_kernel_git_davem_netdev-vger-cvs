/*  include/asm-sparc/bugs.h:  Sparc probes for various bugs.
 *
 *  Copyright (C) 1994 David S. Miller (davem@caip.rutgers.edu)
 */

/*
 * This is included by init/main.c to check for architecture-dependent bugs.
 *
 * Needs:
 *	void check_bugs(void);
 */

/* Various parts of the sparc code check for the necessary
 * bugs themselves.  Perhaps I can at some point make this
 * routine print out the bugs found during boot.  But for
 * now it does nothing.
 */

static void check_bugs(void)
{
	return;
}
