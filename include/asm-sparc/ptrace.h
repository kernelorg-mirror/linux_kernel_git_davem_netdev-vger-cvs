#ifndef _SPARC_PTRACE_H
#define _SPARC_PTRACE_H

#include <asm/psr.h>

/* I have not looked enough into how this should be done. Without playing
 * lots of tricks to optimize I think we need to save the whole register
 * window frame plus the floating-point registers. We'll see...
 */

/* This struct defines the way the registers are stored on the 
 * stack during a system call.
 *
 * I'm beginning to get terribly confused as to how to do this completely.
 * As such, I'm going to be completely anal and save much more than I
 * need to.  The Sparc stack looks like this when we throw the pt_regs
 * onto it.
 *
 * First, there must always be 64 bytes to which it is safe to
 * throw the current register window to at %sp.  Fill/spill handlers
 * depend on this being the case.  This is 'struct reg_window'
 *
 * %sp                       --  %l0 -> %l7
 * %sp+0x20                  --  %i0 -> %i7
 *
 * The rest of this part of the frame is assumed to be set up in a
 * certain way by SunOS and Solaris binaries.  An accurate picture
 * of this whole conglomeration can be found in 'struct sparc_stackf'
 *
 * %sp+0x40                  --  struct return ptr (XXX ugh??? XXX)
 * %sp+0x44                  --  extra arg dump area (6 words)
 * %sp+0x5c                  --  extra extra args, variable length
 *                           --  usually only 1 word in kernel mode
 *
 * Next for a system call, or any other instance where we need a
 * pt_regs stored on the stack, we allocate an extra 80 bytes.
 *
 * %sp+0x60                  --  %psr, %pc, %npc, %y
 * %sp+0x70                  --  %wim, %g1 -> %g7  (%g0 is magic)
 * %sp+0x90                  --  %i0 -> %i7
 *
 * Since we have an extra slot for %g0 (reads always return zero
 * and writes have no effect) we throw %wim there to save space.
 * Note that I'm ignoring floating point registers at this time.
 * I'll probably make a save area ptr in task_struct.tss and only
 * have to worry about it if a process actually uses the FPU.
 *
 * As a special case, for the context switch stack we have a
 * slightly different setup.
 *
 * %sp                       -- sparc_stackf   (as before)
 * %sp+0x60                  -- %psr, %pc, %y, %wim
 */

#ifndef __ASSEMBLY__

struct pt_regs {
	unsigned long psr;   /* for condition codes */
	unsigned long pc;    /* current and next program counter */
	unsigned long npc;
	unsigned long y;
	/* not sure yet whether all regs are necessary
	 * but this is how it is traditionally done on the sparc.
	 * %wim get's put in the %g0 slot at times to make things
	 * easier.
	 */
	unsigned long u_regs[16]; /* globals and ins */
};

/* Handy macros for the u_regs[] array entries.. */
#define UREG_G0        0
#define UREG_G1        1
#define UREG_G2        2
#define UREG_G3        3
#define UREG_G4        4
#define UREG_G5        5
#define UREG_G6        6
#define UREG_G7        7
#define UREG_I0        8
#define UREG_I1        9
#define UREG_I2        10
#define UREG_I3        11
#define UREG_I4        12
#define UREG_I5        13
#define UREG_I6        14
#define UREG_I7        15

#define UREG_WIM       UREG_G0
#define UREG_FP        UREG_I6
#define UREG_RETPC     UREG_I7

/* A register window */
struct reg_window {
	unsigned long locals[8];  /* This windows locals */
	unsigned long ins[8];     /* This windows ins */
};


/* A Sparc stack frame */
struct sparc_stackf {
	unsigned long locals[8];  /* Same as above */
        unsigned long ins[6];     /* Same as above sans %sp and return %pc */
	struct sparc_stackf *fp;  /* Ptr to previous windows frame, is %i6 */
	unsigned long callers_pc; /* Return program counter, is %i7 */
	char *fpret;              /* XXX Frame Pointer return ptr XXX */
	unsigned long xargs[6];   /* Argument dump area, gcc seems to use this */
	unsigned long xxargs[1];  /* Further arg dump area, sized as needed */
};	

/* switch_stack is a degenerate case of sparc_stackf + minimal pt_regs */
struct switch_stack {
	unsigned long locals[8];
	unsigned long ins[6];
	struct sparc_stackf *fp;
	unsigned long callers_pc;
	char *fpret;
	unsigned long xargs[6];
	unsigned long xxargs[1];

	unsigned long psr;
	unsigned long pc;
	unsigned long y;
	unsigned long wim;
};

#define TRACEREG_SZ   sizeof(struct pt_regs)
#define STACKFRAME_SZ sizeof(struct sparc_stackf)
#define REGWIN_SZ     sizeof(struct reg_window)
#define SWSTACK_SZ    sizeof(struct switch_stack)

#ifdef __KERNEL__
/* if previous supervisor is 0, came from user */
#define user_mode(regs) (!((regs)->psr & PSR_PS))
extern void show_regs(struct pt_regs *);
#endif

#else /* __ASSEMBLY__ */
/* Change these if you dork with above structures */
#define TRACEREG_SZ       0x50   /* 80 bytes */
#define STACKFRAME_SZ     0x60   /* 96 bytes, a C-stack basically */
#define REGWIN_SZ         0x40   /* 64 bytes, one window save area */
#define SWSTACK_SZ        0x70   /* 112 bytes */
#endif

/* Trap entry code in entry.S needs the offsets into task_struct
 * to get at the thread_struct goodies during window craziness.
 *
 * NOTE: We need to keep these values under 0x3ff in order to do
 *       efficient load/stores in the window fill/spill handlers.
 *       See TRAP_WIN_CLEAN in entry.S for details.
 */

/* First generic task_struct offsets. */
#define TASK_STATE        0x000
#define TASK_PRIORITY	  0x008
#define TASK_SIGNAL	  0x00c
#define TASK_BLOCKED	  0x010
#define TASK_FLAGS	  0x014
#define TASK_SAVED_KSTACK 0x1d4
#define TASK_KSTACK_PG    0x1d8

/* Members of the tss part of task_struct offset from start
 * of task_struct.
 */
#define THREAD_UMASK      0x354
#define THREAD_W_SAVED    0x358
#define THREAD_KSP        0x35c
#define THREAD_WTEST      0x360
#define THREAD_SADDR      0x364
#define THREAD_SDESC      0x368
#define THREAD_TSS_FLAGS  0x36c
#define THREAD_REG_WINDOW 0x370
#define THREAD_STACK_PTRS 0x570
#define THREAD_PGD_PTR    0x590
#define THREAD_CONTEXT    0x594
#define THREAD_FLOAT_REGS 0x598
#define THREAD_FSR        0x698

/* UGH, these really do not belong here. */
#define TSS_FLAGS_CLEANWINS  0x00000001 /* Clean all windows given to this process. */
#define TSS_FLAGS_AST        0x80000000 /* More VAX compatability crap. */

/* More fun offset macros. These are for pt_regs. */
#define PT_PSR    0x0
#define PT_PC     0x4
#define PT_NPC    0x8
#define PT_Y      0xc
#define PT_G0     0x10   /* For consistancy... */
#define PT_WIM    PT_G0  /* Real usage */
#define PT_G1     0x14
#define PT_G2     0x18
#define PT_G3     0x1c
#define PT_G4     0x20
#define PT_G5     0x24
#define PT_G6     0x28
#define PT_G7     0x2c
#define PT_I0     0x30
#define PT_I1     0x34
#define PT_I2     0x38
#define PT_I3     0x3c
#define PT_I4     0x40
#define PT_I5     0x44
#define PT_I6     0x48
#define PT_FP     PT_I6
#define PT_I7     0x4c

/* Switch_stack offsets */
#define SS_PSR    0x00
#define SS_PC     0x04
#define SS_Y      0x08
#define SS_WIM    0x0c

/* Reg_window offsets */
#define RW_L0     0x00
#define RW_L1     0x04
#define RW_L2     0x08
#define RW_L3     0x0c
#define RW_L4     0x10
#define RW_L5     0x14
#define RW_L6     0x18
#define RW_L7     0x1c
#define RW_I0     0x20
#define RW_I1     0x24
#define RW_I2     0x28
#define RW_I3     0x2c
#define RW_I4     0x30
#define RW_I5     0x34
#define RW_I6     0x38
#define RW_I7     0x3c

/* Stack_frame offsets */
#define SF_L0     0x00    /* Locals */
#define SF_L1     0x04
#define SF_L2     0x08
#define SF_L3     0x0c
#define SF_L4     0x10
#define SF_L5     0x14
#define SF_L6     0x18
#define SF_L7     0x1c
#define SF_I0     0x20    /* Ins */
#define SF_I1     0x24
#define SF_I2     0x28
#define SF_I3     0x2c
#define SF_I4     0x30
#define SF_I5     0x34
#define SF_FP     0x38    /* Frame Pointer */
#define SF_PC     0x3c    /* Return Program Counter */
#define SF_RETP   0x40    /* XXX magic Sparc ABI thing XXX */
#define SF_XARG0  0x44    /* Extra Argument Dump Area */
#define SF_XARG1  0x48
#define SF_XARG2  0x4c
#define SF_XARG3  0x50
#define SF_XARG4  0x54
#define SF_XARG5  0x58
#define SF_XXARG  0x5c    /* And then some more... */

#endif /* !(_SPARC_PTRACE_H) */
