/*
 *
 *	Flow based forwarding rules (usage: firewalling, etc)
 *
 */

#ifndef _NET_FLOW_H
#define _NET_FLOW_H

struct flowi {
	int	proto;		/*	{TCP, UDP, ICMP}	*/

	union {
		struct {
			__u32			daddr;
			__u32			saddr;
		} ip4_u;
		
		struct {
			struct in6_addr *	daddr;
			struct in6_addr *	saddr;
		} ip6_u;
	} nl_u;

	struct device	*dev;

	union {
		struct {
			__u16	sport;
			__u16	dport;
		} ports;

		struct {
			__u8	type;
			__u8	code;
		} icmpt;

		unsigned long	data;
	} uli_u;
};

#define FLOWR_NODECISION	0	/* rule not appliable to flow	*/
#define FLOWR_SELECT		1	/* flow must follow this rule	*/
#define FLOWR_CLEAR		2	/* priority level clears flow	*/
#define FLOWR_ERROR		3

struct fl_acc_args {
	int	type;


#define FL_ARG_FORWARD	1
#define FL_ARG_ORIGIN	2

	union {
		struct sk_buff		*skb;
		struct {
			struct sock	*sk;
			struct flowi	*flow;
		} fl_o;
	} fl_u;
};


struct pkt_filter {
	atomic_t		refcnt;
	unsigned int		offset;
	__u32			value;
	__u32			mask;
	struct pkt_filter	*next;
};

#define FLR_INPUT		1
#define FLR_OUTPUT		2

struct flow_rule {
	atomic_t			refcnt;
	int				valid;
	int				type;
	union {
		struct pkt_filter	*filter;
		struct sock		*sk;
	} u;
	struct flow_rule_ops		*ops;
	unsigned char			private[0];
};

struct flow_rule_ops {
	int			(*accept)(struct dst_entry *,
					  struct fl_acc_args *args);
	struct dst_entry *	(*rt_cache)(struct dst_entry *frule,
					    struct dst_entry *rt,
					    struct fl_acc_args *args);
	void			(*destroy)(struct flow_rule *);
};


static __inline__ struct flow_rule * flow_clone(struct flow_rule *rule)
{
	if (rule)
	{
		atomic_inc(&rule->refcnt);
	}
	return rule;
}

static __inline__ void flow_release(struct flow_rule *rule)
{
	if (atomic_dec_and_test(&rule->refcnt))
		rule->ops->destroy(rule);
}

#endif
