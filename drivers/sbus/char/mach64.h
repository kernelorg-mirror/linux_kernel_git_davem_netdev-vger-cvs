/* $Id: mach64.h,v 1.1 1997-08-19 06:19:14 davem Exp $
 * mach64.h: Ultra/PCI mach64 driver constants etc.
 *
 * Copyright 1997 David S. Miller (davem@caip.rutgers.edu)
 */

struct mach64_info {
	unsigned long regbase;
	unsigned int color_mode;
	unsigned int flags;

	struct pci_dev	*dev;
};

/* The mach64_info flag bits. */
#define MACH64_VT	0x00000001
