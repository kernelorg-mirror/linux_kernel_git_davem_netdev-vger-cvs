/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of the XTP module (xtp.c).
 *
 * Version:	xtp.c	0.0.1	08/10/97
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
/*#include <net/sock.h> */
/*#include <linux/skbuff.h>*/ 
#include <net/tcp.h>
#include <net/xtp.h>


/*extern struct xtp_mib xtp_statistics;*/
extern struct sock *CT[MAXKEYINDEX];
extern CTused;

void xtp_err(struct sk_buff *skb, unsigned char *dp)
{
printk("XTP_ERR called\n");
}


int xtp_connect(struct sock *sk, struct sockaddr *usin, int addr_len)
{
/*****************
int atype;
__u32 ch=0;
struct rtable *rt=NULL;

ch=sk->xtpnum;

if (CT[ch].c->cstate > xtpACTIVE)
	return(-EISCONN);
if (addr_len < sizeof(*usin))
	return(-EINVAL);
if ((usin->sin_family != AF_INET))
	return(-EAFNOSUPPORT);
if ((usin->sin_addr.s_addr==0) || (usin->sin_port==0))
	return(-EINVAL);
if (usin->sin_addr.s_addr==INADDR_ANY)
	usin->sin_addr.s_addr=ip_my_addr();
atype=ip_chk_addr(usin->sin_addr.s_addr);
if ( (atype==IS_BROADCAST) || (atype==IS_MULTICAST) )
	return(-ENETUNREACH);

sk->err=0; 

sk->daddr=usin->sin_addr.s_addr;
CT[ch].c->dsthost=sk->daddr;
sk->dummy_th.dest=htons(usin->sin_port);
CT[ch].c->dstport=htons(usin->sin_port);

if (!sk->saddr)
	sk->saddr=ip_my_addr();
sk->rcv_saddr=sk->saddr; 
sk->dummy_th.source=htons(sk->num);
CT[ch].c->srchost=sk->saddr;
CT[ch].c->srcport=htons(sk->num);

#ifdef XTPDEBUG
	printk("XTP_CONNECT CT[ch]: dst=%u, src=%u\n",CT[ch].c->dsthost,CT[ch].c->srchost);
#endif

rt=ip_rt_route((__u32)usin->sin_addr.s_addr,sk->localroute);
if (rt==NULL)
	return(-ENETUNREACH);
sk->mtu=rt->rt_mtu;
sk->ip_route_cache=rt;

xp->maxdata=sk->mtu-IP_OVERHEAD-XTP_HEADER_SIZE; 

switch (CT[ch].c->tservice)
	{
	case RUWS:
	SetCState(ch,webCONNECTING);
	break;

	case RUSS:
	cli();
	SetCmdOpt(ch,SREQ);
	SetCState(ch,strmCONNECTING);
	if (SendFIRST(sk,NULL,0) < 0)
		return(-880);
	sti();
	while ( (CT[ch].c->cstate==strmCONNECTING) || (CT[ch].c->cstate==xtpSYNC) )
		{
		interruptible_sleep_on(sk->sleep);
		if (current->signal & ~current->blocked)
			sk->err=1;
		if (CT[ch].c->cstate >= xtpEND  ||  sk->err)
			{
			return(-888);
			}
		}
	break;

	case UDS:
	cli();
	SetCmdOpt(ch,SREQ);
	if (SendFIRST(sk,NULL,0) < 0)
		return(-881);
	SetCState(ch,dgramACTIVE);
	sti();
	break;
	}

#ifdef SANITYCHECK
if (CT[ch].c->cstate < xtpACTIVE)
	{
	printk("xtp_connect returned successfully but is less than xtpACTIVE, state=%d\n",CT[ch].c->cstate);
	return(-989);
	}
#endif

CT[ch].c->assoc_timer.expires=jiffies+CT[ch].c->assocTMO;
CT[ch].c->assoc_timer.data=(unsigned long)sk;
add_timer(&CT[ch].c->assoc_timer);
************************/
return(0);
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


int xtp_rcv(struct sk_buff *skb, 
	    unsigned short len)
{
/********************************************************************
__u16 chcrc, oldcrc;
struct xtphdr *pkhdr;
__u32 cth=0;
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
skb->free=1;
skb->dev=dev;

pkhdr=(struct xtphdr *)skb->data;
pkhdr->key.inst=ntohl(pkhdr->key.inst);
pkhdr->key.key=ntohl(pkhdr->key.key);
memcpy(&ss,&pkhdr->cmd,2);
ss1=htons(ss);
memcpy(&pkhdr->cmd,&ss1,2);
pkhdr->dlen=ntohl(pkhdr->dlen);

oldcrc=pkhdr->check;
pkhdr->check=0;
if (pkhdr->cmd.opt & NOCHECK)
	chcrc=xsum(sizeof(*pkhdr),(__u16 *)pkhdr);
else
	chcrc=xsum(len,(__u16 *)pkhdr);
if (oldcrc!=chcrc)
 	{
	printk("XTP Note: different XSUM, in xtp packet=%u, calculated=%u\n",oldcrc,chcrc);
	kfree_skb(skb,FREE_READ);
	return(-1);
 	}
if (!(pkhdr->cmd.ptype & XTP4))
	{
	printk("XTP Note: Received non-version 4 xtp packet\n");
	kfree_skb(skb,FREE_READ);
	return(-1);
	}

if (pkhdr->key.inst & RTN)
     	{
     	cth=pkhdr->key.key;
     	if (CT[cth].c == NULL)
		{
		printk("XTP Note: Return key invalid, key=%u\n",cth);
		kfree_skb(skb,FREE_READ);
		return(-1);
		}
	if (CT[cth].c->cstate==xtpZOMBIE)
		{
		CT[cth].c->rcvd_sync=pkhdr->sync;
		if (SendAControlPk(cth) < 0)
			{
			printk("Err num1\n");
			return(-1);
			}
		return(1);
		}
     	}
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

#ifdef SANITYCHECK
	printk("Found a context for incoming pk: ch=%u\n",cth);
#endif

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
#ifdef XTPDEBUGAPI
	printk("XTPSHUTDOWN: Starting shutdown for ch=%u, method=%d\n",ch,method);
#endif
if (CT[ch].c->cstate > xtpZOMBIE)  
	{
	#ifdef XTPDEBUGAPI
		printk("XTPSHUT: Ending, already end state\n");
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

	case SOCK_XTPDGRAM:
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


static void xtp_close(struct sock *sk, unsigned long timeout)
{
__u32 tmpkey=0;
__u32 inst=90;
int has=90;

tmpkey=sk->tp_pinfo.af_xtp.key.key;
inst=sk->tp_pinfo.af_xtp.key.inst;
has=sk->hashent;

lock_sock(sk);
sk->state=TCP_CLOSE;
sk->dead=1;
release_sock(sk);
if (CT[tmpkey] != NULL)
	{
	destroy_sock(sk);
	CT[tmpkey]=NULL;
	CTused--;
	}
}


/************************/
/*	xsum		*/
/************************/
__u16 xsum(int len,__u16 *ptr)
{
__u32 sum=0;
__u16 oddbyte=0;
__u16 answer;

while (len > 1)
	{
	sum += *ptr++;
	len -=2;
	}

if (len == 1)
	{
	*((unsigned char*)&oddbyte) = *(unsigned char*)ptr;
	sum +=oddbyte;
	}
	
sum = (sum >> 16) + (sum & 0xFFFF);
sum += (sum >> 16);
answer = ~sum;
return(answer);
}


static int xtp_destroy(struct sock *sk)
{
__u32 tmpkey=0;
int has=0;

tmpkey=sk->tp_pinfo.af_xtp.key.key;
has=sk->hashent;
printk("Inside xtpdestroy, key=%u, has=%d\n",tmpkey,has);
printk("\nInside XTP_DESTROY\n");
return(1);
}

int xtp_backlog(struct sock *sk,struct sk_buff *skb)
{
return(1);
}

static void xtp_hash(struct sock *sk)
{
}

static void xtp_unhash(struct sock *sk)
{
}

static void xtp_rehash(struct sock *sk)
{
}

unsigned int xtp_poll(struct socket *sock, poll_table *wait)
{
return(0);
}




unsigned short xtp_good_socknum(void)
{
unsigned short ret=0;
return(ret);
}

static int xtp_verify_bind(struct sock *sk, unsigned short num)
{
return(1);
}


static int xtp_init_sock(struct sock *sk) 
{
struct xtp_ctxt	*xp=&(sk->tp_pinfo.af_xtp);


if (GetChKey(sk) < 0)
	return(-22);
switch(sk->type)
	{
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
	}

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
return(0);
}
 
/*************************

ParseXtpCH(sk);
init_timer(&(xp->rate_timer));

xp->rate_timer.function=&ProcExpRCTimer;
xp->rate_timer.expires=0;
xp->rate_timer.data=(unsigned long)sk;

skb_queue_head_init(&(xp->recvque));
skb_queue_head_init(&(xp->sentque));
skb_queue_head_init(&(xp->errque));
xp->context_byte_lim=XTP_CTXT_MEM_LIM;

if (xp->opt & NOFLOW)
	xp->outballoc.alloc1=XTPMAXSEQ;
else
	{
	xp->cwnd=1;
	xp->outballoc.alloc1=XTP_INBALLOC_WIND;
	}

SetInBState(sk,queREADY);
SetOutBState(sk,queREADY);

init_timer(&xp->sreq_timer);
init_timer(&xp->assoc_timer);
init_timer(&xp->handshake_timer);

xp->sreq_timer.function=&ProcExpSREQTimer;
xp->sreq_timer.expires=0;
xp->sreq_timer.data=(unsigned long)sk;

xp->assoc_timer.function=&ProcASSOCTimer;
xp->assoc_timer.expires=0;
xp->assoc_timer.data=(unsigned long)sk;

xp->handshake_timer.function=&CheckHSTimer;
xp->handshake_timer.expires=0;
xp->handshake_timer.data=(unsigned long)sk;

SetCState(sk,xtpALLOCATED);
return(1);
}*/  /* end of xtp_init_sock */


int xtplisten(struct sock *sk,int quelen)
{
/******************************************************************
__u32 ch,newch;
int x;

ch=sk->xtpnum;
newch=0;
#ifdef XTPDEBUG
	printk("XTPLISTEN, ch=%u, quelen=%d\n",ch,quelen);
#endif
if ( CT[ch].c->cstate != xtpALLOCATED || sk->saddr==0 || sk->num==0 )
	return(-915);
CT[ch].c->srchost=sk->saddr; 

CT[ch].c->srcport=htons(sk->num);

if (quelen > 50)
	quelen=50;
CT[ch].c->lqueue.lq=(struct lqueue_node *)kmalloc(sizeof(struct lqueue_node)*quelen,GFP_ATOMIC);
if (CT[ch].c->lqueue.lq == NULL)
	{
	printk("Error with kmalloc in listen\n");
	return(-1);
	}

for (x=0; x < quelen; x++)
	{
	if (DuplicateCH(ch,&newch) < 0)
		return(-1);
	CT[ch].c->lqueue.lq[x].ch=newch;
	CT[ch].c->lqueue.lq[x].lstate=LQFREE;
	CT[newch].c->parent_index=x;
	}
CT[ch].c->lqueue.lq_len=quelen;
CT[ch].c->lqueue.lq_free=quelen;
CT[ch].c->lqueue.lq_waccept=0;

SetCState(ch,xtpLISTEN);
AddToLQ(ch);
************************************************************/
return(0);
}  /* end of xtplisten */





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
	NULL,		/* No special bind() */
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


