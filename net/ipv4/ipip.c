/*
 *	Linux NET3:	IP/IP protocol decoder. 
 *
 *	Version: $Id: ipip.c,v 1.15 1997-10-10 22:41:14 davem Exp $
 *
 *	Authors:
 *		Sam Lantinga (slouken@cs.ucdavis.edu)  02/01/95
 *
 *	Fixes:
 *		Alan Cox	:	Merged and made usable non modular (its so tiny its silly as
 *					a module taking up 2 pages).
 *		Alan Cox	: 	Fixed bug with 1.3.18 and IPIP not working (now needs to set skb->h.iph)
 *					to keep ip_forward happy.
 *		Alan Cox	:	More fixes for 1.3.21, and firewall fix. Maybe this will work soon 8).
 *		Kai Schulte	:	Fixed #defines for IP_FIREWALL->FIREWALL
 *
 *	This program is free software; you can redistribute it and/or
 *	modify it under the terms of the GNU General Public License
 *	as published by the Free Software Foundation; either version
 *	2 of the License, or (at your option) any later version.
 *
 */
 
#include <linux/config.h>
#include <linux/module.h>
#include <linux/types.h>
#include <linux/sched.h>
#include <linux/kernel.h>
#include <asm/uaccess.h>
#include <linux/skbuff.h>
#include <linux/netdevice.h>
#include <linux/in.h>
#include <linux/tcp.h>
#include <linux/udp.h>
#include <linux/if_arp.h>
#include <linux/mroute.h>

#include <net/datalink.h>
#include <net/sock.h>
#include <net/ip.h>
#include <net/icmp.h>
#include <net/protocol.h>
#include <net/ipip.h>

static struct device *ipip_active_tunnels;
static struct device *ipip_tunnels;
static struct ipip_tunnel *ipip_fb_tunnel;

void ipip_err(struct sk_buff *skb, unsigned char *dp, int len)
{
	/* NI */
	return;
}

/*
 *	The IPIP protocol driver.
 *
 *	On entry here
 *		skb->data is the original IP header
 *		skb->nh points to the initial IP header.
 *		skb->h points at the new header.
 */

int ipip_rcv(struct sk_buff *skb, unsigned short len)
{
	struct device *dev;
	struct iphdr *iph;
	struct ipip_tunnel *tunnel;

	/*
	 *	Discard the original IP header
	 */
	 
	skb_pull(skb, skb->h.raw - skb->nh.raw);
	
	/*
	 *	Adjust pointers
	 */
	 
	iph = skb->nh.iph;
	skb->nh.iph = skb->h.ipiph;
	memset(&(IPCB(skb)->opt), 0, sizeof(struct ip_options));

	/*
	 *	If you want to add LZ compressed IP or things like that here,
	 *	and in drivers/net/tunnel.c are the places to add.
	 */
	
	skb->protocol = htons(ETH_P_IP);
	skb->ip_summed = 0;
	skb->pkt_type = PACKET_HOST;

	tunnel = NULL;
	for (dev=ipip_active_tunnels; dev && (tunnel=(struct ipip_tunnel*)dev->priv);
	     dev=tunnel->next_active) {
		if (iph->daddr == tunnel->parms.iph.saddr &&
		    iph->saddr == tunnel->parms.iph.daddr &&
		    (!tunnel->parms.link || tunnel->parms.link == skb->dev->ifindex))
			break;
	}
	if (tunnel == NULL)
		tunnel = ipip_fb_tunnel;
	if (tunnel == NULL) {
		kfree_skb(skb, FREE_READ);
		return -EINVAL;
	}
	tunnel->stat.rx_packets++;
	skb->dev = dev;
	dst_release(skb->dst);
	skb->dst = NULL;
	netif_rx(skb);
	return(0);
}

/*
 *	Okay, this needs to be high enough that we can fit a "standard"
 *	ethernet header and an IP tunnel header into the outgoing packet.
 *	[36 bytes]
 */
 
#define TUNL_HLEN	(((ETH_HLEN+15)&~15)+sizeof(struct iphdr))

static int ipip_tunnel_open(struct device *dev)
{
	MOD_INC_USE_COUNT;

	cli();
	((struct ipip_tunnel*)dev->priv)->next_active = ipip_active_tunnels;
	ipip_active_tunnels=dev;
	sti();
	return 0;
}

static int ipip_tunnel_close(struct device *dev)
{
	struct device **devp;
	struct ipip_tunnel *tunnel;

	for (devp=&ipip_active_tunnels;
	     *devp && (tunnel=(struct ipip_tunnel*)(*devp)->priv);
	     devp=&tunnel->next_active) {
		if (dev == *devp) {
			cli();
			*devp = tunnel->next_active;
			tunnel->next_active = NULL;
			sti();
		}
	}

	MOD_DEC_USE_COUNT;
	return 0;
}

/*
 *	This function assumes it is being called from dev_queue_xmit()
 *	and that skb is filled properly by that function.
 */

static int ipip_tunnel_xmit(struct sk_buff *skb, struct device *dev)
{
	struct net_device_stats *stats;		/* This device's statistics */
	struct ipip_tunnel *tunnel = (struct ipip_tunnel*)dev->priv;
	struct rtable *rt;     			/* Route to the other host */
	struct device *tdev;			/* Device to other host */
	struct iphdr  *tiph;
	struct iphdr  *iph;			/* Our new IP header */
	int    max_headroom;			/* The extra header space needed */
	u8     tos;
	int    iif;

	stats = &(tunnel->stat);
	tiph = &(tunnel->parms.iph);
  
	/*
	 *  First things first.  Look up the destination address in the 
	 *  routing tables
	 */
	iph = skb->nh.iph;
	tos = tunnel->parms.iph.tos;
	if (tos&1)
		tos = iph->tos;

	if (ip_route_output(&rt, tiph->daddr, tiph->saddr, RT_TOS(tos), tunnel->parms.link)) {
		/* No route to host */
		printk ( KERN_INFO "%s: Can't reach target gateway!\n", dev->name);
		stats->tx_errors++;
		dev_kfree_skb(skb, FREE_WRITE);
		return 0;
	}
	tdev = rt->u.dst.dev;

	if (tdev->type == ARPHRD_TUNNEL) { 
		/* Tunnel to tunnel?  -- I don't think so. */
		printk ( KERN_INFO "%s: Packet targetted at myself!\n" , dev->name);
		ip_rt_put(rt);
		stats->tx_errors++;
		dev_kfree_skb(skb, FREE_WRITE);
		return 0;
	}

	skb->h.ipiph = skb->nh.iph;

	/*
	 * Okay, now see if we can stuff it in the buffer as-is.
	 */
	max_headroom = (((tdev->hard_header_len+15)&~15)+sizeof(struct iphdr));

	if (skb_headroom(skb) < max_headroom || skb_shared(skb)) {
		struct sk_buff *new_skb = skb_realloc_headroom(skb, max_headroom);
		if (!new_skb) {
			ip_rt_put(rt);
  			stats->tx_dropped++;
			dev_kfree_skb(skb, FREE_WRITE);
			return 0;
		}
		dev_kfree_skb(skb, FREE_WRITE);
		skb = new_skb;
	}

	skb->nh.iph = (struct iphdr *) skb_push(skb, sizeof(struct iphdr));
	iif = ((struct rtable*)skb->dst)->key.iif;
	memset(&(IPCB(skb)->opt), 0, sizeof(IPCB(skb)->opt));
	dst_release(skb->dst);
	skb->dst = &rt->u.dst;

	/*
	 *	Push down and install the IPIP header.
	 */
	 
	iph 			=	skb->nh.iph;
	memcpy(iph, tiph, sizeof(struct iphdr));
	iph->tos		=	tos;

	/* If ttl was specified, we set it, but only
	   for locally originated packets.
	   It allows to use OSPF/RIPv2 over tunnels, but still
	   prevents cathastrophic (checked ;-) tunnel loops.
	 */
	if (iif || !tiph->ttl)
		iph->ttl	=	skb->h.ipiph->ttl;
	iph->tot_len		=	htons(skb->len);
	iph->id			=	htons(ip_id_count++);
	ip_send_check(iph);

	stats->tx_bytes += skb->len;
	ip_send(skb);

	/* Record statistics and return */
	stats->tx_packets++;
	return 0;
}

static int
ipip_tunnel_ioctl (struct device *dev, struct ifreq *ifr, int cmd)
{
	struct ipip_parms p;

	switch (cmd) {
	case SIOCGTUNNEL:
		memcpy(&p, &((struct ipip_tunnel*)dev->priv)->parms, sizeof(p));
		if (copy_to_user(ifr->ifr_ifru.ifru_data, &p, sizeof(p)))
			return -EFAULT;
		return 0;

	case SIOCSTUNNEL:
		if (copy_from_user(&p, ifr->ifr_ifru.ifru_data, sizeof(p)))
			return -EFAULT;
		if (p.iph.version != 4 || p.iph.protocol != IPPROTO_IPIP ||
		    p.iph.ihl != 5 || p.iph.frag_off&htons(IP_MF|IP_OFFSET) || 
		    !p.iph.saddr || !p.iph.daddr)
			return -EINVAL;

		start_bh_atomic();
		memcpy(&((struct ipip_tunnel*)dev->priv)->parms, &p, sizeof(p));
		end_bh_atomic();
		return 0;

	default:
		return -EINVAL;
	}
}

static struct net_device_stats *ipip_tunnel_get_stats(struct device *dev)
{
	return &(((struct ipip_tunnel*)dev->priv)->stat);
}


void ipip_tunnel_destroy(struct device *dev)
{
	struct device *d, **dp;

	for (dp=&ipip_tunnels; (d=*dp) != NULL;
	     dp=&((struct ipip_tunnel*)dev->priv)->next) {
		if (d != dev)
			continue;
		*dp = ((struct ipip_tunnel*)dev->priv)->next;
		kfree(dev->priv);
		dev->priv = NULL;
	}
}

EXPORT_SYMBOL(ipip_tunnel_init);

int ipip_tunnel_init(struct device *dev)
{
	struct ipip_tunnel *tunnel;
	struct iphdr *iph;

	dev->priv = kmalloc(sizeof(struct ipip_tunnel), GFP_KERNEL);
	if (dev->priv == NULL)
		return -ENOBUFS;
	tunnel = (struct ipip_tunnel*)dev->priv;
	memset(tunnel, 0, sizeof(*tunnel));
	iph = &tunnel->parms.iph;

	dev->destructor		= ipip_tunnel_destroy;
	dev->open		= ipip_tunnel_open;
	dev->stop		= ipip_tunnel_close;
	dev->hard_start_xmit	= ipip_tunnel_xmit;
	dev->get_stats		= ipip_tunnel_get_stats;
	dev->do_ioctl		= ipip_tunnel_ioctl;
	
	dev_init_buffers(dev);

	dev->hard_header	= NULL;
	dev->rebuild_header 	= NULL;
	dev->set_mac_address 	= NULL;
	dev->hard_header_cache 	= NULL;
	dev->header_cache_update= NULL;

	dev->type		= ARPHRD_TUNNEL;
	dev->hard_header_len 	= TUNL_HLEN;
	dev->mtu		= 1500-sizeof(struct iphdr);
	dev->flags		= IFF_NOARP|IFF_POINTOPOINT;

	memset(iph, 0, sizeof(*iph));
	iph->version		= 	4;
	iph->protocol		=	IPPROTO_IPIP;
	iph->ihl		=	5;

	cli();
	ipip_tunnels=dev;
	tunnel->next=ipip_tunnels;
	sti();

	return 0;
}


#ifdef MODULE

static struct inet_protocol ipip_protocol = {
  ipip_rcv,             /* IPIP handler          */
  ipip_err,             /* TUNNEL error control */
  0,                    /* next                 */
  IPPROTO_IPIP,         /* protocol ID          */
  0,                    /* copy                 */
  NULL,                 /* data                 */
  "IPIP"                /* name                 */
};


/*
 *	And now the modules code and kernel interface.
 */

int init_module( void) 
{
	inet_add_protocol(&ipip_protocol);
	return 0;
}

void cleanup_module( void) 
{
	struct device *dev, *dev_next;
	struct ipip_tunnel *tunnel;

	if ( inet_del_protocol(&ipip_protocol) < 0 )
		printk(KERN_INFO "ipip close: can't remove protocol\n");

	for (dev=ipip_tunnels; dev; dev=dev_next) {
		tunnel=(struct ipip_tunnel*)dev;
		dev_next = tunnel->next;
		unregister_netdevice(dev);
		kfree(dev->priv);
		kfree(dev);
	}
}

#endif
