/* $Id: sunserial.h,v 1.12 1997-08-28 02:23:41 ecd Exp $
 * sunserial.h: SUN serial driver infrastructure.
 *
 * Copyright (C) 1997  Eddie C. Dost  (ecd@skynet.be)
 */

#ifndef _SPARC_SUNSERIAL_H
#define _SPARC_SUNSERIAL_H 1

#include <linux/tty.h>

struct sunserial_operations {
	int	(*rs_init) (void);
	void	(*rs_cons_hook) (int, int, int);
	void	(*rs_kgdb_hook) (int);
	void	(*rs_change_mouse_baud) (int);
	int	(*rs_read_proc) (char *, char **, off_t, int, int *, void *);
};

extern struct sunserial_operations rs_ops;

#endif /* !(_SPARC_SUNSERIAL_H) */
