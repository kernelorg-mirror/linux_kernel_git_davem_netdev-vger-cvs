#include "soft-fp.h"
#include "quad.h"

int FCMPQ(void *rd, void *rs2, void *rs1)
{
	FP_DECL_Q(A); FP_DECL_Q(B);
	long ret;
	unsigned long *fsr = rd;
	printk("FCMPQ\n");
	
	FP_UNPACK_Q(A, rs1);
	FP_UNPACK_Q(B, rs2);
	FP_CMP_Q(ret, B, A, 3);
	if (ret == -1)
		ret = 2;

	*fsr &= ~0xc00; 
	*fsr |= (ret << 10);
	return 1;
}
