#include <linux/kernel.h>

int FNEGS(unsigned long *rd, unsigned long *rs2)
{
	printk("FNEGS\n");
 	/* just set the sign bit */
	rd[0] = rs2[0] ^ 0x80000000UL;
	return 1;
}
                