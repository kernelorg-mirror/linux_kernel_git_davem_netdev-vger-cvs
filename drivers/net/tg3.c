/* $Id: tg3.c,v 1.5 2001-06-17 06:23:33 jgarzik Exp $
 * tg3.c: Broadcom Tigon3 ethernet driver.
 *
 * Copyright (C) 2001 David S. Miller (davem@redhat.com)
 * Copyright (C) 2001 Jeff Garzik (jgarzik@mandrakesoft.com)
 */

#include <linux/module.h>

#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/slab.h>
#include <linux/delay.h>
#include <linux/init.h>
#include <linux/ioport.h>
#include <linux/pci.h>
#include <linux/netdevice.h>
#include <linux/etherdevice.h>
#include <linux/skbuff.h>

#include <asm/system.h>
#include <asm/io.h>
#include <asm/byteorder.h>

#include "tg3.h"

#define DRV_MODULE_NAME		"tg3"
#define PFX DRV_MODULE_NAME	": "
#define DRV_MODULE_VERSION	"0.01"
#define DRV_MODULE_RELDATE	"June 14, 2001"

#define tw32(reg,val)		writel(((val) & 0xffffffff), tp->regs + (reg))
#define tw16(reg,val)		writew(((val) & 0xffff), tp->regs + (reg))
#define tw8(reg,val)		writeb(((val) & 0xff), tp->regs + (reg))
#define tr32(reg)		readl(tp->regs + (reg))
#define tr16(reg)		readw(tp->regs + (reg))
#define tr8(reg)		readb(tp->regs + (reg))

#define TG3_DEF_MAC_MODE	0
#define TG3_DEF_RX_MODE		0
#define TG3_DEF_TX_MODE		0

#define TG3_RING_SIZE		512
#define TG3_RX_RING_BYTES	(sizeof(struct tg3_rx_buffer_desc) * TG3_RING_SIZE)
#define TG3_TX_RING_BYTES	(sizeof(struct tg3_tx_buffer_desc) * TG3_RING_SIZE)

/* MAGIC number. */
//#define T3_MAGIC_NUM		'KevT'
#define T3_MAGIC_NUM		0x4B657654 

/* XXX stuff that should be in tg3.h XXX */
#define RCV_BD_FLAG_END		0x0004
#define SND_BD_FLAG_END		0x0004

#define PKT_BUF_SZ		1536    /* Size of each temporary Rx buffer. */

static char version[] __devinitdata =
	DRV_MODULE_NAME ".c:v" DRV_MODULE_VERSION " (" DRV_MODULE_RELDATE ")\n";

MODULE_AUTHOR("David S. Miller (davem@redhat.com) and Jeff Garzik (jgarzik@mandrakesoft.com)");
MODULE_DESCRIPTION("Broadcom Tigon3 ethernet driver");
MODULE_PARM(tg3_debug, "i");

#ifdef TG3_DEBUG
static int tg3_debug = TG3_DEBUG;
#else
static int tg3_debug = 0;
#endif

static struct pci_device_id tg3_pci_tbl[] __devinitdata = {
	{ PCI_VENDOR_ID_BROADCOM, PCI_DEVICE_ID_TIGON3,
	  PCI_ANY_ID, PCI_ANY_ID, 0, 0, 0UL },
	{ 0, }
};

MODULE_DEVICE_TABLE(pci, tg3_pci_tbl);

static void tg3_stop_hw(struct tg3 *);
static void tg3_init_rings(struct tg3 *);
static void tg3_init_hw(struct tg3 *);

static int tg3_abnormal_irq(struct net_device *dev, struct tg3 *tp)
{
	/* XXX Implement me XXX */
	return 0;
}

static void tg3_tx(struct net_device *dev, struct tg3 *tp)
{
	/* XXX Implement me XXX */
}

static void tg3_rx(struct tg3 *tp)
{
	/* XXX Implement me XXX */
}

static void tg3_interrupt(int irq, void *dev_id, struct pt_regs *regs)
{
	struct net_device *dev = dev_id;
	struct tg3 *tp = dev->priv;

	spin_lock(&tp->lock);

	/* XXX Implement me XXX */

out:
	spin_unlock(&tp->lock);
}

static void tg3_tx_timeout(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	printk(KERN_ERR "%s: transmit timed out, resetting\n",
	       dev->name);
	/* XXX More diagnostics XXX */

	spin_lock_irq(&tp->lock);
	tg3_stop_hw(tp);
	tg3_init_rings(tp);
	tg3_init_hw(tp);
	spin_unlock_irq(&tp->lock);

	netif_wake_queue(dev);
}

static int tg3_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	/* XXX Implement me XXX */

	return 0;
}

#if 1
/* XXX Until jumbogram support is coded XXX */
#define MAX_MTU		1500
#else
#define MAX_MTU		9000
#endif

static int tg3_change_mtu(struct net_device *dev, int new_mtu)
{
	struct tg3 *tp = dev->priv;

	if (new_mtu < 0 || new_mtu > MAX_MTU)
		return -EINVAL;

	spin_lock_irq(&tp->lock);
	tg3_stop_hw(tp);
	dev->mtu = new_mtu;
	tg3_init_rings(tp);
	tg3_init_hw(tp);
	spin_unlock_irq(&tp->lock);

	return 0;
}

static u32 common_block_list[] = {
	SNDDATAI_MODE,
	SNDDATAC_MODE,
	SNDBDS_MODE,
	SNDBDI_MODE,
	SNDBDC_MODE,
	RCVLPC_MODE,
	RCVDBDI_MODE,
	RCVDCC_MODE,
	RCVBDI_MODE,
	RCVCC_MODE,
	RCVLSC_MODE,
	MBFREE_MODE,
	HOSTCC_MODE,
	0x4000,
	0x4400,
	0x4800,
	0x4c00,
};

static const unsigned int max_wait_cnt = 10000;

static void tg3_poll_bit(struct tg3 *tp, unsigned long ofs,
			 unsigned int bit, unsigned set_bit)
{
	unsigned int i;
	unsigned long addr = tp->regs + ofs;
	u32 val;
	
	val = readl(addr);
	if (set_bit) {
		if (val & (1<<bit))
			return;
		val |= (1<<bit);
	} else {
		if ((val & (1<<bit)) == 0)
			return;
		val &= ~(1<<bit);
	}
	writel(val, addr);
	
	/* wait for bit to clear */
	for (i = 0; i < max_wait_cnt; i++) {
		if ((readl(addr) & (1<<bit)) == 0)
			return;
		udelay(100); /* delay len copied from tigon3.c */
	}

	printk(KERN_ERR PFX "tg3_poll_bit timed out, ofs=%lx\n", ofs);
}

static void tg3_stop_block(struct tg3 *tp, unsigned long ofs)
{
	tg3_poll_bit(tp, ofs, 1, 0);
}

static void tg3_reset_block(struct tg3 *tp, unsigned long ofs)
{
	tg3_poll_bit(tp, ofs, 0, 1);
}

static void tg3_stop_intr (struct tg3 *tp)
{
	/* mask PCI interrupt */
	tw32(TG3PCI_MISC_HOST_CTRL, 1);

	/* mask mailbox interrupts */
	tw32(MAILBOX_INTERRUPT_0, 1);
	tw32(MAILBOX_INTERRUPT_1, 1);
	tw32(MAILBOX_INTERRUPT_2, 1);
	tw32(MAILBOX_INTERRUPT_3, 1);
}

static void tg3_stop_rx (struct tg3 *tp)
{
	tp->rx_mode &= RX_MODE_ENABLE;
	tw32(MAC_RX_MODE, tp->rx_mode);
	tg3_stop_block(tp, RCVBDI_MODE);
	tg3_stop_block(tp, RCVLPC_MODE);
	tg3_stop_block(tp, RCVLSC_MODE);
	tg3_stop_block(tp, RCVDBDI_MODE);
	tg3_stop_block(tp, RCVDCC_MODE);
	tg3_stop_block(tp, RCVCC_MODE);
	tp->mac_mode &= MAC_MODE_RDE_ENABLE;
	tw32(MAC_MODE, tp->mac_mode);
}

static void tg3_stop_tx (struct tg3 *tp)
{
	tp->tx_mode &= TX_MODE_ENABLE;
	tw32(MAC_TX_MODE, tp->tx_mode);
	tg3_stop_block(tp, SNDBDS_MODE);
	tg3_stop_block(tp, SNDBDI_MODE);
	tg3_stop_block(tp, SNDDATAI_MODE);
	tg3_stop_block(tp, SNDDATAC_MODE);
	tg3_stop_block(tp, SNDBDC_MODE);
	tp->mac_mode &= MAC_MODE_TDE_ENABLE;
	tw32(MAC_MODE, tp->mac_mode);
}

static void tg3_stop_misc (struct tg3 *tp)
{
	/* XXX finish me XXX */
	tg3_stop_block(tp, RDMAC_MODE);
	tg3_stop_block(tp, WDMAC_MODE);
	tg3_stop_block(tp, DMAC_MODE);

	/* reset flow-through queues */
	tw32(0x5c00, 0xffffffff);
	tw32(0x5c00, 0);
}

static void tg3_stop_paranoid (struct tg3 *tp)
{
	tg3_stop_block(tp, HOSTCC_MODE);
	tg3_stop_block(tp, MBFREE_MODE);
	tg3_stop_block(tp, BUFMGR_MODE);
	tg3_stop_block(tp, MEMARB_MODE);
}

static void tg3_stop_hw(struct tg3 *tp)
{
	tg3_stop_intr(tp);
	tg3_stop_rx(tp);
	tg3_stop_tx(tp);
	tg3_stop_misc(tp);
	tg3_stop_paranoid(tp);
}

static void tg3_link_timer(unsigned long data)
{
	struct tg3 *tp = (struct tg3 *) data;
	int restart_timer = 0;

	/* XXX Implement me XXX */

	if (restart_timer) {
		tp->link_timer.expires = jiffies + ((12 * HZ) / 10);
		add_timer(&tp->link_timer);
	}
}

/* XXX Finish implementing me XXX */
static void tg3_init_hw(struct tg3 *tp)
{
	unsigned int i;
	u32 tmp;
	u16 pci_cmd;
	u8 cacheline_sz;

	pci_cmd = tr16(TG3PCI_COMMAND);
	cacheline_sz = tr8(TG3PCI_CACHELINESZ);

	/* "global reset" (core clock reset, grc register block) */
	tw32(0x6800 + 4, 1);
	mdelay((10*100)/1000);

	pci_write_config_word(tp->pdev, PCI_COMMAND, pci_cmd);
	
	tmp = tr32(TG3PCI_X_CAPS);
	if (tmp & (1<<17)) { /* relaxed ordering enabled, disable it */
		tmp &= (1<<17);
		tw32(TG3PCI_X_CAPS, tmp);
	}
	
	/* probably want other stuff here */
	tw32(TG3PCI_MISC_HOST_CTRL, 0);

	/* handle reset bits for each register block */
	for (i = 0; i < ARRAY_SIZE(common_block_list); i++)
		tg3_reset_block(tp, common_block_list[i]);
	
	tw32(MAC_MODE, 0);
	tw8(TG3PCI_CACHELINESZ, cacheline_sz);

	/* Setup the timer prescalar register. */
	/* Clock is alwasy 66Mhz. */
	tw32(0x6800 + 4, 65 << 1);
}

static void tg3_zero_rings(struct tg3 *tp)
{
	memset(tp->rx_std_buffers, 0,
	       sizeof(struct ring_info) * (TG3_RING_SIZE * 2));
	memset(tp->rx_std, 0, TG3_RX_RING_BYTES);
	memset(tp->tx_ring, 0, TG3_TX_RING_BYTES);
}

static void tg3_init_rings(struct tg3 *tp)
{
	unsigned int i;

	tg3_zero_rings (tp);

	for (i = 0; i < TG3_RING_SIZE; i++) {
		struct tg3_rx_buffer_desc *desc = &tp->rx_std[i];
		desc->idx = i;
		desc->flags = RCV_BD_FLAG_END;
	}

	for (i = 0; i < TG3_RING_SIZE; i++) {
		struct tg3_rx_buffer_desc *desc = &tp->rx_std[i];
		dma_addr_t mapping;

		struct sk_buff *skb = dev_alloc_skb (PKT_BUF_SZ);
		tp->rx_std_buffers[i].skb = skb;
		if (skb == NULL)
			break;
		mapping = pci_map_single (tp->pdev, skb->tail,
					  PKT_BUF_SZ, PCI_DMA_FROMDEVICE);
		tp->rx_std_buffers[i].mapping = mapping;
		skb->dev = tp->dev; /* Mark as being used by this device. */

#if BITS_PER_LONG == 64
		desc->addr_hi = (mapping >> 32) & 0xffffffff;
#endif
		desc->addr_lo = mapping & 0xffffffff;
		desc->len = PKT_BUF_SZ;
	}

	for (i = 0; i < TG3_RING_SIZE; i++) {
		struct tg3_tx_buffer_desc *desc = &tp->tx_ring[i];
		desc->u1.s1.flags = SND_BD_FLAG_END;
	}
}

static void tg3_clean_rings (struct tg3 *tp)
{
	unsigned int i;

	for (i = 0; i < TG3_RING_SIZE; i++) {
		dma_addr_t mapping = tp->rx_std_buffers[i].mapping;
		struct sk_buff *skb = tp->rx_std_buffers[i].skb;

		if (!skb)
			continue;
			
		pci_unmap_single(tp->pdev, mapping, PKT_BUF_SZ, PCI_DMA_FROMDEVICE);
		dev_kfree_skb(skb);
		
		tp->rx_std_buffers[i].skb = NULL;
		tp->rx_std_buffers[i].mapping = 0xdeadf00d;
	}

	/* XXX clean Tx XXX */

	tg3_zero_rings(tp);
}

static int tg3_open(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;
	int err;

	err = request_irq(dev->irq, tg3_interrupt, SA_SHIRQ, dev->name, dev);
	if (err)
		return err;

	tg3_stop_hw(tp);
	tg3_init_rings(tp);
	tg3_init_hw(tp);

	netif_start_queue(dev);

	return 0;
}

static int tg3_close(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	netif_stop_queue(dev);

	del_timer_sync(&tp->link_timer);
	tg3_stop_hw(tp);
	tg3_clean_rings(tp);
	free_irq(dev->irq, dev);

	return 0;
}

static struct net_device_stats *tg3_get_stats(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;
	struct net_device_stats *stats = &tp->net_stats;

	/* XXX Implement me XXX */

	return &tp->net_stats;
}

static void tg3_set_multicast(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	netif_stop_queue(dev);
	/* XXX Implement me XXX */
	netif_wake_queue(dev);
}

static int tg3_ioctl(struct net_device *dev, struct ifreq *ifr, int cmd)
{
	/* XXX Add ethtool etc. XXX */
	return -EINVAL;
}

static int __devinit tg3_check_invariants(struct tg3 *tp)
{
	/* XXX Implement me XXX */

	return 0;
}

static void tg3_free_consistent(struct tg3 *tp)
{
	if (tp->rx_std_buffers) {
		kfree(tp->rx_std_buffers);
		tp->rx_std_buffers = (void *) 0xbedac0ed;
	}
	if (tp->rx_std) {
		pci_free_consistent(tp->pdev, TG3_RX_RING_BYTES,
			tp->rx_std, tp->rx_std_mapping);
		tp->rx_std = (void *) 0xdccab;
	}
	if (tp->tx_ring) {
		pci_free_consistent(tp->pdev, TG3_TX_RING_BYTES,
			tp->tx_ring, tp->tx_desc_mapping);
		tp->tx_ring = (void *) 0xbadf00d;
	}
}

static int __devinit tg3_alloc_consistent(struct tg3 *tp)
{
	tp->rx_std_buffers = kmalloc(sizeof(struct ring_info) * (TG3_RING_SIZE * 2), GFP_KERNEL);
	if (!tp->rx_std_buffers)
		return -ENOMEM;
	tp->tx_buffers = &tp->rx_std_buffers[TG3_RING_SIZE];

	tp->rx_std = pci_alloc_consistent(tp->pdev, TG3_RX_RING_BYTES, &tp->rx_std_mapping);
	if (!tp->rx_std)
		goto err_out;
	
	tp->tx_ring = pci_alloc_consistent(tp->pdev, TG3_TX_RING_BYTES, &tp->tx_desc_mapping);
	if (!tp->tx_ring)
		goto err_out;
	
	tg3_zero_rings(tp);

	return 0;
	
err_out:
	tg3_free_consistent(tp);
	return -ENOMEM;
}

static void __devinit tg3_get_device_address(struct tg3 *tp)
{
	struct net_device *dev = tp->dev;
	u32 hi, lo;

	hi = tr32(MAC_ADDR_0_HIGH);
	lo = tr32(MAC_ADDR_0_LOW);

	dev->dev_addr[5] = lo & 0xff;
	dev->dev_addr[4] = (lo >> 8) & 0xff;
	dev->dev_addr[3] = (lo >> 16) & 0xff;
	dev->dev_addr[2] = (lo >> 24) & 0xff;
	dev->dev_addr[1] = hi & 0xff;
	dev->dev_addr[0] = (hi >> 8) & 0xff;
}

static int __devinit tg3_init_one(struct pci_dev *pdev,
				  const struct pci_device_id *ent)
{
	static int tg3_version_printed = 0;
	unsigned long tg3reg_base, tg3reg_len;
	struct net_device *dev;
	struct tg3 *tp;
	int i, err;

	if (tg3_version_printed++ == 0)
		printk(KERN_INFO "%s", version);

	err = pci_enable_device(pdev);
	if (err) {
		printk(KERN_ERR PFX "Cannot enable PCI device, "
		       "aborting.\n");
		return err;
	}

	if (!(pci_resource_flags(pdev, 0) & IORESOURCE_MEM)) {
		printk(KERN_ERR PFX "Cannot find proper PCI device "
		       "base address, aborting.\n");
		err = -ENODEV;
		goto err_out_disable_pdev;
	}

	err = pci_request_regions(pdev, "tg3");
	if (err) {
		printk(KERN_ERR PFX "Cannot obtain PCI resources, "
		       "aborting.\n");
		goto err_out_disable_pdev;
	}

	pci_set_master(pdev);

	tg3reg_base = pci_resource_start(pdev, 0);
	tg3reg_len = pci_resource_len(pdev, 0);

	dev = alloc_etherdev(sizeof(*tp));
	if (!dev) {
		printk(KERN_ERR PFX "Etherdev alloc failed, aborting.\n");
		err = -ENOMEM;
		goto err_out_free_res;
	}

	SET_MODULE_OWNER(dev);

	tp = dev->priv;
	tp->pdev = pdev;
	tp->dev = dev;
	tp->mac_mode = TG3_DEF_MAC_MODE;
	tp->rx_mode = TG3_DEF_RX_MODE;
	tp->tx_mode = TG3_DEF_TX_MODE;
	spin_lock_init(&tp->lock);

	err = tg3_alloc_consistent(tp);
	if (err) {
		printk(KERN_ERR PFX "Descriptor alloc failed, aborting.\n");
		goto err_out_free_dev;
	}

	init_timer(&tp->link_timer);
	tp->link_timer.function = tg3_link_timer;
	tp->link_timer.data = (unsigned long) tp;

	dev->open = tg3_open;
	dev->stop = tg3_close;
	dev->hard_start_xmit = tg3_start_xmit;
	dev->get_stats = tg3_get_stats;
	dev->set_multicast_list = tg3_set_multicast;
	dev->do_ioctl = tg3_ioctl;
	dev->tx_timeout = tg3_tx_timeout;
	dev->watchdog_timeo = 5 * HZ;
	dev->change_mtu = tg3_change_mtu;
	dev->irq = pdev->irq;

#if 0
	/* Tigon3 can do ipv4 only... */
	dev->features |= NET_F_SG | NETIF_F_IP_CSUM;
#endif

	tp->regs = (unsigned long) ioremap(tg3reg_base, tg3reg_len);
	if (tp->regs == 0UL) {
		printk(KERN_ERR PFX "Cannot map device registers, "
		       "aborting.\n");
		err = -ENOMEM;
		goto err_out_free_cons;
	}

	/* XXX Do something like gem_check_invariants() to probe characteristics
	 * XXX of the chip and make sure what we have we understand and can handle.
	 */

	/* XXX Allocate rx/tx descriptor ring consisten memory. XXX */

	tg3_get_device_address(tp);

	err = register_netdev(dev);
	if (err) {
		printk(KERN_ERR PFX "Cannot register net device, "
		       "aborting.\n");
		goto err_out_iounmap;
	}

	pci_set_drvdata(pdev, dev);

	printk(KERN_INFO "%s: Broadcom Tigon3 (PCI) 10/100/1000BaseT Ethernet ",
	       dev->name);

	for (i = 0; i < 6; i++)
		printk("%2.2x%c", dev->dev_addr[i],
		       i == 5 ? '\n' : ':');

	return 0;

err_out_iounmap:
	iounmap((void *) tp->regs);

err_out_free_cons:
	tg3_free_consistent(tp);

err_out_free_dev:
	kfree(dev);
	
err_out_free_res:
	pci_release_regions(pdev);

err_out_disable_pdev:
	pci_disable_device(pdev);
	pci_set_drvdata(pdev, NULL);
	return err;
}

static void __devexit tg3_remove_one(struct pci_dev *pdev)
{
	struct net_device *dev = pci_get_drvdata(pdev);

	if (dev) {
		struct tg3 *tp = dev->priv;

		unregister_netdev(dev);
		iounmap((void *) tp->regs);
		tg3_free_consistent(tp);
		kfree(dev);
		pci_release_regions(pdev);
		pci_disable_device(pdev);
		pci_set_drvdata(pdev, NULL);
	}
}

static struct pci_driver tg3_driver = {
	name:		DRV_MODULE_NAME,
	id_table:	tg3_pci_tbl,
	probe:		tg3_init_one,
	remove:		tg3_remove_one,

	/* XXX suspend/resume support XXX */
};

static int __init tg3_init(void)
{
	return pci_module_init(&tg3_driver);
}

static void __exit tg3_cleanup(void)
{
	pci_unregister_driver(&tg3_driver);
}

module_init(tg3_init);
module_exit(tg3_cleanup);
