/*
 * $Id: setup.c,v 1.6 1997/08/11 03:46:43 cort Exp $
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
 * Find out what kind of machine we're on
 */
unsigned long identify_machine(unsigned long arg)
{
#ifdef CONFIG_PMAC /* cheat for now - perhaps a check for of could tell us */
	_machine = _MACH_Pmac;
#endif
#ifdef CONFIG_PREP
	if (!strncmp(res.VitalProductData.PrintableModel,"IBM",3))
		_machine = _MACH_IBM;
	else
		_machine = _MACH_Motorola;
	if ( resptr )
		memcpy( &res, (void *)(resptr+KERNELBASE), sizeof(RESIDUAL) );
	else
		/* clearing bss probably clears this but... */
		memset( &res, sizeof(RESIDUAL), 0 );
#endif	
	return arg;
} 

__initfunc(unsigned long
bios32_init(unsigned long memory_start, unsigned long memory_end))
{
	return memory_start;
}

