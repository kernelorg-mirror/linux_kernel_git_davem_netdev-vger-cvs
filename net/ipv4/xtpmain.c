/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of  the XTP module -- xtpmain.
 *
 * Version:	xtpmain.c	0.0.1	05/19/97
 * 		v0811
 *
 * Authors:	Vince Lo Faso, <vincenzo@cs.concordia.ca>
 *
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 */
#include <linux/skbuff.h>
#include <net/sock.h>
#include <net/xtp.h>
#include <net/tcp.h>

extern struct sock *CT[MAXKEYINDEX];
extern __u32	XTPkey;
extern __u32	XTPinst;
extern int	CTused;


void xtp_init(void)
{
	__u32 x;

	CTused=0;
	XTPkey=1;
	XTPinst=0;
	for (x=0; x<MAXKEYINDEX; x++)
		CT[x]=NULL;
} 

int GetChKey(struct sock *sk)
{
	__u32 tmpkey;
	int loop=0;

	if (CTused >= (MAXKEYINDEX-1))
		return(-1);
	tmpkey=XTPkey & (MAXKEYINDEX-1);
	if (tmpkey==0) {
		XTPinst++;
		XTPkey++;
		tmpkey=XTPkey & (MAXKEYINDEX-1);
	}
	while (CT[tmpkey] != NULL) {
		printk(KERN_DEBUG "Current ct[tmpkey] is assigned, key=%u, "
		       "xtpkey=%u\n",tmpkey,XTPkey);
		XTPkey++;
		if (loop++ > MAXKEYINDEX) {
			printk(KERN_DEBUG " Exiting via loop key,ctused=%u.\n",CTused);
			return(-991);
		}
		tmpkey=XTPkey & (MAXKEYINDEX-1);
		printk(KERN_DEBUG " Trying new key=%u, xtpkey=%u\n",tmpkey,XTPkey);
		if (tmpkey==0) {
			XTPinst++;
			XTPkey++;
			tmpkey=XTPkey & (MAXKEYINDEX-1);
		}
	} 
	sk->tp_pinfo.af_xtp.key.key=tmpkey;
	sk->tp_pinfo.af_xtp.key.inst=XTPinst;
	CT[tmpkey]=sk;
	XTPkey++;
	CTused++;
	return(1);
}

void SetCmdOpt(struct xtp_ctxt *xp,__u16 opt)
{
	xp->opt=xp->opt | opt;
	if (opt & SREQ)
		xp->saved_sync++;
}

void ClearCmdOpt(struct xtp_ctxt *xp, __u16 opt)
{
	/* set it and then clear (to be sure) */
	xp->opt=xp->opt | opt;
	xp->opt=xp->opt ^ opt;
}

void SetCState(struct sock *sk, __u8 state)
{
	struct xtp_ctxt *xp=&(sk->tp_pinfo.af_xtp);

#ifdef XTPDEBUGSTATE 
	printk(KERN_DEBUG "CT State:ch=%u, pSt:%s, NewSt:%s.\n",ch,StateString(xp->cstate),StateString(state));
#endif
	xp->pstate=xp->cstate;
	xp->cstate=state;
	switch(state) {
   	case webREQUEST:
		wake_up_interruptible(sk->sleep);
		break;

   	case dgramACTIVE:
		wake_up_interruptible(sk->sleep);
		break;

   	case strmACCEPTED:
		wake_up_interruptible(sk->sleep);
		break;

   	case strmACTIVE:
		wake_up_interruptible(sk->sleep);
		break;

   	case xtpEND:
		wake_up_interruptible(sk->sleep);
		break;
   
   	case xtpZOMBIE:
		del_timer(&xp->assoc_timer);
		del_timer(&xp->sreq_timer);
		xp->assoc_timer.expires=jiffies+20;
		xp->assoc_timer.data=(unsigned long)sk;
		add_timer(&xp->assoc_timer);
		wake_up_interruptible(sk->sleep);
		break;
   	};
} /* end of setcstate */

void SetInBState(struct sock *sk, __u8 state)
{
	struct xtp_ctxt *xp=&(sk->tp_pinfo.af_xtp);

#ifdef XTPDEBUGSTATE
	if (state != queRECV)
		printk(KERN_DEBUG "QUE ST CNG: InB ch=%u, Prev %s New %s.\n",
		       ch,PrintQueState(xp->InBstate),PrintQueState(state));
#endif

	xp->InBstate=state;
	switch(state) {
	case queREADY:
		wake_up_interruptible(sk->sleep);
		break;

	case quePUSH:
		xp->dataready=1;
		wake_up_interruptible(sk->sleep);
		break;
	};
}

void SetOutBState(struct sock *sk,__u8 state)
{
	struct xtp_ctxt *xp=&(sk->tp_pinfo.af_xtp);

#ifdef XTPDEBUGSTATE
	printk(KERN_DEBUG "QUE ST CHNG: OutB ch=%u, Prev %s, New %s\n",
	       ch,PrintQueState(xp->outbstate),PrintQueState(state));
#endif

	xp->outbstate=state;
	switch(state) {
	case queREADY:
		wake_up_interruptible(sk->sleep);
		break;
	};
}

int xtp_EndContext(struct sock *sk)
{
	struct xtp_ctxt *ch=&(sk->tp_pinfo.af_xtp);
	struct sk_buff *skb;

	if (ch->cstate == xtpEND)
		return(2);
	SetInBState(sk,queCLOSED);
	SetOutBState(sk,queCLOSED);
	while ((skb=skb_dequeue(&sk->write_queue)) != NULL)
		kfree_skb(skb,FREE_READ);

	del_timer(&ch->assoc_timer);
	del_timer(&ch->sreq_timer);
	del_timer(&ch->rate_timer);
	del_timer(&ch->handshake_timer);
	SetCState(sk,xtpEND);
	return(1);
}

void ProcRCTimer(unsigned long data)
{
	struct sock *sk;
	struct xtp_ctxt *ch;

	sk=(struct sock *)data;
	if (sk == NULL) {
		printk(KERN_DEBUG "Found data null in exprctimer\n");
		return;
	}
	ch=&(sk->tp_pinfo.af_xtp);
	if (ch == NULL) {
		printk(KERN_DEBUG "Found xtpnum null in exprctimer\n");
		return;
	}
	if (ch->rate_credit > 0)
		ch->rate_credit=ch->outburst;
	else
		ch->rate_credit += ch->outburst;

	if (ch->rate_credit > 0)
		ch->rate_credit=ch->outrate;
	else
		ch->rate_credit += ch->outrate;

#ifdef XTPDEBUGDATA
	printk(KERN_DEBUG "\nRC adding credit, new val=%d\n",ch->rate_credit);
#endif

	ch->rate_timer.expires=jiffies+ch->rateTMO;
	ch->rate_timer.data=(unsigned long)sk;
	add_timer(&ch->rate_timer);
	wake_up_interruptible(sk->sleep);
}

void ProcSREQTimer(unsigned long data)
{
	struct sock *sk;
	struct xtp_ctxt *ch;


	printk(KERN_DEBUG "inside sreq timer\n");
	sk=(struct sock *)data;
	if (sk == NULL) {
		printk(KERN_DEBUG "Found data null in expsreqtimer\n");
		return;
	}
	ch=&(sk->tp_pinfo.af_xtp);
	if (ch == NULL) {
		printk(KERN_DEBUG "Found xtpnum null in expsreqtimer\n");
		return;
	}
	if ( (ch->cstate <= xtpQUIESCENT) || (ch->cstate >= xtpEND) ) {
		printk(KERN_DEBUG "Error in SREQ TIMER CHECK, state=%d.\n",ch->cstate);
		xtp_abort(sk);
		return;
	} else if (ch->cstate==xtpSYNC) {
		printk(KERN_DEBUG "SREQ TM has expired during Sync Handshake\n");
		/* Abort the Context if no more retry */
		if ( ch->retry==0) {
			printk(KERN_DEBUG "Aborting context due to retry=0 in "
			       "Sync Hand Shake\n");
			xtp_abort(sk);
			return;
    		}
		ch->K=ch->K*2;
		ch->sreqTMO=ch->srtt*ch->K;
#ifdef XTPDEBUGTIME
		printk(KERN_DEBUG "New sreqTMO=%u, for xtpsync\n",ch->sreqTMO);
#endif
		if (SendAControlPk(ch) < 0) {
			printk(KERN_DEBUG "Error with sendacontrolpk in "
			       "procexpsreqtimer,aborting\n");
			xtp_abort(sk);
			return;
		}
		ch->retry--;
	} else {
		printk(KERN_DEBUG "SREQ TM has expired, Beginning Sync Handshake\n");
		cli();
		SetCState(sk,xtpSYNC);
		ch->handshake_timer.expires=jiffies+ch->handshakeTMO;
		ch->handshake_timer.data=(unsigned long)sk;
		add_timer(&ch->handshake_timer);
		ch->K=K_VALUE;
		ch->retry=RETRY_COUNT;
		ch->psyncoutbstate=ch->outbstate;
		SetOutBState(sk,queSYNCwait);
		ch->psyncinbstate=ch->InBstate;
		SetInBState(sk,queSYNCwait);
		ch->p_sync_cmdopt=ch->opt;
		ch->opt=0;
		if (SendAControlPk(ch) < 0) {
			printk("Error with sendacontrolpk2 in procexpsreqtimer\n");
			xtp_abort(sk);
			return;
		}
		sti();
	}
}     

void ProcASSOCTimer(unsigned long data)
{
	struct xtp_ctxt *ch;
	struct sock *sk;

	sk=(struct sock *)data;
	if (sk == NULL) {
		printk(KERN_DEBUG "Found data null in expassoctimer\n");
		return;
	}
	ch=&(sk->tp_pinfo.af_xtp);
	if (ch==NULL) {
		printk(KERN_DEBUG "Found null ch in proc assoctimer\n");
		return;
	}
	if (ch->cstate==xtpZOMBIE) {
		xtp_abort(sk);
		wake_up_interruptible(sk->sleep);
	} else if (ch->pkcount==0) {
		printk(KERN_DEBUG "ASSOC TM has expired, Beginning Sync Handshake\n");
		ch->assoc_timer.expires=jiffies+ch->assocTMO;
		ch->assoc_timer.data=(unsigned long)sk;
		add_timer(&ch->assoc_timer);
		if (ch->cstate==xtpSYNC)
			return;
		ch->handshake_timer.expires=jiffies+ch->handshakeTMO;
		ch->handshake_timer.data=(unsigned long)sk;
		add_timer(&ch->handshake_timer);
		ch->K=K_VALUE;
		ch->retry=RETRY_COUNT;
		cli();
		SetCState(sk,xtpSYNC);
		ch->psyncoutbstate=ch->outbstate;
		SetOutBState(sk,queSYNCwait);
		ch->psyncinbstate=ch->InBstate;
		SetInBState(sk,queSYNCwait);
		sti();
		SetCmdOpt(ch,SREQ);
		if (SendAControlPk(ch) < 0) {
			printk(KERN_DEBUG "Error with sendacontrol in procassoctimer\n");
			xtp_abort(sk);
			return;
		}
	} else {
		ch->pkcount=0;
		ch->assoc_timer.expires=jiffies+ch->assocTMO;
		ch->assoc_timer.data=(unsigned long)sk;
		ch->assoc_timer.function=&ProcASSOCTimer;
		add_timer(&ch->assoc_timer);
	}
}

void ProcHSTimer(unsigned long data)
{
	struct sock *sk; 

	sk=(struct sock *)data;
	printk(KERN_DEBUG "inside hs   timer\n");
	sk=(struct sock *)data;
	if (sk == NULL) {
		printk(KERN_DEBUG "Found data null in exphstimer\n");
		return;
	}
	if (&(sk->tp_pinfo.af_xtp) == NULL) {
		printk(KERN_DEBUG "Found xtpnum null in exphstimer\n");
		return;
	}
	/* When the Handshake timer expires we simply shutdown the xtp context,
	   and return an error to the user/api.				         */
	printk(KERN_DEBUG "The HandShake Timer Expired, shutdowning(ending) context, "
	       "jiff=%lu\n",jiffies);
	xtp_abort(sk);
}   


int xtp_to_ip(struct sk_buff *skbuff)
{
	struct xtphdr *hdr;
	__u16 chcrc;
	/*unsigned short ss,ss1;*/
	struct sock *sk=skbuff->sk;
	struct xtp_ctxt *ch=&(sk->tp_pinfo.af_xtp);
	struct sk_buff *skb2=NULL;

	if (skbuff==NULL) {
		printk(KERN_DEBUG "FOUND null skb, state=%d\n",ch->cstate);
		return(-1);
	}
	if (skbuff->h.xh==NULL) {
		printk(KERN_DEBUG "FOUND null skb->h.xh\n");
		return(-1);
	}

#ifdef XTPDEBUG
	printk(KERN_DEBUG "Send...\n");
	ParseHDR((char *)hdr);
#endif

	/* Calculate Checksum */   
	hdr=skbuff->h.xh;
	hdr->check=0;
	if (hdr->cmd.opt & NOCHECK)
		chcrc=xsum(sizeof(*hdr),(__u16 *)hdr);
	else
		chcrc=xsum(hdr->dlen+sizeof(struct xtphdr),(__u16 *)hdr);
	hdr->check=chcrc;

	/** Convert to network byte order **/
	/***
	  hdr->key.inst=htonl(hdr->key.inst);
	  hdr->key.key=htonl(hdr->key.key);
	  memcpy(&ss,&hdr->cmd,2);
	  ss1=htons(ss);
	  memcpy(&hdr->cmd,&ss1,2);
	  hdr->dlen=htonl(hdr->dlen);
	  ***/

	if (sk->type != SOCK_DGRAM) {
		skb_queue_tail(&sk->write_queue,skbuff);
		skb2=skb_clone(skbuff,GFP_KERNEL);
		ip_queue_xmit(skb2);
	} else
		ip_queue_xmit(skbuff);

	if (hdr->cmd.opt & SREQ) {
		/* In case there is a timer running already, remove it. */
		del_timer(&ch->sreq_timer);
		/* Set the tmo value, and set the timer */         
		ch->sreq_timer.expires=ch->sreqTMO+jiffies;
		ch->sreq_timesent=jiffies;
		ch->sreq_timer.data=(unsigned long)sk;
		add_timer(&ch->sreq_timer);
		ClearCmdOpt(ch,SREQ);
	}

	/* For future use, just track this for now 
	   CT[0]->last_sent=jiffies;
	   CT[0]->num_pksent++;
	   CT[ch]->last_sent=jiffies;
	   CT[ch]->num_pksent++;
	   */
	return(0); 
}   

xtp_abort(struct sock *sk)
{
	xtp_EndContext(sk);
}

