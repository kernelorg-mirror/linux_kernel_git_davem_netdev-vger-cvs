/* $Id: tg3.c,v 1.3 2001-06-15 04:58:04 jgarzik Exp $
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

#define tw32(reg,val)		writel((val), tp->regs + (reg))
#define tw16(reg,val)		writew((val), tp->regs + (reg))
#define tw8(reg,val)		writeb((val), tp->regs + (reg))
#define tr32(reg)		readl(tp->regs + (reg))
#define tr16(reg)		readw(tp->regs + (reg))
#define tr8(reg)		readb(tp->regs + (reg))

/* MAGIC number. */
//#define T3_MAGIC_NUM                        'KevT'
#define T3_MAGIC_NUM                       0x4B657654 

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

static void tg3_stop(struct tg3 *, unsigned long);
static void tg3_init_rings(struct tg3 *, int);
static void tg3_init_hw(struct tg3 *);

static int tg3_abnormal_irq(struct net_device *dev, struct tg3 *tp)
{
	/* XXX Implement me XXX */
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
	tg3_stop(tp, tp->regs);
	tg3_init_rings(tp, 1);
	tg3_init_hw(tp);
	spin_unlock_irq(&tp->lock);

	netif_wake_queue(dev);
}

static int tg3_start_xmit(struct sk_buff *skb, struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	/* XXX Implement me XXX */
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
	tg3_stop(tp, tp->regs);
	dev->mtu = new_mtu;
	tg3_init_rings(tp, 1);
	tg3_init_hw(tp);
	spin_unlock_irq(&tp->lock);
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

static void tg3_stop(struct tg3 *tp, unsigned long regs)
{
	unsigned int i;
	u32 tmp;
	
	tg3_stop_intr(tp);
	
	/* remove enable bits, if present, from common blocks */
	for (i = 0; i < ARRAY_SIZE(common_block_list); i++)
		tg3_stop_block(tp, common_block_list[i]);

	/* clear the RDE/TDE bits, whatever that is */
	tmp = tr32(MAC_MODE);
	if (tmp & ( (1<<21) | (1<<22) )) {
		tmp &= ~( (1<<21) | (1<<22) );
		tw32(MAC_MODE, tmp);
	}

	/* reset flow-through queues */
	tw32(0x5c00, 0xffffffff);
	tw32(0x5c00, 0);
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

static void tg3_clean_rings(struct tg3 *tp)
{
	/* XXX Implement me XXX */
}

static void tg3_init_rings(struct tg3 *tp, int from_irq)
{
	/* XXX Implement me XXX */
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

static int tg3_open(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;
	unsigned long regs = tp->regs;

	if (request_irq(tp->pdev->irq, tg3_interrupt,
			SA_SHIRQ, dev->name, (void *) dev))
		return -EAGAIN;

	tg3_stop(tp, tp->regs);
	/* XXX init rx/tx rings XXX */
	tg3_init_hw(tp);

	return 0;
}

static int tg3_close(struct net_device *dev)
{
	struct tg3 *tp = dev->priv;

	del_timer_sync(&tp->link_timer);
	tg3_stop(tp, tp->regs);
	/* XXX clean tx/rx rings, etc. XXX */
	free_irq(tp->pdev->irq, (void *) dev);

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
	tp->dev = dev;
	tp->pdev = pdev;
	spin_lock_init(&tp->lock);
	pci_set_drvdata(pdev, dev);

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
		goto err_out_free_dev;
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

		/* XXX free consistent dma areas etc. */

		iounmap((void *) tp->regs);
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
