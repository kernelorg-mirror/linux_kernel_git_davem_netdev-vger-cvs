/*
 * INET		An implementation of the XTP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Definitions for the XTP module.
 *
 * Version:	@(#)xtp.h	0.0.1	05/18/97
 *		0812
 *
 * Authors:	Vince Lo Faso, <vincenzo@cs.concordia.ca>
 *
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 */

#ifndef _XTP_H
#define _XTP_H

#include <linux/xtp.h>
/*#include <linux/route.h>*/


/***** HASH STUFF  *****/
#define XTP_ACTIVE_HTABLE_SIZE	1024
#define XTP_LISTEN_HTABLE_SIZE	  32
#define XTP_PORT_HTABLE_SIZE	  64

extern struct sock	*xtp_active_hash[XTP_ACTIVE_HTABLE_SIZE];
extern struct sock 	*xtp_listen_hash[XTP_LISTEN_HTABLE_SIZE];
extern struct sock	*xtp_port_hash[XTP_PORT_HTABLE_SIZE];

#define XTP_NO_CHECK	0
#define MAXKEYINDEX     1024 		/* max number of context handles */
#define XTPMAXSEQ	1294967295
#define RTN     	0x80000000
#define RETURNERR  	4000000000


/*  GLOBAL VARIABLES  */
struct sock	*CT[MAXKEYINDEX];
__u32	XTPkey;
__u32	XTPinst;
int 	CTused;


/* XTP TIMER VALUES  */
/************************************
 	1 jiffy     =  10 msec  
	100 jiffies =  1  sec 
*************************************/
#define MINSREQTMO	1	/*  0.01 seconds */

/* XTP TIMER VALUES  (in secs x jiffies (100/sec) ) */
#define XTP_ASSOC_TMO    	30000	/* 300 seconds */ 
#define XTP_ZOMBIE_TMO		2000	/* 20 seconds  */ 
#define XTP_SREQ_TMO    	1000	/* 2 seconds  */ 
#define XTP_HANDSHAKE_TMO    	18000	/* 180 seconds */ 


/* DATA QUEUE STATES */
#define queREADY	1
#define queRECV		5
#define queSEND		7
#define queRCwait	10	
#define queSYNCwait	11	
#define queFCwait	12
#define quePUSH		15
#define queFINISH_RECV  21
#define queFINISH_SEND_PENDING 22
#define queFINISH_SEND	23
#define queCLOSED	99

/*  ALLOC & MEM VALUES */
#define XTP_INBALLOC_WIND	35000
#define XTP_CTXT_MEM_LIM	100000

#define RETRY_COUNT       4
#define K_VALUE		  2
#define EDGE_TRIGGER	0.75   /* 75% */

/* Context States */
#define xtpQUIESCENT	 0	/* CT is in initial startup state */
#define xtpALLOCATED	 2	/* Resources for an XTP Socket has been allocated */

#define xtpLISTEN	30	/* CT is waiting for a First pk */
#define strmCONNECTING  32	/* F packet sent to establish connection */
#define strmACCEPTED    33	/* CT has received but not processed First pk */

#define xtpACTIVE       50 	/* Able to send/receive */

#define strmACTIVE	55
#define dgramACTIVE	58
#define webCONNECTING	60
#define webREQUEST	61
#define webREQUEST_FP	62
#define webREPLY	63
#define webREPLY_FP	64

#define xtpSYNC         70	/* CT is performing a sync handshake */

#define strmWCLOSEpending 80	/* the WCLOSE bit has been sent */
#define strmWCLOSED	  81	/* the WCLOSE bit has been acknowledged */
#define strmRCLOSED	  84	/* the RCLOSE bit has been processed and acknowledged */

#define dgramWCLOSED	88

#define xtpZOMBIE       90	/* CT has gone in zombie state, waiting for timeout before terminating */
#define xtpEND		97	/* The END bit has been received */
#define xtpUNAVAILABLE	99

/* Packet Types */
#define DATA	0x20
#define CNTL	0x21
#define FIRST	0x22
#define ECNTL	0x23
#define TCNTL	0x25
#define DIAG	0x28

#define CONTROL_TYPE 0x01

/* XTP Versions */
#define XTP4	  0x20

/* Bit fields of CMD */
#define	NOCHECK	0x4000
#define	EDGE	0x2000
#define	NOERR	0x1000
#define	MULTI	0x0800
#define	RES	0x0400
#define	SORT	0x0200
#define	NOFLOW	0x0100
#define	FASTNAK 0x0080
#define	SREQ	0x0040
#define	DREQ	0x0020
#define	WCLOSE	0x0010
#define	RCLOSE	0x0008
#define	EOM	0x0004
#define	END	0x0002
#define	BTAG	0x0001


/* Address Formats (aformat) */
#define IPAddr		1

/* Address Domain (adomain) */
#define TCPdomain	6
#define UDPdomain	17
#define XTPdomain	36

/* Traffic Services */
#define Unspecified	0
#define UDS		1
#define ADS		2
#define TS		3
#define RUSS		4
#define	UMSS		5
#define RMSS		6
#define RUWS		8

/* Traffic Format */
#define NullTraffic	0
#define RateTraffic	1

/* XTP PACKET SEGMENT SIZES */
#define XTP_HEADER_SIZE		32
#define XTP_CCONTROL_SIZE	20
#define XTP_TCONTROL_SIZE	56
#define XTP_ECONTROL_OVHD	24
#define XTP_ASEG_SIZE		16
#define XTP_TSPEC_SIZE		24
#define XTP_DGSEG_SIZE		 8
#define XTP_ECSPAN		16
#define IP_OVERHEAD		20

#define XTP_MTU_ETHERNET	1460
#define XTP_MTU_INTERNET	512	
#define DIAG_MAX		100	

extern struct proto xtp_prot;

/* xtpmisc.c */
extern __u16 xsum(int, __u16 *);
extern void ParseXtpCH(struct sock *);
extern void ParseHDR(char *);
extern void ParseSKB(struct sk_buff *);
extern void ParseSKB2(struct sk_buff *);
/*extern void ParseRT(struct rtable *);*/
extern void ParseCH(struct xtp_ctxt *);
extern char *PrintQueState(__u8);
extern char *StateString(__u8);

/* xtpmain.c */
extern int  GetChKey(struct sock *);
extern void SetCState(struct sock *,__u8);  
extern void SetCmdOpt(struct xtp_ctxt *,__u16);
extern void ClearCmdOpt(struct xtp_ctxt *,__u16);
extern void SetOutBState(struct sock *, __u8);
extern void SetInBState(struct sock *, __u8);
extern void ShutdownCH(struct xtp_ctxt *);
extern void ProcASSOCTimer(unsigned long);
extern void ProcRCTimer(unsigned long);
extern void ProcSREQTimer(unsigned long);
extern void ProcHSTimer(unsigned long);
extern int  xtp_EndContext(struct sock *);
extern int xtp_to_ip(struct sk_buff *);

/* xtp_output.c */
extern int  SendFIRST(struct sock *, char *, int);
extern int  SendAControlPk(struct xtp_ctxt *);

/*
extern int  SendDIAG(struct sk_buff *,int,int,char *);
extern int  SendCNTL(__u32);
extern int  WriteDataToNet(struct sock *,char *, int, int);
extern int  ReSendDATA(__u32,int,int,int); 
 xtp_input.c 
extern int  ContextLookUp(struct xtp_key,__u32, __u32 *);
extern int  ServiceInBData(__u32, struct sk_buff *);
extern int  FirstPacketMatching(char *, __u32, __u32 *);
*/
 
/* xtp.c */
extern int 	xtp_connect(struct sock *, struct sockaddr *, int);
extern struct sock *xtp_accept(struct sock *, int flags);
extern void 	xtp_write_wakeup(struct sock *);
extern void 	xtp_read_wakeup(struct sock *);
extern unsigned int xtp_poll(struct socket *, poll_table *);
extern int 	xtp_ioctl(struct sock *, int, unsigned long);
extern void 	xtp_shutdown(struct sock *, int);
extern int 	xtp_setsockopt(struct sock *, int, int, char *, int);
extern int 	xtp_getsockopt(struct sock *, int, int, char *, int *);
extern int 	xtp_sendmsg(struct sock *, struct msghdr *, int);
extern int 	xtp_recvmsg(struct sock *, struct msghdr *, int, int, int, int *);
extern int 	xtp_bind(struct sock *, struct sockaddr *, int);
extern int 	xtp_backlog(struct sock *, struct sk_buff *);
extern unsigned short xtp_good_socknum(void);
extern int  	xtp_rcv(struct sk_buff *, unsigned short);
extern int  	xtpaccept(struct sock *, struct sock *, int);
extern void	xtp_err(struct sk_buff *, unsigned char *);
extern struct sock *xtp_lookup_listener(__u32, unsigned short);


/* These are support functions for hashing, taken from DaveM's tcp.h  */
static __inline__ int xtp_port_hashfn(__u16 lport)
{
	return (lport ^ (lport >> 7)) & (XTP_PORT_HTABLE_SIZE - 1);
}

static __inline__ int xtp_sk_port_hashfn(struct sock *sk)
{
	__u16 lport = sk->num;
	return xtp_port_hashfn(lport);
}

static __inline__ int xtp_listen_hashfn(unsigned short num)
{
	return num & (XTP_LISTEN_HTABLE_SIZE - 1);
}

static __inline__ int xtp_sk_listen_hashfn(struct sock *sk)
{
	return xtp_listen_hashfn(sk->num);
}

static __inline__ void xtp_sk_bindify(struct sock *sk)
{
	int hashent = xtp_sk_port_hashfn(sk);
	struct sock **htable = &xtp_port_hash[hashent];

	if((sk->bind_next = *htable) != NULL)
		(*htable)->bind_pprev = &sk->bind_next;
	*htable = sk;
	sk->bind_pprev = htable;
}

static __inline__ void xtp_sk_unbindify(struct sock *sk)
{
	if(sk->bind_next)
		sk->bind_next->bind_pprev = sk->bind_pprev;
	*(sk->bind_pprev) = sk->bind_next;
}


#endif	/* _XTP_H */
