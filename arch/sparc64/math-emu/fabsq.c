#include "soft-fp.h"
#include "quad.h"

int FABSQ(void *rd, void *rs2)
{
	FP_DECL_Q(A); FP_DECL_Q(R);

	__FP_UNPACK_Q(A, rs2);
	_FP_FRAC_COPY_2(R, A);
	R_c = A_c;
	R_e = A_e;
	R_s = 0;
	__FP_PACK_Q(rd, R);
	return 1;
}
