/*
 * INET		An implementation of the XTP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Implementation of  the XTP module -- xtp_input.
 *
 * Version:	xtp_input.c	0.0.1	05/19/97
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

/*
#define XTPDEBUG  
#define XTPDEBUGDATA  
#define XTPDEBUGTIME
#define XTPDEBUGSTATE
*/


/* Global variables */
extern struct context_table_array CT[MAXKEYINDEX];
extern struct translation_map TRM[MAXKEYINDEX];
extern __u32 LQ[MAXKEYINDEX];

extern __u32 TRMNum;

extern int LQlen;

/****************************/
/*   FirstPacketMatching    */
/****************************/
int FirstPacketMatching(char *pk,__u32 host,__u32 *cth)
{
	__u32 x,lch;
	struct xtp_first_pk *F;
	int maxitems;
	__u16 chcmdopt;

	lch=0;
	maxitems=0;
	F=(struct xtp_first_pk *)pk; 

	/*** Search through the XTP Listen Queue ***/
	/* Ideally this should be a hash table/array */
	maxitems=LQlen;

#ifdef XTPDEBUG
	printk("There are %d items in LISTEN Queue.\n",maxitems);
#endif;

	for (x=0; x < maxitems; x++) {
		lch=GetLQCH(x);
	#ifdef XTPDEBUG
		printk("Checking listen ch: %u\n",lch);
	#endif
	
		/*** CHECK FOR ADDRESS CRITERIA ***/
		/* Check Actual Address Values */
		/* note: skip aformat check, this xtp implementation
		   will only work & run on IP 			*/
		if (CT[lch].c->adomain != F->aseg.adomain) {
			printk("Address domain for listening ch=%d, Fpacket=%d\n",
			       CT[lch].c->adomain,F->aseg.adomain);
			continue;
		}
		/* check if the listening context will accept the packet's src ip */
		if ( !( (CT[lch].c->dsthost==0) ||
			(CT[lch].c->dsthost==F->aseg.srchost) ) ) {
			printk("Address: ch=%u, CT.dsthost=%u, packet(Srchost)=%u\n",
			       lch, CT[lch].c->dsthost, F->aseg.srchost);
			continue;
		}
		/* check if the listening CH has the port that the Fpk is looking for */
		if ( CT[lch].c->sk->num != F->aseg.dstport ) {
			printk("Address: ch=%u, CT.SrcPort=%d, packet(dstport)=%d\n",
			       lch, CT[lch].c->sk->num, F->aseg.dstport);
			continue;
		}
	#ifdef XTPDEBUG
		printk("Passed all Address Checks: ch=%u\n",lch);
	#endif

		/* CHECK FOR TRAFFIC CRITERIA */      
		/* traffic service */
		if ( (CT[lch].c->tservice!=Unspecified) &&
		     (CT[lch].c->tservice!=F->tspec.service) ) {
			printk("Traffic Service failed\n");
			continue;
		}
		/* traffic format */	
		if (CT[lch].c->tformat != F->tspec.tformat) {
			printk("Traffic Format failed\n");
			continue;
		}
		/* Check Actual Traffic Values */
		switch(F->tspec.tformat) {
       		case NullTraffic:
			break;
        	 			
       		case RateTraffic:
			if (CT[lch].c->inrate != F->tspec.inrate)
				continue;
			if (CT[lch].c->outrate != F->tspec.outrate)
				continue;
			if (CT[lch].c->inburst != F->tspec.inburst)
				continue;
			if (CT[lch].c->outburst != F->tspec.outburst)
				continue;
			/*if (CT[lch].c->maxdata != F->tspec.maxdata)
			  continue;*/
			break;
        	 			
       		default:
			printk("Unsupported Traffic Format\n");
			continue;
		};
	#ifdef XTPDEBUG
		printk("Passed all traffic checks\n");;
	#endif

		/**** Check MODE Bits ****/
		chcmdopt=CT[lch].c->opt;
		/* check NOERR bit */
		if ( (F->hdr.cmd.opt & NOERR) != (chcmdopt & NOERR) ) {
			printk("NOERR checks not equal\n");
			continue;
		}
		/* check NOFLOW bit */
		if ( (F->hdr.cmd.opt & NOFLOW) != (chcmdopt & NOFLOW) ) {
			printk("NOFLOW checks not equal\n");
			continue;
		}
		/* check RES bit */
		if (F->hdr.cmd.opt & RES) {
			printk("The RES bit is not supported\n");
			return(-1);
		}
		/* check SORT bit */
		if (F->hdr.cmd.opt & SORT) {
			printk("The SORT bit is not supported\n");
			return(-1);
		}
		/* check BTAG bit */
		if (F->hdr.cmd.opt & BTAG) {
			printk("The BTAG bit is not supported\n");
			return(-1);
		}
		/* check MULTI bit */
		if (F->hdr.cmd.opt & MULTI) {
			printk("The MULTI bit is not supported\n");
			return(-1);
		}

		/**** ACCEPT FIRST PACKET ****/
		/* VNOTE: the listen ch is ready to accept this First packet.
		   check if this new First packet will exceed the lch's listen queue */
		if ( CT[lch].c->lqueue.lq_free == 0)
			return(0);
		cli();
		for (x=0; x < CT[lch].c->lqueue.lq_len; x++) {
			if (CT[lch].c->lqueue.lq[x].lstate==LQFREE) {
				CT[lch].c->lqueue.lq_free--;
				CT[lch].c->lqueue.lq[x].lstate=LQLIMBO;
				*cth=CT[lch].c->lqueue.lq[x].ch;
				sti();
				return(1);
			}
		}
		printk("\nSHOULD never reach here\n");
		sti(); 
		return(1);
	} /* for loop -- listen queue */
	return(-1);
} /* end of FirstPacketMatching */


/************************/
/*   ContextLookUp	*/
/************************/
int ContextLookUp(struct xtp_key key,__u32 host,__u32 *ch)
{
	int x;

	/* NOTE: all of this needs improvement, a real hash function/tabe is needed. */

	/* Check if [key,host] combo is already in Translation Map */
	for (x=0; x<TRMNum; x++)
		if ( (TRM[x].key.key == key.key) && (host == TRM[x].host) ) {
			*ch=TRM[x].cth;
			return(1);
		}
	return(-1);
} /* ContextLookUp */


/************************/
/*  ProcessFIRST	*/
/************************/
int ProcessFIRST(__u32 ch,struct sk_buff *skb)
{
	int len;
	struct xtp_first_pk *F;
	__u32 parent,index;

	F=(struct xtp_first_pk *)skb->data;

	/***  PROCESS XTPHEADER INFO  ***/
	ch->key.key=F->hdr.key.key;
	ch->key.inst=RTN;
	ch->rcvd_sync=F->hdr.sync;  
	ch->outballoc.alloc1=F->hdr.seq.seq1;  

	/* PROCESS ADDRESS SEGMENT INFO */
	ch->dsthost=skb->saddr;
	ch->dstport=F->aseg.srcport;
	AddTRMap(ch,F->hdr.key,skb->saddr);
   
	/* PROCESS TRAFFIC SPECIFICATION SEGMENT INFO */
	/* done in demux */
   
	ch->inbseq.seq1=F->aseg.alen+F->tspec.tlen;

	/* PROCESS DATA SEGMENT INFO */
	/*  check if this FIRST packet has data in it */
	len=F->hdr.dlen - F->aseg.alen - F->tspec.tlen;
	if (len > 0) {
		skb_pull(skb,XTP_HEADER_SIZE+XTP_ASEG_SIZE+XTP_TSPEC_SIZE);
		SetInBState(ch,queRECV);
		ch->inbseq.seq1 +=len;
		ch->recvque_bsize += skb->truesize;
		ch->recvque_dsize += len;
		ch->recv_bytes_cum += len;
		skb->seq=F->aseg.alen+F->tspec.tlen;
		skb->end_seq=F->hdr.dlen-1;
		skb->free=0;
		skb_queue_tail(&ch->recvque,skb);
      	}

	/***  PROCESS CMD OPTIONS  ***/
	if (F->hdr.cmd.opt & RCLOSE) {
		SetCmdOpt(ch,WCLOSE);
		SetOutBState(ch,queCLOSED);
	}

	switch(ch->tservice) {
	case RUWS:
		SetCState(ch,webREQUEST);
		break;

	case RUSS:
		SetCState(ch,strmACCEPTED);
		break;

	case UDS:
		SetCState(ch,dgramACTIVE);
		break;
	};

	parent=ch->parent;
	index=ch->parent_index;
	CT[parent].c->lqueue.lq[index].lstate=LQWACCEPT;
	CT[parent].c->lqueue.lq_waccept++;
	wake_up_interruptible(CT[parent].c->sk->sleep);
	return(1);
}  /* end of ProcessFirst */


/************************/
/*  ProcessDATA		*/
/************************/
int ProcessDATA(__u32 ch,struct sk_buff *skb)
{
	struct xtp_data_pk *D;
	struct sock *sk;

	D=(struct xtp_data_pk *)skb->data;
	sk=ch->sk;
	ch->recv_datapk++;

	/* Safety checks */
	if (D->hdr.dlen <= 0) {
		SendDIAG(skb,6,2,"Protocol Error: Received Data Packet with no data\0");
		return(-1);
	}

	if (D->hdr.dlen + ch->recvque_dsize + ch->errque_dsize > ch->context_byte_lim) {
		printk("Overflowing context data queues, discarding packet, ch=%u\n",ch);
		/*ch->dropped_pk++;*/
		return(-1);
	}

	ch->rcvd_sync=D->hdr.sync;

#ifdef XTPDEBUGDATA
	printk("ProcD:InBSeq=%u, SeqIn DataPk=%u\n",ch->inbseq.seq1,D->hdr.seq.seq1);
#endif

	skb_pull(skb,XTP_HEADER_SIZE);
	skb->seq=D->hdr.seq.seq1;
	skb->end_seq=D->hdr.seq.seq1+D->hdr.dlen-1;
   	
	/*  Process data according to seq number and error control setting  */
	if ( (D->hdr.seq.seq1==ch->inbseq.seq1) || (ch->opt & NOERR) ) {
		SetInBState(ch,queRECV);
		ch->inbseq.seq1 += D->hdr.dlen;
		ch->recvque_bsize += skb->truesize;
		ch->recvque_dsize += D->hdr.dlen;
		ch->recv_bytes_cum += D->hdr.dlen;
		skb->free=0;
		skb_queue_tail(&ch->recvque,skb);
#ifdef XTPDEBUGDATA
		printk("ProcD: seq=%d, endseq=%d, ch=%u\n",skb->seq,skb->end_seq,ch);
#endif
		if (ch->errque.qlen > 0)
			CheckErrSpan(ch);
	} else if (D->hdr.seq.seq1 > ch->inbseq.seq1) {               
		/** OUT OF SEQ DATA **/
		ch->errque_bsize += skb->truesize;
		ch->errque_dsize += D->hdr.dlen;
		ch->err_bytes_cum += D->hdr.dlen;
		XtpQueueSKB(skb,&ch->errque);
#ifdef XTPDEBUG
		printk("Received err data ch=%u, errquelen=%d\n",ch,ch->errque.qlen);
#endif
	} else {
		printk("\n **** NOTE: received data (dup??) partial dup ??, seq=%d, "
		       "endseq=%d\n",skb->seq,skb->end_seq);
	}

	cli();
	if (ch->recvque_dsize >=  5000)
		SetInBState(ch,quePUSH);
	sti();
	return(1); 
} /* ProcessDATA */


/************************/
/*  ProcessECNTL	*/
/************************/
int ProcessECNTL(__u32 ch,struct sk_buff *skb)
{
	int m_st_seq,datalen=0,x,nspans,last_resend=0;
	struct xtp_ecspan *ecspans;
	struct xtp_error_pk *E;

	ch->recv_ecpk++;
	ch->cwnd=1;	
	E=(struct xtp_error_pk *)skb->h.xh;
	memcpy(&nspans,&E->ecntl.nspan,sizeof(nspans));
	printk("In ProcessECNTL: nspan=%d\n",nspans);
	ecspans=(struct xtp_ecspan *)((char *)&E->ecntl.nspan+4);
	printk("\nECSPAN: st_seq=%u, end_seq=%u\n",
	       ecspans->st_seq.seq1, ecspans->end_seq.seq1);

	m_st_seq=E->ecntl.rseq.seq1;
	datalen=ecspans->st_seq.seq1 - m_st_seq;
	if (nspans==1) {
		/* check for implied gobackN for xxx 
		   this does not take into consideration pk in flight */
		if (ecspans->end_seq.seq1 < ch->outbseq.seq1) {
			printk("Applying gobackN...\n");
			if (ReSendDATA(ch,m_st_seq,datalen,0) < 0)
				return(-1); 
			m_st_seq=ecspans->end_seq.seq1;
			datalen=ch->outbseq.seq1 - ecspans->end_seq.seq1;
		}
		last_resend=1;
	}
	if (ReSendDATA(ch,m_st_seq,datalen,last_resend) < 0)
		return(-1);
	for (x=1; x < nspans; x++) {
		m_st_seq=ecspans->end_seq.seq1;
		ecspans=(struct xtp_ecspan *)(&E->ecntl.echo+8+x*16);
		printk("\nECSPAN: st_seq=%u, end_seq=%u\n",
		       ecspans->st_seq.seq1, ecspans->end_seq.seq1);
		datalen=ecspans->st_seq.seq1 - m_st_seq;
		if (x == nspans-1) {
			/* check for implied gobackN for xxx 
			   this does not take into consideration pk in flight */
			if (ecspans->end_seq.seq1 < ch->outbseq.seq1) {
				if (ReSendDATA(ch,m_st_seq,datalen,0) < 0)
					return(-1);
				m_st_seq=ecspans->end_seq.seq1;
				datalen=ch->outbseq.seq1 - ecspans->end_seq.seq1;
			}
			last_resend=1;
		}
		if (ReSendDATA(ch,m_st_seq,datalen,last_resend) < 0)
			return(-1);
	}
	return(1);
}  /* end of ProcessECNTL */


/************************/
/*  ProcessTCNTL	*/
/************************/
int ProcessTCNTL(__u32 ch,struct sk_buff *skb)
{ 
	struct xtp_traffic_pk *T;

	ch->recv_tcpk++;
	T=(struct xtp_traffic_pk *)skb->h.xh;
	/***  PROCESS TCNTL SEGMENT Info  ***/
	/* XKEY */
	ch->key.key=T->tcntl.xkey.key;
	ch->key.inst=RTN;

	/* 
	   For the moment we do not perform traffic negotiation.
	   Simply check that the traffic parameters are the same, else abort and 
	   send DIAG pk. 
	   */
	if ( (T->tcntl.service != ch->tservice) || (T->tcntl.tformat != ch->tformat) ) {
		SendDIAG(skb,4,6,"Request Refuse: 1xx\0");
		ShutdownCH(ch);
	} else if ( (T->tcntl.inrate != ch->inrate) ||
		    (T->tcntl.inburst != ch->inburst) ) {
		SendDIAG(skb,4,6,"Request Refuse: 2xx\0");
		ShutdownCH(ch);
	} else if ( (T->tcntl.outrate != ch->outrate) ||
		    (T->tcntl.outburst != ch->outburst) ) {
		SendDIAG(skb,4,6,"Request Refuse: 3xx\0");
		ShutdownCH(ch);
	}
	/* perhaps this should go to process-control ??*/
	if (ch->cstate==strmCONNECTING) {
		SetCState(ch,strmACTIVE);
	}
	return(1);
}  /* end of ProcessTCNTL */


/************************/
/*  ProcessDIAG		*/
/************************/
int ProcessDIAG(__u32 ch,struct xtp_diag_pk *DG)
{
	/* Always shutdown the XTP context when a DAIG is received, inform the
	   user/api.								*/

#ifdef XTPDEBUG
	printk("Aborting context due to recvd diag, ch=%u\n",ch);
#endif
	ShutdownCH(ch);
	/*sk->err=1;*/
	wake_up_interruptible(ch->sk->sleep);
	return(1);
}


/*************************/
/*  ProcessCONTROL_TYPE	 */
/*************************/
int ProcessCONTROL_TYPE(__u32 ch,struct sk_buff *skb)
{
	struct sock *sk;
	struct sk_buff *start,*curr,*skbtmp;
	struct xtp_control_pk *C;
	int sreqDelta;
	__u32	temp_old_alloc;

	C=(struct xtp_control_pk *)skb->h.xh;
	sk=ch->sk;

	/*** PROCESS XTPHEADER INFO  ***/
	/* check if this control packet is stale */
	if ( C->hdr.sync < ch->rcvd_sync)
		return(-1);

	if (C->hdr.seq.seq1 != ch->inbseq.seq1) {
		printk("PROCESS_CON: Found control seq different,setting gobackseq; "
		       "c_seq=%u, inb_seq=%u\n",C->hdr.seq.seq1,ch->inbseq.seq1);
		ch->gobackSEQ=C->hdr.seq.seq1;
	}

	ch->rcvd_sync=C->hdr.sync;

	/*** PROCESS COMMON CONTROL SEGMENT  ***/

	/* ECHO: check if this is THE pk we are waiting for */
	if (C->cntl.echo == ch->saved_sync) {
		/* #1: STOP THE SREQ TIMER */
		/* there are times when there is no timer running */
		if (del_timer(&ch->sreq_timer)) {
			sreqDelta=jiffies-ch->sreq_timesent;
			ch->sreq_timesent=0;
			UpdateRTT(ch,sreqDelta);
		}
#ifdef XTPDEBUGTIME
		else {
			printk("Deleted sreq timer that didn't exist!, ch=%u\n",ch);
		}
#endif


		/* #2: Respond according to Context State */
		if (ch->cstate == xtpSYNC) {
#ifdef XTPDEBUGTIME
			printk("Deleting the HSh timer\n");
#endif
			del_timer(&ch->handshake_timer);
      		
			/* Reset the Context State to what it was before
			 * the SYNC state.
			 */
			SetCState(ch,ch->pstate);
			ch->opt=ch->p_sync_cmdopt;

			/* Reset Queue State too */ 
			SetOutBState(ch,ch->psyncoutbstate);
			SetInBState(ch,ch->psyncinbstate);
		}

		if ( (ch->cstate==strmWCLOSEpending) &&
		     (C->cntl.rseq.seq1 == ch->outbseq.seq1) ) {
			cli();
			SetCState(ch,strmWCLOSED);	
			SetCmdOpt(ch,END);
			if (SendCNTL(ch) < 0)
				return(-1); 
			SetCState(ch,xtpZOMBIE);
			sti();
		}

		/* Process Queue State */
		cli();
		/*if ( (ch->outbstate==queFINISH_SEND_PENDING) && (C->cntl.rseq.seq1 == ch->outbseq.seq1) )*/
		if (ch->outbstate==queFINISH_SEND_PENDING) {
			if (C->cntl.rseq.seq1 == ch->outbseq.seq1) {
				SetOutBState(ch,queREADY);
			}
		}
		sti();	 

	}      		

	/* ALLOC */
	if ( !(ch->opt & NOFLOW) ) {
		/* Implement Slow-Start: calculate cwnd */
		cli();
		ch->cwnd++;	
		ch->int_cwnd_seq=ch->outbseq.seq1+ch->cwnd*ch->maxdata;

#ifdef XTPDEBUGDATA
		printk("New CWND is %u, int_cwnd=%u, maxdata=%d\n",
		       ch->cwnd, ch->int_cwnd_seq, ch->maxdata);
#endif

		temp_old_alloc=ch->outballoc.alloc1;

		/* Use min of sender's cwnd & recv's cwnd */
		if (C->cntl.alloc.alloc1 > ch->int_cwnd_seq)
			ch->outballoc.alloc1=ch->int_cwnd_seq;
		else {
			ch->outballoc.alloc1=C->cntl.alloc.alloc1;
			ch->cwnd--;	
		}

		ch->alloc_wind=ch->outballoc.alloc1 - temp_old_alloc;

#ifdef XTPDEBUGDATA
		printk("Using alloc=%u, outseq=%u, Cpk alloc=%u\n",
		       ch->outballoc.alloc1,ch->outbseq.seq1,
		       C->cntl.alloc.alloc1,ch->outbstate);
#endif

		/* Check if New Alloc increased FC Window or decreased it 
		   and stopped flow.						 */
		if ( (ch->outballoc.alloc1 > ch->outbseq.seq1) &&
		     (ch->outbstate==queFCwait || ch->outbstate==quePUSH) ) {
			SetOutBState(ch,queSEND);
			wake_up_interruptible(ch->sk->sleep);
		}
		sti();
	}

	/* RSEQ */
	if (!(ch->opt & NOERR)) {
		cli();
		if (C->cntl.rseq.seq1 > ch->outbrseq.seq1) {
			ch->outbrseq.seq1=C->cntl.rseq.seq1;
			start=(struct sk_buff *)&ch->sentque;
			curr=ch->sentque.next;
			if (curr==NULL)
				return(1);
			while (curr != start) {
				if (ch->outbrseq.seq1 >= curr->end_seq) {
					skbtmp=curr;
					curr=curr->next;
					skb_unlink(skbtmp);
					ch->sentque_dsize -=
						(skbtmp->end_seq-skbtmp->seq+1);
					ch->sentque_bsize -= skbtmp->truesize;
					skbtmp->free=1;
					kfree_skb(skbtmp,FREE_WRITE);
				} else
					curr=curr->next;
			}
		}
		sti();
	}
	return(1);
}  /* Process CONTROL_TYPE */


/********************/
/*  ServiceInBData  */
/********************/
int ServiceInBData(__u32 ch,struct sk_buff *skb)
{
	int rc=0;

#ifdef XTPDEBUG
	printk("\nProcessing...");
	ParseHDR((char *)skb->h.xh);
#endif

	ch->pkcount++;
	if (skb->h.xh->cmd.ptype & CONTROL_TYPE) {
		rc=ProcessCONTROL_TYPE(ch,skb);	
		switch (skb->h.xh->cmd.ptype) {
		case CNTL:
			ch->recv_ccpk++;
			break;

		case ECNTL:
			rc=ProcessECNTL(ch,skb);
			break;
	
		case TCNTL:
			rc=ProcessTCNTL(ch,skb);
			break;
	
		default:
			printk("Error!, PACKET Type is Invalid!, key=%u\n",
			       skb->h.xh->key.key);
			return(-1);
       		};
	} else {
		switch (skb->h.xh->cmd.ptype) {
		case DATA:
			rc=ProcessDATA(ch,skb);
			break;
	
		case FIRST:
			rc=ProcessFIRST(ch,skb);
			break;

		case DIAG:	
			rc=ProcessDIAG(ch,(struct xtp_diag_pk *)skb->h.xh);
			break;
	
		default:
			printk("Error!, PACKET Type is Invalid!, key=%u\n",
			       skb->h.xh->key.key);
			return(-1);
        	};
	}
	
	if (rc < 0)
		return(rc);

	/* DREQ */        
	if (skb->h.xh->cmd.opt & DREQ) {
		if (ch->errque.qlen == 0) {
			ch->dreqset=1;
			SetInBState(ch,quePUSH);
			SetInBState(ch,queREADY);
		}
       	}

	/* RCLOSE */
	if ((skb->h.xh->cmd.opt & RCLOSE) && (ch->outbstate != queCLOSED) ) {
		SetOutBState(ch,queCLOSED);
		if (ch->cstate==webREQUEST_FP) 
			SetCState(ch,webREPLY);
       	}

	/* WCLOSE */
	if ( (skb->h.xh->cmd.opt & WCLOSE) && (!(ch->opt & RCLOSE)) ) {
		cli();
		if (ch->errque.qlen == 0) {
			/* request is successful */
			SetCmdOpt(ch,RCLOSE);
			SetInBState(ch,quePUSH);
			SetInBState(ch,queCLOSED);
			switch(ch->cstate) {
			case webREQUEST:
				SetCState(ch,webREPLY);
				break;
	
			case strmACTIVE:
				/*SetCState(ch,strmRCLOSED);*/
				break;

			case dgramACTIVE:
				SetCState(ch,dgramWCLOSED);
				break;
			};
		}
		sti();
	}

	/* tmp check */
	if ((skb->h.xh->cmd.opt & RCLOSE) && !(ch->opt & WCLOSE) ) {
		printk("Error: a RCLOSE was received and my "
		       "WCLOSE(outb queue is not closed), ch=%u\n",ch);
       	}

	/* check for SREQ */
	if (skb->h.xh->cmd.opt & SREQ)
		if (SendAControlPk(ch) < 0) {
			printk("\nErr with sendacontrol pk in serviceinbdata, "
			       "aborting,ch=%u\n",ch);
			ShutdownCH(ch);
			return(-1);
      		}
	
	/* check for END BIT */
	if (skb->h.xh->cmd.opt & END)
		ShutdownCH(ch);	
	return(1);
}  /* end of ServiceInBData */

