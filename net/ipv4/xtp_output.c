/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of  the XTP module -- xtp_output.
 *
 * Version:	xtp_output.c	0.0.1	05/19/97
 *		0813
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

#define EXTRA_OVERHEAD	127
/* this is: iphdr=20+40+20+15+MAXHEADER=32 */

int SendFIRST(struct sock *sk,char *buff,int datalen)
{
	struct sk_buff *skb=NULL;
	struct xtp_ctxt *ch=&(sk->tp_pinfo.af_xtp);
	int pksize;

	pksize=XTP_HEADER_SIZE+XTP_ASEG_SIZE+XTP_TSPEC_SIZE+datalen+EXTRA_OVERHEAD;
	if ( (skb=sock_wmalloc(sk,pksize,0,GFP_KERNEL)) == NULL) {
		printk(KERN_DEBUG "*** ERROR with skb malloc in F pk\n");
		return(-1);
	}
	skb->sk=sk;

	if (ip_build_header(skb,sk) < 0) {
		printk(KERN_DEBUG "Error with ip_build_header in SendF\n");
		kfree_skb(skb,FREE_WRITE);
		return(-ENETUNREACH);
	}

	/*  Add xtp data and header */

	/* Prepare FIRST Packet HEADER */
	skb->h.xh=(struct xtphdr *)skb_put(skb,sizeof(struct xtp_first_pk));
	memcpy(skb->h.xh,&ch->key,sizeof(struct xtp_first_pk));

	/* Set XTP HEADER Info that is specific to FIRST pk */
	skb->h.xh->cmd.ptype=FIRST;
	if (skb->h.xh->cmd.opt & RCLOSE) {
		skb->h.xh->seq.seq1=0;
		skb->h.xh->seq.seq2=0;
	} else {
		skb->h.xh->seq.seq1=XTP_INBALLOC_WIND;
		skb->h.xh->seq.seq2=0;
	}
	skb->h.xh->dlen=XTP_ASEG_SIZE+XTP_TSPEC_SIZE+datalen;

	/* If there is data to send in First Packet, add it now */
	if (datalen > 0) {
		/*memcpy_fromfs(skb_put(skb,datalen),buff,datalen);*/
		skb->seq=ch->outbseq.seq1;
		skb->end_seq=ch->outbseq.seq1+datalen-1;
		ch->rate_credit -= datalen;
	} else {
		skb->seq=0;
		skb->end_seq=skb->h.xh->dlen;
	}

	/* Update Seq Number */
	ch->outbseq.seq1=pksize-XTP_HEADER_SIZE;

	xtp_to_ip(skb);

	if (ch->opt & DREQ)
		ClearCmdOpt(ch,DREQ);

	/* VNOTE: ?? this should be in send traffic pk ??? */
	ch->xkey_sent=1;

	return(1);
}

int SendAControlPk(struct xtp_ctxt *ch)
{
	return(1);
}
