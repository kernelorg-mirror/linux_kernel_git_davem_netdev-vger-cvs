/* $Id: ide.h,v 1.2 1997-08-27 09:51:32 davem Exp $
 * ide.h: Ultra/PCI specific IDE glue.
 *
 * Copyright (C) 1997 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef _SPARC64_IDE_H
#define _SPARC64_IDE_H

#ifdef __KERNEL__

typedef unsigned long ide_ioreg_t;

#undef  MAX_HWIFS
#define MAX_HWIFS	2

extern int sparc64_ide_ports_known;
extern ide_ioreg_t sparc64_ide_regbase[MAX_HWIFS];
extern ide_ioreg_t sparc64_idedma_regbase; /* one for both channels */
extern unsigned int sparc64_ide_irq;

extern void sparc64_ide_probe(void);

#define	ide_sti()	sti()

static __inline__ int ide_default_irq(ide_ioreg_t base)
{
	if(sparc64_ide_ports_known == 0)
		sparc64_ide_probe();
	return sparc64_ide_irq;
}

static __inline__ ide_ioreg_t ide_default_io_base(int index)
{
	if(sparc64_ide_ports_known == 0)
		sparc64_ide_probe();
	return sparc64_ide_regbase[index];
}

static __inline__ void ide_init_hwif_ports(ide_ioreg_t *p, ide_ioreg_t base, int *irq)
{
	ide_ioreg_t port = base;
	int i = 9;

	while(i--)
		*p++ = port++;
	if(base == sparc64_ide_regbase[0])
		*p = sparc64_idedma_regbase + 0x2;
	else
		*p = sparc64_idedma_regbase + 0xa;
	if(irq != NULL)
		*irq = sparc64_ide_irq;
}

typedef union {
	unsigned int		all	: 8;	/* all of the bits together */
	struct {
		unsigned int	bit7	: 1;
		unsigned int	lba	: 1;
		unsigned int	bit5	: 1;
		unsigned int	unit	: 1;
		unsigned int	head	: 4;
	} b;
} select_t;

static __inline__ int ide_request_irq(unsigned int irq,
				      void (*handler)(int, void *, struct pt_regs *),
				      unsigned long flags, const char *name, void *devid)
{
	return request_irq(irq, handler, SA_SHIRQ, name, devid);
}

static __inline__ void ide_free_irq(unsigned int irq, void *dev_id)
{
	free_irq(irq, dev_id);
}

static __inline__ int ide_check_region(ide_ioreg_t base, unsigned int size)
{
	return check_region(base, size);
}

static __inline__ void ide_request_region(ide_ioreg_t base, unsigned int size,
					  const char *name)
{
	request_region(base, size, name);
}

static __inline__ void ide_release_region(ide_ioreg_t base, unsigned int size)
{
	release_region(base, size);
}

#undef  SUPPORT_SLOW_DATA_PORTS
#define SUPPORT_SLOW_DATA_PORTS 0

#undef  SUPPORT_VLB_SYNC
#define SUPPORT_VLB_SYNC 0

#undef  HD_DATA
#define HD_DATA ((ide_ioreg_t)0)

static __inline__ int ide_ack_intr(ide_ioreg_t status_port, ide_ioreg_t irq_port)
{
	unsigned char raised = inb(irq_port);

	if(raised & 0x4) {
		/* ACK it... */
		outb(0x4, irq_port);
		return 1;
	}
	return 0;
}

static __inline__ void ide_fix_driveid(struct hd_driveid *id)
{
}

static __inline__ void ide_release_lock (int *ide_lock)
{
}

static __inline__ void ide_get_lock (int *ide_lock, void (*handler)(int, void *, struct pt_regs *), void *data)
{
}

#endif /* __KERNEL__ */

#endif /* _SPARC64_IDE_H */
