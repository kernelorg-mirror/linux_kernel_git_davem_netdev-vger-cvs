#include "soft-fp.h"
#include "quad.h"

int FXTOQ(void *rd, void *rs2)
{
	FP_DECL_Q(R);
	unsigned long a = *(unsigned long *)rs2;

	FP_FROM_INT_Q(R, a, 64, unsigned long);
	__FP_PACK_Q(rd, R);
	return 1;
}
