/* qlogicpti.c: Performance Technologies QlogicISP sbus card driver.
 *
 * Copyright (C) 1996 David S. Miller (davem@caipfs.rutgers.edu)
 *
 * A lot of this driver was directly stolen from Erik H. Moe's PCI
 * Qlogic ISP driver.  Mucho kudos to him for this code.
 *
 * An even bigger kudos to John Grana at Performance Technologies
 * for providing me with the hardware to write this driver, you rule
 * John you really do.
 */

#include <linux/kernel.h>
#include <linux/delay.h>
#include <linux/types.h>
#include <linux/string.h>
#include <linux/malloc.h>
#include <linux/blk.h>
#include <linux/proc_fs.h>
#include <linux/stat.h>

#include "scsi.h"
#include "hosts.h"
#include "qlogicpti.h"

#include <asm/sbus.h>
#include <asm/dma.h>
#include <asm/system.h>
#include <asm/machines.h>
#include <asm/ptrace.h>
#include <asm/pgtable.h>
#include <asm/oplib.h>
#include <asm/vaddrs.h>
#include <asm/io.h>
#include <asm/byteorder.h>

#include <linux/module.h>

#define MAX_TARGETS	16
#define MAX_LUNS	8

#include "qlogicpti_asm.c"

static struct qlogicpti *qptichain;
static int qptis_running = 0;

#define PACKB(a, b)			(((a)<<4)|(b))

/* XXX fix this paramater table for PTI specific ISP commands */
const u_char mbox_param[] = {
	PACKB(1, 1),	/* MBOX_NO_OP */
	PACKB(5, 5),	/* MBOX_LOAD_RAM */
	PACKB(2, 0),	/* MBOX_EXEC_FIRMWARE */
	PACKB(5, 5),	/* MBOX_DUMP_RAM */
	PACKB(3, 3),	/* MBOX_WRITE_RAM_WORD */
	PACKB(2, 3),	/* MBOX_READ_RAM_WORD */
	PACKB(6, 6),	/* MBOX_MAILBOX_REG_TEST */
	PACKB(2, 3),	/* MBOX_VERIFY_CHECKSUM	*/
	PACKB(1, 3),	/* MBOX_ABOUT_FIRMWARE */
	PACKB(0, 0),	/* 0x0009 */
	PACKB(0, 0),	/* 0x000a */
	PACKB(0, 0),	/* 0x000b */
	PACKB(0, 0),	/* 0x000c */
	PACKB(0, 0),	/* 0x000d */
	PACKB(1, 2),	/* MBOX_CHECK_FIRMWARE */
	PACKB(0, 0),	/* 0x000f */
	PACKB(5, 5),	/* MBOX_INIT_REQ_QUEUE */
	PACKB(6, 6),	/* MBOX_INIT_RES_QUEUE */
	PACKB(4, 4),	/* MBOX_EXECUTE_IOCB */
	PACKB(2, 2),	/* MBOX_WAKE_UP	*/
	PACKB(1, 6),	/* MBOX_STOP_FIRMWARE */
	PACKB(4, 4),	/* MBOX_ABORT */
	PACKB(2, 2),	/* MBOX_ABORT_DEVICE */
	PACKB(3, 3),	/* MBOX_ABORT_TARGET */
	PACKB(2, 2),	/* MBOX_BUS_RESET */
	PACKB(2, 3),	/* MBOX_STOP_QUEUE */
	PACKB(2, 3),	/* MBOX_START_QUEUE */
	PACKB(2, 3),	/* MBOX_SINGLE_STEP_QUEUE */
	PACKB(2, 3),	/* MBOX_ABORT_QUEUE */
	PACKB(2, 4),	/* MBOX_GET_DEV_QUEUE_STATUS */
	PACKB(0, 0),	/* 0x001e */
	PACKB(1, 3),	/* MBOX_GET_FIRMWARE_STATUS */
	PACKB(1, 2),	/* MBOX_GET_INIT_SCSI_ID */
	PACKB(1, 2),	/* MBOX_GET_SELECT_TIMEOUT */
	PACKB(1, 3),	/* MBOX_GET_RETRY_COUNT	*/
	PACKB(1, 2),	/* MBOX_GET_TAG_AGE_LIMIT */
	PACKB(1, 2),	/* MBOX_GET_CLOCK_RATE */
	PACKB(1, 2),	/* MBOX_GET_ACT_NEG_STATE */
	PACKB(1, 2),	/* MBOX_GET_ASYNC_DATA_SETUP_TIME */
	PACKB(1, 3),	/* MBOX_GET_PCI_PARAMS */
	PACKB(2, 4),	/* MBOX_GET_TARGET_PARAMS */
	PACKB(2, 4),	/* MBOX_GET_DEV_QUEUE_PARAMS */
	PACKB(0, 0),	/* 0x002a */
	PACKB(0, 0),	/* 0x002b */
	PACKB(0, 0),	/* 0x002c */
	PACKB(0, 0),	/* 0x002d */
	PACKB(0, 0),	/* 0x002e */
	PACKB(0, 0),	/* 0x002f */
	PACKB(2, 2),	/* MBOX_SET_INIT_SCSI_ID */
	PACKB(2, 2),	/* MBOX_SET_SELECT_TIMEOUT */
	PACKB(3, 3),	/* MBOX_SET_RETRY_COUNT	*/
	PACKB(2, 2),	/* MBOX_SET_TAG_AGE_LIMIT */
	PACKB(2, 2),	/* MBOX_SET_CLOCK_RATE */
	PACKB(2, 2),	/* MBOX_SET_ACTIVE_NEG_STATE */
	PACKB(2, 2),	/* MBOX_SET_ASYNC_DATA_SETUP_TIME */
	PACKB(3, 3),	/* MBOX_SET_PCI_CONTROL_PARAMS */
	PACKB(4, 4),	/* MBOX_SET_TARGET_PARAMS */
	PACKB(4, 4),	/* MBOX_SET_DEV_QUEUE_PARAMS */
	PACKB(0, 0),	/* 0x003a */
	PACKB(0, 0),	/* 0x003b */
	PACKB(0, 0),	/* 0x003c */
	PACKB(0, 0),	/* 0x003d */
	PACKB(0, 0),	/* 0x003e */
	PACKB(0, 0),	/* 0x003f */
	PACKB(1, 2),	/* MBOX_RETURN_BIOS_BLOCK_ADDR */
	PACKB(6, 1),	/* MBOX_WRITE_FOUR_RAM_WORDS */
	PACKB(2, 3)	/* MBOX_EXEC_BIOS_IOCB */
};

#define MAX_MBOX_COMMAND	(sizeof(mbox_param)/sizeof(u_short))

/* queue length's _must_ be power of two: */
#define QUEUE_DEPTH(in, out, ql)	((in - out) & (ql))
#define REQ_QUEUE_DEPTH(in, out)	QUEUE_DEPTH(in, out, 		     \
						    QLOGICISP_REQ_QUEUE_LEN)
#define RES_QUEUE_DEPTH(in, out)	QUEUE_DEPTH(in, out, RES_QUEUE_LEN)

static struct proc_dir_entry proc_scsi_qlogicpti = {
	PROC_SCSI_QLOGICPTI, 7, "qlogicpti",
	S_IFDIR | S_IRUGO | S_IXUGO, 2
};

static inline void qlogicpti_enable_irqs(struct qlogicpti_regs *qregs)
{
	qregs->sbus_ctrl = SBUS_CTRL_ERIRQ | SBUS_CTRL_GENAB;
}


static inline void qlogicpti_disable_irqs(struct qlogicpti_regs *qregs)
{
	qregs->sbus_ctrl = 0;
}

/* Detect all PTI Qlogic ISP's in the machine. */
int qlogicpti_detect(Scsi_Host_Template *tpnt)
{
	struct qlogicpti *qpti, *qlink;
	struct Scsi_Host *qpti_host;
	struct linux_sbus *sbus;
	struct linux_sbus_device *qpti_dev, *sbdev_iter;
	struct qlogicpti_regs *qregs;
	volatile unsigned char *sreg;
	unsigned char bsizes, bsizes_more;
	int nqptis = 0, nqptis_in_use = 0;
	int qpti_node, i;

	tpnt->proc_dir = &proc_scsi_qlogicpti;
	qptichain = 0;
	if(!SBus_chain)
		panic("No SBUS in qlogicpti_detect()");
	for_each_sbus(sbus) {
		for_each_sbusdev(sbdev_iter, sbus) {
			qpti_dev = svdev_iter;
			if(strcmp(qpti_dev->prom_name, "ptisp") &&
			   strcmp(qpti_dev->prom_name, "PTI,ptisp"))
				continue;
			qpti_host = scsi_register(tpnt, sizeof(struct qlogicpti));
			if(!qpti_host)
				panic("Cannot register PTI Qlogic ISP SCSI host");
			qpti = (struct qlogicpti *) qpti_host->hostdata;
			if(!qpti)
				panic("No qpti in hostdata");
			qpti->qhost = qpti_host;
			qpti->qdev = qpti_dev;
			qpti->qpti_id = nqptis++;
			if(qptichain) {
				qlink = qptichain;
				while(qlink->next) qlink = qlink->next;
				qlink->next = qpti;
			} else {
				qptichain = qpti;
			}
			qpti->next = 0;
			qpti_node = qpti_dev->prom_node;
			prom_getstring(qpti_node, "name", qpti->prom_name,
				       sizeof(qpti->prom_name));
			qpti->prom_node = esp_node;
			prom_apply_sbus_ranges(qpti->qdev->my_bus,
					       qpti->qdev->reg_addrs, 1);
			qpti->qregs = qregs = (struct qlogicpti_regs *)
				sparc_alloc_io(qpti->qdev->reg_addrs[0].phys_addr, 0,
					       qpti->qdev->reg_addrs[0].reg_size,
					       "PTI Qlogic/ISP Registers",
					       qpti->qdev->reg_addrs[0].which_io, 0x0);
			if(!qregs)
				panic("PTI Qlogic/ISP registers unmappable");

			/* Map this one read only. */
			qpti->sreg = sreg = (volatile unsigned char *)
				sparc_alloc_io((qpti->qdev->reg_addrs[0].phys_addr +
					       (16 * PAGE_SIZE)), 0,
					       sizeof(unsigned char),
					       "PTI Qlogic/ISP Status Reg",
					       qpti->qdev->reg_addrs[0].which_io, 1);
			if(!sreg)
				panic("PTI Qlogic/ISP status reg unmappable");

			qpti_host->base = (unsigned char *)qregs;
			qpti_host->io_port = (unsigned int) qregs;
			qpti_host->n_io_port = (unsigned char)
				qpti->qdev->regs_addrs[0].reg_size;
			qpti_host->irq = qpti->irq = qpti->qdev->irqs[0].pri;

			/* Allocate the irq only if necessary. */
			for_each_qlogicpti(qlink) {
				if((qlink != qpti) && (qpti->irq == qlink->irq)) {
					goto qpti_irq_acquired; /* BASIC rulez */
				}
			}
			if(request_irq(qpti->qhost->irq, qlogicpti_intr_handler,
				       SA_INTERRUPT, "PTI Qlogic/ISP SCSI", NULL))
				panic("Cannot acquire PTI Qlogic/ISP irq line");
qpti_irq_acquired:
			printk("qpti%d: IRQ %d ", qpti->qpti_id, qpti->qhost->irq);

			/* Figure out our scsi ID on the bus */
			qpti->scsi_id = prom_getintdefault(qpti->prom_node,
							   "initiator-id",
							   -1);
			if(qpti->scsi_id == -1)
				qpti->scsi_id = prom_getintdefault(qpti->prom_node,
								   "scsi-initiator-id",
								   -1);
			if(qpti->scsi_id == -1)
				qpti->scsi_id =
					prom_getintdefault(qpti->qdev->my_bus->prom_node,
							   "scsi-initiator-id", 7);
			qpti->qhost->this_id = qpti->scsi_id;

			/* Check for differential SCSI-bus. */
			qpti->differential =
				prom_getbool(qpti->prom_node, "differential");
			if(qpti->differential)
				printk("Differential ");
			printk("SCSI ID %s ", qpti->scsi_id);

			/* Check for what the best SBUS burst we can use happens
			 * to be on this machine.
			 */
			bsizes =
				prom_getintdefault(qpti->prom_node, "burst-sizes", 0xff);
			bsizes &= 0xff;
			bsizes_mode = prom_getintdefault(qpti->qdev->my_bus->prom_node,
							 "burst-sizes", 0xff);
			if(bsizes_more != 0xff)
				bsizes &= bsizes_more;
			if(bsizes == 0xff || (bsizes & DMA_BURST16)==0 ||
			   (bsizes & DMA_BURST32) == 0)
				bsizes = (DMA_BURST32 - 1);
			qpti->bursts = bsizes;

			qlogicpti_load_firmware();
			if(qlogicpti_verify_tmon())
				panic("PTI Qlogic/ISP tmon verification failed");
			if(qlogicpti_reset_hardware())
				panic("PTI Qlogic/ISP cannot be reset");

			printk("(Firmware v%d.%d) [%s Wide, using %s interface]\n",
			       qpti->fware_majrev, qpti->fware_minreg,
			       (qpti->ultra ? "Ultra" : "Fast"),
			       (qpti->differential ? "differential" : "single ended"));

			/* XXX enable irqs */

			qptis_in_use++;
		}
	}
	printk("QPTI: Total of %d PTI Qlogic/ISP hosts found, %d actually in use.\n",
	       nqptis, qptis_in_use);
	qptis_running = qptis_in_use;
	return nqptis;
}

int qlogicisp_release(struct Scsi_Host *host)
{
	struct qlogicpti *qpti = (struct qlogicpti *) host->hostdata;
	struct qlogicpti_regs *qregs = qpti->qregs;

	qregs->sbus_ctrl = 0;
	free_irq(host->irq, NULL);        /* XXX see what this does */
	sparc_unmap_io_area(qregs);       /* XXX too lazy to lookup prototype */
	sparc_unmap_io_area(qpti->sreg);  /* XXX too lazy to lookup prototype */

	return 0;
}

const char *qlogicpti_info(struct Scsi_Host *host)
{
	static char buf[80];
	struct qlogicpti *qpti = (struct qlogicpti *) host->hsotdata;

	/* XXX add info on differential, dvma bursts, ultrawide scsi3 etc. */
	sprintf(buf,
		"PTI Qlogic,ISP SBUS SCSI irq %d regs at %08lx\n",
		host->irq, (unsigned long) qpti->qregs);
	return buf;
}

/* I am a certified frobtronicist. */
static inline void marker_frob(struct Command_entry *cmd)
{
	struct Marker_Entry *marker = (struct Marker_entry *) cmd;

	memset(marker, 0, sizeof(*marker)); /* Grrr, inefficient */
	marker->hdr.entry_type = ENTRY_MARKER;
	marker->hdr.entry_cnt = 1;
	marker->modifier = SYNC_ALL;
}

static inline void cmd_frob(struct Command_entry *cmd, Scsi_Cmnd *Cmnd)
{
	memset(cmd, 0, sizeof(*cmd));       /* Grrr, inefficient */
	cmd->hdr.entry_type = ENTRY_COMMAND;
	cmd->hdr.entry_cnt = 1;
	cmd->handle = (u_int) Cmnd;          /* magic mushroom */
	cmd->target_lun = Cmnd->lun;
	cmd->target_id = Cmnd->target;
	cmd->cdb_length = Cmnd->cmd_len;
	cmd->control_flags = CFLAG_READ | CFLAG_WRITE;
	cmd->time_out = 30;
	memcpy(cmd->cdb, Cmnd->cmnd, Cmnd->cmd_len);   /* Grrr, inefficient */
}

/* Do it to it baby. */
static inline int load_cmd(Scsi_Cmnd *Cmnd, struct Command_entry *cmd,
			   struct qlogicpti *qpti, struct qlogicpti_regs *qregs,
			   u_int in_ptr, u_int out_ptr)
{
	struct dataseg * ds;
	struct scatterlist *sg;
	int sg_count = Cmnd->use_sg;
	int i, n;

	if(sg_count) {
		mmu_get_scsi_sgl((struct mmu_sglist *)Cmnd->buffer, (Cmnd->use_sg - 1),
				 qpti->qdev->my_bus);

		cmd->segment_cnt = sg_count;
		sg = (struct scatterlist *) Cmnd->request_buffer;
		ds = cmd->dataseg;

		/* Fill in first four sg entries: */
		n = sg_count;
		if(n > 4)
			n = 4;
		for(i = 0; i < n; i++, sg++) {
			ds[i].d_base = sg->dvma_address;
			ds[i].d_count = sg->length;
		}
		sg_count -= 4;
		while(sg_count > 0) {
			++cmd->hdr.entry_cnt;
			cont = (struct Continuation_Entry *) &qpti->req[in_ptr][0];
			in_ptr = NEXT_PTR(in_ptr);
			if(in_ptr == out_ptr) {
				/* XXX AIEEE recovery code you pinhead!!! */
				printk("qlogicpti: Unexpected request queue overflow\n");
				return 1;
			}
			cont->hdr.entry_type = ENTRY_CONTINUATION;
			cont->hdr.entry_cnt = 0;
			cont->hdr.sys_def_1 = 0;
			cont->hdr.flags = 0;
			cont->reserved = 0;
			ds = cont->dataseg;
			n = sg_count;
			if(n > 7)
				n = 7;
			for(i = 0; i < n; i++, sg++) {
				ds[i].d_base = sg->dvma_address;
				ds[i].d_count = sg->length;
			}
			sg_count -= n;
		}
	} else {
		Cmnd->SCp.ptr = mmu_get_scsi_one((char *)Cmnd->request_buffer,
						 Cmnd->request_bufflen,
						 qpti->qdev->my_bus);

		cmd->dataseg[0].d_base = (u_int) Cmnd->SCp.ptr;
		cmd->dataseg[0].d_count = Cmnd->request_bufflen;
		cmd->segment_cnt = 1;
	}
	qregs->mbox4 = in_ptr;
	qpti->req_in_ptr = in_ptr;
}

static inline update_can_queue(struct Scsi_Host *host, u_int in_ptr, u_int out_ptr)
{
	int num_free QLOGICISP_REQ_QUEUE_LEN - REQ_QUEUE_DEPTH(in_ptr, out_ptr);
	host->can_queue = host->host_busy + num_free;
	host->sg_tablesize = QLOGICISP_MAX_SG(num_free);
}

/*
 * The middle SCSI layer ensures that queuecommand never gets invoked
 * concurrently with itself or the interrupt handler (though the
 * interrupt handler may call this routine as part of
 * request-completion handling).
 *
 * "This code must fly." -davem
 */
int qlogicpti_queuecommand(Scsi_Cmnd *Cmnd, void (*done)(Scsi_Cmnd *))
{
	struct Continuation_Entry *cont;
	struct Scsi_Host *host = Cmnd->host;
	struct qlogicpti *qpti = (struct qlogicpti *) host->hostdata;
	struct qlogicpti_regs *qregs = qpti->qregs;
	u_int in_ptr = qpti->req_in_ptr;
	u_int out_ptr = qregs->mbox4;
	struct Command_Entry *cmd = (struct Command_Entry *) &qpti->req[in_ptr][0];

	Cmnd->scsi_done = done;
	in_ptr = NEXT_PTR(in_ptr);
	if((in_ptr == out_ptr) || (qpti->send_marker && (NEXT_PTR(in_ptr)==out_ptr))) {
		/* XXX Should pause the ISP and check the queues */
		printk("QlogicPTI : request queue overflow\n");
		if(qpti->send_marker) {
			qregs->mbox4 = in_ptr;
			qpti->req_in_ptr = in_ptr;
		}
		return 1;
	}
	if(qpti->send_marker) {
		marker_frob(cmd);
		qpti->send_marker = 0;
		in_ptr = NEXT_PTR(in_ptr);
	}
	cmd_frob(cmd, Cmnd);
	load_cmd(Cmnd, cmd, apti, qregs, in_ptr, out_ptr);
	update_can_queue(host, in_ptr, out_ptr);
	return 0;
}

static int qlogicpti_return_status(struct Status_Entry *sts)
{
	int host_status = DID_ERROR;

	switch(sts->completion_status) {
	      case CS_COMPLETE:
		host_status = DID_OK;
		break;
	      case CS_INCOMPLETE:
		if (!(sts->state_flags & SF_GOT_BUS))
			host_status = DID_NO_CONNECT;
		else if (!(sts->state_flags & SF_GOT_TARGET))
			host_status = DID_BAD_TARGET;
		else if (!(sts->state_flags & SF_SENT_CDB))
			host_status = DID_ERROR;
		else if (!(sts->state_flags & SF_TRANSFERRED_DATA))
			host_status = DID_ERROR;
		else if (!(sts->state_flags & SF_GOT_STATUS))
			host_status = DID_ERROR;
		else if (!(sts->state_flags & SF_GOT_SENSE))
			host_status = DID_ERROR;
		break;
	      case CS_DMA_ERROR:
	      case CS_TRANSPORT_ERROR:
		host_status = DID_ERROR;
		break;
	      case CS_RESET_OCCURRED:
		host_status = DID_RESET;
		break;
	      case CS_ABORTED:
		host_status = DID_ABORT;
		break;
	      case CS_TIMEOUT:
		host_status = DID_TIME_OUT;
		break;
	      case CS_DATA_OVERRUN:
	      case CS_COMMAND_OVERRUN:
	      case CS_STATUS_OVERRUN:
	      case CS_BAD_MESSAGE:
	      case CS_NO_MESSAGE_OUT:
	      case CS_EXT_ID_FAILED:
	      case CS_IDE_MSG_FAILED:
	      case CS_ABORT_MSG_FAILED:
	      case CS_NOP_MSG_FAILED:
	      case CS_PARITY_ERROR_MSG_FAILED:
	      case CS_DEVICE_RESET_MSG_FAILED:
	      case CS_ID_MSG_FAILED:
	      case CS_UNEXP_BUS_FREE:
		host_status = DID_ERROR;
		break;
	      case CS_DATA_UNDERRUN:
		host_status = DID_OK;
		break;
	      default:
		printk("qlogicpti : unknown completion status 0x%04x\n",
		       sts->completion_status);
		host_status = DID_ERROR;
		break;
	}

	return (sts->scsi_status & STATUS_MASK) | (host_status << 16);
}

#define ASYNC_EVENT_INTERRUPT	0x01

void qlogicpti_intr_handler(int irq, void *dev_id, struct pt_regs *regs)
{
	static int running = 0;
	Scsi_Cmnd *Cmnd;
	struct Status_Entry *sts;
	struct Scsi_Host *host;
	struct qlogicpti *qpti;
	u_int in_ptr, out_ptr;
	u_short status;

	/* It is ok to take irq's on one qpti while the other
	 * is amidst the processing of a reset.
	 */
	running++;
	if(running > qptis_running)
		printk("qlogicpti_intr_handler: yieee, recursive interrupt!\n");

	/* Handle all ISP interrupts showing */
repeat:
	again = 0;
	for_each_qlogicpti(qpti) {
		if(qpti->qregs->sbus_stat & SBUS_STAT_RINT) {
			struct qlogicpti_regs *qregs = qpti->qregs;

			again = 1;
			in_ptr = qregs->mbox5;
			qregs->hcctrl = HCCTRL_CRIRQ;
			if(qregs->sbus_semaphore & ASYNC_EVENT_INTERRUPT) {
				switch(qregs->mbox0) {
				case ASYNC_SCSI_BUS_RESET:
				case EXECUTION_TIMEOUT_RESET:
					qpti->send_marker = 1;
					break;
				case INVALID_COMMAND:
				case HOST_INTERFACE_ERROR:
				case COMMAND_ERROR:
				case COMMAND_PARAM_ERROR:
					printk("hello wilber");
					break;
				}
				qregs->sbus_semaphore = 0;
			}

			/* This looks like a network driver! */
			out_ptr = qpti->res_out_ptr;
			while(out_ptr != in_ptr) {
				sts = (struct Status_Entry *) &qpti->res[out_ptr][0];
				out_ptr = NEXT_PTR(out_ptr);
				Cmnd = (Scsi_Cmnd *) sts->handle; /* but_to_virt?!?! */
				if(sts->completion_status == CS_RESET_OCCURRED ||
				   sts->completion_status == CS_ABORTED ||
				   (sts->status_flags & STF_BUS_RESET))
					qpti->send_marker = 1;
				if(sts->state_flags & SF_GOT_SENSE)
					/* Grrr, inefficient... */
					memcpy(Cmnd->sense_buffer, sts->req_sense_data,
					       sizeof(Cmnd->sense_buffer));
				if(sts->hdr.entry_type == ENTRY_STATUS)
					Cmnd->result = qlogicpti_return_status(sts);
				else
					Cmnd->result = DID_ERROR << 16;
				qregs->mbox5 = out_ptr;
				if(Cmnd->use_sg)
					mmu_release_scsi_sgl((struct mmu_sglist *)
							     Cmnd->buffer,
							     Cmnd->use_sg - 1,
							     qpti->qdev->my_bus);
				else
					mmu_release_scsi_one((char *)
							     Cmnd->SCp.ptr,
							     Cmnd->request_bufflen,
							     qptr->qdev->my_bus);
				Cmnd->scsi_done(Cmnd);
			}
			qpti->res_out_ptr = out_ptr;
		}
	}
	if(again)
		goto repeat;
	running--;
}

int qlogicpti_abort(Scsi_Cmnd *Cmnd)
{
	u_short param[6];
	struct Scsi_Host *host = Cmnd->host;
	struct qlogicpti *qpti = (struct qlogicpti *) host->hostdata;
	int return_status = SCSI_ABORT_SUCCESS;

	qlogicpti_disable_irqs(qpti->qregs);
	param[0] = MBOX_ABORT;
	param[1] = (((u_short) Cmnd->target) << 8) | Cmnd->lun;
	param[2] = ((unsigned int)Cmnd) >> 16;
	param[3] = ((unsigned int)cmdaddr) & 0xffff;
	qlogicpti_mbox_command(qpti, param);
	if(param[0] != MBOX_COMMAND_COMPLETE) {
		/* XXX Aieee, reset the bus and the chip when this happens pinhead! */
		printk("qlogicpti : scsi abort failure: %x\n", param[0]);
		return_status = SCSI_ABORT_ERROR;
	}
	qlogicpti_enable_irqs(qpti->qregs);
	return return_status;
}

int qlogicpti_reset(Scsi_Cmnd *Cmnd, unsigned int reset_flags)
{
	u_short param[6];
	struct Scsi_Host *host = Cmnd->host;
	struct qlogicpti *qpti = (struct qlogicpti *) host->hostdata;
	int return_status = SCSI_RESET_SUCCESS;

	/* XXX Check that Cmnd is not NULL, if it is NULL then reset entire bus! */

	/* XXX NO no no silly rabbit, abort specified target/lun/cmd not the bus! */
	param[0] = MBOX_BUS_RESET;
	param[1] = qpti->host_param.bus_reset_delay;
	qlogicpti_disable_irqs(qpti->qregs);
	qlogicpti_mbox_command(qpti, param);
	if(param[0] != MBOX_COMMAND_COMPLETE) {
		/* XXX Aieee, reset the chip when this happens pinhead! */
		printk("qlogicisp : scsi bus reset failure: %x\n", param[0]);
		return_status = SCSI_RESET_ERROR;
	}
	qlogicpti_enable_irqs(qpti->qregs);
	return return_status;
}

static int qlogicpti_reset_hardware(struct Scsi_Host *host)
{
	struct qlogicpti *qpti = (struct qlogicpti *) host->hostdata;
	struct qlogicpti_regs *qregs = qpti->qregs;
	u_short param[6];
	int loop_count, i;

	qregs->sbus_ctrl = SBUS_CTRL_RESET;
	qregs->hcctrl = HCCTRL_RESET;
	qregs->hcctrl = HCCTRL_REL;
	/* XXX BIOS disable here?!?!? */

	loop_count = DEFAULT_LOOP_COUNT;
	while(--loop_count && (qregs->hcctrl == HCCTRL_RRIP)) /* XXX RISC_BUSY?!?! */
		barrier();
	if(!loop_count)
		printk("qlogicpti: reset_hardware loop timeout\n");
	qregs->sbus_cfg1 = 0; /* XXX check this out */

	/* Reload the firmware.  XXX use dvma for this instead */
	for(i = 0; i < risc_code_length01; i++) {
		param[0] = MBOX_WRITE_RAM_WORD;
		param[1] = risc_code_addr01 + i;
		param[2] = risc_code01[i];
		qlogicpti_mbox_command(qpti, param);
		if(param[0] != MBOX_COMMAND_COMPLETE) {
			printk("qlogicpti: firmware load failure\n");
			return 1;
		}
	}

	param[0] = MBOX_VERIFY_CHECKSUM;
	param[1] = risc_code_addr01;
	qlogicpti_mbox_command(qpti, param);
	if(param[0] != MBOX_COMMAND_COMPLETE) {
		printk("qlogicpti: ram checksum failure\n");
		return 1;
	}

	param[0] = MBOX_EXEC_FIRMWARE;
	param[1] = risc_code_addr01;
	qlogicpti_mbox_command(qpti, param);
	param[0] = MBOX_ABOUT_FIRMWARE;
	qlogicpti_mbox_command(qpti, param);
	if(param[0] != MBOX_COMMAND_COMPLETE) {
		printk("qlogicpti : about firmware failure\n");
		return 1;
	}
	return 0;
}

static int qlogicpti_init(struct Scsi_Host *sh)
{
	struct qlogicpti *qpti = (struct qlogicpti *) sh->hostdata;
	u_short vendor_id, device_id, command;

	/* XXX what do we do here?!?! */
	return 0;
}

static int qlogicpti_mbox_command(struct qlogicpti *qpti, u_short param[])
{
	struct qlogicpti_regs *qregs = qpti->qregs;
	int loop_count;

	if(mbox_param[param[0]] = 0)
		return 1;

	loop_count = DEFAULT_LOOP_COUNT;
	while(--loop_count && (qregs->hcctrl & HCCTRL_HIRQ)) /* XXX 0x0080 the same? */
		barrier();
	if(!loop_count)
		printk("qlogicpti: mbox_command loop timeout #1\n");

	switch(mbox_param[param[0]] >> 4) {
	case 6: qregs->mbox5 = param[5];
	case 5: qregs->mbox4 = param[4];
	case 4: qregs->mbox3 = param[3];
	case 3: qregs->mbox2 = param[2];
	case 2: qregs->mbox1 = param[1];
	case 1: qregs->mbox0 = param[0];
	}

	qregs->sbus_semaphore = 0;
	qregs->hcctrl = HCCTRL_CRIRQ;
	qregs->hcctrl = HCCTRL_SHIRQ;

	loop_count = DEFAULT_LOOP_COUNT;
	while(--loop_count && !(qregs->sbus_stat & SBUS_STAT_RINT))
		barrier();
	if(!loop_count)
		printk("qlogicpti: mbox_command loop timeout #2\n");

	loop_count = DEFAULT_LOOP_COUNT;
	while(--loop_count && (qregs->mbox0 == 0x04))
		barrier();
	if(!loop_count)
		printk("qlogicpti: mbox_command loop timeout #3\n");

	switch(mbox_param[param[0]] & 0xf) {
	case 6: param[5] = qregs->mbox5;
	case 5: param[4] = qregs->mbox4;
	case 4: param[3] = qregs->mbox3;
	case 3: param[2] = qregs->mbox2;
	case 2: param[1] = qregs->mbox1;
	case 1: param[0] = qregs->mbox0;
	}

	qregs->sbus_semaphore = 0;
	qregs->hcctrl = HCCTRL_CRIRQ;
	return 0;
}

#ifdef MODULE
Scsi_Host_Template driver_template = QLOGICPTI;

#include "scsi_module.c"
#endif /* MODULE */
