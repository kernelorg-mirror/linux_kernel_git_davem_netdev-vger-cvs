/* not needed in optimised version 
 * #include "soft-fp.h"
 * #include "quad.h"
 */
#include <linux/kernel.h>      /* for printk() */
 
int FABSS(unsigned long *rd, unsigned long *rs2)
{
	printk("FABSS\n");
	/* Clear the sign bit (high bit of word 0) */
	rd[0] = rs2[0] & 0x7fffffffUL;
	return 1;
}
