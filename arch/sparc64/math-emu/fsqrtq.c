#include "soft-fp.h"
#include "quad.h"

int FSQRTQ(unsigned long *rd, void *rs2)
{
	printk ("fsqrtq is not yet emulated\n");
	rd[0] = 0x7fff0fffffffffffUL;
	rd[1] = 0xffffffffffffffffUL; /* Signaling NaN */
	return 1;
}
