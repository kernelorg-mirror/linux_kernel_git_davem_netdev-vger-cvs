#ifndef _IF_TUNNEL_H_
#define _IF_TUNNEL_H_

#define SIOCGTUNNEL   (SIOCDEVPRIVATE + 0)
#define SIOCSTUNNEL   (SIOCDEVPRIVATE + 1)

struct ipip_parms
{
	int			link;
	struct iphdr		iph;
};

#endif /* _IF_TUNNEL_H_ */
