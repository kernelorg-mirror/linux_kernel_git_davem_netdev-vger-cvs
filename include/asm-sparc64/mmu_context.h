/* $Id: mmu_context.h,v 1.6 1997-04-01 09:34:38 davem Exp $ */
#ifndef __SPARC64_MMU_CONTEXT_H
#define __SPARC64_MMU_CONTEXT_H

#include <asm/system.h>
#include <asm/spitfire.h>

#define NO_CONTEXT     0

#ifndef __ASSEMBLY__

/* Initialize the context related info for a new mm_struct
 * instance.
 */
#define init_new_context(mm)	((mm)->context = NO_CONTEXT)

#define destroy_context(mm)	do { } while(0)

extern __inline__ void get_mmu_context(struct task_struct *tsk)
{

	if(!(tsk->tss.flags & SPARC_FLAG_KTHREAD) &&
	   !(tsk->flags & PF_EXITING)) {
		struct mm_struct *mm = tsk->mm;
		static int i = 1; /* Just wanna get it to work. -DaveM */

		if(mm->context == NO_CONTEXT)
			mm->context = i++;

		/* Get current set of user windows out of the cpu. */
		flushw_user();

		/* Jump into new ASN. */
		spitfire_set_secondary_context(mm->context);
	}
}

#endif /* !(__ASSEMBLY__) */

#endif /* !(__SPARC64_MMU_CONTEXT_H) */
