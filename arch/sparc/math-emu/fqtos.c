#include "soft-fp.h"
#include "quad.h"
#include "single.h"

int FQTOS(void *rd, void *rs2)
{
	FP_DECL_Q(A); FP_DECL_S(R);
	printk("FQTOS\n");
	
	FP_UNPACK_Q(A, rs2);
	FP_CONV(S,Q,1,4,R,A); /* 1,2 on 64bit */
	FP_PACK_S(rd, R);
	return 1;
}
