#ifndef _ASMSPARC_SIGNAL_H
#define _ASMSPARC_SIGNAL_H

/* On the Sparc the signal handlers get passed a 'sub-signal' code
 * which we document here.
 */

typedef unsigned long sigset_t;		/* at least 32 bits */

#define _NSIG             32
#define NSIG		_NSIG

#define SIGHUP		 1
#define SIGINT		 2
#define SIGQUIT		 3
#define SIGILL		 4
        /* Sub-SIGILL codes */
#define    SUBSIG_STACK       0
#define    SUBSIG_ILLINST     2
#define    SUBSIG_PRIVINST    3
#define    SUBSIG_BADTRAP(t)  (0x80 + (n))

#define SIGTRAP		 5
#define SIGABRT		 6
#define SIGIOT		 6

#define SIGEMT           7       /* XXX SunOS: EMT instruction XXX */
        /* Sub-SIGEMT codes */
#define    SUBSIG_TAG    10      /* Tag overflow */

#define SIGFPE		 8
        /* Sub_SIGFPE codes */
#define    SUBSIG_FPDISABLED     0x400 /* FPU disabled trap */
#define    SUBSIG_FPERROR        0x404 /* FPU (generic) exception */
#define    SUBSIG_FPINTOVFL      0x001 /* Integer Overflow */
#define    SUBSIG_FPSTSIG        0x002 /* XXX mysterious XXX */
#define    SUBSIG_IDIVZERO       0x014 /* Integer div by zero */
#define    SUBSIG_FPINEXACT      0x0c4 /* FP Inexact result */
#define    SUBSIG_FPDIVZERO      0x0c8 /* FP Divide by Zero */
#define    SUBSIG_FPUNFLOW       0x0cc /* FP Underflow */
#define    SUBSIG_FPOPERROR      0x0d0 /* FP Operand is bogus */
#define    SUBSIG_FPOVFLOW       0x0d4 /* FP Overflow */


#define SIGKILL		 9
#define SIGBUS          10       /* SunOS: Bus error */
        /* Sub_SIGBUS codes */
#define    SUBSIG_BUSTIMEOUT    1
#define    SUBSIG_ALIGNMENT     2
#define    SUBSIG_MISCERROR     5 /* XXX mysterious XXX */

#define SIGSEGV		11
        /* Sub_SIGSEGV codes */
#define    SUBSIG_NOMAPPING     3
#define    SUBSIG_PROTECTION    4
#define    SUBSIG_SEGERROR      5 /* XXX mysterious XXX */

#define SIGSYS          12       /* SunOS: Bogon arg to sys-call */
#define SIGPIPE		13
#define SIGALRM		14
#define SIGTERM		15
#define SIGURG          16       /* SunOS: Urgent condition on I/O channel */

/* SunOS values which deviate from the Linux/i386 ones */
#define SIGSTOP		17
#define SIGTSTP		18
#define SIGCONT		19
#define SIGCHLD		20

#define SIGTTIN		21
#define SIGTTOU		22
#define SIGIO		23
#define SIGPOLL		SIGIO   /* SysV name for SIGIO */
#define SIGXCPU		24
#define SIGXFSZ		25
#define SIGVTALRM	26
#define SIGPROF		27
#define SIGWINCH	28
#define SIGLOST		29
#define SIGUSR1		30
#define SIGUSR2		31

#ifdef __KERNEL__
#include <asm/sigcontext.h>
#endif

/* A SunOS sigstack */
struct sigstack {
	char *stackp;
	int whee_onstack;
};

/* Sigvec flags */
#define SV_SSTACK    1     /* This signal handler should use sig-stack */
#define SV_INTR      2     /* Sig return should not restart system ??? */
#define SV_RESET     4     /* Set handler to SIG_DFL upon taken signal */
#define SV_IGNCHILD  8     /* Do not send SIGCHLD */

/*
 * sa_flags values: SA_STACK is not currently supported, but will allow the
 * usage of signal stacks by using the (now obsolete) sa_restorer field in
 * the sigaction structure as a stack pointer. This is now possible due to
 * the changes in signal handling. LBT 010493.
 * SA_INTERRUPT is a no-op, but left due to historical reasons. Use the
 * SA_RESTART flag to get restarting signals (which were the default long ago)
 */
#define SA_NOCLDSTOP	SV_IGNCHILD
#define SA_STACK	SV_SSTACK
#define SA_RESTART	SV_RESET
#define SA_INTERRUPT	SV_INTR
#define SA_NOMASK	0x10
#define SA_ONESHOT	0x20

#define SIG_BLOCK          0x00	/* for blocking signals */
#define SIG_UNBLOCK        0x40	/* for unblocking signals */
#define SIG_SETMASK        0x80	/* for setting the signal mask */

/* Type of a signal handler.  */
typedef void (*__sighandler_t)(int, int, struct sigcontext_struct *, char *);

#define SIG_DFL	((__sighandler_t)0)	/* default signal handling */
#define SIG_IGN	((__sighandler_t)1)	/* ignore signal */
#define SIG_ERR	((__sighandler_t)-1)	/* error return from signal */

struct sigaction {
	__sighandler_t sa_handler;
	sigset_t sa_mask;
	unsigned long sa_flags;
};

#endif
