/* $Id: chmc.c,v 1.1 2001-03-29 11:43:28 davem Exp $
 * memctrlr.c: Driver for UltraSPARC-III memory controller.
 *
 * Copyright (C) 2001 David S. Miller (davem@redhat.com)
 */

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/types.h>
#include <linux/slab.h>
#include <linux/init.h>
#include <asm/spitfire.h>
#include <asm/chmctrl.h>
#include <asm/oplib.h>
#include <asm/io.h>

struct logical_bank_info {
	u64		raw_reg;
	int		valid;
	int		uk;
	int		um;
	int		lk;
	int		lm;
	u64		base;
	unsigned long	size;
	int		interleave;
};

#define CHMCTRL_NBANKS	2
#define CHMCTRL_NDIMMS	4

/* OBP memory-layout property format. */
struct obp_mem_layout {
	/* One max 8-byte string label per DIMM.  Usually
	 * this matches the label on the motherboard where
	 * that DIMM resides.
	 */
	char	dimm_labels[(CHMCTRL_NBANKS * CHMCTRL_NDIMMS)][8];

	/* 722 more bytes, I don't know the layout of it :-( */
	char	unknown[722];
};

struct mctrl_info {
	struct mctrl_info	*next;
	int			portid;
	int			index;

	struct obp_mem_layout	*layout_prop;
	int			layout_size;

	void			*regs;

	u64			timing_control1;
	u64			timing_control2;
	u64			timing_control3;
	u64			timing_control4;
	u64			memaddr_control;

	struct logical_bank_info banks[4];
};

static struct mctrl_info *all_mcs;

/* Accessing the registers is slightly complicated.  If you want
 * to get at the memory controller which is on the same processor
 * the code is executing, you must use special ASI load/store else
 * you go through the global mapping.
 */
static u64 read_mcreg(struct mctrl_info *mp, unsigned long offset)
{
	unsigned long ret;

	if (mp->portid == smp_processor_id()) {
		__asm__ __volatile__("ldxa	[%1] %2, %0"
				     : "=r" (ret)
				     : "r" (offset), "i" (ASI_MCU_CTRL_REG));
	} else {
		__asm__ __volatile__("ldxa	[%1] %2, %0"
				     : "=r" (ret)
				     : "r" (mp->regs + offset),
				       "i" (ASI_PHYS_BYPASS_EC_E));
	}
	return ret;
}

#if 0 /* currently unused */
static void write_mcreg(struct mctrl_info *mp, unsigned long offset, u64 val)
{
	if (mp->portid == smp_processor_id()) {
		__asm__ __volatile__("stxa	%0, [%1] %2"
				     : : "r" (val),
				         "r" (offset), "i" (ASI_MCU_CTRL_REG));
	} else {
		__asm__ __volatile__("ldxa	%0, [%1] %2"
				     : : "r" (val),
				         "r" (mp->regs + offset),
				         "i" (ASI_PHYS_BYPASS_EC_E));
	}
}
#endif

static void interpret_one_decode_reg(struct logical_bank_info *p, u64 val)
{
	p->raw_reg = val;
	p->valid = (val & MEM_DECODE_VALID) >> MEM_DECODE_VALID_SHIFT;
	p->uk = (val & MEM_DECODE_UK) >> MEM_DECODE_UK_SHIFT;
	p->um = (val & MEM_DECODE_UM) >> MEM_DECODE_UM_SHIFT;
	p->lk = (val & MEM_DECODE_LK) >> MEM_DECODE_LK_SHIFT;
	p->lm = (val & MEM_DECODE_LM) >> MEM_DECODE_LM_SHIFT;

	p->base  =  (p->um);
	p->base &= ~(p->uk);
	p->base <<= PA_UPPER_BITS_SHIFT;

	switch(p->lk) {
	case 0x0f:
	default:
		p->interleave = 1;
		break;

	case 0x0e:
		p->interleave = 2;
		break;

	case 0x0c:
		p->interleave = 4;
		break;

	case 0x08:
		p->interleave = 8;
		break;

	case 0x10:
		p->interleave = 8;
		break;
	};

	/* UK[10] is reserved, and UK[11] is not set for the SDRAM
	 * bank size definition.
	 */
	p->size = (p->uk & ((1 << 10) - 1)) << PA_UPPER_BITS_SHIFT;
	p->size /= p->interleave;
}

static void fetch_decode_regs(struct mctrl_info *mp)
{
	if (mp->layout_size == 0)
		return;

	interpret_one_decode_reg(&mp->banks[0],
				 read_mcreg(mp, CHMCTRL_DECODE1));
	interpret_one_decode_reg(&mp->banks[1],
				 read_mcreg(mp, CHMCTRL_DECODE2));
	interpret_one_decode_reg(&mp->banks[2],
				 read_mcreg(mp, CHMCTRL_DECODE3));
	interpret_one_decode_reg(&mp->banks[3],
				 read_mcreg(mp, CHMCTRL_DECODE4));
}

static int init_one_mctrl(int node, int index)
{
	struct mctrl_info *mp = kmalloc(sizeof(*mp), GFP_KERNEL);
	int portid = prom_getintdefault(node, "portid", -1);
	struct linux_prom64_registers p_reg_prop;
	int t;

	if (!mp)
		return -1;
	memset(mp, 0, sizeof(*mp));
	if (portid == -1) {
		kfree(mp);
		return -1;
	}

	mp->portid = portid;
	mp->layout_prop = NULL;
	mp->layout_size = prom_getproplen(node, "memory-layout");
	if (mp->layout_size < 0)
		mp->layout_size = 0;

	if (mp->layout_size > 0) {
		mp->layout_prop =
			kmalloc(mp->layout_size, GFP_KERNEL);
		if (!mp->layout_prop) {
			kfree(mp);
			return -1;
		}
		prom_getproperty(node, "memory-layout",
				 (char *) mp->layout_prop,
				 mp->layout_size);
	}

	t = prom_getproperty(node, "reg",
			     (char *) &p_reg_prop,
			     sizeof(p_reg_prop));
	if (t < 0 || p_reg_prop.reg_size != 0x48) {
		if (mp->layout_prop)
			kfree(mp->layout_prop);
		kfree(mp);
		return -1;
	}
	mp->regs = ioremap(p_reg_prop.phys_addr, p_reg_prop.reg_size);

	fetch_decode_regs(mp);
	if (mp->layout_size != 0UL) {
		mp->timing_control1 = read_mcreg(mp, CHMCTRL_TCTRL1);
		mp->timing_control2 = read_mcreg(mp, CHMCTRL_TCTRL2);
		mp->timing_control3 = read_mcreg(mp, CHMCTRL_TCTRL3);
		mp->timing_control4 = read_mcreg(mp, CHMCTRL_TCTRL4);
		mp->memaddr_control = read_mcreg(mp, CHMCTRL_MACTRL);
	}
	mp->index = index;

	/* Report the device. */
	printk(KERN_INFO "chmc%d: US3 memory controller at %p [%s]\n",
	       mp->index,
	       mp->regs, (mp->layout_prop ? "ACTIVE" : "INACTIVE"));

	return 0;
}

static int __init chmc_init(void)
{
	int node, index;

	/* This driver is only for cheetah platforms. */
	if (tlb_type != cheetah)
		return -ENODEV;

	node = prom_getchild(prom_root_node);
	index = 0;
	while ((node = prom_searchsiblings(node, "memory-controller")) != 0) {
		int ret = init_one_mctrl(node, index);

		if (!ret)
			index++;

		node = prom_getsibling(node);
		if (!node)
			break;
	}

	return 0;
}

static void __exit chmc_cleanup(void)
{
	struct mctrl_info *p = all_mcs;

	while (p != NULL) {
		struct mctrl_info *next = p->next;

		kfree(p->layout_prop);
		iounmap(p->regs);
		kfree(p);

		p = next;
	}
	all_mcs = NULL;
}

module_init(chmc_init);
module_exit(chmc_cleanup);
