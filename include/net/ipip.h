#ifndef __NET_IPIP_H
#define __NET_IPIP_H 1

#include <linux/if_tunnel.h>

extern void ipip_err(struct sk_buff *skb, unsigned char*, int);
extern int ipip_rcv(struct sk_buff *skb, unsigned short len);

struct ipip_tunnel
{
	struct device		*next;
	struct device		*next_active;
	struct ipip_parms	parms;
	struct net_device_stats	stat;
	char 			name[0];
};

extern int ipip_tunnel_init(struct device *dev);

#endif
