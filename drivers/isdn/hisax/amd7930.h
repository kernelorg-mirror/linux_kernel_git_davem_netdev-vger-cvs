/* $Id: amd7930.h,v 1.1 1998-01-15 12:00:30 ecd Exp $
 *
 */

struct amd7930_hw {
	u_char *tx_buff;
	u_char *rv_buff;
	int rv_buff_in;
	int rv_buff_out;
	struct sk_buff *rv_skb;
	struct hdlc_state *hdlc_state;
	struct tq_struct tq_rcv;
	struct tq_struct tq_xmt;
	struct sk_buff *tx_skb; /* B-Channel transmit Buffer */
};

extern void release_io_amd7930(struct IsdnCard *card);
extern int setup_amd7930(struct IsdnCard *card);
extern int init_amd7930(struct IsdnCardState *sp);

