/*
Support function for debugging XTP.
August 12, 1997.
*/

#include <linux/skbuff.h>
#include <net/sock.h>
#include <net/ip.h>
#include <net/raw.h>
#include <linux/etherdevice.h>
#include <net/xtp.h>

extern CTused;

void ParseXtpCH(struct sock *sk)
{
	struct xtp_ctxt *xp;

	xp=&(sk->tp_pinfo.af_xtp);
	printk("\nSock:\n");
	/*printk("hashent=%d, wmemalloc=%u, rmemalloc=%u\n",sk->hashent,sk->wmem_alloc,sk->rmem_alloc);*/
	printk("key=%u, inst=%u, CTused=%d, maxkey=%d\n",
	       xp->key.key,xp->key.inst,CTused,MAXKEYINDEX);
}

void ParseCH(struct xtp_ctxt *ch)
{
	printk(KERN_DEBUG "XTP-CH\n");
	printk(KERN_DEBUG "Addr Info\n");
	printk(KERN_DEBUG "  src=%u, dst=%u, sport=%u, dport=%u\n",
	       ch->srchost,ch->dsthost,ch->srcport,ch->dstport);
}

void ParseHDR(char *pk)
{
	struct xtphdr *hdr;
	__u16 opt;
	struct xtp_control_pk *c;
	struct xtp_first_pk *f;
	struct xtp_traffic_pk *t;
	struct xtp_error_pk *e;
	struct xtp_diag_pk *dg;
	char buff[100];

	hdr=(struct xtphdr *)pk;

	printk(KERN_DEBUG "key=%u, inst=%u, cmd.ptype=%u, cmd.opt=%u ",
	       hdr->key.key,hdr->key.inst,hdr->cmd.ptype,hdr->cmd.opt);

	opt=hdr->cmd.opt;
	if (opt & END)
		printk(KERN_DEBUG "END ");
	if (opt & EOM)
		printk(KERN_DEBUG "EOM ");
	if (opt & WCLOSE)
		printk(KERN_DEBUG "WCLOSE ");
	if (opt & RCLOSE)
		printk(KERN_DEBUG "RCLOSE ");
	if (opt & DREQ)
		printk(KERN_DEBUG "DREQ ");
	if (opt & SREQ)
		printk(KERN_DEBUG "SREQ ");
	if (opt & FASTNAK)
		printk(KERN_DEBUG "FASTNAK ");
	if (opt & EDGE)
		printk(KERN_DEBUG "EDGE ");
	printk(KERN_DEBUG "\n");

	printk(KERN_DEBUG "dlen=%u, sort=%u,   sync=%u,   seq1=%u, seq2=%u\n",
	       hdr->dlen,hdr->sort,hdr->sync,hdr->seq.seq1,hdr->seq.seq2);

	switch(hdr->cmd.ptype) {
	case 32:
		printk(KERN_DEBUG "DATA PACKET\n\n");
		break;

	case 33:
		c=(struct xtp_control_pk *)pk;
		printk(KERN_DEBUG "rseq=%u, rseq1=%u,  alloc=%u, alloc2=%u, echo=%d\n",
		       c->cntl.rseq.seq1,c->cntl.rseq.seq2,c->cntl.alloc.alloc1,
		       c->cntl.alloc.alloc2,c->cntl.echo);
		printk(KERN_DEBUG "CONTROL PACKET\n\n");
		break;

	case 34:
		f=(struct xtp_first_pk *)pk;
		printk(KERN_DEBUG "alen=%u, adomain=%u, aform=%u, dp=%d, dh=%u, sp=%d, "
		       "sh=%u\n",
		       f->aseg.alen,f->aseg.adomain,f->aseg.aformat,f->aseg.dstport,
		       f->aseg.dsthost,f->aseg.srcport,f->aseg.srchost);
		printk(KERN_DEBUG "tlen=%hu, service=%u, tform=%u, maxdata=%u, inr=%u, "
		       "outr=%d\n",
		       f->tspec.tlen,f->tspec.service,f->tspec.tformat,
		       f->tspec.maxdata,f->tspec.inrate,f->tspec.outrate);
		printk(KERN_DEBUG "FIRST PACKET\n\n");
		break;

	case 37:
		t=(struct xtp_traffic_pk *)pk;
		printk(KERN_DEBUG "rseq=%u, rseq1=%u, alloc=%u, alloc2=%u, echo=%d, "
		       "xkey=%u\n",
		       t->tcntl.rseq.seq1,t->tcntl.rseq.seq2,t->tcntl.alloc.alloc1,
		       t->tcntl.alloc.alloc2,t->tcntl.echo,t->tcntl.xkey.key);
		printk(KERN_DEBUG "tlen=%hu, service=%u, tform=%u, maxdata=%u, inr=%u, "
		       "outr=%d\n",
		       t->tcntl.tlen,t->tcntl.service,t->tcntl.tformat,
		       t->tcntl.maxdata,t->tcntl.inrate,t->tcntl.outrate);
		printk(KERN_DEBUG "TRAFFIC PACKET\n\n");
		break;
	
	case ECNTL:
		e=(struct xtp_error_pk *)pk;
		printk(KERN_DEBUG "rseq=%u, rseq1=%u, alloc=%u, alloc2=%u, echo=%d\n",
		       e->ecntl.rseq.seq1,e->ecntl.rseq.seq2,e->ecntl.alloc.alloc1,
		       e->ecntl.alloc.alloc2,e->ecntl.echo);
		printk(KERN_DEBUG "nspan=%d\n",e->ecntl.nspan);
		printk(KERN_DEBUG "ERROR PACKET\n\n");
		break;
	
	case 40:
		dg=(struct xtp_diag_pk *)pk;
		memset(buff,'\0',100);
		memcpy(buff,dg->dgseg.message,dg->hdr.dlen-8);
		printk(KERN_DEBUG "code=%d, val=%d, msg=%s\n",
		       dg->dgseg.code,dg->dgseg.val,buff);
		printk(KERN_DEBUG "DIAG PACKET\n\n");
		break;
	};
}

/***
int ParseSTATS(__u32 ch)
{ 
printk("\n*******************************************************\n");
printk("STAT INFO: ch %u\n",ch);
printk("Traffic & Congestion Info: \n");
printk("  rate: in=%d, out=%d ;; burst: in=%d, out=%d\n",CT[ch].c->inrate,CT[ch].c->outrate,CT[ch].c->inburst,CT[ch].c->outburst);
printk("  maxdata=%d, mtu=%d\n",CT[ch].c->maxdata,CT[ch].c->sk->mtu);
printk("  cwnd=%d\n",CT[ch].c->cwnd);
printk("  rtt=%d, srtt=%d, sreqtmo=%d, #updates=%d\n",CT[ch].c->rtt,CT[ch].c->srtt,CT[ch].c->sreqTMO,CT[ch].c->num_rtt_updates);
printk("Packet & Bytes Info:\n");
printk("  recvd: data=%d,   cc=%d,   tc=%d,   er=%d\n",CT[ch].c->recv_datapk,CT[ch].c->recv_ccpk,CT[ch].c->recv_tcpk,CT[ch].c->recv_ecpk);
printk("  sent:  data=%d,   cc=%d,   tc=%d,   er=%d,   redata=%d\n",CT[ch].c->sent_datapk,CT[ch].c->sent_ccpk,CT[ch].c->sent_tcpk,CT[ch].c->sent_ecpk,CT[ch].c->sent_redatapk);
printk("  total: pksent=%d, pkrecv=%d\n",CT[ch].c->num_pksent,CT[ch].c->num_pkrcvd);
printk("Addr Info:\n");
printk("  src=%u,   dst=%u\n",CT[ch].c->srchost,CT[ch].c->dsthost);
printk("Memory Info:\n");
printk("  Curr(data) mem: sentque=%d, recvque=%d, errque=%d\n",CT[ch].c->sentque_dsize,CT[ch].c->recvque_dsize,CT[ch].c->errque_dsize);
printk("  Curr(actl) mem: sentque=%d, recvque=%d, errque=%d\n",CT[ch].c->sentque_bsize,CT[ch].c->recvque_bsize,CT[ch].c->errque_bsize);
printk("  sk que lens: sent=%d,    recv=%d,    errque=%d\n",CT[ch].c->sentque.qlen,CT[ch].c->recvque.qlen,CT[ch].c->errque.qlen);
printk("  Cumulative : sent=%d,    recv=%d\n",CT[ch].c->sent_bytes_cum,CT[ch].c->recv_bytes_cum);
printk("\n");
return(1);
}
***/


/****
char *StateString(__u8 state)
{
switch(state)
   {
   case xtpQUIESCENT:
   return("xtpQUIESCENT\0");
   break;
   
   case xtpALLOCATED:
   return("xtpALLOCATED\0");
   break;
   
   case xtpLISTEN:
   return("xtpLISTEN\0");
   break;
   
   case strmACCEPTED:
   return("strmACCEPTED\0");
   break;
   
   case webCONNECTING:
   return("webCONNECTING\0");
   break;

   case strmCONNECTING:
   return("strmCONNECTING\0");
   break;
   
   case webREQUEST:
   return("webREQUEST\0");
   break;
   
   case webREQUEST_FP:
   return("webREQUEST_FP\0");
   break;

   case webREPLY:
   return("webREPLY\0");
   break;

   case webREPLY_FP:
   return("webREPLY_FP\0");
   break;

   case strmACTIVE:
   return("strmACTIVE\0");
   break;
   
   case dgramACTIVE:
   return("dgramACTIVE\0");
   break;
   
   case dgramWCLOSED:
   return("dgramWCLOSED\0");
   break;

   case strmWCLOSED:
   return("strmWCLOSED\0");
   break;
   
   case strmWCLOSEpending:
   return("strmWCLOSEpending\0");
   break;
   
   case strmRCLOSED:
   return("strmRCLOSED\0");
   break;
   
   case xtpEND:
   return("xtpEND\0");
   break;

   case xtpUNAVAILABLE:
   return("xtpUNAVAILABLE\0");
   break;
   
   case xtpSYNC:
   return("xtpSYNC\0");
   break;
   
   case xtpZOMBIE:
   return("xtpZOMBIE\0");
   break;
  
   default:
   return("UNKNOWN\0"); 
   }
}



char *PrintQueState(__u8 state)
{
switch(state)
	{
	case queREADY:
	return("queREADY\0");
	break;

	case queSEND:
	return("queSEND\0");
	break;

	case queRECV:
	return("queRECV\0");
	break;

	case quePUSH:
	return("quePUSH\0");
	break;

	case queFINISH_SEND_PENDING:
	return("queFINISH_SEND_PENDING\0");
	break;

	case queFINISH_RECV:
	return("queFINISH_RECV\0");
	break;

	case queFCwait:
	return("queFCwait\0");
	break;

	case queCLOSED:
	return("queCLOSED\0");
	break;

	default:
	return("???\0");
	}
} 
***/


void ParseSKB(struct sk_buff *skb)
{
	struct ethhdr *eth=skb->mac.ethernet;
	struct iphdr *iph=skb->nh.iph;

	printk(KERN_DEBUG "Skbuff:\n");
	printk(KERN_DEBUG "Mac: dst=%p, src=%p, proto=%u\n",
	       eth->h_dest,eth->h_source,eth->h_proto);
	printk(KERN_DEBUG "Net: hlen=%u, tos=%u, tlen=%u, id=%u, frag=%u\n",
	       iph->ihl,iph->tos,iph->tot_len,iph->id,iph->frag_off);
	printk(KERN_DEBUG "     ttl=%u, prot=%u, saddr=%u, daddr=%u\n",
	       iph->ttl,iph->protocol,iph->saddr,iph->daddr);
}

void ParseSKB2(struct sk_buff *skb)
{
	printk(KERN_DEBUG "skb2\n");
	printk(KERN_DEBUG "when=%lu, seq=%u, endseq=%u, ackseq=%u, len=%u\n",
	       skb->when,skb->seq,skb->end_seq,skb->ack_seq,skb->len);
	printk(KERN_DEBUG "pktype=%u, prot=%u, truesz=%u\n",
	       skb->pkt_type,skb->protocol,skb->truesize);
}
/*
void ParseRT(struct rtable *rt)
{
printk(KERN_DEBUG "Rtable: \n");
printk(KERN_DEBUG "flags=%u, dst=%u, src=%u, gateway=%u\n",rt->rt_flags,rt->rt_dst,rt->rt_src,rt->rt_gateway);
}
*/

