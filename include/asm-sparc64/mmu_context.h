/* $Id: mmu_context.h,v 1.2 1996-12-26 15:36:50 davem Exp $ */
#ifndef __SPARC64_MMU_CONTEXT_H
#define __SPARC64_MMU_CONTEXT_H

#define NO_CONTEXT     -1

/* Initialize the context related info for a new mm_struct
 * instance.
 */
#define init_new_context(mm) ((mm)->context = NO_CONTEXT)

extern void spitfire_get_new_context(struct mm_struct *mm);

extern __inline__ void get_mmu_context(struct task_struct *tsk)
{
	struct mm_struct *mm = tsk->mm;

	if(tsk->mm->context == NO_CONTEXT)
		spitfire_get_new_context(mm);

	/* Get current set of user windows out of the cpu. */
	__asm__ __volatile__("
		rdpr		%otherwin, %g1
1:
		rdpr		%otherwin, %g2
		brnz,pnt	%g2, 1b
		 save		%sp, %0, %sp
1:
		subcc		%g1, 1, %g1
		brne,pnt	%xcc, 1b
		 restore	%g0, %g0, %g0
	" : : "i" (-REGWIN_SZ)
	  : "g1", "g2");

	/* Jump into new ASN. */
	spitfire_set_primary_context(mm->context);
	spitfire_set_secondary_context(mm->context);
}

#endif /* !(__SPARC64_MMU_CONTEXT_H) */
