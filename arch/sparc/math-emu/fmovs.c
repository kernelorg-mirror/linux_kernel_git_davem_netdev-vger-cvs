#include <linux/kernel.h>
int FMOVS(unsigned long *rd, unsigned long *rs2)
{
	printk("FMOVS\n");
	rd[0] = rs2[0];
	return 0;
}
