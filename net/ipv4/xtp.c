/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of the XTP module (xtp.c).
 *
 * Version:	xtp.c	0.0.1	08/10/97
 *		0812
 *
 * Authors:	Vince Lo Faso, <vincenzo@cs.concordia.ca>
 *
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 */

#include <asm/types.h>
#include <linux/types.h>
#include <net/tcp.h>
#include <net/xtp.h>

extern struct xtp_mib xtp_statistics;
extern struct sock *CT[MAXKEYINDEX];
extern CTused;

struct sock *xtp_active_hash[XTP_ACTIVE_HTABLE_SIZE];
struct sock *xtp_listen_hash[XTP_LISTEN_HTABLE_SIZE];
struct sock *xtp_port_hash[XTP_PORT_HTABLE_SIZE];

/* NOTE: all hash functions are taken from DaveM's tcp implementation.
 *	 XTP, like TCP, really needs three separate hash tables.  
 *	 Unless there are reasons for changing, XTP will follow TCP's
 *	 hash implementation  (VL).
 */

static __inline__ int xtp_active_hashfn(__u32 laddr, __u16 lport,
					__u32 faddr, __u16 fport)
{
	return ((laddr ^ lport) ^ (faddr ^ fport)) & ((XTP_ACTIVE_HTABLE_SIZE/2) - 1);
}


static __inline__ int xtp_sk_active_hashfn(struct sock *sk)
{
	__u32 laddr=sk->rcv_saddr;
	__u16 lport=sk->num;
	__u32 faddr=sk->daddr;
	__u16 fport=sk->dummy_th.dest;

	return xtp_active_hashfn(laddr,lport,faddr,fport);
}


static int xtp_verify_bind(struct sock *sk, unsigned short snum)
{
	struct sock *sk2;
	int retval=0, sk_reuse=sk->reuse;
	unsigned char state;
	int sk2_reuse;

	SOCKHASH_LOCK();
	sk2 = xtp_port_hash[xtp_port_hashfn(snum)];
	for(; sk2 != NULL; sk2 = sk2->bind_next) {
		if((sk2->num == snum) && (sk2 != sk)) {
			state=sk2->state;
			sk2_reuse=sk2->reuse;
			if(!sk2->rcv_saddr || !sk->rcv_saddr) {
				if((!sk2_reuse)	|| (!sk_reuse) || (state==TCP_LISTEN)) {
					retval=1;
					break;
				}
			} else if(sk2->rcv_saddr == sk->rcv_saddr) {
				if((!sk2_reuse) || (!sk_reuse) || (state==TCP_LISTEN)) {
					retval=1;
					break;
				}
			}
		}
	}
	SOCKHASH_UNLOCK();
	return retval;
}


static __inline__ int xtp_lport_inuse(int num)
{
	struct sock *sk = xtp_port_hash[xtp_port_hashfn(num)];

	for(; sk != NULL; sk = sk->bind_next) {
		if(sk->num == num)
			return 1;
	}
	return 0;
}


/* Find a "good" local port, this is family independant.
 * There are several strategies working in unison here to
 * get the best possible performance.  The current socket
 * load is kept track of, if it is zero there is a strong
 * likely hood that there is a zero length chain we will
 * find with a small amount of searching, else the load is
 * what we shoot for for when the chains all have at least
 * one entry.  The base helps us walk the chains in an
 * order such that a good chain is found as quickly as possible.  -DaveM
 */
unsigned short xtp_good_socknum(void)
{
	static int start = PROT_SOCK;
	static int binding_contour = 0;
	int best = 0;
	int size = 32767; /* a big num. */
	int retval = 0, i, end, bc;

	SOCKHASH_LOCK();
	i = xtp_port_hashfn(start);
	end = i + XTP_PORT_HTABLE_SIZE;
	bc = binding_contour;
	do {
		struct sock *sk = xtp_port_hash[xtp_port_hashfn(i)];
		if(!sk) {
			retval=(start + i);
			start=(retval + 1);

			/* Check for decreasing load. */
			if(bc != 0)
				binding_contour = 0;
			goto done;
		} else {
			int j = 0;
			do { 
				sk = sk->bind_next; 
			} while(++j < size && sk);
			if(j < size) {
				best = (start + i);
				size = j;
				if(bc && size <= bc) {
					start = best + 1;
					goto verify;
				}
			}
		}
	} while(++i != end);

	/* Socket load is increasing, adjust our load average. */
	binding_contour = size;
verify:
	if(size < binding_contour)
		binding_contour = size;

	if(best > 32767)
		best -= (32768 - PROT_SOCK);

	while(xtp_lport_inuse(best))
		best += XTP_PORT_HTABLE_SIZE;
	retval = best;
done:
	if(start > 32767)
		start -= (32768 - PROT_SOCK);

	SOCKHASH_UNLOCK();

	return retval;
}


static void xtp_hash(struct sock *sk)
{
	unsigned char state;

	SOCKHASH_LOCK();
	state = sk->state;
	if(state != TCP_CLOSE || !sk->dead) {
		struct sock **skp;

		if(state == TCP_LISTEN)
			skp = &xtp_listen_hash[xtp_sk_listen_hashfn(sk)];
		else
			skp = &xtp_active_hash[xtp_sk_active_hashfn(sk)];

		if((sk->next = *skp) != NULL)
			(*skp)->pprev = &sk->next;
		*skp = sk;
		sk->pprev = skp;
		xtp_sk_bindify(sk);
	}
	SOCKHASH_UNLOCK();
}


static void xtp_unhash(struct sock *sk)
{
	SOCKHASH_LOCK();
	if(sk->pprev) {
		if(sk->next)
			sk->next->pprev = sk->pprev;
		*sk->pprev = sk->next;
		sk->pprev = NULL;
		xtp_sk_unbindify(sk);
	}
	SOCKHASH_UNLOCK();
}


static void xtp_rehash(struct sock *sk)
{
	unsigned char state;

	SOCKHASH_LOCK();
	state = sk->state;
	if(sk->pprev) {
		if(sk->next)
			sk->next->pprev = sk->pprev;
		*sk->pprev = sk->next;
		sk->pprev = NULL;
		xtp_sk_unbindify(sk);
	}
	if(state != TCP_CLOSE || !sk->dead) {
		struct sock **skp;

		if(state == TCP_LISTEN) {
			skp = &xtp_listen_hash[xtp_sk_listen_hashfn(sk)];
		} else {
			/* NOTE: the TIME_WAIT never applies to XTP.  For
			 * now leave it here.  Clean it up at a later date (VL).
			 */
			int hash= xtp_sk_active_hashfn(sk);
			if(state == TCP_TIME_WAIT)
				hash += (XTP_ACTIVE_HTABLE_SIZE/2);
			skp = &xtp_active_hash[hash];
		}

		if((sk->next = *skp) != NULL)
			(*skp)->pprev = &sk->next;
		*skp = sk;
		sk->pprev = skp;
		xtp_sk_bindify(sk);
	}
	SOCKHASH_UNLOCK();
}


/* Don't inline this cruft.  Here are some nice properties to
 * exploit here.  The BSD API does not allow a listening TCP
 * to specify the remote port nor the remote address for the
 * connection.  So always assume those are both wildcarded
 * during the search since they can never be otherwise.
 */
struct sock *xtp_lookup_listener(u32 daddr, unsigned short hnum)
{
	struct sock *sk;
	struct sock *result = NULL;

	for(sk = xtp_listen_hash[xtp_listen_hashfn(hnum)]; sk; sk = sk->next) {
		if(sk->num == hnum) {
			__u32 rcv_saddr = sk->rcv_saddr;

			if(rcv_saddr) {
				if(rcv_saddr == daddr)
					return sk; /* Best possible match. */
			} else if(!result)
				result = sk;
		}
	}
	return result;
}


/* Sockets in TCP_CLOSE state are _always_ taken out of the hash, so
 * we need not check it for TCP lookups anymore, thanks Alexey. -DaveM
 */
static inline struct sock *__xtp_lookup(struct xtphdr *th,
					   u32 saddr, u16 sport, u32 daddr, u16 dport)
{
	unsigned short hnum = ntohs(dport);
	struct sock *sk;
	int hash = xtp_active_hashfn(daddr, hnum, saddr, sport);

	/* Optimize here for direct hit, only listening connections can
	 * have wildcards anyways.  It is assumed that this code only
	 * gets called from within NET_BH.
	 */
	for(sk = xtp_active_hash[hash]; sk; sk = sk->next)
		if(sk->daddr		== saddr		&& /* remote address */
		   sk->dummy_th.dest	== sport		&& /* remote port    */
		   sk->num		== hnum			&& /* local port     */
		   sk->rcv_saddr	== daddr)		   /* local address  */
			goto hit; /* You sunk my battleship! */

	/* Must check for a TIME_WAIT'er before going to listener hash. */
	for(sk = xtp_active_hash[hash+(XTP_ACTIVE_HTABLE_SIZE/2)]; sk; sk = sk->next)
		if(sk->daddr		== saddr		&& /* remote address */
		   sk->dummy_th.dest	== sport		&& /* remote port    */
		   sk->num		== hnum			&& /* local port     */
		   sk->rcv_saddr	== daddr)		   /* local address  */
			goto hit;

	sk = xtp_lookup_listener(daddr, hnum);
hit:
	return sk;
}


__inline__ struct sock *xtp_lookup(u32 saddr, u16 sport, u32 daddr, u16 dport)
{
	return __xtp_lookup(0, saddr, sport, daddr, dport);
}


/*
 * Check that a TCP address is unique, don't allow multiple
 * connects to/from the same address
 *	I don't think this applies to XTP.  The xtp key/context will 
 *	always be different. (VL)
 */
static int xtp_unique_address(u32 saddr, u16 snum, u32 daddr, u16 dnum)
{
	int retval = 1, hashent = xtp_active_hashfn(saddr, snum, daddr, dnum);
	struct sock * sk;

	/* Make sure we are allowed to connect here.
	 * But freeze the hash while we snoop around.
	 */
	SOCKHASH_LOCK();
	sk = xtp_active_hash[hashent];
	for (; sk != NULL; sk = sk->next) {
		if(sk->daddr		== daddr		&& /* remote address */
		   sk->dummy_th.dest	== dnum			&& /* remote port */
		   sk->num		== snum			&& /* local port */
		   sk->saddr		== saddr) {		   /* local address */
			retval = 0;
			goto out;
		}
	}

	/* Must check TIME_WAIT'ers too. */
	sk = xtp_active_hash[hashent + (XTP_ACTIVE_HTABLE_SIZE/2)];
	for (; sk != NULL; sk = sk->next) {
		if(sk->daddr		== daddr		&& /* remote address */
		   sk->dummy_th.dest	== dnum			&& /* remote port */
		   sk->num		== snum			&& /* local port */
		   sk->saddr		== saddr) {		   /* local address */
			retval = 0;
			goto out;
		}
	}
out:
	SOCKHASH_UNLOCK();
	return retval;
}


void xtp_err(struct sk_buff *skb, unsigned char *dp)
{
	printk("XTP_ERR called\n");
}

int xtp_connect(struct sock *sk, struct sockaddr *uaddr, int addr_len)
{
	int tmp;
	struct rtable *rt;
	struct sockaddr_in *usin = (struct sockaddr_in *) uaddr;
	struct xtp_ctxt *ch=&(sk->tp_pinfo.af_xtp);

	/* TEMP */
	if (ch==NULL) {
		printk(KERN_DEBUG "Found NULL ch in xtpconnect\n");
		return(-1);
	}

	/* Internal Checks */
	if (sk->state != TCP_CLOSE || ch->cstate > xtpACTIVE) 
		return(-EISCONN);

	/* Don't allow a double connect. */
	if (sk->daddr)
		return(-EINVAL);
	if (addr_len < sizeof(struct sockaddr_in))
		return(-EINVAL);
	if (usin->sin_family != AF_INET) {
		static int complained;
		if (usin->sin_family)
			return(-EAFNOSUPPORT);
		if (!complained++)
			printk(KERN_DEBUG "%s forgot to set "
			       "AF_INET in " __FUNCTION__ "\n",
			       current->comm);
	}

	if (sk->dst_cache) {
		dst_release(sk->dst_cache);
		sk->dst_cache=NULL;
	}

	tmp=ip_route_connect(&rt,usin->sin_addr.s_addr, sk->saddr,
			     RT_TOS(sk->ip_tos)|(sk->localroute || 0));
	if (tmp < 0)
		return tmp;

	if (rt->rt_flags&(RTF_MULTICAST|RTF_BROADCAST)) {
		ip_rt_put(rt);
		return -ENETUNREACH;
	}

	lock_sock(sk);
	sk->dst_cache = &rt->u.dst;
	if (sk->priority == SOPRI_NORMAL)
		sk->priority = rt->u.dst.priority;

	sk->err=0;

	/* Set ADDRESS Info */
	sk->daddr = rt->rt_dst;
	if (!sk->saddr)
		sk->saddr = rt->rt_src;
	sk->rcv_saddr = sk->saddr;
	sk->dummy_th.dest = usin->sin_port;

	/* Put the address info into the context */
	ch->dsthost=sk->daddr;
	ch->srchost=sk->saddr;
	ch->dstport=ntohs(usin->sin_port);
	ch->srcport=ntohs(sk->num);
	/*ParseCH(ch);*/

	/*  Set MTU  */
	sk->mtu = rt->u.dst.pmtu;
	if ( (sk->ip_pmtudisc==IP_PMTUDISC_DONT ||
	      (sk->ip_pmtudisc==IP_PMTUDISC_WANT && rt->rt_flags&RTF_NOPMTUDISC)) &&
	     rt->u.dst.pmtu > 576)
		sk->mtu = 576;
	if(sk->mtu < 64)
		sk->mtu = 64;	/* Sanity limit */
 
	/* Set MSS */
	if (sk->user_mss)
		sk->mss = sk->user_mss;
	else
		sk->mss = (sk->mtu - sizeof(struct iphdr) - sizeof(struct xtphdr));
	if (sk->mss < 1) {
		printk(KERN_DEBUG "initial sk->mss below 1\n");
		sk->mss = 1;	/* Sanity limit */
	}
	ch->maxdata=sk->mss;
	release_sock(sk);

	switch (sk->type) {
	case SOCK_WEB:
		SetCState(sk,webCONNECTING);
		break;

	case SOCK_STREAM:
		cli();
		SetCmdOpt(ch,SREQ);
		SetCState(sk,strmCONNECTING);
		if (SendFIRST(sk,NULL,0) < 0)
			return(-880);
		sti();
		while ( (ch->cstate==strmCONNECTING) || (ch->cstate==xtpSYNC) )	{
			interruptible_sleep_on(sk->sleep);
			if (current->signal & ~current->blocked)
				sk->err=1;
			if (ch->cstate >= xtpEND  ||  sk->err)
				return(-888);
		}
		break;

	case SOCK_DGRAM:
		cli();
		SetCmdOpt(ch,SREQ);
		if (SendFIRST(sk,NULL,0) < 0)
			return(-881);
		SetCState(sk,dgramACTIVE);
		sti();
		break;
	};

	/* At this point the connect was successful */
	/* Start the ASSOC Timer [the XTP Spec calls this xxxx */
	ch->assoc_timer.expires=jiffies+ch->assocTMO;
	ch->assoc_timer.data=(unsigned long)sk;
	add_timer(&(ch->assoc_timer));
	return(0);


/**********************
buff = sock_wmalloc(sk, MAX_SYN_SIZE, 0, GFP_KERNEL);
if (buff == NULL) 
	{
	release_sock(sk);
	return(-ENOBUFS);
	}

 Put in the IP header and routing stuff. 
tmp = ip_build_header(buff, sk);
if (tmp < 0) 
	{
	kfree_skb(buff, FREE_WRITE);
	release_sock(sk);
	return(-ENETUNREACH);
	}

xh = (struct xtphdr *) skb_put(buff,sizeof(struct xtphdr));
buff->h.xh = xh;

memcpy(xh,(void *)&(sk->dummy_th), sizeof(*xh));
buff->seq = sk->write_seq++;
buff->end_seq = sk->write_seq;
***********************************************/

/* Socket identity change complete, no longer
 * in TCP_CLOSE, so rehash.
 */
/****************
buff->csum = 0;
xtp_rehash(sk);

skb_queue_tail(&sk->write_queue, buff);

buff->when = jiffies;

skb1 = skb_clone(buff, GFP_KERNEL);
ip_queue_xmit(skb1);

release_sock(sk);
*********************/
}


struct sock *xtp_accept(struct sock *sk, int flags)
{
	return(0);
}


int xtpaccept(struct sock *sk, struct sock *newsk, int flags)
{
	__u32 ach=0;
/********************************************************************
__u32 ch,newch,ach;
struct rtable *rt=NULL;
int x;

ch=sk->xtpnum;
newch=newsk->xtpnum;
if (CT[ch].c->cstate != xtpLISTEN)
	return(-1);

xtp_terminate(newch);
newch=0;

while (CT[ch].c->lqueue.lq_waccept==0)
	{
	interruptible_sleep_on(sk->sleep);
	if (current->signal & ~current->blocked)
		{
		#ifdef XTPDEBUG
			printk("XTPACCEPT: returned from sleep, an error\n"); 
		#endif
		sk->err=1;
		return(-1);
		}
	}

ach=0;
cli();
for (x=0; x < CT[ch].c->lqueue.lq_len; x++)
	{
	if ( CT[ch].c->lqueue.lq[x].lstate==LQWACCEPT )
		{
		CT[ch].c->lqueue.lq[x].lstate=LQUSED;
		ach=CT[ch].c->lqueue.lq[x].ch;
		CT[ch].c->lqueue.lq_waccept--;
		break;
		}
	}
sti();


CT[ach].c->sk=newsk;
newsk->xtpnum=ach;
newsk->saddr=sk->saddr; 
newsk->rcv_saddr=sk->rcv_saddr;
newsk->daddr=CT[ach].c->dsthost;

newsk->dummy_th.source=CT[ach].c->srcport;
newsk->dummy_th.dest=CT[ach].c->dstport;

rt=ip_rt_route(newsk->daddr,newsk->localroute);
if (rt==NULL)
	return(-920);
newsk->mtu=rt->rt_mtu;
newsk->ip_route_cache=rt;

CT[ach].c->sreq_timer.function=&ProcExpSREQTimer;
CT[ach].c->sreq_timer.expires=0;
CT[ach].c->sreq_timer.data=(unsigned long)newsk;

CT[ach].c->handshake_timer.function=&CheckHSTimer;
CT[ach].c->handshake_timer.expires=0;
CT[ach].c->handshake_timer.data=(unsigned long)newsk;

CT[ach].c->assoc_timer.expires=jiffies+CT[ach].c->assocTMO;
CT[ach].c->assoc_timer.data=(unsigned long)newsk;
add_timer(&CT[ach].c->assoc_timer);
**********************************************************************/
	return(ach);
}  /* xtpaccept */


void xtp_retransmit(struct sock *sk, int all)
{
	printk("XTP_RETRANSMIT called\n");
}


void xtp_write_wakeup(struct sock *sk)
{
	printk("XTP_WRITE_WAKEUP called\n");
}

void xtp_read_wakeup(struct sock *sk)
{
	printk("XTP_READ_WAKEUP called\n");
}

int xtpcount=0; 

int xtp_rcv(struct sk_buff *skb, unsigned short len)
{
	struct xtp_ctxt *ch;
	struct sock *sk;
	struct xtphdr *hdr;
	struct xtp_first_pk *F;
	__u16 chcrc, oldcrc;
	__u32 saddr, daddr;
	__u32 hashkey;

	saddr=skb->nh.iph->saddr;
	daddr=skb->nh.iph->daddr;
	hdr=skb->h.xh;
	skb_pull(skb,skb->h.raw - skb->data);

	oldcrc=hdr->check;
	hdr->check=0;
	if (hdr->cmd.opt & NOCHECK)
		chcrc=xsum(sizeof(*hdr),(__u16 *)hdr);
	else
		chcrc=xsum(len,(__u16 *)hdr);
	if (oldcrc!=chcrc) {
		printk("XTP Note: different XSUM, in xtp packet=%u, "
		       "calculated=%u\n", oldcrc, chcrc);
		kfree_skb(skb,FREE_WRITE);
		return(-1);
 	}
	if (!(hdr->cmd.ptype & XTP4)) {
		printk("XTP Note: Received non-version 4 xtp packet\n");
		kfree_skb(skb,FREE_WRITE);
		return(-1);
	}

	if (hdr->key.inst & RTN) {
		hashkey=hdr->key.key & (MAXKEYINDEX-1);
		if (CT[hashkey] == NULL) {
			printk(KERN_DEBUG "XTP Note: Return key invalid, key=%u\n",
			       hashkey);
			kfree_skb(skb,FREE_WRITE);
			return(-1);
		}
		sk=CT[hashkey];
		ch=&(sk->tp_pinfo.af_xtp);
		if (ch->key.inst != hdr->key.inst) {
			printk(KERN_DEBUG "XTP Note: Return key has different "
			       "instance value\n");
			kfree_skb(skb,FREE_WRITE);
			return(-1);
		}
		if (ch->cstate==xtpZOMBIE) {
			ch->rcvd_sync=hdr->sync;
			/*
			 * if (SendAControlPk(cth) < 0) {
			 *	printk(KERN_DEBUG "Err num1\n");
			 *	return(-1);
			 * }
			 */
			return(1);
		}
     	} else if (hdr->cmd.ptype==FIRST) {
		printk(KERN_DEBUG "FOUND First Pk\n");
		F=(struct xtp_first_pk *)hdr;
		/* security check */
		if (F->aseg.srchost != saddr) {
			printk(KERN_DEBUG "\n*** Found a pk with diff saddr "
			       "and pk_saddr\n");
			return(-1);
		}

		sk=xtp_lookup_listener(daddr,F->aseg.dstport);

		if (sk == NULL)
			printk(KERN_DEBUG "Unsuccessful lookup\n");
		else
			printk(KERN_DEBUG "Successful lookup\n");
		
		ParseHDR((char *)hdr);
		/*
		 * if ( (ret=FirstPacketMatching((char *)pkhdr,skb->saddr,&cth)) <= 0)
		 * {
		 * 	if (ret != 0)
		 * 		SendDIAG(skb,1,1,"Context Refused: No Listener\0");
		 *	kfree_skb(skb,FREE_READ);
		 * 	return(-1);
		 * }
		 */
	}


/*ParseSKB(skb);
ParseSKB2(skb); */

	kfree_skb(skb,FREE_WRITE);
	return(0);

/********************************************************************
struct xtphdr *pkhdr;
int rc,ret;
unsigned short ss,ss1;


xtpcount++;

TTTTTTTTTTTTTT
int drop;
drop=xtpcount % 8;
printk("XTPRCV: count=%d, drop=%d: daddr=%u, saddr=%u, len=%u\n",xtpcount,drop,daddr,saddr,len);
if (drop==0)
	{	
	printk("\n **** DROPPING a Packet:\n");
	kfree_skb(skb,FREE_READ);
	return(-1);
	}
TTTTTTTTTTTTTTTTTTTTTTT

CT[0].c->last_recv=jiffies;
CT[0].c->num_pkrcvd++;
skb_pull(skb,skb->ip_hdr->ihl*4);
skb->h.xh=(struct xtphdr *)skb->data;

skb->saddr=saddr;
skb->daddr=daddr;
skb->dev=dev;

pkhdr=(struct xtphdr *)skb->data;
pkhdr->key.inst=ntohl(pkhdr->key.inst);
pkhdr->key.key=ntohl(pkhdr->key.key);
memcpy(&ss,&pkhdr->cmd,2);
ss1=htons(ss);
memcpy(&pkhdr->cmd,&ss1,2);
pkhdr->dlen=ntohl(pkhdr->dlen);

else    
     	{   
	if (ContextLookUp(pkhdr->key,skb->saddr,(int *)&cth) == 1)
		{
		if (pkhdr->cmd.ptype==FIRST)
			{
			if (pkhdr->cmd.opt & SREQ)
				{
				CT[cth].c->rcvd_sync=pkhdr->sync;
				if (SendAControlPk(cth) < 0)
					{
					ParseHDR((char *)pkhdr);
					printk("Err num2, xtprcv\n");
					return(-1);
					}
				}	
			return(1);
			}
		}
	else    
		{
		if (pkhdr->cmd.ptype==FIRST)
			{
			if ( (ret=FirstPacketMatching((char *)pkhdr,skb->saddr,&cth)) <= 0)
				{
				if (ret != 0)
					SendDIAG(skb,1,1,"Context Refused: No Listener\0");
				kfree_skb(skb,FREE_READ);
				return(-1);
				}
			}
		else
			{
   			SendDIAG(skb,3,0,"Invalid Conext: Non-FIRST Packet cannot be matched to a context\0");
			kfree_skb(skb,FREE_READ);
   			return(-1);
   			}
        	}
     	}

if (pkhdr->cmd.opt & SORT)
	rc=ServiceInBData(cth,skb);
else
	rc=ServiceInBData(cth,skb);

if (rc < 0)
	{
	printk("\nXTPRCV: return from serviceinbdata was an error\n");
	kfree_skb(skb,FREE_READ);
	}
if (skb->free)
	{
	kfree_skb(skb,FREE_READ);
	}

CT[cth].c->num_pkrcvd++;
CT[cth].c->last_recv=jiffies;
**************************************************************/
	return(1);
}


int xtp_ioctl(struct sock *sk, int cmd, unsigned long arg)
{
	printk("XTP_IOCTL called\n");
	return(1);
}


void xtp_shutdown(struct sock *sk, int how)
{
/********************************************************************
int method;
__u32 ch;

ch=sk->xtpnum;
method=--how;
if (CT[ch].c->cstate > xtpZOMBIE)  
	{
	#ifdef XTPDEBUGAPI
		printk("XTPSHUT: already end state\n");
	#endif
	return;
	}
if (method < 0 || method > 2)
	{		
	printk("Cannot shutdown using method %d for ch=%u\n",method,ch);
	return;
	}
	
switch (sk->type)
	{
	case SOCK_WEB:
	#ifdef XTPDEBUGAPI
		if (CT[ch].c->InBstate != queCLOSED)
			{
			printk("XTP_SHUTDOWN: inbstate for ch=%u is %d\n",ch,CT[ch].c->InBstate);
			}
		if (CT[ch].c->outbstate != queCLOSED)
			{
			printk("XTP_SHUTDOWN: outbstate for ch=%u is %d\n",ch,CT[ch].c->outbstate);
			}
	#endif
	break;

	case SOCK_DGRAM:
	if (method==2)
		{
		cli();
		SetCmdOpt(ch,END|WCLOSE);
		if (SendCNTL(ch) < 0)
			return;
		SetCState(ch,dgramWCLOSED);
		ShutdownCH(ch);
		sti();
		}
	else if (method==0)
		{
		if (!(CT[ch].c->opt & RCLOSE))
			{	
			SetInBState(ch,quePUSH);
			SetInBState(ch,queCLOSED);	
			}
		}
	else 
		{
		if (!(CT[ch].c->opt & WCLOSE))
			{
			cli();
			SetOutBState(ch,queCLOSED);
			SetCmdOpt(ch,WCLOSE);
			if (SendAControlPk(ch) < 0)
				{
				sti();
				printk("Err num2, shutdown, ch=%u\n",ch);
				return;
				}
			sti();
			}
		}
	break;	

 	case SOCK_XTPSTREAM:
	if (method==2)
		{
		if (CT[ch].c->cstate==strmRCLOSED)
			{
			#ifdef XTPDEBUGAPI
				printk("XTPSHUDOWN: has been initiated by dest context\n");
			#endif
			break;
			}
		else
			{
			cli();
			SetCmdOpt(ch,SREQ|WCLOSE);
			if (SendCNTL(ch) < 0)
				return;
			SetCState(ch,strmWCLOSEpending);
			sti();
			}
		while (CT[ch].c->cstate < xtpZOMBIE)
			{
			#ifdef XTPDEBUGAPI
				printk("Going to sleep for stream WCLOSE\n");
			#endif
			interruptible_sleep_on(sk->sleep);
			if (current->signal & ~current->blocked)
				sk->err=1;
			if (sk->err) 
				return;
			}
		}
	else if (method==0)
		{
		if (!(CT[ch].c->opt & RCLOSE))
			{	
			SetInBState(ch,quePUSH);
			SetInBState(ch,queCLOSED);	
			}
		}
	else
		{
		if (!(CT[ch].c->opt & WCLOSE))
			{
			cli();
			SetOutBState(ch,queCLOSED);
			SetCmdOpt(ch,WCLOSE|SREQ);
			if (SendAControlPk(ch) < 0)
				{
				sti();
				printk("Err num3\n");	
				return;
				}
			sti();
			}
		}
	break;
	}

#ifdef XTPDEBUGAPI
	printk("Ending shutdown syscall for ch=%u\n",ch);
#endif
******************************************************************/
}


int xtp_setsockopt(struct sock *sk, int level, int optname, char *optval, int optlen)
{
	printk("XTP_SETSOCKOPT is called\n");
	return(1);
}


int xtp_getsockopt(struct sock *sk, int level, int optname, char *optval, int *optlen)
{
	printk("XTP_GETSOCKOPT called\n");
	xtp_unique_address(1,1,1,1);
	return(1);
}


int xtp_sendmsg(struct sock *sk, struct msghdr *msg, int len)
{
	int bufflen=0;
/********************************************************************
__u32 ch;
int eom,bufflen,ret;
char *buff;

ch=sk->xtpnum;
CT[ch].c->sk->sndbuf=10000000;
#ifdef XTPDEBUGAPI
	printk("SENDMSG: Starting: ch=%u, len=%d, flags=%d, nonblock=%d\n",ch,len,flags,nonblock);
	if (len <= 0)
		return(-9780);
#endif

if ( (CT[ch].c->cstate < xtpACTIVE) || (CT[ch].c->outbstate==queCLOSED) )
	{
	#ifdef XTPDEBUGAPI
		printk("SENDMSG: Ending, send queue is closed, or state not ready\n");
	#endif
	sk->err=1; 
	return(-9770);
	}
while (CT[ch].c->outbstate != queREADY)
	{
	#ifdef XTPDEBUGAPI
		printk("SENDMSG: send queue is not ready, going to sleep, state=%d\n",CT[ch].c->outbstate);
	#endif
	interruptible_sleep_on(sk->sleep);
	if (current->signal & ~current->blocked)
		sk->err=1;
	if ( sk->err || CT[ch].c->outbstate==queCLOSED )
		{
		#ifdef XTPDEBUGAPI
			printk("SENDMSG: Ending, return from sleep and send que is inactive, ch=%u, err=%d\n",ch,sk->err);
		#endif
		return(-9771);
		}
	}

lock_sock(sk);
buff=msg->msg_iov->iov_base;
bufflen=len;
if (flags==1)
	eom=1;
else
	eom=0;
eom=1;

CT[ch].c->rate_timer.expires=jiffies+CT[ch].c->rateTMO;
CT[ch].c->rate_timer.data=(unsigned long)sk;
add_timer(&CT[ch].c->rate_timer);

if (CT[ch].c->outbstate==queREADY)
	SetOutBState(ch,queSEND);
else
	printk("WARNING, outbque not in queSEND state\n");

if ((ret=WriteDataToNet(sk,buff,bufflen,eom)) < 0)
	{
	printk("Error with WriteDataToNet: ret=%d\n",ret);
	release_sock(sk);
	sk->err=1;
	del_timer(&CT[ch].c->rate_timer);
	return(-9800);
	}

while ( (CT[ch].c->outbstate != queREADY) && (CT[ch].c->outbstate != queCLOSED) )
	{
	#ifdef XTPDEBUGAPI
		printk("SENDMSG: sendmsg has not finished yet...going to sleep, state=%d\n",CT[ch].c->outbstate);
	#endif
	interruptible_sleep_on(sk->sleep);
	if (current->signal & ~current->blocked)
		sk->err=1;
	if (sk->err)
		{
		#ifdef XTPDEBUGAPI
			printk("SENDMSG: Ending, return from 2nd sleep with err ch=%u, err=%d\n",ch,sk->err);
		#endif
		return(-9777);
		}
	}

del_timer(&CT[ch].c->rate_timer);

#ifdef XTPDEBUGDAPI
	printk("SENDMSG: Ending send call: ch=%u, len=%d\n",ch,bufflen);
#endif
release_sock(sk);
**********************************************************************/
	return(bufflen);
} /* xtp_sendmsg */

 
int xtp_recvmsg(struct sock *sk, struct msghdr *msg, int len, int nonblock, int flags, int *addrlen)
{
	int datalen=0;
/********************************************************************
__u32 ch;
struct sk_buff *skb;
int datalen,skblen;
struct iovec *iovbuff;

ch=sk->xtpnum;
iovbuff=msg->msg_iov;

#ifdef XTPDEBUGAPI
	printk("RECVMSG: Starting: ch=%u, len=%d, flags=%d, nonblock=%d\n",ch,len,flags,nonblock);
#endif

if ((!CT[ch].c->dataready) && (CT[ch].c->recvque_dsize  < len))
	{
	if ( CT[ch].c->InBstate==queCLOSED ||  CT[ch].c->cstate < xtpACTIVE )
		return(-333);
	while ( CT[ch].c->dataready==0 && CT[ch].c->recvque_dsize < len )
		{
		if (CT[ch].c->InBstate==queCLOSED)
			return(-986); 
		#ifdef XTPDEBUGAPI
			printk("Going to sleep for recvmsg, ch=%u\n",ch);
		#endif
		interruptible_sleep_on(sk->sleep);
		if (current->signal & ~current->blocked)
			{
			sk->err=1;
			return(-910);
			}
		}
	}

lock_sock(sk);
cli();
datalen=0;

#ifdef XTPDEBUGAPI
	printk("RECVMSG: Ending rec_quelen=%d, recv_size=%d\n",CT[ch].c->recvque.qlen,CT[ch].c->recvque_dsize);
#endif
while ((skb=skb_dequeue(&CT[ch].c->recvque)) != NULL)
	{
	skblen=skb->end_seq-skb->seq+1;
	if (datalen+skblen <= len)
		{
		memcpy_toiovec(iovbuff,skb->data,skblen);
		datalen += skblen;
		CT[ch].c->recvque_bsize -= skb->truesize;
		kfree_skb(skb,FREE_READ);
		}
	else
		{
		skblen=len-datalen;
		if (skblen > 0)
			{
			memcpy_toiovec(iovbuff,skb->data,skblen);
			datalen=len;
			skb_pull(skb,skblen);
			skb->seq += skblen;
			skb_queue_head(&CT[ch].c->recvque,skb);
			}
		CT[ch].c->recvque_dsize -= datalen;
		sti();
		release_sock(sk);
		return(datalen);
		}
	}
CT[ch].c->dataready=0;
CT[ch].c->recvque_dsize -= datalen;
sti();
if (CT[ch].c->dreqset==1 && CT[ch].c->cstate < xtpZOMBIE)
	{
	CT[ch].c->dreqset=0;
	if (SendAControlPk(ch) < 0)
		{
		printk("Err num4\n");
		return(-1);
		}
	}
release_sock(sk);
*****************************************************************/
	return(datalen);
} /* recv_msg */


void xtp_close(struct sock *sk, unsigned long timeout)
{
	__u32 tmpkey=0;

	tmpkey=sk->tp_pinfo.af_xtp.key.key;
	xtp_EndContext(sk);

	lock_sock(sk);
	sk->state=TCP_CLOSE;
	sk->dead=1;
	release_sock(sk);
	if (CT[tmpkey] != NULL) {
		destroy_sock(sk);
		CT[tmpkey]=NULL;
		CTused--;
	}
}

__u16 xsum(int len,__u16 *ptr)
{
	__u32 sum=0;
	__u16 oddbyte=0;
	__u16 answer;

	while (len > 1) {
		sum += *ptr++;
		len -=2;
	}

	if (len == 1) {
		*((unsigned char*)&oddbyte) = *(unsigned char*)ptr;
		sum +=oddbyte;
	}
	
	sum = (sum >> 16) + (sum & 0xFFFF);
	sum += (sum >> 16);
	answer = ~sum;
	return(answer);
}


/**************************************************
static int xtp_destroy(struct sock *sk)
{
__u32 tmpkey=0;
int has=0;

tmpkey=sk->tp_pinfo.af_xtp.key.key;
printk("Inside xtpdestroy, key=%u, has=%d\n",tmpkey,has);
printk("\nInside XTP_DESTROY\n");
return(1);
}
****************************************************/


int xtp_backlog(struct sock *sk,struct sk_buff *skb)
{
	return(1);
}

unsigned int xtp_poll(struct socket *sock, poll_table *wait)
{
	return(0);
}

int xtp_bind(struct sock *sk, struct sockaddr *uaddr, int addr_len)
{
	struct sockaddr_in *addr=(struct sockaddr_in *)uaddr;
	unsigned short snum;
	int chk_addr_ret;

	/* Check these errors (active socket, bad address length, double bind). */
	if ((sk->state != TCP_CLOSE) || (addr_len < sizeof(struct sockaddr_in)) ||
	    (sk->num != 0))
		return -EINVAL;
		
	/* Check the address passed */
	chk_addr_ret = __ip_chk_addr(addr->sin_addr.s_addr);
	if (addr->sin_addr.s_addr != 0 && chk_addr_ret != IS_MYADDR &&
	    chk_addr_ret != IS_MULTICAST && chk_addr_ret != IS_BROADCAST) 
		return -EADDRNOTAVAIL;	/* Source address MUST be ours! */

	sk->rcv_saddr=sk->saddr=addr->sin_addr.s_addr;
	if(chk_addr_ret == IS_MULTICAST || chk_addr_ret == IS_BROADCAST)
		sk->saddr = 0;  /* Use device */

	/* Check the port passed */
	snum=ntohs(addr->sin_port);
	if (snum == 0) {
		snum=sk->prot->good_socknum();
		if (snum==0)
			return (-EAGAIN);
	} else {
		if (snum < PROT_SOCK && !suser())
			return(-EACCES);
		/* Make sure we are allowed to bind here. */
		if(sk->prot->verify_bind(sk, snum))
			return -EADDRINUSE;
	}
	sk->num=snum;
	sk->dummy_th.source=ntohs(snum);
	sk->daddr=0;
	sk->dummy_th.dest=0;
	sk->prot->rehash(sk);
	add_to_prot_sklist(sk);
	dst_release(sk->dst_cache);
	sk->dst_cache=NULL;
	return(0);
}

static int xtp_init_sock(struct sock *sk) 
{
	struct xtp_ctxt	*xp=&(sk->tp_pinfo.af_xtp);

	if (GetChKey(sk) < 0)
		return(-22);
	switch(sk->type) {
	case SOCK_STREAM: 
		xp->tservice=RUSS;
		SetCmdOpt(xp,0);
		break;

	case SOCK_DGRAM:
		xp->tservice=UDS;
		SetCmdOpt(xp,NOERR);
		break;

	case SOCK_WEB:
		xp->tservice=RUWS;
		SetCmdOpt(xp,0);
		break;
	};

	xp->alen=XTP_ASEG_SIZE;
	xp->adomain=XTPdomain;
	xp->aformat=IPAddr;
	xp->tlen=XTP_TSPEC_SIZE;
	xp->tformat=RateTraffic;
	xp->maxdata=XTP_MTU_INTERNET-XTP_HEADER_SIZE-20;
	xp->inrate=1000000;
	xp->inburst=10000;
	xp->outrate=1000000;
	xp->outburst=10000;

	xp->cstate=xtpQUIESCENT;
	xp->pstate=xtpQUIESCENT;

	xp->rtt=XTP_SREQ_TMO;
	xp->srtt=XTP_SREQ_TMO;
	xp->assocTMO=XTP_ASSOC_TMO;
	xp->handshakeTMO=XTP_HANDSHAKE_TMO;
	xp->sreqTMO=XTP_SREQ_TMO;

	xp->rate_credit=xp->outrate;
	xp->rateTMO=100;  

	init_timer(&(xp->rate_timer));
	xp->rate_timer.function=&ProcRCTimer;
	xp->rate_timer.expires=0;
	xp->rate_timer.data=(unsigned long)sk;

	skb_queue_head_init(&(xp->recvque));
	skb_queue_head_init(&(xp->sentque));
	skb_queue_head_init(&(xp->errque));
	xp->context_byte_lim=XTP_CTXT_MEM_LIM;

	if (xp->opt & NOFLOW) {
		xp->outballoc.alloc1=XTPMAXSEQ;
	} else {
		xp->cwnd=1;
		xp->outballoc.alloc1=XTP_INBALLOC_WIND;
	}

	SetInBState(sk,queREADY);
	SetOutBState(sk,queREADY);

	init_timer(&xp->sreq_timer);
	init_timer(&xp->assoc_timer);
	init_timer(&xp->handshake_timer);

	/* ASSOC Timer */
	xp->assoc_timer.function=&ProcASSOCTimer;
	xp->assoc_timer.expires=0;
	xp->assoc_timer.data=(unsigned long)sk;

	/* SREQ Timer */
	xp->sreq_timer.function=&ProcSREQTimer;
	xp->sreq_timer.expires=0;
	xp->sreq_timer.data=(unsigned long)sk;

	/* HandShake Timer */
	xp->handshake_timer.function=&ProcHSTimer;
	xp->handshake_timer.expires=0;
	xp->handshake_timer.data=(unsigned long)sk;

	SetCState(sk,xtpALLOCATED);

	sk->state=TCP_CLOSE;
	sk->priority=1;
	sk->max_unacked=2048;
	sk->max_ack_backlog=SOMAXCONN;
	sk->mtu=576;
	sk->mss=536;

	return(0);
}  /* end of xtp_init_sock */

struct proto xtp_prot = {
	(struct sock *)&xtp_prot,
	(struct sock *)&xtp_prot,
	xtp_close,
	xtp_connect,
	xtp_accept,
	NULL,
	xtp_write_wakeup,
	xtp_read_wakeup,
	xtp_poll,
	xtp_ioctl,
	xtp_init_sock,
	NULL,		/*xtp_destroy,*/
	xtp_shutdown,
	xtp_setsockopt,
	xtp_getsockopt,
	xtp_sendmsg,
	xtp_recvmsg,
	xtp_bind,		/* special bind() */
	xtp_backlog,
	xtp_hash,
	xtp_unhash,
	xtp_rehash,
	xtp_good_socknum,
	xtp_verify_bind,
	128,
	0,
	"XTP",
	0,
	0
};
