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
#include <asm/hardirq.h>

#define DEBUG

void bh_handler(void * data)
{
	struct buffer_head * bh = data;
	bh->b_end_io(bh, 1);
}

void new_ll_rw_block(struct io_device * dev, int rw, struct buffer_head ** bhs, int nr)
{
	struct io_request * req[64];
	int reqs = 0;
	int i;

#ifdef DEBUG
	if(in_interrupt()) {
		printk("new_ll_rw_block: beware, you called me from an interrupt!\n");
	}
#endif
	
	rw &= 1; /* filter out {r,w}ahead */

	for(i = 0; i < nr; i++) {
		void * adr;
		long b_size;
		loff_t offset;
		struct buffer_head * bh = bhs[i];

		if(!bh)
			continue;
		
		set_bit(BH_Req, &bh->b_state);

#if 0
		/* avoid old broken races... */
		if(test_and_set_bit(BH_Lock, &bh->b_state))
			continue;
#else
		/* Uhhuh.. Nasty dead-lock possible here.. */
		if (buffer_locked(bh))
			continue;
		/* Maybe the above fixes it, and maybe it doesn't boot. Life is interesting */
		lock_buffer(bh);
#endif

		if(!dev->default_source)
			dev->default_source = new_io_source(dev);
		
		if(!rw) {
			if(buffer_uptodate(bh)) {
				unlock_buffer(bh);
				continue;
			}
		} else {
			if(!buffer_dirty(bh)) {
				unlock_buffer(bh);
				continue;
			}
		}
		mark_buffer_clean(bh);
		/* test-and-clear would be better to avoid races... */
		
		adr = bh->b_data;
		b_size = bh->b_size;
#ifdef DEBUG
		if(b_size > BLOCK_SIZE || b_size < 512)
			printk("bad b_size=%ld\n", b_size);
#endif
		offset = ((loff_t)bh->b_blocknr) * b_size;
#ifdef DEBUG
		if(offset > dev->hd->max_size)
			printk("bh=%p bad blocknr=%lux offset=%ld\n", bh, bh->b_blocknr, (long)offset);
#endif
		
		bh->b_rdev = bh->b_dev;
		bh->b_rsector = bh->b_blocknr * (b_size >> 9);

		for(;;) {
			long len;
			req[reqs] = req_alloc();
			len = make_blocks(adr, b_size, offset, dev, req[reqs]);
			if(!len) {
				printk("new_ll_rw_block: bad request size\n");
				continue;
			}
			b_size -= len;
			adr += len;
			offset += len;
			
			req[reqs]->operation = rw;
			req[reqs]->status.data = bh;
			req[reqs]->status.callback = bh_handler;
			req[reqs]->prio = prio_foreground;
			
			reqs++;
			if(!b_size)
				break;
			panic("current interface code cannot handle splitted requests");
		}
	}
	add_requests(dev->default_source, req, reqs);
}
