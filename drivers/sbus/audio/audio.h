/*
 * drivers/sbus/audio/audio.h
 *
 * Sparc Audio Midlayer
 * Copyright (C) 1996 Thomas K. Dyas (tdyas@noc.rutgers.edu)
 */

#ifndef _AUDIO_H_
#define _AUDIO_H_

#ifdef __KERNEL__

#include <linux/types.h>
#include <linux/fs.h>
#include <linux/wait.h>


#define NR_SPARCAUDIO_DRIVERS 1


/* Bounce buffers are preallocated and used as needed. */

#define NR_SPARCAUDIO_BUFFERS 32

struct sparcaudio_buffer
{
  __u8 *current;
  __u32 size;
  __u32 remaining;
  __u8 data[PAGE_SIZE - sizeof(__u8 *) - 2*sizeof(__u32)];
};


struct sparcaudio_driver
{
  const char * d_name;
  struct sparcaudio_operations *d_op;
  int d_busy;
  void *d_private;

  /* Bounce buffer information. */
  struct sparcaudio_buffer **d_buffers;
  int d_num_buffers;
  int d_buf_head;
  int d_buf_tail;
  int d_buf_active;
  struct wait_queue *d_free_space, d_output_done;
};

struct sparcaudio_operations
{
  int (*open)(struct inode *, struct file *, struct sparcaudio_driver *);
  void (*release)(struct inode *, struct file *, struct sparcaudio_driver *);
  int (*ioctl)(struct inode *, struct file *, unsigned int, unsigned long,
		struct sparcaudio_driver *);

  /* Ask driver to begin playing a buffer. */
  int (*start_output)(struct sparcaudio_driver *, struct sparcaudio_buffer *);

  /* Ask driver to stop playing a buffer. */
  int (*stop_output)(struct sparcaudio_driver *);

  /* Set and get the audio encoding method. */
  int (*set_encoding)(int encoding);
  int (*get_encoding)(void);

  /* Set and get the audio sampling rate (samples per second). */
  int (*set_sampling_rate)(int sampling_rate);
  int (*get_sampling_rate)(void);

  /* Set and get the audio output port. */
  int (*set_output_port)(int output_port);
  int (*get_output_port)(void);

  /* Set and get the audio input port. */
  int (*set_input_port)(int input_port);
  int (*get_input_port)(void);

};

extern int register_sparcaudio_driver(struct sparcaudio_driver *);
extern int unregister_sparcaudio_driver(struct sparcaudio_driver *);

#endif

#endif
