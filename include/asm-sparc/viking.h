/* viking.h:  Defines specific to the TI Viking MBUS module.
 *            This is SRMMU stuff.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */
#ifndef _SPARC_VIKING_H
#define _SPARC_VIKING_H

/* Bits in the SRMMU control register, specifically in the SysControl
 * field.
 */
#define VIKING_DCENABLE     0x00000100   /* Enable data cache */
#define VIKING_ICENABLE     0x00000200   /* Enable instruction cache */
#define VIKING_SBENABLE     0x00000400   /* Enable store buffer */
#define VIKING_MMODE        0x00000800   /* MBUS mode */
#define VIKING_PCENABLE     0x00001000   /* Enable parity checking */
/* Boot mode, 0 at boot-time, 1 after prom initializes the MMU. */
#define VIKING_BMODE        0x00002000   
#define VIKING_SPENABLE     0x00004000   /* Enable bus cache snooping */
/* The deal with this AC bit is that if you are going to modify the
 * contents of physical ram using the MMU bypass, you had better set
 * this bit or things will get unsynchronized.  This is only applicable
 * if an E-cache (ie. a PAC) is around and the Viking is not in MBUS mode.
 */
#define VIKING_ACENABLE     0x00008000   /* Enable alternate caching */
#define VIKING_TCENABLE     0x00010000   /* Enable table-walks to be cached */
#define VIKING_DPENABLE     0x00040000   /* Enable the data prefetcher */

#endif
