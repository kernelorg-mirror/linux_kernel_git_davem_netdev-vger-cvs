/* $Id: tg3.h,v 1.1 2001-06-14 16:32:20 davem Exp $
 * tg3.h: Definitions for Broadcom Tigon3 ethernet driver.
 *
 * Copyright (C) 2001 David S. Miller (davem@redhat.com)
 */

#ifndef _T3_H
#define _T3_H

#define RX_COPY_THRESHOLD  256

enum link_state {
	aneg_wait,
	force_wait,
};

struct tg3 {
	spinlock_t			lock;
	unsigned long			regs;

	int				rx_new, rx_old;
	int				tx_new, tx_old;

	struct net_device_state		net_stats;

	struct timer_list		link_timer;
	int				timer_ticks;
	enum link_state			lstate;

	struct pci_dev			*pdev;
	struct net_device		*dev;
};

#endif /* !(_T3_H) */
