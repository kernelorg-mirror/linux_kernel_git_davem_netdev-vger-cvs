/** -*- linux-c -*- ***********************************************************
 * Linux PPP over Ethernet (PPPoE) Socket Implementation (RFC 2516) 
 *
 * Version:	0.4.0
 *
 * Author:	Michal Ostrowski <mostrows@styx.uwaterloo.ca>
 *
 * Releases:	0.0	Basic socket operations
 *		0.1	Added support for PPP channels
 *		0.2	Clean-up and proper setting of hard_header_len
 *			in the PPP device
 *		0.3     Moved driver into drivers/net, modified 
 *                      length of address field
 *		0.4	Added support for forwarding ioctls
 *
 * Fixes:
 *
 * 
 *
 * 0.2   1999-09-14 David Huggins-Daines <dhd@debian.org>:
 *	- Ported to Alpha (i.e. fixed some excessively broken casts)
 *	- Fixed get_tag()
 *	- Fixed pppoe_xmit() to set skb->nh.raw and avert dmesg disaster
 *	- Tested with Sympatico HSE service in Ottawa :)
 *
 * 0.2.1 1999-09-16 Michal Ostrowski <mostrows@styx.uwaterloo.ca>:
 *	- Fixed handling of AC_COOKIE tag
 *	- Fixed?? setting of length of discovery messages
 *	 1999-09-17 Woody Suwalski <woody@rebel.com>:
 *	- Packed structs in if_pppoe.h to support ARMlinux
 *
 * 0.2.2 1999-09-20 Michal Ostrowski <mostrows@styx.uwaterloo.ca>:
 *	- Fixed stack initialization problems (gcc 2.7.2)
 *	- get_sock_by_dev doesn't return dead sockets
 *
 * 0.2.3 1999-10-12 Michal Ostrowski <mostrows@styx.uwaterloo.ca>:
 *	- Fixed more data initialization problems
 *	- Added description to Configure.help
 *       1999-10-08 Julian Elischer <julian@whistle.com>:
 *	- get_tag security fix (checks that tag fits within message)
 *
 * 0.3.0 1999-10-15 Michal Ostrowski <mostrows@styx.uwaterloo.ca>:
 *	- Moved driver to drivers/net
 *	- Expanded length of concentrator name field in sockaddr_pppoe
 *	- Another tweak to get_tag
 *
 * TODO:
 *    -  get_new_sid must check that the sid it gives out is unique
 *       thus it must check all PPPOE sockets and check for this
 *
 * License:
 *		This program is free software; you can redistribute it and/or
 *		modify it under the terms of the GNU General Public License
 *		as published by the Free Software Foundation; either version
 *		2 of the License, or (at your option) any later version.
 *
 */

#include <linux/string.h>
#include <linux/module.h>

#include <asm/uaccess.h>

#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/malloc.h>
#include <linux/errno.h>

#include <linux/netdevice.h>
#include <linux/net.h>
#include <linux/inetdevice.h>
#include <linux/etherdevice.h>
#include <linux/skbuff.h>
#include <linux/init.h>
#include <linux/if_pppoe.h>
#include <net/sock.h>
#include <linux/ppp_channel.h>
#include <linux/ppp_defs.h>
#include <linux/if_ppp.h>
#include <linux/if_pppvar.h>
#include <linux/init.h>
#include <linux/notifier.h>
#include <linux/file.h>
#include <linux/proc_fs.h>

/* This should be replaced with a proper debug facility. */
#if  0
#define DEBUG printk
#define LINKAGE 
#define STATIC 
#else
#define LINKAGE inline
#define STATIC  static
#define DEBUG(s,args...) do { } while (0);
#endif

STATIC int __attribute__((unused)) pppoe_debug = 0;
#define PPPOE_HASH_SIZE 16

int pppoe_ioctl(struct socket *sock, unsigned int cmd, unsigned long arg);
int pppoe_xmit(struct ppp_channel *chan, struct sk_buff *skb);

struct pfwd_entry {
	struct pfwd_entry *next;
	unsigned char client[ETH_ALEN];
	unsigned char server[ETH_ALEN];
	struct net_device *client_dev;
	struct net_device *dev;
	int  sid;
	char have_server;
	int timeout;
	struct pppoe_item *to_client;
	struct pppoe_item *to_server;
};

#if 0
#define CHECKPTR(x,y) { if (!x && debug &7 ){ printk(KERN_INFO "PPPoE Invalid pointer : %s , %p\n",#x,(x)); error=-EINVAL; goto y; }}
#else
#define CHECKPTR(x,y) if (0 && (x) && error && debug) goto y ;
#endif

/* This is a macro so that I could add goto's to exit a function if needed */
/* Does this need any sort of locking? */
/* One is not allowed to resurrect a dead socket */
#define PPPOE_CHANGE_STATE(sk, s) \
do {	DEBUG(KERN_CRIT "PPPoE state change %p %i %i\n", (sk), (sk)->state, s);	\
	if ((sk)->state != PPPOE_DEAD) {					\
		(sk)->state = s;						\
		(sk)->state_change(sk);						\
	}									\
} while (0)

/***************************************************************************
 *
 * Return the location where the next tag can be put 
 *
 **************************************************************************/
STATIC LINKAGE struct pppoe_tag *next_tag(struct pppoe_hdr *ph)
{
	return (struct pppoe_tag *)
		(((char *) &ph->tag) + ntohs(ph->length));
}

/**************************************************************************
 *
 * Update header to reflect the addition of a new tag
 *
 **************************************************************************/
STATIC LINKAGE void add_tag(struct pppoe_hdr *ph, struct pppoe_tag *pt)
{
	int len = (ntohs(ph->length) +
		   ntohs(pt->tag_len) +
		   sizeof(struct pppoe_tag));

	if (pt != next_tag(ph))
		printk(KERN_CRIT "PPPoE add_tag caller is buggy\n");

	ph->length = htons(len);
}

/*************************************************************************
 *
 * Look for a tag of a specific type
 *
 ************************************************************************/
STATIC LINKAGE struct pppoe_tag *get_tag(struct pppoe_hdr *ph, u_int16_t idx)
{
        char *end = (char *) next_tag(ph);
        char *ptn = NULL;
        struct pppoe_tag *pt = &ph->tag[0];

        /* 
         * Keep processing tags while a tag header will still fit.
	 *
	 * This check will ensure that the entire tag header pointed 
	 * to by pt will fit inside the message, and thus it will be
	 * valid to check the tag_type and tag_len fields.
         */
        while ((char *)(pt + 1) <= end) {
		/*   
		 * If the tag data would go past the end of the packet, abort.
		 */ 
		ptn = (((char *) (pt + 1)) + ntohs(pt->tag_len));
		if (ptn > end)
			return NULL;

		if (pt->tag_type == idx)
			return pt;

		pt = (struct pppoe_tag *) ptn;
        }

        return NULL;
}


static rwlock_t pppoe_hash_lock = RW_LOCK_UNLOCKED;


/***********************************************************************
 *  A pppoe_item is an object that can receive PPPoE frames
 *  Each item is bound to an integer/eth address by which
 *  it can be identified, and packets can be assigned to it
 *
 *  pppoe_item's represent sockets or forwarding entries, as determined
 *  by the "type" field
 *
 **********************************************************************/
struct pppoe_item;
typedef void (*fwd_fn_t)(struct pppoe_item *pi,
			 struct sk_buff *skb, struct net_device *dev);

STATIC void pppoe_sk_rcv(struct pppoe_item *pi,
			 struct sk_buff *skb, struct net_device *dev);

STATIC void pppoe_fwd_rcv(struct pppoe_item *pi,
			  struct sk_buff *skb, struct net_device *dev);

#define ITEM_SOCK	0
#define ITEM_FWD	1
struct pppoe_item {
	/* This must be large enough to hold a pointer. */
	unsigned long sid;

	unsigned char addr[ETH_ALEN];

	int type; /* 0 - sk , 1 pfe */

	union {
		struct sock *sk;
		struct pfwd_entry *pfe;
		void *raw;
	} d;
	fwd_fn_t fwd_fn;
	struct pppoe_item *next;
	struct pppoe_item *sibling;
	struct timer_list timer;
};


void pppoe_item_expire(unsigned long __data);

STATIC LINKAGE struct pppoe_item *new_pppoe_item(unsigned long sid,
						 char *addr,
						 int type, 
						 void *data,
						 fwd_fn_t fn)
{
	struct pppoe_item *pi;

	pi = kmalloc(sizeof(struct pppoe_item), GFP_KERNEL);
	if (!pi)
		return NULL;

	memset(pi, 0, sizeof(struct pppoe_item));
	memcpy(pi->addr, addr, ETH_ALEN);

	pi->sid = sid;
	pi->type = type;
	pi->d.raw = data;
	pi->fwd_fn = fn;
	pi->timer.data = (unsigned long) pi;
	pi->timer.function = pppoe_item_expire;

	return pi;
}

STATIC LINKAGE void free_item(struct pppoe_item *pi)
{
	if (pi != NULL) {
		del_timer(&pi->timer);
		kfree(pi);
	}
}

STATIC LINKAGE int cmp_2_item(struct pppoe_item *a, struct pppoe_item *b)
{
	return (a->sid == b->sid &&
		(memcmp(a->addr, b->addr, ETH_ALEN) == 0));
}

STATIC LINKAGE int cmp_item(struct pppoe_item *a, unsigned long sid, char *addr)
{
	return (a->sid == sid &&
		(memcmp(a->addr,addr,ETH_ALEN) == 0));
}

STATIC int hash_item(unsigned long sid, unsigned char *addr)
{
	int i = 0;
	union {
		char c[sizeof(unsigned long)];
		unsigned long i;
	} hash;

	hash.i = sid;

	for (i = 0; i < ETH_ALEN; ++i)
		hash.c[0] = hash.c[0] ^ addr[i];

	for (i = 1; i < sizeof(int); ++i)
		hash.c[0] = hash.c[0] ^ hash.c[i];

	i = (int) (hash.c[0] & (PPPOE_HASH_SIZE - 1));

	return i;
}	

STATIC struct pppoe_item *item_hash_table[PPPOE_HASH_SIZE] = { 0, };

/**********************************************************************
 *
 *  Set/get/delete/rehash items  (internal versions)
 *  
 **********************************************************************/
STATIC struct pppoe_item *__get_item(unsigned long sid, unsigned char *addr)
{
	int hash = hash_item(sid, addr);
	struct pppoe_item *ret;

	ret = item_hash_table[hash];

	while (ret && !cmp_item(ret, sid, addr))
		ret = ret->next;

	return ret;
}

STATIC int __set_item(struct pppoe_item *pi)
{
	int hash = hash_item(pi->sid, pi->addr);
	struct pppoe_item *ret;

	ret = item_hash_table[hash];
	while (ret) {
		if (cmp_2_item(ret, pi))
			return -EALREADY;

		ret = ret->next;
	}

	if (!ret) {
		pi->next = item_hash_table[hash];
		item_hash_table[hash] = pi;
	}

	return 0;
}

STATIC struct pppoe_item *__delete_item(unsigned long sid, char *addr)
{
	int hash = hash_item(sid, addr);
	struct pppoe_item *ret, **src;

	ret = item_hash_table[hash];
	src = &item_hash_table[hash];

	while (ret) {
		if (cmp_item(ret, sid, addr)) {
			*src = ret->next;
			break;
		}

		src = &ret->next;
		ret = ret->next;
	}

	return ret;
}


/**********************************************************************
 *
 *  Set/get/delete/rehash items
 *  
 **********************************************************************/
STATIC struct pppoe_item *get_item(unsigned long sid, unsigned char *addr)
{
	struct pppoe_item *pi;

	read_lock_bh(&pppoe_hash_lock);
	pi = __get_item(sid, addr);
	read_unlock_bh(&pppoe_hash_lock);

	return pi;
}

STATIC int set_item(struct pppoe_item *pi)
{
	int i;

	if (!pi)
		return -EINVAL;

	write_lock_bh(&pppoe_hash_lock);
	i = __set_item(pi);
	write_unlock_bh(&pppoe_hash_lock);

	return i;
}

STATIC struct pppoe_item *delete_item(unsigned long sid, char *addr)
{
	struct pppoe_item *ret;

	write_lock_bh(&pppoe_hash_lock);
	ret = __delete_item(sid, addr);
	write_unlock_bh(&pppoe_hash_lock);

	return ret;
}

STATIC int rehash_item(struct pppoe_item *pi, unsigned char *addr, unsigned long num)
{
	int retval;

	write_lock_bh(&pppoe_hash_lock);
	__delete_item(pi->sid, pi->addr);
	pi->sid = num;
	memcpy(pi->addr, addr, ETH_ALEN);
	retval = __set_item(pi);
	write_unlock_bh(&pppoe_hash_lock);

	return retval;
}

/************************************************************************
 *
 * Expire a pppoe item after timeout (forwarding entries only)
 *
 ************************************************************************/
void pppoe_item_expire(unsigned long __data)
{
	struct pppoe_item *pi = (struct pppoe_item *) __data;
	struct pppoe_item *pi2;
	
	DEBUG(KERN_CRIT "PPPoE item expire: %08lx\n", __data);
	
	pi2 = delete_item(pi->sid, pi->addr);
	if (pi2 == pi) {
		pi = pi->sibling;

		free_item(pi2);
		
		if (pi) {
			pi2 = delete_item(pi->sid, pi->addr);
			if (pi2 == pi)
				free_item(pi2);
		}
	}
}

STATIC LINKAGE void free_fwd_entry(struct pfwd_entry *pe)
{
	if (pe != NULL) {
		struct pppoe_item *pi;

		if (pe->to_client) {
			pi = delete_item(pe->to_client->sid, pe->to_client->addr);
			free_item(pi);
		}

		if (pe->to_server) {
			pi = delete_item(pe->to_client->sid, pe->to_client->addr);
			free_item(pi);
		}

		pi = delete_item(pe->sid, pe->client);
		if (pi != NULL)
			free_item(pi);
	
		kfree(pe);
	}
}

STATIC LINKAGE struct pfwd_entry *alloc_fwd_entry(void)
{
	struct pfwd_entry *fe;

	fe = kmalloc(sizeof(struct pfwd_entry), GFP_KERNEL);

	if (fe != NULL)
		memset(fe, 0, sizeof(struct pfwd_entry));

	return fe;
}


/***********************************************************************
 *
 * Generate a new session id
 *
 **********************************************************************/
STATIC unsigned long get_new_sid(char *addr)
{
	STATIC unsigned long pppoe_sid = 10;
	STATIC DECLARE_MUTEX(sid_sem);
	unsigned long val = 0;

	down(&sid_sem);
	do {
		val = pppoe_sid++;

		/* These values we return are used as the sk->num
		 * value on a sock, so it cannot be larger than
		 * 16-bits.
		 */
		if (pppoe_sid > 0xffff)
			pppoe_sid = 10;
	} while (get_item(val, addr));
	up(&sid_sem);

	return val;
}


/***************************************************************************
 *
 *  Handler for device events
 *  Will check for various changes to the state of devices
 *  that PPPoE sockets are on --- so far only cares about the MTU
 *
 **************************************************************************/
STATIC int pppoe_device_event(struct notifier_block *this, 
			      unsigned long event, void *ptr)
{
	int error = NOTIFY_DONE;
#if 0
	struct net_device *dev = (struct net_device *) ptr;
	struct sock *sk = NULL;
	
	sk = get_sock_by_dev(dev, sk);

	/* Only look at sockets that are using this specific device. */
	while (sk && sk->protinfo.af_pppoe && sk->protinfo.af_pppoe->dev) {
		switch (event) {
		case NETDEV_CHANGEMTU:
			/* A change in mtu is a bad thing, requiring
			 * LCP re-negotiation.
			 */

			if (sk->protinfo.af_pppoe->connected == 1)
				error = NOTIFY_BAD;
			break;

		default:
			printk(KERN_INFO "PPPoE unknown device event %li\n",event);
			break;
		};

		sk = get_sock_by_dev(dev, sk);
	}
#endif 

	return error;
}


STATIC struct notifier_block pppoe_notifier = {
	pppoe_device_event,
	NULL,
	0
};


/*************************************************************************
 * Construct and send a discovery message.
 ************************************************************************/
STATIC int pppoe_send_disc_msg(struct sock *sk,
			       struct net_device *dev,
			       char *dest,
			       const struct pppoe_hdr *hdr, 
			       int num_tags, 
			       struct pppoe_tag **tags)
{
	struct sk_buff *skb;
	int data_len = sizeof(struct pppoe_hdr);
	struct pppoe_hdr *ph = NULL;
	struct pppoe_tag *tag = NULL;
	int i, error = 0;
	int got_host_uniq = 0;

	for (i = 0; i < num_tags; i++) {
		if (!tags[i])
			continue;

		got_host_uniq |= (tags[i]->tag_type == PTT_HOST_UNIQ);

		data_len += (ntohs(tags[i]->tag_len) +
			     sizeof(struct pppoe_tag));
	}

	/* if no HOST_UNIQ tags --- add one with ethernet address */
	if (!got_host_uniq)
		data_len += (sizeof(struct pppoe_tag) +
			     sizeof(struct pppoe_item *));

	/* Required by RFC to leave room for RELAY_SID */
	if (hdr->code == PADI_CODE)
		data_len += 12;

	skb = dev_alloc_skb(data_len + 32);
#if 0
	skb = sock_wmalloc(sk, dev->hard_header_len + data_len + 32,
			   0, GFP_ATOMIC);
#endif	
	if (!skb) {
		DEBUG(KERN_CRIT "PPPoE NO MEM :receiving PADI\n");
		goto end;
	} 

	/* Reserve space for headers. */
	skb_reserve(skb, dev->hard_header_len);
	skb->nh.raw = skb->data;
	skb->dev = dev;
	skb->protocol = __constant_htons(ETH_P_PPP_DISC);

	ph = (struct pppoe_hdr *) skb_put(skb, data_len);
	memset(ph, 0, data_len);

	dev->hard_header(skb, dev, ETH_P_PPP_DISC, dest,
			 NULL, data_len);

	memcpy(ph, hdr, sizeof(struct pppoe_hdr));
	ph->length = __constant_htons(0);

	if (!got_host_uniq && sk != NULL) {
		tag = next_tag(ph);
		tag->tag_type = PTT_HOST_UNIQ;
		tag->tag_len = htons(sizeof(struct pppoe_item *));
		memcpy(tag->tag_data,
		       &sk->protinfo.af_pppoe->pi->sid,
		       sizeof(struct pppoe_item *));

		add_tag(ph, tag);
	}

	for (i = 0; i < num_tags; i++) {
		if (!tags[i])
			continue;

		tag = next_tag(ph);
		memcpy(tag, tags[i],
		       sizeof(struct pppoe_tag) + ntohs(tags[i]->tag_len));
		
		add_tag(ph, tag);
	}

	error = dev_queue_xmit(skb);

end:
	return error;
}

void send_padt(struct sock *sk)
{
	struct pppoe_hdr ph;
	struct pppoe_opt *po = sk->protinfo.af_pppoe;

	if (sk->num != 0) {
		ph.ver = 1;
		ph.type = 1;
		ph.code = PADT_CODE;
		ph.sid = sk->num;
		ph.length = 0;
		pppoe_send_disc_msg(sk, po->dev, po->remote, &ph, 0, NULL);
	}
}

/********************************************************************
 *
 * Handle a registration request
 * Put the skb on the receive queue, wake up the socket which
 * is 'connect'ing
 *
 ******************************************************************/
void pppoe_rcv_padr(struct pppoe_item *pi, struct sk_buff *rcv)
{
	struct sock *sk = pi->d.sk;
	struct pppoe_hdr *ph;
	struct pppoe_tag *srv_name;

	DEBUG(KERN_CRIT "PPPoE rcv_padr\n");

	ph = (struct pppoe_hdr *) rcv->nh.raw;
	srv_name = get_tag(ph, PTT_SRV_NAME);

	if (!srv_name || ((ntohs(srv_name->tag_len) != 0) &&
			  strncmp(sk->protinfo.af_pppoe->sp.sa_service,
				  srv_name->tag_data,
				  ntohs(srv_name->tag_len)) != 0 &&
			  sk->protinfo.af_pppoe->sp.sa_service[0] != 0)) {
		DEBUG(KERN_CRIT "PPPoE rcv_padr Bad srv name in msg\n");
		goto end;
	}
	
	if (sk->state == PPPOE_ACCEPT) {
		skb_queue_tail(&sk->receive_queue, rcv);
		PPPOE_CHANGE_STATE(sk, PPPOE_CONNECTED);
	} else {
		kfree_skb(rcv);
	}
	return;

end:
	kfree_skb(rcv);
}

void pppoe_rcv_pads(struct pppoe_item *pi, struct sk_buff *rcv)
{
	struct sock *sk = pi->d.sk;
	struct pppoe_hdr *ph;
	struct pppoe_tag *srv_name;
	int error = 0;

	DEBUG(KERN_CRIT "PPPoE rcv_pads\n");

	ph = (struct pppoe_hdr *) rcv->nh.raw;
	srv_name = get_tag(ph, PTT_SRV_NAME);

	if (!srv_name || ((ntohs(srv_name->tag_len) != 0) &&
			  strncmp(sk->protinfo.af_pppoe->rsp.sa_service,
				  srv_name->tag_data,
				  ntohs(srv_name->tag_len)) != 0 &&
			  sk->protinfo.af_pppoe->rsp.sa_service[0] != 0)) {
		DEBUG(KERN_CRIT "PPPoE rcv_pads Bad srv name in msg\n");
		goto end;
	}

	sk->num = ph->sid;

	memcpy(sk->protinfo.af_pppoe->remote,
	       rcv->mac.ethernet->h_source, ETH_ALEN);

	sk->protinfo.af_pppoe->dev = rcv->dev;

	pi->fwd_fn = pppoe_sk_rcv;

	error = rehash_item(pi, sk->protinfo.af_pppoe->remote,
			    (unsigned long) sk->num);
	if (error < 0) {
		send_padt(sk);
		DEBUG(KERN_CRIT "PPPoE rcv_pads, sid in use\n");
		sk->err = -error;
		PPPOE_CHANGE_STATE(sk, PPPOE_DEAD);
	} else {
		PPPOE_CHANGE_STATE(sk, PPPOE_CONNECTED);
		DEBUG(KERN_CRIT "PPPoE rcv_pads connected!\n");
	}

end:
	kfree_skb(rcv);
}

void pppoe_rcv_padt(struct pppoe_item *pi, struct sk_buff *rcv)
{
	struct sock *sk = pi->d.sk;
	struct pppoe_hdr *ph;

	DEBUG(KERN_CRIT "PPPoE rcv_padt\n");

	ph = (struct pppoe_hdr *) rcv->nh.raw;
	PPPOE_CHANGE_STATE(sk, PPPOE_CONNECTED);

	if (sk->protinfo.af_pppoe->connected) {
		ppp_unregister_channel(&sk->protinfo.af_pppoe->chan);
		sk->protinfo.af_pppoe->connected = 0;
	}

	sock_wake_async(sk->socket, 1, POLL_ERR);
	kfree_skb(rcv);
}

void pppoe_rcv_padi(struct pppoe_item *pi, struct sk_buff *rcv)
{
	struct sock *sk = pi->d.sk;
	int len = 0;
	struct pppoe_hdr newph;
	char   ac_buf[sizeof(struct pppoe_tag) + PPPOE_NMSIZ];
	struct pppoe_hdr *ph;
	struct pppoe_tag *tags[] = { (struct pppoe_tag *)ac_buf, NULL, NULL, NULL };

	DEBUG(KERN_CRIT "PPPoE rcv_padi\n");

	newph.ver = 1;
	newph.type = 1;
	newph.code = PADO_CODE;
	newph.sid = 0;
	newph.length = 0;

	ph = (struct pppoe_hdr *) rcv->nh.raw;

	/* Must copy SRV_NAME tags */
	tags[1] = get_tag(ph, PTT_SRV_NAME);

	/* Must copy HOST_UNIQ tags */
	tags[2] = get_tag(ph, PTT_HOST_UNIQ);
	tags[3] = get_tag(ph, PTT_RELAY_SID);

	if (!tags[1] || ((ntohs(tags[1]->tag_len) != 0) &&
			 strncmp(sk->protinfo.af_pppoe->sp.sa_service,
				 tags[1]->tag_data,
				 ntohs(tags[1]->tag_len)) != 0)) {
		DEBUG(KERN_CRIT "PPPoE rcv_padi tag mismatch\n");
		goto end;
	}

	len = min(strlen(sk->protinfo.af_pppoe->sp.sa_name), PPPOE_NMSIZ);

	memcpy(tags[0]->tag_data, sk->protinfo.af_pppoe->sp.sa_name, len);

	tags[0]->tag_type = PTT_AC_NAME;
	tags[0]->tag_len  = htons(len);

	pppoe_send_disc_msg(sk,
			    rcv->dev,
			    rcv->mac.ethernet->h_source,
			    &newph,
			    4,tags);

end:
	kfree_skb(rcv);
}

void pppoe_rcv_pado(struct pppoe_item *pi, struct sk_buff *rcv)
{
	struct sock *sk = pi->d.sk;
	struct pppoe_hdr *ph = NULL;
	struct pppoe_tag *ac_name;
	struct pppoe_hdr newph;
	struct pppoe_tag *tags[4];

	DEBUG(KERN_CRIT "PPPoE rcv_pado\n");

	newph.ver = 1;
	newph.type = 1;
	newph.code = PADR_CODE;
	newph.sid = 0;
	newph.length = 0;
	memset(tags, 0, 4 * sizeof(struct pppoe_tag *));

	ph = (struct pppoe_hdr *) rcv->nh.raw;
	tags[0] = get_tag(ph, PTT_SRV_NAME);
	tags[1]	= get_tag(ph, PTT_AC_COOKIE);
	ac_name = get_tag(ph, PTT_AC_NAME);
	tags[2] = get_tag(ph, PTT_HOST_UNIQ);
	tags[3] = get_tag(ph, PTT_RELAY_SID);

	if (!tags[0] || ((ntohs(tags[0]->tag_len) != 0) &&
			 sk->protinfo.af_pppoe->rsp.sa_service[0] != 0 &&
			 strncmp(sk->protinfo.af_pppoe->rsp.sa_service,
				 tags[0]->tag_data,
				 ntohs(tags[0]->tag_len)) != 0)) {
		DEBUG(KERN_CRIT "PPPoE rcv_pado Bad srv name in msg\n");
		goto end;
	}

	pppoe_send_disc_msg(sk,
			    rcv->dev,
			    rcv->mac.ethernet->h_source,
			    &newph,
			    4, tags);

	sk->state = PPPOE_SOFFER;

end:
	kfree_skb(rcv);
}


STATIC void fwd_frame(struct pppoe_item *pi, struct sk_buff *skb)
{
	struct pfwd_entry *pe = pi->d.pfe;
	struct pppoe_hdr *ph = (struct pppoe_hdr *) skb->nh.raw;
	struct pppoe_tag *pt = get_tag(ph, PTT_RELAY_SID);
	struct pppoe_item *tc = NULL; /* To client */
	struct pppoe_item *ts = NULL; /* To server */
	int error = 0;
	char *dest;
	int from_client = (memcmp(pe->client,
				  skb->mac.ethernet->h_source, ETH_ALEN) == 0);

	if (pi->type == ITEM_SOCK)
		goto do_skb_free;

	/* Verify that match occured due to RELAY_SID contents,
	 * this will identify the MAC addr for the other end.
	 */
	if (!pe->have_server &&
	    !from_client &&
	    memcmp(pe->client, pt->tag_data, ETH_ALEN) == 0) {
		memcpy(pe->server,
		       skb->mac.ethernet->h_source, ETH_ALEN);
		pe->have_server = 1;
	}

	if (from_client && !pe->client_dev) {
		pe->client_dev = skb->dev;
		skb->dev = pe->dev;
	} else if (!pe->client_dev) {
		goto do_skb_free;
	} else {
		skb->dev = pe->client_dev;
	}

	if (!from_client && pe->have_server &&
	    memcmp(pe->server, skb->mac.ethernet->h_source, ETH_ALEN) != 0)
		goto do_skb_free;

	/* Slap on a RELAY_SID tag, but not on PADT's. */
	if (!pt && ph->code != PADT_CODE) {
		unsigned char *header_end;

		header_end = (unsigned char *) ph;
		header_end += (sizeof(struct pppoe_hdr) +
			       ntohs(ph->length) +
			       ETH_ALEN +
			       sizeof(struct pppoe_tag));

		if (header_end > (skb->data + skb->len)) {
			printk (KERN_INFO "PPPoE no room in skb %p %d %p\n",
				skb->data, skb->len, ph);
			goto do_skb_free;
		}

		pt = next_tag(ph);
		pt->tag_type = PTT_RELAY_SID;
		pt->tag_len = htons(ETH_ALEN);
		memcpy(pt->tag_data,
		       skb->mac.ethernet->h_source, ETH_ALEN);

		add_tag(ph, pt);
	}

	/* Check for sid's and register items if apropos. */
	if (ph->sid && !pi->sid) {
		DEBUG(KERN_CRIT "PPPoE fwd registration complete\n");

		tc = new_pppoe_item((unsigned long) ph->sid,
				    pe->server, ITEM_FWD,
				    pe, pppoe_fwd_rcv);
		if (!tc)
			goto do_skb_free;

		if (set_item(tc) < 0)
			goto do_skb_free;

		/* Add item in second direction. */
		ts = new_pppoe_item(get_new_sid(pe->client), pe->client, ITEM_FWD,
				    pe, pppoe_fwd_rcv);
		if (!ts)
			goto free_tc;

		if (set_item(ts) < 0)
			goto free_ts;

		ts->sibling = tc;
		tc->sibling = ts;

		ph->sid = ts->sid;
	} else if (ph->code == PADT_CODE) {
		/* Check for PADT's --- must remove items. */
		struct pppoe_item *pi = delete_item((unsigned long) ph->sid,
						    skb->mac.ethernet->h_source);

		if (pi && pi->sibling) {
			struct pppoe_item *pi2 = pi->sibling;

			/* Must remark the side properly here because we don't 
			 * fall through to the "else if (pi->sid)".
			 */
			ph->sid = pi2->sid;

			delete_item(pi2->sid, pi2->addr);
			free_item(pi2);
		}

		free_item(pi);
	} else if (pi->sid) {
		/* Swap sid's so each side of this host sees different sid's. */
		if (pi->sibling)
			ph->sid = pi->sibling->sid;
	}

	if (!from_client) {
		dest = pe->client;
		skb->dev = pe->client_dev;
	} else {
		if (pe->have_server)
			dest = pe->server;
		else
			dest = skb->dev->broadcast;
		skb->dev = pe->dev;
	}

	skb->dev->hard_header(skb, skb->dev, ETH_P_PPP_DISC,
			      dest, skb->dev->dev_addr, skb->len);

	error = dev_queue_xmit(skb);

	return;

free_ts:
	delete_item(ts->sid, ts->addr);
	free_item(ts);

free_tc:
	free_item(tc);

do_skb_free:
	kfree_skb(skb);
	DEBUG(KERN_CRIT "PPPoE fwd error return\n");
}


STATIC int pppoe_disc_rcv(struct sk_buff *skb, struct net_device *dev,
			  struct packet_type *pt)
{
	struct pppoe_item *pi = NULL;
	struct pppoe_hdr *ph = NULL;
	struct pppoe_tag *tag = NULL;
	struct sock *sk = NULL;

	ph = (struct pppoe_hdr *) skb->nh.raw;

	if ((ph->code != PADI_CODE) &&
	    (ph->code != PADO_CODE) &&
	    (ph->code != PADR_CODE) &&
	    (ph->code != PADT_CODE) &&
	    (ph->code != PADS_CODE)) {
		printk(KERN_INFO "PPPoE protocol error; discovery code %x\n",
		       ph->code);
		goto do_skb_free;
	}

	/* All but PADS require that sid == 0. */
	if ((ph->sid != 0) &&
	    ((ph->code != PADS_CODE) && (ph->code != PADT_CODE))) {
		printk(KERN_INFO "PPPoE protocol error: discovery packet with sid!=0\n");
		printk(KERN_INFO "PPPoE protocol error: %02x %02x\n", ph->sid, ph->code);
		printk(KERN_INFO "PPPoE dump: %x%x\n",
		       htonl(*((int *) ph)),htonl(*(((int *) ph) + 1)));
		goto do_skb_free;
	}

	/* Check the relay tag --- if it matches the local ethernet
	 * address then it's a tag the we put in -- pass this frame
	 * off to the forwarding code.
	 */
	tag = get_tag(ph, PTT_RELAY_SID);

	if (tag &&
	    ntohs(tag->tag_len) == ETH_ALEN &&
	    memcmp(skb->dev->dev_addr, tag->tag_data, ETH_ALEN) != 0)
		pi = get_item(0, tag->tag_data);

	if (!pi)
		pi = get_item((unsigned long) ph->sid,
			      skb->mac.ethernet->h_source);

	if (pi && pi->type == ITEM_FWD) {
		fwd_frame(pi, skb);
		return 0;
	}

	tag = get_tag(ph, PTT_HOST_UNIQ);
	if (tag &&
	    ntohs(tag->tag_len) == sizeof(struct pppoe_item *)) {
		unsigned long id = *((unsigned long *) tag->tag_data);
		pi = get_item(id, skb->mac.ethernet->h_dest);

		/* HOST_UNIQ value should match pointer. */
		if ((unsigned long) pi != id)
			pi = NULL;
	}

	if (!pi)
		pi = get_item((unsigned long) ph->sid,
			      skb->mac.ethernet->h_dest);

	if (!pi && memcmp(skb->mac.ethernet->h_dest,
			  skb->dev->broadcast, ETH_ALEN) == 0)
		pi = get_item((unsigned long) ph->sid, skb->dev->dev_addr);

	if (!pi || pi->type != ITEM_SOCK)
		goto do_skb_free;

	sk = pi->d.sk;

	/*
	 * If the socket specifies a remote address 
	 * that it wants, then check here that 
	 * we have a match .
	 */
	if (sk->protinfo.af_pppoe->remote[0] != 0 &&
	    memcmp(sk->protinfo.af_pppoe->remote,
		   skb->mac.ethernet->h_source,
		   ETH_ALEN) != 0)
		goto do_skb_free;

	/* Must have the service name tag. */
	tag = get_tag(ph, PTT_SRV_NAME);
	if (!tag) {
		printk(KERN_INFO "PPPoE No srv_name tag\n");
		goto do_skb_free;
	}

	/* Check the device bindings. */
	if (skb->dev != sk->protinfo.af_pppoe->dev &&
	    sk->protinfo.af_pppoe->dev) {
		printk(KERN_INFO "PPPoE Device mismatch\n");
		goto do_skb_free;
	}

	skb_set_owner_r(skb, sk);
	switch (ph->code) {
	case PADI_CODE:
		/* Make sure socket state and msg code match. */
		if ((sk->state == PPPOE_LISTENING) ||
		    (sk->state == PPPOE_ACCEPT))
			pppoe_rcv_padi(pi, skb);
		break;

	case PADO_CODE:
		if (sk->state == PPPOE_SINIT)
			pppoe_rcv_pado(pi, skb);
		break;

	case PADR_CODE:
		if ((sk->state == PPPOE_LISTENING) ||
		    (sk->state == PPPOE_ACCEPT))
			pppoe_rcv_padr(pi, skb);
		break;

	case PADS_CODE:
		if (sk->state == PPPOE_SOFFER)
			pppoe_rcv_pads(pi, skb);
		break;

	case PADT_CODE:
		if (sk->num && sk->num == ph->sid)
			pppoe_rcv_padt(pi, skb);
		break;

	default:
		kfree_skb(skb);
		break;
	};

leave:
	return 0;

do_skb_free:
       	kfree_skb(skb);
	goto leave;
}

/************************************************************************
 * Receive a PPPoE Session frame.
 ***********************************************************************/
STATIC int pppoe_ses_rcv(struct sk_buff *skb, struct net_device *dev, struct packet_type *pt)
{
	struct pppoe_hdr *ph = (struct pppoe_hdr *) skb->nh.raw;
	struct pppoe_item *pi;

	pi = get_item((unsigned long) ph->sid, skb->mac.ethernet->h_source);
	if (pi && pi->fwd_fn)
		(*pi->fwd_fn)(pi, skb, dev);
	else
		kfree_skb(skb);

	return 0;
}

/************************************************************************
 * Receive a frame to be delivered locally.
 ***********************************************************************/
STATIC void pppoe_sk_rcv(struct pppoe_item *pi,
			 struct sk_buff *skb, struct net_device *dev)
{
	struct sock *sk = pi->d.sk;
	struct pppoe_opt *po;

	if (!sk || sk->state != PPPOE_CONNECTED)
		goto abort;

	if (pi->type != ITEM_SOCK)
		goto abort;

	po = sk->protinfo.af_pppoe;

	if (memcmp(skb->mac.ethernet->h_source,
		   sk->protinfo.af_pppoe->remote,
		   ETH_ALEN) != 0)
		goto abort;

	/* Give it to the PPP device or the socket,
	 * giving preference to the PPP device.
	 */
	if (sk->protinfo.af_pppoe->connected) {
		skb_pull(skb, sizeof(struct pppoe_hdr));
		ppp_input(&po->chan, skb);
	} else {
		sock_queue_rcv_skb(sk, skb);
	}
	return;

abort:
	kfree_skb(skb);
}

/************************************************************************
 * Receive a frame to be forwarded.
 ***********************************************************************/
STATIC void pppoe_fwd_rcv(struct pppoe_item *pi,
			  struct sk_buff *skb,struct net_device *dev)
{
	struct pfwd_entry *pfe = pi->d.pfe;
	unsigned char *dest = NULL;
	unsigned char *src = skb->mac.ethernet->h_source;
	struct pppoe_hdr *ph = (struct pppoe_hdr *) skb->nh.raw;

	if (pi->type != ITEM_FWD || !pfe)
		return;

	if (pfe->have_server && memcmp(src, pfe->server, ETH_ALEN) == 0) {
		skb->dev = pfe->client_dev;
		dest = pfe->client;
	} else if (memcmp(src, pfe->client, ETH_ALEN) == 0) {
		skb->dev = pfe->dev;
		dest = pfe->server;
	} else {
		kfree_skb(skb);
		return;
	}

	if (pi->sibling)
		ph->sid = pi->sibling->sid;

	skb->dev->hard_header(skb, skb->dev, ETH_P_PPP_SES,
			      dest, skb->dev->dev_addr,
			      skb->len);
	dev_queue_xmit(skb);

	if (pfe->timeout > 0)
		mod_timer(&pi->timer, jiffies + (pfe->timeout * HZ));
}

struct packet_type pppoed_ptype = {
	__constant_htons(ETH_P_PPP_DISC),
	NULL,
	pppoe_disc_rcv,
	NULL,
	NULL
};

struct packet_type pppoes_ptype = {
	__constant_htons(ETH_P_PPP_SES),
	NULL,
	pppoe_ses_rcv,
	NULL,
	NULL
};

/**********************************************************************
 * The destruct hook --- this can be trashed if there is no need for
 * the sock to clear its receive queue.
 *********************************************************************/
void sock_pppoe_destruct(struct sock *sk)
{
	if (sk->protinfo.destruct_hook)
		kfree(sk->protinfo.destruct_hook);

	while (skb_queue_len(&sk->receive_queue) > 0) {
		struct sk_buff *skb = skb_dequeue(&sk->receive_queue);
		kfree_skb(skb);
	}
}

int pppoe_backlog_rcv(struct sock *sk, struct sk_buff *skb)
{
	DEBUG(KERN_CRIT "Backlog rcv called: %p\n", sk);

	if (sk->state != PPPOE_CONNECTED)
		sk->protinfo.af_pppoe->pi->fwd_fn(sk->protinfo.af_pppoe->pi,
						  skb, skb->dev);
	else
		kfree_skb(skb);

	return 0;
}

/***********************************************************************
 * Initialize a new struct sock.
 **********************************************************************/
STATIC int get_new_sock(struct socket *sock)
{
	int error = 0;
	struct sock *sk = sk_alloc(PF_PPPOE, GFP_KERNEL, 1);

	if (!sk)
		return -ENOMEM;

	sock_init_data(sock, sk);

	sk->family = PF_PPPOE;
	sk->destruct = sock_pppoe_destruct;
	sk->backlog_rcv = pppoe_backlog_rcv;
	sk->next = NULL;
	sk->pprev = NULL;
	sk->state = PPPOE_SNONE;
	sk->type = SOCK_STREAM;

	sk->protinfo.af_pppoe = kmalloc(sizeof(struct pppoe_opt), GFP_KERNEL);
	if (!sk->protinfo.af_pppoe) {
		error = -ENOMEM;
		goto free_sk;
	}

	memset((void *) sk->protinfo.af_pppoe, 0, sizeof(struct pppoe_opt));

	/* Delete the protinfo when it is time to do so. */
	sk->protinfo.destruct_hook = sk->protinfo.af_pppoe;
	sock->sk = sk;

	return 0;

free_sk:
	sk_free(sk);
	return error;
}

int pppoe_release(struct socket *sock)
{
	struct sock *sk = sock->sk;
	struct pppoe_opt *po;
	int error = 0;

	if (!sk)
		return 0;

	DEBUG(KERN_CRIT "PPPoE release %p\n", sk);

	if (sk->dead)
		return -EBADF;

	lock_sock(sk);
	write_lock_irq(&sk->callback_lock);

	sk->dead = 1;

	po = sk->protinfo.af_pppoe;
	if (po->pi)
		delete_item(po->pi->sid, po->pi->addr);

	/* Signal the death of the socket. */
	sk->state = PPPOE_DEAD;

	/* Clear connection to ppp device, if attached. */
	if (po->connected) {
		ppp_unregister_channel(&po->chan);
		po->connected = 0;
	}

	if (sk->num != 0)
		send_padt(sk);

	sk->protinfo.af_pppoe = NULL;

	write_unlock_irq(&sk->callback_lock);
	sock_put(sk);
	MOD_DEC_USE_COUNT;

	return error;
}

void wake_connecting_sock(unsigned long arg)
{
	struct sock *sk = (struct sock *) arg;

	DEBUG(KERN_CRIT "PPPoE waking socket %p\n", sk);

	if (sk->state == PPPOE_SINIT)
	    PPPOE_CHANGE_STATE(sk, PPPOE_SNONE);
}

int pppoe_connect(struct socket *sock, struct sockaddr *uservaddr,
		  int sockaddr_len, int flags)
{
	struct sock *sk = sock->sk;
	struct net_device *dev = NULL;
	struct sockaddr_pppoe *sp = (struct sockaddr_pppoe *) uservaddr;
	int len = min(strlen(sp->sa_service), PPPOE_NMSIZ);
	char srv_buf[sizeof(struct pppoe_tag) + PPPOE_NMSIZ];
	struct pppoe_hdr newph;
	struct pppoe_tag *local_srv = (struct pppoe_tag *) srv_buf;
	int error = 0;
	int sleep_time = 100;
	int count = 1;
	DECLARE_WAITQUEUE(wq, current);

	if (sk->dead)
		return -EBADF;

	newph.ver = 1;
	newph.type = 1;
	newph.code = PADI_CODE;
	newph.sid = 0;
	newph.length = 0;

	lock_sock(sk);

	if (sk->protinfo.af_pppoe->dev) {
		dev = sk->protinfo.af_pppoe->dev;
	} else { 
		struct pppoe_item *pi;

		dev = dev_get_by_name(sp->sa_dev);
		sk->protinfo.af_pppoe->dev = dev;

		pi = new_pppoe_item(0, dev->dev_addr, ITEM_SOCK, sk, NULL);
		if (!pi) {
			error = -ENOMEM;
			goto end;
		}

		pi->sid = (unsigned long) pi;

		if ((error = set_item(pi)) < 0) {
			free_item(pi);
			goto end;
		}

		sk->protinfo.af_pppoe->pi = pi;
	}

	if (!(dev->flags & IFF_UP)) {
		error = -ENETDOWN;
		goto end;
	}

	memcpy(&sk->protinfo.af_pppoe->rsp, sp,
	       sizeof(struct sockaddr_pppoe));

	for (;;) {
		if (sk->state == PPPOE_CONNECTED)
			break;

		/* Try to connect up to 10 times --- 10 seems reasonable? */
		if (count++ >= 10) {
			error=-ECONNREFUSED;
			break;
		}

		if (sk->state == PPPOE_SINIT || sk->state == PPPOE_SNONE) {
			memcpy(local_srv->tag_data, sp->sa_service, len);

			local_srv->tag_type = PTT_SRV_NAME;
			local_srv->tag_len  = htons(len);

			error = pppoe_send_disc_msg(sk,
						    dev,
						    dev->broadcast,
						    &newph,
						    1, &local_srv);

			if (error < 0) {
				DEBUG(KERN_CRIT "PPPoE PADI transmission failed: %i\n",
				      error);
				PPPOE_CHANGE_STATE(sk, PPPOE_DEAD);
				goto end;
			}

			PPPOE_CHANGE_STATE(sk, PPPOE_SINIT);
			DEBUG(KERN_CRIT "PPPoE transmitted req\n");
		}

		sk->timer.function = wake_connecting_sock;
		sk->timer.data = (unsigned long) sk;
		mod_timer(&sk->timer, jiffies + sleep_time);

		error = 0;
		add_wait_queue(sk->sleep, &wq);
		current->state = TASK_INTERRUPTIBLE;

		release_sock(sk);
		schedule();
		lock_sock(sk);

		DEBUG(KERN_CRIT "PPPoE connect alive %i\n", sk->state);
		current->state = TASK_RUNNING;
		remove_wait_queue(sk->sleep, &wq);

		if (signal_pending(current)) {
			DEBUG(KERN_CRIT "PPPoE connect terminated by signal %i\n",
			      sk->state);
			del_timer(&sk->timer);
			error = -ERESTARTSYS;
			goto end;
		}

		if (sk->state == PPPOE_CONNECTED) {
			del_timer(&sk->timer);
			break;
		} else if (sk->state == PPPOE_DEAD) {
			error = sock_error(sk);
			if (error >= 0)
				error = -EBADF;
			goto end;
		}

		/* RFC 2516 requires this, but never specifies the initial
		 * time-out.
		 */
		sleep_time = sleep_time * 2;
	}

	if (sk->state == PPPOE_CONNECTED) {
		error = 0;
		sock->state = SS_CONNECTED;
	}

end:
	release_sock(sk);
	return error;
}

int pppoe_accept(struct socket *sock, struct socket *newsock,
		 int flags)
{
	struct sock *sk = sock->sk;
	struct sock *sk1 = newsock->sk;
	int error = 0;
	DECLARE_WAITQUEUE(wq, current);
	struct sk_buff *rcv = NULL;
	struct net_device *dev = NULL;
	struct pppoe_hdr ph;
	struct pppoe_hdr *oldph;
	int len;
	int len2;
	char srv_buf[sizeof(struct pppoe_tag) + PPPOE_NMSIZ];
	char ac_buf[sizeof(struct pppoe_tag) + PPPOE_NMSIZ];
	struct pppoe_tag *local_srv = (struct pppoe_tag *) srv_buf;
	struct pppoe_tag *local_ac = (struct pppoe_tag *) ac_buf;
	struct pppoe_item *pi = NULL;
	struct pppoe_tag *tags[4];

	DEBUG(KERN_CRIT "pppoe_accept entry %p\n", sk);

	if (sk->state != PPPOE_LISTENING)
		return -EBADF;

	ph.ver = 1;
	ph.type = 1;
	ph.code = PADS_CODE;
	ph.sid = 0;
	ph.length = 0;

	lock_sock(sk);

	if (skb_queue_len(&sk->receive_queue) == 0) {
		DEBUG(KERN_CRIT "pppoe_accept empty queue %p\n", sk);

		PPPOE_CHANGE_STATE(sk, PPPOE_ACCEPT);
		error = 0;

		add_wait_queue(sk->sleep, &wq);

		for (;;) {
			current->state = TASK_INTERRUPTIBLE;
			release_sock(sk);
			schedule();
			DEBUG(KERN_CRIT "pppoe_accept awake %p\n", sk);
			lock_sock(sk);
			current->state = TASK_RUNNING;
			remove_wait_queue(sk->sleep, &wq);
			DEBUG(KERN_CRIT "pppoe_accept task_running %p\n", sk);

			if (sk->state == PPPOE_CONNECTED)
				break;

			if (signal_pending(current)) {
				DEBUG(KERN_CRIT "pppoe_accept signal %p\n", sk);

				if (sk->state == PPPOE_ACCEPT)
					sk->state = PPPOE_LISTENING;

				error = -ERESTARTSYS;
				goto end;
			}
		}

		DEBUG(KERN_CRIT "pppoe_accept switch %p\n", sk);

		switch (sk->state) {
		case PPPOE_CONNECTED:
			break;

		case PPPOE_DEAD:
			error = -EBADF;
			goto end;

		default:
			/* This shouldn't happen. */
			error = -EINVAL;
			goto end;
		};
	}

	DEBUG(KERN_CRIT "pppoe_accept receive %p\n", sk);
	if (skb_queue_len(&sk->receive_queue) == 0) {
		DEBUG(KERN_CRIT "PPPoE: Receive queue should not be 0\n");
		error = -EINVAL;
		goto end;
	}

	rcv = skb_dequeue(&sk->receive_queue);
	if (!rcv) {
		error = -EIO;
		goto end;
	}

	PPPOE_CHANGE_STATE(sk, PPPOE_LISTENING);

	oldph = (struct pppoe_hdr *) rcv->nh.raw;

	dev = rcv->dev;

	/* A new socket will be allocated
	 * --- must account for this in module usage count
	 */
	MOD_INC_USE_COUNT;

	error = get_new_sock(newsock);
	sk1 = newsock->sk;

	DEBUG(KERN_CRIT "pppoe_accept new sock %p %p\n", sk, sk1);

	if (error < 0) {
		MOD_DEC_USE_COUNT;
		goto end;
	}

	lock_sock(sk1);

	memcpy(&sk1->protinfo.af_pppoe->sp,
	       &sk->protinfo.af_pppoe->sp,
	       sizeof(struct sockaddr_pppoe));

	memcpy(sk1->protinfo.af_pppoe->remote,
	       rcv->mac.ethernet->h_source, ETH_ALEN);

	sk1->num = (unsigned short) get_new_sid(sk1->protinfo.af_pppoe->remote);
	sk1->protinfo.af_pppoe->dev = dev;
	DEBUG(KERN_CRIT "PPPoE Setting num: %p %i\n", sk1, sk1->num);

	ph.sid = sk1->num;
	len = min(strlen(sk->protinfo.af_pppoe->sp.sa_service), PPPOE_NMSIZ);
	len2 = min(strlen(sk->protinfo.af_pppoe->sp.sa_name), PPPOE_NMSIZ);

	memcpy(local_srv->tag_data, sk->protinfo.af_pppoe->sp.sa_service, len);
	local_srv->tag_type = PTT_SRV_NAME;
	local_srv->tag_len  = htons(len);

	memcpy(local_ac->tag_data, sk->protinfo.af_pppoe->sp.sa_name, len2);
	local_ac->tag_type = PTT_AC_NAME;
	local_ac->tag_len  = htons(len);

	/* Use the old tags. */
	tags[0] = local_srv;
	tags[1] = local_ac;

	/* Must copy HOST_UNIQ,RELAY_SID tags. */
	tags[2] = get_tag(oldph, PTT_HOST_UNIQ);
	tags[3] = get_tag(oldph, PTT_RELAY_SID);

	/* Set up the new socket in the item's hash table. */
	pi = new_pppoe_item((unsigned long) sk1->num, sk1->protinfo.af_pppoe->remote,
			    ITEM_SOCK, sk1, pppoe_sk_rcv);

	release_sock(sk1);

	if (!pi) {
		error = -ENOMEM;
		goto do_skb_free;
	}

	sk1->protinfo.af_pppoe->pi = pi;

	error = set_item(pi);

	if (error < 0) {
		DEBUG(KERN_CRIT "Set item failed: %i", error);
		goto do_item_free;
	}

	error = pppoe_send_disc_msg(sk1,
				    rcv->dev,
				    rcv->mac.ethernet->h_source,
				    &ph,
				    4, tags);

	if (error != 0) {
		DEBUG(KERN_CRIT "Send failed: %i", error);
		goto do_item_free;
	}

 	sk1->state = PPPOE_CONNECTED;
	newsock->state = SS_CONNECTED;

do_skb_free:
	DEBUG(KERN_CRIT "pppoe_accept exiting %p\n", sk);
	kfree_skb(rcv);

end:
	DEBUG(KERN_CRIT "pppoe_accept exiting 2 %p\n", sk);
	release_sock(sk);
	return error;

do_item_free:
	delete_item(pi->sid, pi->addr);
	free_item(pi);
	goto do_skb_free;
}

int pppoe_getname(struct socket *sock, struct sockaddr *uaddr,
		  int *usockaddr_len, int peer)
{
	int len = sizeof(struct sockaddr_pppoe);

	DEBUG(KERN_CRIT "PPPoE getname\n");

	memcpy(uaddr, &sock->sk->protinfo.af_pppoe->sp, len);
	*usockaddr_len = len;

	return 0;
}

int pppoe_ioctl(struct socket *sock, unsigned int cmd,
		unsigned long arg)
{
	struct sock *sk = sock->sk;
	struct pppoe_opt *po;
	int val = 0;
	int err = 0;

	lock_sock(sk);

	po = sk->protinfo.af_pppoe;
	switch (cmd) {
	case PPPIOCATTACH:
		err = -EINVAL;
		if (get_user(val, (int *) arg))
			break;

		err = -ENOTCONN;
		if (sk->state != PPPOE_CONNECTED)
			break;

		err = -EALREADY;
		if (po->connected)
			break;

		memset((void *) &po->chan, 0, sizeof(struct ppp_channel));
		po->chan.private = sk;

		po->chan.hdrlen = (sizeof(struct pppoe_hdr) +
				   po->dev->hard_header_len);

		po->chan.ops = &pppoe_chan_ops;
		err = ppp_register_channel(&po->chan, val);
		if (err != 0)
			break;

		po->connected = 1;
		break;

	case PPPIOCDETACH:
		err = -ENXIO;
		if (!po->connected)
			break;
		ppp_unregister_channel(&po->chan);

		po->connected = 0;
		err = 0;
		break;

		/* I've survived so far without these ioctls - any others? */
#define DEBUG_IOCTL(x)	 case (x): /*DEBUG(KERN_CRIT "PPPoE ioctl" #x"\n");*/ break;
		DEBUG_IOCTL(TIOCSETD);
		DEBUG_IOCTL(TCIOFLUSH);
		DEBUG_IOCTL(TIOCNXCL);
		DEBUG_IOCTL(PPPIOCXFERUNIT);
		DEBUG_IOCTL(PPPIOCGFLAGS);
		DEBUG_IOCTL(PPPIOCNEWUNIT);
		DEBUG_IOCTL(PPPIOCGUNIT);
		DEBUG_IOCTL(F_SETFL);
		DEBUG_IOCTL(F_GETFL);

	case PPPIOCGMRU:
		err = -ENXIO;
		if (!po->connected)
			break;
		if (put_user(po->dev->mtu - sizeof(struct pppoe_hdr)- PPP_HDRLEN,
			     (int *) arg))
			break;
		err = 0;
		break;

	case PPPIOCSMRU:
		err = -ENXIO;
		if (!po->connected)
			break;
		if (get_user(val,(int *) arg))
			break;

		if (val < (po->dev->mtu - sizeof(struct pppoe_hdr) - PPP_HDRLEN))
			err = 0;
		else 
			err = -EINVAL;
		break;

	case PPPIOCSFLAGS:
		if (get_user(val, (int *) arg))
			break;
		err = 0;
		break;

	case PPPOEIOCSFWD:
	case PPPOEIOCDFWD:
	{
		struct pppoe_fwd_arg_t pfa;
		struct pfwd_entry *pe;
		struct net_device *dev;
		struct pppoe_item *pi;

		err = -EINVAL;
		if (copy_from_user(&pfa, (void *) arg,
				  sizeof(struct pppoe_fwd_arg_t)))
			break;

		err = -ENOMEM;
		if (cmd == PPPOEIOCSFWD) {
			err = -ENODEV;
			dev = dev_get_by_name(pfa.ifname);
			if (!dev)
				break;

			err = -ENOMEM;
			pe = alloc_fwd_entry();
			if (!pe)
				break;

			pe->dev = dev;
			memcpy(pe->client, pfa.client, ETH_ALEN);
			pe->timeout = pfa.timeout;

			pi = new_pppoe_item(0, pe->client, ITEM_FWD,
					    pe, NULL);
			if (!pi) {
				free_fwd_entry(pe);
				break;
			}

			err = set_item(pi);
			if (err == 0)
				MOD_INC_USE_COUNT;
		} else {
			unsigned char addr[ETH_ALEN];

			memcpy(addr, pfa.client, ETH_ALEN);
			pi = delete_item(0, addr);
			if (pi) {
				free_fwd_entry(pi->d.pfe);
				MOD_DEC_USE_COUNT;
			}
		}
		err = 0;
		break;
	}

	case PPPOEIOCGFWD:
	{
		struct pppoe_fwd_arg_t pfa;
		struct pppoe_item *pi;

		err = -EINVAL;
		if (copy_from_user(&pfa, (void *) arg,
				  sizeof(struct pppoe_fwd_arg_t)))
			break;

		pi = get_item(0, pfa.client);
		if (!pi || pi->type != ITEM_FWD) {
			memset(pfa.ifname, 0, IFNAMSIZ);
		} else {
			memcpy(pfa.ifname, pi->d.pfe->dev->name, IFNAMSIZ);
		}
		pfa.timeout = pi->d.pfe->timeout;
		if (!copy_to_user((void *) arg, &pfa,
				 sizeof(struct pppoe_fwd_arg_t)))
			err = 0;

		break;
	}

	default:
		/*DEBUG(KERN_CRIT "PPPoE unknown ioctl %i\n", cmd);*/
		break;
	};

	release_sock(sk);
	return err;
}

int pppoe_listen(struct socket *sock, int len)
{
	struct sock *sk = sock->sk;
	int error = 0;

	DEBUG(KERN_CRIT "PPPoE listen %p\n", sk);

	lock_sock(sk);

	if (!sk->protinfo.af_pppoe->pi) {
		error = -EOPNOTSUPP;
		goto end;
	}

	if (sk->state != PPPOE_SNONE) {
		DEBUG(KERN_CRIT "PPPoE bad socket state %i\n", sk->state);
		error = -EOPNOTSUPP;
		goto end;
	}

	PPPOE_CHANGE_STATE(sk, PPPOE_LISTENING);

end:
	release_sock(sk);
	return error;
}

int pppoe_bind(struct socket *sock, struct sockaddr *uaddr, int addr_len)
{
	struct sock *sk = sock->sk;
	struct pppoe_item *pi;
	int error = 0;
	struct net_device *dev = NULL;
	struct sockaddr_pppoe *sp = (struct sockaddr_pppoe *) uaddr;

	if (addr_len != sizeof(struct sockaddr_pppoe))
		return -EINVAL;

	lock_sock(sk);

	/* Check if bind is to a specific device. */
	if (sp->sa_dev[0] != 0) {
		dev = dev_get_by_name(sp->sa_dev);
		if (!dev) {
			error = -ENODEV;
			goto end;
		}
	}

	memcpy(&sk->protinfo.af_pppoe->sp, sp, sizeof(struct sockaddr_pppoe));
	sk->protinfo.af_pppoe->dev = dev;

	pi = new_pppoe_item(0, dev->dev_addr, ITEM_SOCK, sk, NULL);
	if (!pi) {
		error = -ENOMEM;
		goto end;
	}

	if ((error = set_item(pi)) < 0) {
		free_item(pi);
		goto end;
	}
	sk->protinfo.af_pppoe->pi = pi;

end:
	release_sock(sk);
	return error;
}

int pppoe_sendmsg(struct socket *sock, struct msghdr *m,
		  int total_len, struct scm_cookie *scm)
{
	struct sk_buff *skb = NULL;
	struct sock *sk = sock->sk;
	int error = 0;
	struct iovec *iov;
	struct pppoe_hdr hdr;
	struct pppoe_hdr *ph;
	int i = 0;
	struct net_device *dev;
	char *start;
	int copied = 0;

	if (sk->dead || sk->state != PPPOE_CONNECTED) {
		error= -ENOTCONN;
		goto end;
	}

	hdr.ver = 1;
	hdr.type = 1;
	hdr.code = 0;
	hdr.sid = sk->num;

	dev = sk->protinfo.af_pppoe->dev;

	skb = sock_wmalloc(sk, total_len + dev->hard_header_len + 32,
			   0, GFP_KERNEL);
	if (!skb) {
		error = -ENOMEM;
		goto end;
	}

	/* Reserve space for headers. */
	skb_reserve(skb, dev->hard_header_len);
	skb->nh.raw = skb->data;
	skb->dev = dev;
	skb->priority = sk->priority;
	skb->protocol = __constant_htons(ETH_P_PPP_SES);

	ph = (struct pppoe_hdr *) skb_put(skb, total_len + sizeof(struct pppoe_hdr));
	start = (char *) &ph->tag[0];
	copied = 0;

	for (i = 0; i < m->msg_iovlen; i++) {
		iov = &m->msg_iov[i];
		if (copied + iov->iov_len + sizeof(struct pppoe_hdr) > dev->mtu)
			break;
		copy_from_user(&start[copied], iov->iov_base, iov->iov_len);
		copied += iov->iov_len;
	}

	dev->hard_header(skb, dev, ETH_P_PPP_SES,
			 sk->protinfo.af_pppoe->remote,
			 NULL, copied);

	memcpy(ph, &hdr, sizeof(struct pppoe_hdr));

	ph->length = htons(copied);

	dev_queue_xmit(skb);
	return copied;

end:
	return error;
}

/************************************************************************
 *
 * xmit function called by generic PPP driver
 * sends PPP frame over PPPoE socket
 *
 ***********************************************************************/
int pppoe_xmit(struct ppp_channel *chan, struct sk_buff *skb)
{
	struct sock *sk = (struct sock *) chan->private;
	struct net_device *dev = sk->protinfo.af_pppoe->dev;
	struct pppoe_hdr hdr;
	struct pppoe_hdr *ph;
	int headroom = skb_headroom(skb);
	int data_len = skb->len;

	if (sk->dead != 0 || sk->state != PPPOE_CONNECTED)
		return 0;

	hdr.ver	= 1;
	hdr.type = 1;
	hdr.code = 0;
	hdr.sid	= sk->num;
	hdr.length = htons(skb->len);

	/* Copy the skb if there is no space for the header. */
	if ((skb->data - sizeof(struct pppoe_hdr)) < skb->head ||
	    headroom < (sizeof(struct pppoe_hdr) + dev->hard_header_len)) {
		struct sk_buff *skb2 = dev_alloc_skb(skb->len +
						     sizeof(struct pppoe_hdr) +
						     dev->hard_header_len);

		if (skb2 == NULL)
			return 0;

		skb_reserve(skb2, dev->hard_header_len + sizeof(struct pppoe_hdr));
		memcpy(skb_put(skb2, skb->len), skb->data, skb->len);
		kfree_skb(skb);
		skb = skb2;
	}

	ph = (struct pppoe_hdr *) skb_push(skb, sizeof(struct pppoe_hdr));
	memcpy(ph, &hdr, sizeof(struct pppoe_hdr));
	skb->protocol = __constant_htons(ETH_P_PPP_SES);
	skb->nh.raw = skb->data;
	skb->dev = dev;

	dev->hard_header(skb, dev, ETH_P_PPP_SES,
			 sk->protinfo.af_pppoe->remote,
			 NULL, data_len);

	dev_queue_xmit(skb);

	/* Ready to xmit next packet --- or should the dev queue be checked
	 * to make sure it isn't full?
	 */
	ppp_output_wakeup(chan);

	return 1;
}

struct ppp_channel_ops pppoe_chan_ops = { pppoe_xmit };

int pppoe_rcvmsg(struct socket *sock, struct msghdr *m, int total_len, int flags, struct scm_cookie *scm)
{
	struct sock *sk = sock->sk;
	struct sk_buff *skb = NULL;
	int error = 0;
	int len;
	struct pppoe_hdr *ph = NULL;

	if (sk->protinfo.af_pppoe->connected) {
		error = -EIO;
		goto end;
	}

	DEBUG(KERN_CRIT "PPPoE rcvmsg entry\n");

	skb = skb_recv_datagram(sk, flags, 0, &error);

	DEBUG(KERN_CRIT "PPPoE rcvmsg continue\n");

	m->msg_namelen = 0;

	if (skb) {
		error = 0;
		ph = (struct pppoe_hdr *) skb->nh.raw;
		len = ntohs(ph->length);

		error = memcpy_toiovec(m->msg_iov, (unsigned char *) &ph->tag[0], len);
		if (error < 0)
			goto do_skb_free;
		error = len;
	}

do_skb_free:
	if (skb)
		kfree_skb(skb);
end:
	return error;
}

struct proto_ops pppoe_ops = {
	AF_PPPOE,
	pppoe_release,
	pppoe_bind,
	pppoe_connect,
	sock_no_socketpair,
	pppoe_accept,
	pppoe_getname,
	datagram_poll,
	pppoe_ioctl,
	pppoe_listen,
	sock_no_shutdown,
	sock_no_setsockopt,
	sock_no_getsockopt,
	pppoe_ioctl,
	pppoe_sendmsg,
	pppoe_rcvmsg,
	sock_no_mmap
};

int pppoe_create(struct socket *sock, int protocol)
{
	int error = 0;

	MOD_INC_USE_COUNT;

	sock->state = SS_UNCONNECTED;
	sock->ops   = &pppoe_ops;

	error = get_new_sock(sock);
	if (error < 0)
		goto end;

	sock->sk->state = PPPOE_SNONE;

	return 0;

end:
	MOD_DEC_USE_COUNT;

	return error;
}

struct net_proto_family pppoe_proto_family = {
	PF_PPPOE,
	pppoe_create
};

int pppoe_proc_info(char *buffer, char **start, off_t offset, int length)
{
	struct pppoe_item *pi;
	int len = 0;
	off_t pos = 0;
	off_t begin = 0;
	int size;
	int i;

	len += sprintf(buffer,
		       "Id       Address              Type   Device\n");
	pos = len;

	write_lock_bh(&pppoe_hash_lock);

	for (i = 0; i < PPPOE_HASH_SIZE; i++) {
		pi = item_hash_table[i];
		while (pi) {
			char *dev="N/A";

			if (pi->type==ITEM_SOCK &&
			    pi->d.sk->protinfo.af_pppoe &&
			    pi->d.sk->protinfo.af_pppoe->dev) {
				dev = pi->d.sk->protinfo.af_pppoe->dev->name;
			} else if (pi->type == ITEM_FWD &&
				   pi->d.pfe &&
				   pi->d.pfe->dev) {
				dev = pi->d.pfe->dev->name;
			}

			size = sprintf(buffer + len,
				       "%08lX %02X:%02X:%02X:%02X:%02X:%02X %7s %8s\n",
				       pi->sid, pi->addr[0], pi->addr[1],
				       pi->addr[2], pi->addr[3], pi->addr[4],
				       pi->addr[5],
				       (pi->type == ITEM_SOCK ? "SOCK" : "FWD"),
				       dev);
			len += size;
			pos += size;
			if (pos < offset) {
				len = 0;
				begin = pos;
			}

			if (pos > offset + length)
				break;

			pi = pi->next;
		}

		if (pi)
			break;
  	}
	write_unlock_bh(&pppoe_hash_lock);

  	*start = buffer + (offset - begin);
  	len -= (offset - begin);
  	if (len > length)
  		len = length;
	if (len < 0)
		len = 0;
  	return len;
}

int __init pppoe_init(void)
{
	int err = 0;

	dev_add_pack(&pppoed_ptype);
	dev_add_pack(&pppoes_ptype);
	register_netdevice_notifier(&pppoe_notifier);
	err = sock_register(&pppoe_proto_family);
	proc_net_create("pppoe", 0, pppoe_proc_info);

	if (err == 0)
		printk(KERN_INFO "Registered PPPoE v0.4.pre1\n");

	return err;
}

#ifdef MODULE

MODULE_PARM(debug, "i");

int init_module(void)
{
	return pppoe_init();
}

void cleanup_module(void)
{
	int i = 0;
	struct pppoe_item *pi;

	dev_remove_pack(&pppoed_ptype);
	dev_remove_pack(&pppoes_ptype);
	unregister_netdevice_notifier(&pppoe_notifier);
	sock_unregister(PF_PPPOE);

	for (i = 0; i < PPPOE_HASH_SIZE; i++) {
		while (item_hash_table[i]) {
			pi = item_hash_table[i];
			printk(KERN_CRIT "Still have item %p %ld %p %p\n",
			       pi, pi->sid, pi->timer.next, pi->timer.prev);
			item_hash_table[i] = pi->next;
			free_item(pi);
		}
	}
	proc_net_remove("pppoe");
}

#else

int __init pppoe_proto_init(struct net_proto *np)
{
	return pppoe_init();
}

#endif
