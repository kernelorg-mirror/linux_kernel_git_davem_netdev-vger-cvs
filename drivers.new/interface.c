/* drivers/block.new/interface.c
 *
 *                    map old-style ll_rw_* functions to new io_request layer
 *
 * (C) 1997 Thomas Schoebel-Theuer
 */

/* This interface is intended as temporary glue until the frontend is
 * rewritten to take advantage of new features such as io_sources,
 * background IO etc.
 */

#include <linux/sched.h>
#include <linux/fs.h>
#include <linux/locks.h>
#include <linux/io_req.h>

void bh_handler(void * data)
{
	struct buffer_head * bh = data;
	mark_buffer_uptodate(bh, 1);
	unlock_buffer(bh);
	wake_up(&bh->b_wait);
}

void new_ll_rw_block(struct io_device * dev, int rw, struct buffer_head * bh)
{
	struct io_request * req;
	void * adr;
	long b_size;
	loff_t offset;

	if(!dev->default_source)
		dev->default_source = new_io_source(dev);

	rw &= 1; /* filter out {r,w}ahead */
	if(!rw) {
		if(buffer_uptodate(bh))
			return;
	} else {
		if(!buffer_dirty(bh))
			return;
		mark_buffer_clean(bh);
		/* test-and-clear would be better to avoid races... */
	}

	/* avoid old broken races... */
	if(test_and_set_bit(BH_Lock, &bh->b_state))
		return;
	/* Note: testing for buffer_update() / buffer_dirty() before that
	 * introduces other SMP races, but they should not do any harm. */
	
	adr = bh->b_data;
	b_size = bh->b_size;
	offset = (loff_t)bh->b_blocknr * b_size;
	for(;;) {
		long len;
		for(;;) {
			req = req_alloc();
			if(req)
				break;
			schedule();
		}
		len = make_blocks(adr, b_size, offset, dev, req);
		if(!len) {
			printk("new_ll_rw_block: bad request size\n");
			return;
		}
		b_size -= len;
		adr += len;
		offset += len;

		req->operation = rw;
		req->status.data = bh;
		req->status.callback = bh_handler;
		req->prio = IOPRIO_FOREGROUND;

		add_requests(dev->default_source, &req, 1);
		if(!b_size)
			break;
	}
}
