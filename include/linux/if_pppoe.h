#ifndef __LINUX_IF_PPPOE_H
#define __LINUX_IF_PPPOE_H

#ifndef ETH_ALEN
#include <linux/if_ether.h>
#endif  /* !(ETH_ALEN) */

/***************************************************************************
 * Linux PPP over Ethernet (PPPoE) Socket Implementation (RFC 2516) 
 *
 * This file supplies definitions required by the PPP over Ethernet driver
 * (pppoe.c).  All version information wrt this file is located in pppoe.c
 *
 * License:
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 *
 */

#ifdef  __KERNEL__
#include <linux/netdevice.h>
#include <linux/sched.h>
#include <asm/semaphore.h>
#include <linux/ppp_channel.h>
#endif /* __KERNEL__ */

/* For user-space programs to pick up these definitions
 * which they wouldn't get otherwise without defining __KERNEL__
 */
#ifndef AF_PPPOE
#define AF_PPPOE	24
#define PF_PPPOE	AF_PPPOE
#endif /* !(AF_PPPOE) */

/************************************************************************
 *  RFC 2516 puts no real restrictions on the upper limit of the service
 *  or concentrator names.  However, I had to choose something and 16
 *  seemed like a reasonable limit.   So until somebody objects...
 *
 *  Note: RFC 2516 does not specify how a socket interface should be 
 *        applied to PPPoE, so I'm sort of winging it here.
 ***********************************************************************/
#define PPPOE_NMSIZ	16
#define CNCTRTSIZE	48                    /* Some concentrator names are
					       * really long */
struct sockaddr_pppoe {
	sa_family_t	sa_family;	      /* address family, AF_PPPOE */
	char		sa_dev[IFNAMSIZ];     /* device to use */ 
	char		sa_service[PPPOE_NMSIZ]; /* service name */
	char		sa_name[CNCTRTSIZE];    /* concentrator name */
} __attribute__ ((packed));

/***********************************************************************
 * sa_dev  --- specify which device to be using , if blank  any device
 *	   --- must be specified if doing a "connect"
 * sa_service --- service name to offer to clients or to request from 
 *                PPPoE concentrators --- leave blank for any
 * sa_name --- concentrator name to advertise --- for informational
 *             purposes only, used only when doing a listen/accept
 ***********************************************************************/

/*********************************************************************
 * ioctl interface for defining forwarding entries
 ********************************************************************/
struct pppoe_fwd_arg_t {
	unsigned char client[ETH_ALEN];	/* Eth address to provide service for*/
	unsigned char ifname[IFNAMSIZ];	/* Interface to forward over */
	unsigned int  timeout;          /* Inactivity timeout (seconds) */
};

#define PPPOEIOCSFWD	_IOW(0xB1 ,0, sizeof(struct pppoe_fwd_arg_t))
#define PPPOEIOCDFWD	_IOW(0xB1 ,1, sizeof(struct pppoe_fwd_arg_t))
#define PPPOEIOCGFWD	_IOWR(0xB1,2, sizeof(struct pppoe_fwd_arg_t))

#ifdef  __KERNEL__

/* Codes to identify message types */
#define PADI_CODE	0x09
#define PADO_CODE	0x07
#define PADR_CODE	0x19
#define PADS_CODE	0x65
#define PADT_CODE	0xa7

struct pppoe_tag {
	__u16 tag_type;
	__u16 tag_len;
	char tag_data[0];
} __attribute ((packed));

/* Tag identifiers */
#define PTT_EOL		__constant_htons(0x0000)
#define PTT_SRV_NAME	__constant_htons(0x0101)
#define PTT_AC_NAME	__constant_htons(0x0102)
#define PTT_HOST_UNIQ	__constant_htons(0x0103)
#define PTT_AC_COOKIE	__constant_htons(0x0104)
#define PTT_VENDOR 	__constant_htons(0x0105)
#define PTT_RELAY_SID	__constant_htons(0x0110)
#define PTT_SRV_ERR     __constant_htons(0x0201)
#define PTT_SYS_ERR  	__constant_htons(0x0202)
#define PTT_GEN_ERR  	__constant_htons(0x0203)

struct pppoe_hdr {
	__u8 ver : 4;
	__u8 type : 4;
	__u8 code;
	__u16 sid;
	__u16 length;
	struct pppoe_tag tag[0];
} __attribute__ ((packed));

/* PPPoE socket states */
enum {
    PPPOE_SNONE		= 0,  /* Initial state */
    PPPOE_CONNECTED	= 1,  /* Connection established ==TCP_ESTABLISHED */
    PPPOE_SINIT		= 2,  /* Sent discovery initiation */
    PPPOE_SOFFER	= 3,  /* Sent offer message */
    PPPOE_ACCEPT	= 4,  /* Doing an accept operation */
    PPPOE_UNUSED	= 5,  /* This Ssate not in use */
    PPPOE_LISTENING	= 6,  /* Listening for discover initiation msg*/
    PPPOE_DEAD		= 7   
};

extern struct ppp_channel_ops pppoe_chan_ops;

#ifdef CONFIG_PPPOE
extern int  pppoe_proto_init(struct net_proto *np);
#endif /* CONFIG_PPPOE */

#endif /* __KERNEL__ */

#endif /* !(__LINUX_IF_PPPOE_H) */
