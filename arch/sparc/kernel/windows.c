/* windows.c: Routines to deal with register window management
 *            at the C-code level.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/string.h>
#include <linux/mm.h>

/* Do save's until all user register windows are out of the cpu. */
void flush_user_windows(void)
{
	if(current->tss.uwinmask)
		flush_user_windows();
}

static inline void shift_window_buffer(int first_win, int last_win, struct thread_struct *tp)
{
	int i;

	for(i = first_win; i < last_win; i++) {
		tp->rwbuf_stkptrs[i] = tp->rwbuf_stkptrs[i+1];
		memcpy(&tp->reg_window[i], &tp->reg_window[i+1], sizeof(struct reg_window));
	}
}

/* Place as many of the user's current register windows 
 * on the stack that we can.  Even if the %sp is unaligned
 * we still copy the window there, the only case that we don't
 * succeed is if the %sp points to a bum mapping altogether.
 * setup_frame() and do_sigreturn() use this before shifting
 * the user stack around.  Future instruction and hardware
 * bug workaround routines will need this functionality as
 * well.
 */
void synchronize_user_stack(void)
{
	struct thread_struct *tp = &current->tss;
	int window;

	flush_user_windows();

	if(!tp->w_saved)
		return;

	/* Ok, there is some dirty work to do. */
	for(window = tp->w_saved - 1; window >= 0; window--) {
		unsigned long sp = tp->rwbuf_stkptrs[window];

		/* See if %sp is reasonable at all. */
		if(verify_area(VERIFY_WRITE, (char *) sp, sizeof(struct reg_window)))
			continue;

		/* Ok, let it rip. */
		memcpy((char *) sp, &tp->reg_window[window], sizeof(struct reg_window));
		shift_window_buffer(window, tp->w_saved - 1, tp);
		tp->w_saved--;
	}
}

/* Try to push the windows in a threads window buffer to the
 * user stack.  Unaligned %sp's are not allowed here.
 */

#define stack_is_bad(sp) \
  (((sp) & 7) || verify_area(VERIFY_WRITE, (char *) (sp), sizeof(struct reg_window)))

void try_to_clear_window_buffer(void)
{
	struct thread_struct *tp = &current->tss;
	int window;

	flush_user_windows();
	for(window = 0; window < tp->w_saved; window++) {
		unsigned long sp = tp->rwbuf_stkptrs[window];
		if(stack_is_bad(sp))
			do_exit(SIGILL);
		else
			memcpy((char *) sp, &tp->reg_window[window],
			       sizeof(struct reg_window));
	}
	tp->w_saved = 0;
}

/* Returning from the current trap to user mode requires a
 * grabbing of the stack at %sp right now before it can
 * succeed.
 */
void try_to_grab_rett_window(struct pt_regs *regs)
{
	struct thread_struct *tp = &current->tss;
	unsigned long sp = regs->u_regs[UREG_FP];

	if(stack_is_bad(sp))
		do_exit(SIGILL);
	memcpy(&tp->reg_window[0], (char *) sp, sizeof(struct reg_window));
}

/* A window underflow from user mode requires two register
 * windows to be checked, the one we will rett into and the
 * one behind that one.
 */
void try_to_grab_wuf_windows(struct pt_regs *regs)
{
	struct thread_struct *tp = &current->tss;
	unsigned long sp;

	try_to_grab_rett_window(regs);
	sp = tp->reg_window[0].ins[6];
	if(stack_is_bad(sp))
		do_exit(SIGILL);
	memcpy(&tp->reg_window[1], (char *) sp, sizeof(struct reg_window));
}
