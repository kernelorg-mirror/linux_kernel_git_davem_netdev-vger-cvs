/*
 * $Id: setup.c,v 1.8 1997/08/11 05:23:07 cort Exp $
 * Common prep/pmac boot and setup code.
 */

#include <linux/config.h>
#include <linux/string.h>
#include <linux/sched.h>
#include <linux/init.h>

#include <asm/residual.h>

/* copy of the residual data */
RESIDUAL res;
/* ptr to residual data from hw, must be initialized so not in bss (gets cleared )*/
unsigned long resptr = 0;
int _machine;

/*
 * Find out what kind of machine we're on and save any data we need
 * from the early boot process (devtree is copied on pmac by prom_init() )
 */
unsigned long identify_machine(unsigned long r3, unsigned long r4, unsigned long r5,
			       unsigned long r6, unsigned long r7)
{
	extern unsigned long initrd_start, initrd_end;
	extern char cmd_line[256];
#ifdef CONFIG_PMAC /* cheat for now - perhaps a check for OF could tell us */
	_machine = _MACH_Pmac;
#endif
#ifdef CONFIG_PREP
	if (!strncmp(res.VitalProductData.PrintableModel,"IBM",3))
		_machine = _MACH_IBM;
	else
		_machine = _MACH_Motorola;
	/* make a copy of residual data */
	if ( r3 )
		memcpy( (void *)&res,(void *)(r3+KERNELBASE), sizeof(RESIDUAL) );
	/* take care of initrd if we have one */
	if ( r4 )
	{
		initrd_start = r4 + KERNELBASE;
		initrd_end = r5 + KERNELBASE;
	}
	/* take care of cmd line */
	if ( r6 )
	{

		*(char *)(r7+KERNELBASE) = 0;
		strcpy(cmd_line, (char *)(r6+KERNELBASE));
	}
	cmd_line[0] = 0;
#endif	
	return r3;
} 

__initfunc(unsigned long
bios32_init(unsigned long memory_start, unsigned long memory_end))
{
	return memory_start;
}

