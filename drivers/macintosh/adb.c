/*
 * Device driver for the Apple Desktop Bus
 * and the /dev/adb device on macintoshes.
 *
 * Copyright (C) 1996 Paul Mackerras.
 */
#include <linux/types.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/malloc.h>
#include <linux/fs.h>
#include <linux/mm.h>
#include <asm/prom.h>
#include <asm/adb.h>
#include <asm/cuda.h>
#include <asm/pmu.h>
#include <asm/uaccess.h>
#include <asm/hydra.h>

enum adb_hw adb_hardware;
int (*adb_send_request)(struct adb_request *req, int sync);
int (*adb_autopoll)(int on);
static void adb_scan_bus(void);

static struct adb_handler {
	void (*handler)(unsigned char *, int, struct pt_regs *, int);
	int original_adress;
	int handler_id;
} adb_handler[16];

static int adbDevices[16];

static int adb_nodev(void)
{
	return -1;
}

static void printADBreply(struct adb_request *req) {

        int i;

        printk("adb reply(%d) ",req->reply_len);
        for(i=0;i<req->reply_len;i++)
                printk("%x ",req->reply[i]);
        printk("\n");

}


static void adb_scan_bus(void) {

	int i,adbDeviceCount=0,highFree=0,noMovement;
	int device;
	struct adb_request req;
	
	/* reset ADB bus */
	adb_request(&req, NULL, ADBREQ_SYNC,1,0);

	for(i=1;i<16;i++) {
		memset(&req,sizeof(req),0);
		adb_request(&req, NULL,ADBREQ_SYNC | ADBREQ_REPLY,1,
                            (i <<4) | 0xf);
		if(req.reply_len) {
			printk("(present) ");
			adb_handler[i].original_adress=i;
			adbDevices[adbDeviceCount++]=i;
		}
		else if(i>highFree)
			highFree=i;
	}


	/* Note we cheat here, we reset noMovement to 0 each time we move
	   a device */

	for(noMovement=0;noMovement<11;noMovement++) { /* was 11 */
		for(i=0;i<adbDeviceCount;i++) {
			device=adbDevices[i];
			adb_request(&req, NULL, ADBREQ_SYNC | ADBREQ_REPLY,1,
								(device << 4) | 0xf);

			printADBreply(&req);
			adb_request(&req, NULL, ADBREQ_SYNC ,3,
							(device << 4) | 0xb, (highFree | 0x60),0xfe);

			adb_request(&req, NULL, ADBREQ_SYNC | ADBREQ_REPLY,1,
								(device << 4) | 0xf);
			if(req.reply_len) {
				adbDevices[adbDeviceCount++]=highFree;
				adb_handler[highFree].original_adress=device;
				while(adb_handler[highFree].original_adress)
					highFree--;

				noMovement=0;
			}
			else {
				adb_request(&req, NULL, ADBREQ_SYNC,3,
							(highFree << 4) | 0xb, (device | 0x60),0xfe);
			}
		}	
	}
			
	for(i=0;i<16;i++) 
		printk("[%d]: %d ",i, adb_handler[i].original_adress);
	printk("\n");

	for(i=0;i<adbDeviceCount;i++) {
		adb_request(&req, NULL, ADBREQ_SYNC | ADBREQ_REPLY,1, 
			        (adbDevices[i] << 4) | 0xf);
		adb_handler[adbDevices[i]].handler_id=(req.reply[2]);
		printk("[%d]:%d %x\n",i,adbDevices[i],
	           adb_handler[adbDevices[i]].handler_id);
	}
	printk("\n");

}
void adb_init(void)
{
	adb_hardware = ADB_NONE;
	adb_send_request = (void *) adb_nodev;
	adb_autopoll = (void *) adb_nodev;
	if ( (_machine != _MACH_chrp) && (_machine != _MACH_Pmac) )
		return;		
	via_cuda_init();
	via_pmu_init();
	macio_adb_init();
	if (adb_hardware == ADB_NONE)
		printk(KERN_WARNING "Warning: no ADB interface detected\n");
	else {
		adb_scan_bus();
		adb_autopoll(1);
	}
}

int
adb_request(struct adb_request *req, void (*done)(struct adb_request *),
	    int flags, int nbytes, ...)
{
	va_list list;
	int i;
	struct adb_request sreq;

	if (req == NULL) {
		req = &sreq;
		flags |= ADBREQ_SYNC;
	}
	req->nbytes = nbytes;
	req->done = done;
	req->reply_expected = flags & ADBREQ_REPLY;
	va_start(list, nbytes);
	for (i = 0; i < nbytes; ++i)
		req->data[i] = va_arg(list, int);
	va_end(list);
	return adb_send_request(req, flags & ADBREQ_SYNC);
}

/* Ultimately this should return the number of devices with
   the given default id. */
int
adb_register(int default_id,int handler_id,struct adb_ids *ids,
	     void (*handler)(unsigned char *, int, struct pt_regs *, int))
{

    int i;

    ids->nids=0;
    for(i=1;i<16;i++) {
        if((adb_handler[i].original_adress == default_id) ||
           (adb_handler[i].handler_id == handler_id)) {
            if (adb_handler[i].handler != 0)
                panic("Two handlers for ADB device %d\n", default_id);
            adb_handler[i].handler = handler;
            ids->id[ids->nids++]=i;
        }
    }
    return 1;
}

void
adb_input(unsigned char *buf, int nb, struct pt_regs *regs, int autopoll)
{
	int i, id;
	static int dump_adb_input = 0;
	id = buf[0] >> 4;
	if (dump_adb_input) {
		printk(KERN_INFO "adb packet: ");
		for (i = 0; i < nb; ++i)
			printk(" %x", buf[i]);
		printk(", id = %d\n", id);
	}
	if (adb_handler[id].handler != 0) {
		(*adb_handler[id].handler)(buf, nb, regs, autopoll);
	}
}

/*
 * /dev/adb device driver.
 */

#define ADB_MAJOR	56	/* major number for /dev/adb */

extern void adbdev_init(void);

struct adbdev_state {
	struct adb_request req;
};

static struct wait_queue *adb_wait;

static int adb_wait_reply(struct adbdev_state *state, struct file *file)
{
	int ret = 0;
	struct wait_queue wait = { current, NULL };

	add_wait_queue(&adb_wait, &wait);
	current->state = TASK_INTERRUPTIBLE;

	while (!state->req.complete) {
		if (file->f_flags & O_NONBLOCK) {
			ret = -EAGAIN;
			break;
		}
		if (signal_pending(current)) {
			ret = -ERESTARTSYS;
			break;
		}
		schedule();
	}

	current->state = TASK_RUNNING;
	remove_wait_queue(&adb_wait, &wait);

	return ret;
}

static void adb_write_done(struct adb_request *req)
{
	if (!req->complete) {
		req->reply_len = 0;
		req->complete = 1;
	}
	wake_up_interruptible(&adb_wait);
}

static int adb_open(struct inode *inode, struct file *file)
{
	struct adbdev_state *state;

	if (MINOR(inode->i_rdev) > 0 || adb_hardware == ADB_NONE)
		return -ENXIO;
	state = kmalloc(sizeof(struct adbdev_state), GFP_KERNEL);
	if (state == 0)
		return -ENOMEM;
	file->private_data = state;
	state->req.complete = 1;
	return 0;
}

static int adb_release(struct inode *inode, struct file *file)
{
	struct adbdev_state *state = file->private_data;

	if (state) {
		file->private_data = NULL;
		if (!state->req.complete)
			if (adb_wait_reply(state, file))
				return 0;
		kfree(state);
	}
	return 0;
}

static long long adb_lseek(struct file *file, loff_t offset, int origin)
{
	return -ESPIPE;
}

static ssize_t adb_read(struct file *file, char *buf,
			size_t count, loff_t *ppos)
{
	int ret;
	struct adbdev_state *state = file->private_data;

	if (count < 2)
		return -EINVAL;
	if (count > sizeof(state->req.reply))
		count = sizeof(state->req.reply);
	ret = verify_area(VERIFY_WRITE, buf, count);
	if (ret)
		return ret;

	ret = adb_wait_reply(state, file);
	if (ret)
		return ret;

	ret = state->req.reply_len;
	if (ret && copy_to_user(buf, state->req.reply, ret))
		return -EFAULT;

	return ret;
}

static ssize_t adb_write(struct file *file, const char *buf,
			 size_t count, loff_t *ppos)
{
	int ret, i;
	struct adbdev_state *state = file->private_data;

	if (count < 2 || count > sizeof(state->req.data))
		return -EINVAL;
	ret = verify_area(VERIFY_READ, buf, count);
	if (ret)
		return ret;

	if (!state->req.complete) {
		/* A previous request is still being processed.
		   Wait for it to finish. */
		ret = adb_wait_reply(state, file);
		if (ret)
			return ret;
	}

	state->req.nbytes = count;
	state->req.done = adb_write_done;
	state->req.complete = 0;
	if (copy_from_user(state->req.data, buf, count))
		return -EFAULT;

	switch (adb_hardware) {
	case ADB_NONE:
		return -ENXIO;
	case ADB_VIACUDA:
		state->req.reply_expected = 1;
		ret = cuda_send_request(&state->req);
		return ret? ret: count;
	case ADB_VIAPMU:
		if (state->req.data[0] == ADB_PACKET)
			break;
		ret = pmu_send_request(&state->req);
		return ret? ret: count;
	default:
		break;
	}

	if (state->req.data[0] != ADB_PACKET)
		return -EINVAL;
	for (i = 0; i < state->req.nbytes-1; ++i)
		state->req.data[i] = state->req.data[i+1];
	state->req.nbytes--;
	state->req.reply_expected =
		((state->req.data[0] & 0xc) == 0xc);
	ret = adb_send_request(&state->req, 0);
	return ret? ret: count;
}

static struct file_operations adb_fops = {
	adb_lseek,
	adb_read,
	adb_write,
	NULL,		/* no readdir */
	NULL,		/* no poll yet */
	NULL,		/* no ioctl yet */
	NULL,		/* no mmap */
	adb_open,
	adb_release
};

void adbdev_init()
{
	if ( (_machine != _MACH_chrp) && (_machine != _MACH_Pmac) )
		return;		
	if (register_chrdev(ADB_MAJOR, "adb", &adb_fops))
		printk(KERN_ERR "adb: unable to get major %d\n", ADB_MAJOR);
}
