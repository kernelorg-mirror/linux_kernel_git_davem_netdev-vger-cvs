/* winmacro.h: Window loading-unloading macros.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */
/* Store the register window onto the 8-byte aligned area starting
 * at %reg.  It might be %sp, it might not, we don't care.
 */
#define STORE_WINDOW(reg) \
	std	%l0, [%reg + RW_L0]; \
	std	%l2, [%reg + RW_L2]; \
	std	%l4, [%reg + RW_L4]; \
	std	%l6, [%reg + RW_L6]; \
	std	%i0, [%reg + RW_I0]; \
	std	%i2, [%reg + RW_I2]; \
	std	%i4, [%reg + RW_I4]; \
	std	%i6, [%reg + RW_I6];

/* Load a register window from the area beginning at %reg. */
#define LOAD_WINDOW(reg) \
	ldd	[%reg + RW_L0], %l0; \
	ldd	[%reg + RW_L2], %l2; \
	ldd	[%reg + RW_L4], %l4; \
	ldd	[%reg + RW_L6], %l6; \
	ldd	[%reg + RW_I0], %i0; \
	ldd	[%reg + RW_I2], %i2; \
	ldd	[%reg + RW_I4], %i4; \
	ldd	[%reg + RW_I6], %i6;

/* Clean all window registers except %o6 and %o7. */
#define CLEAN_WINDOW \
        or      %g0, %g0, %l0; \
        or      %g0, %g0, %l1; \
        or      %g0, %g0, %l2; \
        or      %g0, %g0, %l3; \
        or      %g0, %g0, %l4; \
        or      %g0, %g0, %l5; \
        or      %g0, %g0, %l6; \
        or      %g0, %g0, %o0; \
        or      %g0, %g0, %o1; \
        or      %g0, %g0, %o2; \
        or      %g0, %g0, %o3; \
        or      %g0, %g0, %o4; \
        or      %g0, %g0, %o5;
