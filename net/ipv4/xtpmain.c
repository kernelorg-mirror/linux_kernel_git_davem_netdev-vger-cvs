/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of  the XTP module -- xtpmain.
 *
 * Version:	xtpmain.c	0.0.1	05/19/97
 * 		v0724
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


/* Global variables */
struct sock 	*CT[MAXKEYINDEX];
__u32	XTPkey;
__u32	XTPinst;
int 	CTused;


void xtp_init(void)
{
__u32 x;

CTused=0;
XTPkey=1;
XTPinst=0;
for (x=0; x<MAXKEYINDEX; x++)
	CT[x]=NULL;
}  /* end of xtp_init */


int GetChKey(struct sock *sk)
{
__u32 tmpkey;
int loop=0;

if (CTused >= (MAXKEYINDEX-1))
	return(-1);
tmpkey=XTPkey & (MAXKEYINDEX-1);
if (tmpkey==0)
	{
	XTPinst++;
	XTPkey++;
	tmpkey=XTPkey & (MAXKEYINDEX-1);
	}
while (CT[tmpkey] != NULL)
	{
	printk(KERN_DEBUG "Current ct[tmpkey] is assigned, key=%u, xtpkey=%u\n",tmpkey,XTPkey);
	XTPkey++;
	if (loop++ > MAXKEYINDEX)
		{
		printk(KERN_DEBUG " Exiting via loop key,ctused=%u.\n",CTused);
		return(-991);
		}
	tmpkey=XTPkey & (MAXKEYINDEX-1);
	printk(KERN_DEBUG " Trying new key=%u, xtpkey=%u\n",tmpkey,XTPkey);
	if (tmpkey==0)
		{
		XTPinst++;
		XTPkey++;
		tmpkey=XTPkey & (MAXKEYINDEX-1);
		}
	} 
sk->hashent=XTPkey;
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
	printk("CT State:ch=%u, pSt:%s, NewSt:%s.\n",ch,StateString(xp->cstate),StateString(state));
#endif
xp->pstate=xp->cstate;
xp->cstate=state;
switch(state)
   	{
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
   	}
return;
} /* end of setcstate */


void SetInBState(struct sock *sk, __u8 state)
{
struct xtp_ctxt *xp=&(sk->tp_pinfo.af_xtp);

#ifdef XTPDEBUGSTATE
	if (state != queRECV)
		printk("QUE ST CNG: InB ch=%u, Prev %s New %s.\n",ch,PrintQueState(xp->InBstate),PrintQueState(state));
#endif

xp->InBstate=state;
switch(state)
	{
	case queREADY:
   	wake_up_interruptible(sk->sleep);
	break;

	case quePUSH:
	xp->dataready=1;
   	wake_up_interruptible(sk->sleep);
	break;
	}
}


void SetOutBState(struct sock *sk,__u8 state)
{
struct xtp_ctxt *xp=&(sk->tp_pinfo.af_xtp);

#ifdef XTPDEBUGSTATE
	printk("QUE ST CHNG: OutB ch=%u, Prev %s, New %s\n",ch,PrintQueState(xp->outbstate),PrintQueState(state));
#endif

xp->outbstate=state;
switch(state)
	{
	case queREADY:
   	wake_up_interruptible(sk->sleep);
	break;
	}
}


