#ifndef _ASMsparc_SIGCONTEXT_H
#define _ASMsparc_SIGCONTEXT_H

/* This is what SunOS does, so shall I. */

struct sigcontext_struct {
	unsigned long sigc_onstack;      /* state to restore */
	unsigned long sigc_mask;         /* sigmask to restore */
	unsigned long sigc_sp;           /* stack pointer */
	unsigned long sigc_pc;           /* program counter */
	unsigned long sigc_npc;          /* next program counter */
	unsigned long sigc_psr;          /* for condition codes etc */
	unsigned long sigc_g1;           /* XXX must guarentee this? XXX */
	unsigned long sigc_o0;           /* XXX this too? XXX */
	unsigned long sigc_oswins;       /* outstanding windows */
	char *sigc_spbuf[8];             /* stack ptrs for each regwin buf */
	unsigned long sigc_wbuf[8];      /* Windows to restore after signal */
};

#endif
