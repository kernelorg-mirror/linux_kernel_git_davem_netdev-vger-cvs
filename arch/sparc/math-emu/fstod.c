#include "soft-fp.h"
#include "double.h"
#include "single.h"

int FSTOD(void *rd, void *rs2)
{
	FP_DECL_S(A); FP_DECL_D(R);
	printk("FSTOD\n");

	FP_UNPACK_S(A, rs2);
	FP_CONV(D,S,2,1,R,A); /* 1,1 on 64bit */
	FP_PACK_D(rd, R);
	return 1;
}
