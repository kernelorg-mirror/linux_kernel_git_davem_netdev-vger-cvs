/*
 *  linux/arch/m68k/hp300/config.c
 *
 *  Copyright (C) 1998 Philip Blundell <philb@gnu.org>
 *
 *  This file contains the HP300-specific initialisation code.  It gets
 *  called by setup.c.
 */

#include <linux/config.h>
#include <linux/types.h>
#include <linux/mm.h>
#include <linux/kd.h>
#include <linux/tty.h>
#include <linux/console.h>
#include <linux/interrupt.h>
#include <linux/init.h>
#include <asm/machdep.h>
#include <asm/blinken.h>
#include <asm/io.h>                               /* readb() and writeb() */
#include <asm/hwtest.h>                           /* hwreg_present() */
#include <linux/dio.h>  /* so we can scan the DIO bus for the serial port */
#include <linux/16c552.h>                         /* for our UART stuff */

#include "ints.h"
#include "time.h"

void hp_debug_init(void);

#ifdef CONFIG_HEARTBEAT
static void hp300_pulse(int x)
{
   if (x)
      blinken_leds(0xfe);
   else
      blinken_leds(0xff);
}
#endif

static int hp300_keyb_init(void)
{
  return 0;
}

static int hp300_kbdrate(struct kbd_repeat *k)
{
  return 0;
}

static void hp300_kbd_leds(unsigned int leds)
{
}

__initfunc(void config_hp300(void))
{
  hp_debug_init();                                /* serial console, essentially */

  mach_sched_init      = hp300_sched_init;
  mach_keyb_init       = hp300_keyb_init;
  mach_kbdrate         = hp300_kbdrate;
  mach_kbd_leds        = hp300_kbd_leds;
  mach_init_IRQ        = hp300_init_IRQ;
  mach_request_irq     = hp300_request_irq;
  mach_free_irq        = hp300_free_irq;
#if 0
  mach_get_model       = hp300_get_model;
  mach_get_irq_list    = hp300_get_irq_list;
#endif
  mach_gettimeoffset   = hp300_gettimeoffset;
#if 0
  mach_gettod          = hp300_gettod;
  mach_reset           = hp300_reset;
#endif
#ifdef CONFIG_HEARTBEAT
  mach_heartbeat       = hp300_pulse;
#endif
  conswitchp	       = &fb_con;
  mach_max_dma_address = 0xffffffff;

}

/* If we're using a serial console, we have to provide some quick-and-dirty
 * routines to talk to the serial port so we can talk to it before the
 * genuine serial driver has been initialised...
 * How much should be #ifdef CONFIG_SERIAL_CONSOLE?
 */
/* these bits duplicate stuff in drivers/char/ser_hpdca.[ch] */
#define DCABRD(x) (153600 / (x))
static int baud_table[16] = 
{ 0, DCABRD(50), DCABRD(75), DCABRD(110), DCABRD(134), DCABRD(150), DCABRD(200), DCABRD(300),
  DCABRD(600), DCABRD(1200), DCABRD(1800), DCABRD(2400), DCABRD(4800), DCABRD(9600),
  DCABRD(19200), DCABRD(38400)
};

static struct uart_16c550 *uart = 0;

static inline void hpdca_out(char c)
{
   u_char stat;
   int timo;
      
   timo = 50000;
   while (!(uart->LSR & THRE) && --timo)
      barrier();
   uart->THR = c;
   timo = 1500000;
   while (!(uart->LSR & THRE) && --timo)          /* wait for Tx to complete */
      barrier();
   stat = uart->IIR;                             /* ack any generated interrupts */
}


void hpdca_serial_console_write(struct console*co, const char *str,
                                        unsigned int count)
{
    while (count--) {
    	if (*str == '\n')
    	    hpdca_out('\r');
    	hpdca_out(*str++);
    }
}

#ifdef CONFIG_SERIAL_CONSOLE
int hpdca_serial_console_wait_key(struct console *co)
{
   u_char stat;
   
   while(!(uart->LSR & DR))
      barrier();
   stat = uart->IIR;                              /* clear any generated ints */
   return(uart->RBR);
}

static struct console hpdca_console_driver = {
	"debug",
	hpdca_serial_console_write,
	NULL, /* read */
	NULL, /* device */
	hpdca_serial_console_wait_key,
	NULL, /* unblank */
	NULL, /* setup */
	CON_PRINTBUFFER,
	-1,
	0,
	NULL
};
#endif /* CONFIG_SERIAL_CONSOLE */

#ifndef CONFIG_SERIAL_CONSOLE
__initfunc(static int hpdca_init_serial_console( int cflag ))
#else
int hpdca_init_serial_console(int cflag)
#endif
{
    /* here cflag encodes rqd baud rate, parity, etc */
   int baud = cflag & CBAUD;
   int ctrl = 0;
   int div, scode;
   u_char stat;
   int dly;
      
   switch (cflag & CSIZE)
   {
      case CS5:
         ctrl = data_5bit;
         break;
      case CS6:
         ctrl = data_6bit;
         break;
      case CS7:
         ctrl = data_7bit;
         break;
      case CS8:
         ctrl = data_8bit;
         break;
   }
   
   ctrl |= ((cflag & PARENB) ? ((cflag & PARODD) ? 0x8 : 0x18) : 0x00);

   if (baud < B1200 || baud > B38400) 
      baud = B9600;  /* sensible default for unimplemented rates */
   
   div = baud_table[baud];

   /* Unfortunately we have to do a complete scan of the DIO bus in 
    * order to locate the serial port...
    */
   for (scode = 0; scode < DIO_SCMAX; ++scode)
   {
      u_char *va;
      u_char id;
      
      /* skip the hole and the internal HPIB controller */
      if (DIO_SCINHOLE(scode) || DIO_ISIHPIB(scode))
         continue;

      va = dio_scodetoviraddr(scode);
      if (!va)
         continue;

      if (!hwreg_present(va + DIO_IDOFF))         /* nothing there */
         continue;

      id = DIO_ID(va);                            /* get the ID byte */

      if (id != DIO_ID_DCA0 && id != DIO_ID_DCA0REM 
          && id != DIO_ID_DCA1 && id != DIO_ID_DCA1REM)
         continue;

      printk("Console is HP DCA at select code %d\n", scode);
      /* OK, this is the DCA, set it up */
      writeb(0xff, va);                           /* DCA reset */
      /* should udelay(100) here */
      for(dly = 0; dly < 10000; dly++)
         barrier();                               /* defeat GCC optimisation! */
      
      uart = (struct uart_16c550 *)(va+16);       /* offset of the UART on the board */
      break;
   }
   
   if (!uart)                                     /* no DCA detected, abort */
      return 0;

   uart->IER = 0;                                 /* disable interrupts */
   uart->MCR = OUT2;                              /* master interrupt enable */
   uart->LCR = (ctrl | DLAB);                     /* usual messing around to set divisor */
   uart->DLM = ((div >> 8) & 0xff);
   uart->DLL = (div & 0xff);
   uart->LCR = ctrl;
   for(dly = 0; dly < 10000; dly++)
      barrier();                                  /* defeat GCC optimisation! */
   stat = uart->IIR;                              /* ack any interrupts raised */
   return 1;                                      /* success */
}

__initfunc(void hp_debug_init(void))
{
#ifdef CONFIG_SERIAL_CONSOLE
	/* Try to initialise the DCA serial port */
	if (hpdca_init_serial_console(B9600 | CS8))
           register_console(&hpdca_console_driver);
#endif /* CONFIG_SERIAL_CONSOLE */
}
	
