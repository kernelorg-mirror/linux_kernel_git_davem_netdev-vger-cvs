/* kgdb.h: Defines and declarations for serial line source level
 *         remote debugging of the Linux kernel using gdb.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */
#ifndef _SPARC_KGDB_H
#define _SPARC_KGDB_H

#ifndef __ASSEMBLY__
/* To init the kgdb engine. */
extern void set_debug_traps(void);

/* To enter the debugger explicitly. */
extern void breakpoint(void);

/* For convenience we define the format of a kgdb trap breakpoint
 * frame here also.
 */
struct kgdb_frame {
	unsigned long globals[8];
	unsigned long outs[8];
	unsigned long ins[8];
	unsigned long fpregs[32];
	unsigned long y;
	unsigned long psr;
	unsigned long wim;
	unsigned long tbr;
	unsigned long pc;
	unsigned long npc;
	unsigned long fpsr;
	unsigned long cpsr;
};
#endif /* !(__ASSEMBLY__) */

/* Macros for assembly usage of the kgdb breakpoint frame. */
#define KGDB_G0     0x000
#define KGDB_G1     0x004
#define KGDB_G2     0x008
#define KGDB_G4     0x010
#define KGDB_G6     0x018
#define KGDB_O0     0x020
#define KGDB_O2     0x028
#define KGDB_O4     0x030
#define KGDB_O6     0x038
#define KGDB_I0     0x040
#define KGDB_I2     0x048
#define KGDB_I4     0x050
#define KGDB_I6     0x058
#define KGDB_F0     0x060
#define KGDB_F2     0x068
#define KGDB_F4     0x070
#define KGDB_F6     0x078
#define KGDB_F8     0x080
#define KGDB_F10    0x088
#define KGDB_F12    0x090
#define KGDB_F14    0x098
#define KGDB_F16    0x0a0
#define KGDB_F18    0x0b8
#define KGDB_F20    0x0c0
#define KGDB_F22    0x0c8
#define KGDB_F24    0x0d0
#define KGDB_F26    0x0d8
#define KGDB_F28    0x0e0
#define KGDB_F30    0x0e8
#define KGDB_Y      0x0f0
#define KGDB_PSR    0x0f4
#define KGDB_WIM    0x0f8
#define KGDB_TBR    0x0fc
#define KGDB_PC     0x100
#define KGDB_NPC    0x104
#define KGDB_FPSR   0x108
#define KGDB_CPSR   0x10c

#define SAVE_KGDB_GLOBALS(reg) \
        std     %g0, [%reg + STACKFRAME_SZ + KGDB_G0]; \
        std     %g2, [%reg + STACKFRAME_SZ + KGDB_G2]; \
        std     %g4, [%reg + STACKFRAME_SZ + KGDB_G4]; \
        std     %g6, [%reg + STACKFRAME_SZ + KGDB_G6];

#define SAVE_KGDB_INS(reg) \
        std     %i0, [%reg + STACKFRAME_SZ + KGDB_I0]; \
        std     %i2, [%reg + STACKFRAME_SZ + KGDB_I2]; \
        std     %i4, [%reg + STACKFRAME_SZ + KGDB_I4]; \
        std     %i6, [%reg + STACKFRAME_SZ + KGDB_I6];

#define SAVE_KGDB_FPREGS(reg) \
        std     %f0, [%reg + STACKFRAME_SZ + KGDB_F0]; \
        std     %f2, [%reg + STACKFRAME_SZ + KGDB_F2]; \
        std     %f4, [%reg + STACKFRAME_SZ + KGDB_F4]; \
        std     %f6, [%reg + STACKFRAME_SZ + KGDB_F6]; \
        std     %f8, [%reg + STACKFRAME_SZ + KGDB_F8]; \
        std     %f10, [%reg + STACKFRAME_SZ + KGDB_F10]; \
        std     %f12, [%reg + STACKFRAME_SZ + KGDB_F12]; \
        std     %f14, [%reg + STACKFRAME_SZ + KGDB_F14]; \
        std     %f16, [%reg + STACKFRAME_SZ + KGDB_F16]; \
        std     %f18, [%reg + STACKFRAME_SZ + KGDB_F18]; \
        std     %f20, [%reg + STACKFRAME_SZ + KGDB_F20]; \
        std     %f22, [%reg + STACKFRAME_SZ + KGDB_F22]; \
        std     %f24, [%reg + STACKFRAME_SZ + KGDB_F24]; \
        std     %f26, [%reg + STACKFRAME_SZ + KGDB_F26]; \
        std     %f28, [%reg + STACKFRAME_SZ + KGDB_F28]; \
        std     %f30, [%reg + STACKFRAME_SZ + KGDB_F30]; \

#define SAVE_KGDB_SREGS(reg, reg_y, reg_psr, reg_wim, reg_tbr, reg_pc, reg_npc) \
        st      %reg_y, [%reg + STACKFRAME_SZ + KGDB_Y]; \
        st      %reg_psr, [%reg + STACKFRAME_SZ + KGDB_PSR]; \
        st      %reg_wim, [%reg + STACKFRAME_SZ + KGDB_WIM]; \
        st      %reg_tbr, [%reg + STACKFRAME_SZ + KGDB_TBR]; \
        st      %reg_pc, [%reg + STACKFRAME_SZ + KGDB_PC]; \
        st      %reg_npc, [%reg + STACKFRAME_SZ + KGDB_NPC];

#define LOAD_KGDB_GLOBALS(reg) \
        ld      [%sp + STACKFRAME_SZ + KGDB_G1], %g1; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_G2], %g2; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_G4], %g4; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_G6], %g6;

#define LOAD_KGDB_INS(reg) \
        ldd     [%sp + STACKFRAME_SZ + KGDB_I0], %i0; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_I2], %i2; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_I4], %i4; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_I6], %i6;

#define LOAD_KGDB_SREGS(reg, reg_y_and_psr, reg_pc_and_npc) \
        ldd     [%sp + STACKFRAME_SZ + KGDB_Y], %reg_y_and_psr; \
        ldd     [%sp + STACKFRAME_SZ + KGDB_PC], %reg_pc_and_npc;

#endif /* !(_SPARC_KGDB_H) */
