/*
 * INET		An implementation of the TCP/IP protocol suite for the LINUX
 *		operating system.  INET is implemented using the  BSD Socket
 *		interface as the means of communication with the user level.
 *
 *		Definitions for the TCP protocol.
 *
 * Version:	@(#)xtp.h	1.0.0	05/18/97
 *
 * Author:	Vince Lo Faso, <vincenzo@cs.concordia.ca>
 *
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 */
#ifndef _LINUX_XTP_H
#define _LINUX_XTP_H

#include <linux/types.h>
#include <asm/byteorder.h>


/* NOTE: 2^32= 4,294,967,296 */

/**********   Basic XTP Types   *********/
struct xtp_key 
	{
	__u32 inst;
	__u32 key;
	};

struct xtp_seq
	{
	__u32 seq1;
	__u32 seq2;
	};

struct xtp_alloc
	{
	__u32 alloc1;
	__u32 alloc2;
	};

struct xtp_cmd
	{
	__u8 ptype;
	__u8 rsvd;
	__u16 opt;
	};

/* Error Control types */			
struct xtp_ecspan
	{
	struct xtp_seq	st_seq;
	struct xtp_seq	end_seq;
	};


/********** XTP Segment Types **********/

struct xtphdr 
	{
	struct xtp_key	key;
	struct xtp_cmd	cmd;
	__u32 	 	dlen;
	__u16 		check;
	__u16 		sort;
	__u32	 	sync;
	struct xtp_seq	seq;
	};

struct xtp_aseg 
	{
	__u16	alen;
	__u8 	adomain;
	__u8 	aformat;
        __u32 	dsthost;
        __u32 	srchost;
        __u16	dstport;
        __u16 	srcport;
	};

struct xtp_tspec 
	{
	__u16	tlen;
	__u8	service;
	__u8 	tformat;
	__u32 	maxdata;
	__u32 	inrate;
	__u32 	inburst;
	__u32 	outrate;
	__u32 	outburst;
	};

struct xtp_tcontrol
        {
        struct xtp_seq	rseq;
        struct xtp_alloc alloc;
        __u32  		echo;
        __u32  		rsvd;
        struct xtp_key	xkey;
	__u16		tlen;
	__u8 		service;
	__u8 		tformat;
	__u32 		maxdata;
	__u32 		inrate;
	__u32 		inburst;
	__u32 		outrate;
	__u32 		outburst;
        };

struct xtp_ccontrol 
       {
       struct xtp_seq	rseq;
       struct xtp_alloc	alloc;
       __u32   		echo;
       };

struct xtp_econtrol 
       {
       struct xtp_seq  	rseq;
       struct xtp_alloc	alloc;
       __u32   		echo;
       __u32   		nspan;
       };
       
struct xtp_dseg 
       {
       int code;
       int val;
       char message[100];
       };       
	
/* XTP PACKET TYPES */
	
struct xtp_first_pk
	{
	struct xtphdr	hdr;
	struct xtp_aseg aseg;
	struct xtp_tspec tspec;
	};

struct xtp_traffic_pk
        {
        struct xtphdr	hdr;
	struct xtp_tcontrol tcntl;
        };

struct xtp_data_pk
        {
        struct xtphdr	hdr;
        };
        
struct xtp_control_pk
        {
        struct xtphdr	hdr;
        struct xtp_ccontrol cntl;
        };
        
struct xtp_error_pk
        {
        struct xtphdr	hdr;
        struct xtp_econtrol ecntl;
        };

struct xtp_diag_pk
        {
        struct xtphdr	hdr;
        struct xtp_dseg	dgseg;
        };

struct xtp_ctxt
	{
	struct xtp_key	key;		/* Context's key/return key for out bound pks */
	__u8		ptype;
	__u8		rsvd;
	__u16  		opt;		/* command options		*/
	__u32		dlen;
	__u16		check;
        __u16		sort;		/* sort value			*/
	__u32	        saved_sync;   	/* increment with every SREQ sent (CNTL pk count)*/
	struct xtp_seq	outbseq;     	/* Current Seq    */

	/* ADDRESS INFO */
	__u16		alen;		/* address length		*/
	__u8		adomain;	/* internet address domain	*/
	__u8		aformat;	/* address format		*/
	__u32		dsthost;
	__u32		srchost;
	__u16		dstport;
	__u16		srcport;

	/* TRAFFIC/SERVICE INFO */
	__u16		tlen;
	__u8		tservice;
	__u8		tformat;
	__u32		maxdata;	/* serves as the MSS for XTP  */
	__u32		inrate;
	__u32		inburst;
	__u32		outrate;
	__u32		outburst;

	/* COMMON CONTROL */
	struct xtp_seq 	inbseq;		/* Seq waiting to receive next */
	__u32		rcvd_sync;

	/* RATE INFO */
	int		rate_credit;	/* bytes */
	int		rateTMO;	/* rate TimeOut value */
	struct timer_list rate_timer;

 	__u8	   	K;
	__u8      	retry;
	int		rtt;		/* round trip time */
	int		srtt;	 	/* smoothed rtt    */
	struct sock	*sk;
	int		dataready;
	int 		dreqset;

	__u32		parent;
	int		parent_index;
	__u32 	 	chkey;       	/* return key for destination host */

        /*   TIMERS   */      
	struct timer_list assoc_timer;	
	struct timer_list handshake_timer;	
	struct timer_list sreq_timer;
	int		handshakeTMO; 	/* Handshake 	Timeout value */
	int		assocTMO;     	/* Association	Timeout value */
	int		sreqTMO;      	/* SREQ 	Timeout value */
	__u32		sreq_timesent;

	__u8	        cstate;     	/* context state 		*/
	__u8		pstate;		/* previous context state	*/
	char		saved_edge;	/* last edge setting		*/
	char		rcvd_edge;	/* edge setting from recvd packet */
	__u16		pkcount;      	/* packet counter for Data packets */
	int		xkey_sent;
	__u32		cwnd;		/* Congestion Window, maintained by sender */
	__u32		int_cwnd_seq;	/* Congestion Sequence Num, derived from cwnd */

	/* DATA QUEUES */
	struct sk_buff_head	recvque;
	struct sk_buff_head 	errque;
	struct sk_buff_head	sentque;

	int		sentque_bsize;
	int 		recvque_bsize;		/* Number of bytes on the Receive queue */
	int		errque_bsize;
	int		sentque_dsize;
	int 		recvque_dsize;		/* Number of bytes on the Receive queue */
	int		errque_dsize;
	
	int		sent_bytes_cum;
	int 		recv_bytes_cum;		/* Number of bytes on the Receive queue */
	int		err_bytes_cum;
	int		context_byte_lim;

	__u8		InBstate;
	__u8 		psyncinbstate;
	__u8		outbstate;
	__u8 		psyncoutbstate;
	struct xtp_alloc outballoc;		/* Send Alloc, useable congestion (window) seq num */
	struct xtp_seq	outbrseq;		/* Low Seq Number (acknowledged seq number) */
	__u32		alloc_wind;		/* Allocation Window in seq num */
	int		eom;
	__u16 		p_sync_cmdopt;
	
	int		hlisten;

	/* Error Control Queue */
	__u32		gobackSEQ;
	int		ec_numspans;

	/* STATS */
	__u32		first_recv;
	__u32		last_recv;
	__u32		first_sent;
	__u32		last_sent;
	__u32		num_pksent;
	__u32		num_pkrcvd;

	__u32		num_rtt_updates;
	__u32		sent_datapk;
	__u32		sent_redatapk;
	__u32		sent_ecpk;
	__u32		sent_ccpk;
	__u32		sent_tcpk;
	__u32		recv_datapk;
	__u32		recv_ccpk;
	__u32		recv_ecpk;
	__u32		recv_tcpk;

 	};

#endif	/* _LINUX_XTP_H */
