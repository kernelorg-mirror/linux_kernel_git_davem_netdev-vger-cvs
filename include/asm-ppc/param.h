#ifndef _ASM_PPC_PARAM_H
#define _ASM_PPC_PARAM_H

#ifdef CONFIG_MBX
/* I hate doing this....but it's got to be here.  The MPC8xx can be
 * driven from a wide variety of frequencies.  On the MBX, the 32.768 kHz
 * crystal is used.   We can interrogate the VPD to determine this, but
 * unfortunately the kernel is not designed to handle this as a boot
 * variable.....so this is what we get.  This frequency divided by 4
 * becomes the time base for the variety of timers in the MPC8xx.
 * Since we can't get an exact 100 Hz timer, I had to bump it up to 128 Hz.
 * I found only one case, the mcd driver, that assumes HZ is 100 Hz (I
 * did not fix it because it is used for a simple time-out, and there was
 * nothing I could do about it anyway).   -- Dan
 */
#define HZ 128
#define TMBCLK_HZ 8192		/* Frequency of timebase clock */
#endif

#ifndef HZ
#define HZ 100
#endif

#define EXEC_PAGESIZE	4096

#ifndef NGROUPS
#define NGROUPS		32
#endif

#ifndef NOGROUP
#define NOGROUP		(-1)
#endif

#define MAXHOSTNAMELEN	64	/* max length of hostname */

#endif
