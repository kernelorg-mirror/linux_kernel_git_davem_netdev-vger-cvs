/* ptrace.c: Sparc process tracing support.
 *
 * Copyright (C) 1996 David S. Miller (davem@caipfs.rutgers.edu)
 *
 * Based upon code written by Ross Biro, Linus Torvalds, Bob Manson,
 * and David Mosberger.
 */

#include <linux/kernel.h>
#include <linux/sched.h>
#include <linux/mm.h>
#include <linux/errno.h>
#include <linux/ptrace.h>
#include <linux/user.h>

#include <asm/pgtable.h>
#include <asm/system.h>

/* change a pid into a task struct. */
static inline struct task_struct * get_task(int pid)
{
	int i;

	for (i = 1; i < NR_TASKS; i++) {
		if (task[i] != NULL && (task[i]->pid == pid))
			return task[i];
	}
	return NULL;
}

/*
 * This routine gets a long from any process space by following the page
 * tables. NOTE! You should check that the long isn't on a page boundary,
 * and that it is in the task area before calling this: this routine does
 * no checking.
 */
static unsigned long get_long(struct task_struct * tsk,
	struct vm_area_struct * vma, unsigned long addr)
{
	pgd_t * pgdir;
	pmd_t * pgmiddle;
	pte_t * pgtable;
	unsigned long page, retval;

	DBG(DBG_MEM_ALL, ("getting long at 0x%lx\n", addr));
repeat:
	pgdir = pgd_offset(vma->vm_mm, addr);
	if (pgd_none(*pgdir)) {
		do_no_page(tsk, vma, addr, 0);
		goto repeat;
	}
	if (pgd_bad(*pgdir)) {
		printk("ptrace: bad page directory %08lx\n", pgd_val(*pgdir));
		pgd_clear(pgdir);
		return 0;
	}
	pgmiddle = pmd_offset(pgdir, addr);
	if (pmd_none(*pgmiddle)) {
		do_no_page(tsk, vma, addr, 0);
		goto repeat;
	}
	if (pmd_bad(*pgmiddle)) {
		printk("ptrace: bad page middle %08lx\n", pmd_val(*pgmiddle));
		pmd_clear(pgmiddle);
		return 0;
	}
	pgtable = pte_offset(pgmiddle, addr);
	if (!pte_present(*pgtable)) {
		do_no_page(tsk, vma, addr, 0);
		goto repeat;
	}
	page = pte_page(*pgtable);
/* this is a hack for non-kernel-mapped video buffers and similar */
	if (page >= high_memory)
		return 0;
	page += addr & ~PAGE_MASK;
	retval = *(unsigned long *) page;
	flush_page_to_ram(page);
	return retval;
}

/*
 * This routine puts a long into any process space by following the page
 * tables. NOTE! You should check that the long isn't on a page boundary,
 * and that it is in the task area before calling this: this routine does
 * no checking.
 *
 * Now keeps R/W state of page so that a text page stays readonly
 * even if a debugger scribbles breakpoints into it.  -M.U-
 */
static void put_long(struct task_struct * tsk, struct vm_area_struct * vma,
	unsigned long addr, unsigned long data)
{
	pgd_t *pgdir;
	pmd_t *pgmiddle;
	pte_t *pgtable;
	unsigned long page;

repeat:
	pgdir = pgd_offset(vma->vm_mm, addr);
	if (!pgd_present(*pgdir)) {
		do_no_page(tsk, vma, addr, 1);
		goto repeat;
	}
	if (pgd_bad(*pgdir)) {
		printk("ptrace: bad page directory %08lx\n", pgd_val(*pgdir));
		pgd_clear(pgdir);
		return;
	}
	pgmiddle = pmd_offset(pgdir, addr);
	if (pmd_none(*pgmiddle)) {
		do_no_page(tsk, vma, addr, 1);
		goto repeat;
	}
	if (pmd_bad(*pgmiddle)) {
		printk("ptrace: bad page middle %08lx\n", pmd_val(*pgmiddle));
		pmd_clear(pgmiddle);
		return;
	}
	pgtable = pte_offset(pgmiddle, addr);
	if (!pte_present(*pgtable)) {
		do_no_page(tsk, vma, addr, 1);
		goto repeat;
	}
	page = pte_page(*pgtable);
	if (!pte_write(*pgtable)) {
		do_wp_page(tsk, vma, addr, 1);
		goto repeat;
	}
/* this is a hack for non-kernel-mapped video buffers and similar */
	if (page < high_memory) {
		*(unsigned long *) (page + (addr & ~PAGE_MASK)) = data;
		flush_page_to_ram(page);
	}
/* we're bypassing pagetables, so we have to set the dirty bit ourselves */
/* this should also re-instate whatever read-only mode there was before */
	flush_cache_page(vma, page);
	set_pte(pgtable, pte_mkdirty(mk_pte(page, vma->vm_page_prot)));
	flush_tlb_page(vma, page);
}

static struct vm_area_struct * find_extend_vma(struct task_struct * tsk,
					       unsigned long addr)
{
	struct vm_area_struct * vma;

	addr &= PAGE_MASK;
	vma = find_vma(tsk,addr);
	if (!vma)
		return NULL;
	if (vma->vm_start <= addr)
		return vma;
	if (!(vma->vm_flags & VM_GROWSDOWN))
		return NULL;
	if (vma->vm_end - addr > tsk->rlim[RLIMIT_STACK].rlim_cur)
		return NULL;
	vma->vm_offset -= vma->vm_start - addr;
	vma->vm_start = addr;
	return vma;
}

/*
 * This routine checks the page boundaries, and that the offset is
 * within the task area. It then calls get_long() to read a long.
 */
static int read_long(struct task_struct * tsk, unsigned long addr,
	unsigned long * result)
{
	struct vm_area_struct * vma = find_extend_vma(tsk, addr);

	if (!vma)
		return -EIO;
	*result = get_long(tsk, vma, addr);
	return 0;
}

/*
 * This routine checks the page boundaries, and that the offset is
 * within the task area. It then calls put_long() to write a long.
 */
static int write_long(struct task_struct * tsk, unsigned long addr,
	unsigned long data)
{
	struct vm_area_struct * vma = find_extend_vma(tsk, addr);

	if (!vma)
		return -EIO;
	put_long(tsk, vma, addr, data);
	return 0;
}

/* Returning from ptrace is a bit tricky because the syscall return
 * low level code assumes any value returned which is negative and
 * is a valid errno will mean setting the condition codes to indicate
 * an error return.  This doesn't work, so we have this hook.
 */
static inline void pt_error_return(struct pt_regs *regs, unsigned long error)
{
	regs->u_regs[UREG_I0] = error;
	regs->psr |= PSR_C;
	regs->pc = regs->npc;
	regs->npc += 4;
}

static inline void pt_succ_return(struct pt_regs *regs, unsigned long value)
{
	regs->u_regs[UREG_I0] = value;
	regs->psr &= ~PSR_C;
	regs->pc = regs->npc;
	regs->npc += 4;
}

/* Fuck me gently with a chainsaw... */
static inline void read_sunos_user(struct pt_regs *regs, unsigned long offset,
				   struct task_struct *tsk)
{
	struct pt_regs *cregs = tsk->tss.kregs;
	struct thread_struct *t = &tsk->tss;
	int error = 0;

	if(offset >= 1024)
		offset -= 1024; /* whee... */
	if(offset & ((sizeof(unsigned long) - 1))) {
		pt_error_return(regs, EIO);
		return;
	}
	if(offset >= 16 && offset < 784) {
		offset -= 16; offset >>= 2;
		pt_succ_return(regs, *(((unsigned long *)(&t->reg_window[0]))+offset));	
		return;
	}
	if(offset >= 784 && offset < 832) {
		offset -= 784; offset >>= 2;
		pt_succ_return(regs, *(((unsigned long *)(&t->rwbuf_stkptrs[0]))+offset));
		return;
	}
	switch(offset) {
	case 0:
		regs->u_regs[UREG_I0] = t->ksp;
		break;
	case 4:
		regs->u_regs[UREG_I0] = t->kpc;
		break;
	case 8:
		regs->u_regs[UREG_I0] = t->kpsr;
		break;
	case 12:
		regs->u_regs[UREG_I0] = t->uwinmask;
		break;
	case 832:
		regs->u_regs[UREG_I0] = t->w_saved;
		break;
	case 896:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_G0];
		break;
	case 900:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I1];
		break;
	case 904:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I2];
		break;
	case 908:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I3];
		break;
	case 912:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I4];
		break;
	case 916:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I5];
		break;
	case 920:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I6];
		break;
	case 924:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I7];
		break;
	case 940:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I0];
		break;
	case 944:
		regs->u_regs[UREG_I0] = cregs->u_reg[UREG_I1];
		break;

		/* Rest of them are completely unsupported. */
	default:
		pt_error_return(regs, EIO);
		return;
	}
	regs->psr &= ~PSR_C;
	regs->pc = regs->npc;
	regs->npc += 4;
	return;
}

static inline void write_sunos_user(struct pt_regs *regs, unsigned long offset,
				    struct task_struct *tsk)
{
	struct pt_regs *cregs = tsk->tss.kregs;
	struct thread_struct *t = &tsk->tss;
	unsigned long value = regs->u_regs[UREG_I3];
	int error = 0;

	if(offset >= 1024)
		offset -= 1024; /* whee... */
	if(offset & ((sizeof(unsigned long) - 1)))
		goto failure;
	if(offset >= 16 && offset < 784) {
		offset -= 16; offset >>= 2;
		*(((unsigned long *)(&t->reg_window[0]))+offset) = value;
		goto success;
	}
	if(offset >= 784 && offset < 832) {
		offset -= 784; offset >>= 2;
		*(((unsigned long *)(&t->rwbuf_stkptrs[0]))+offset) = value;
		goto success;
	}
	switch(offset) {
	case 896:
		cregs->u_reg[UREG_G0] = value;
		break;
	case 900:
		cregs->u_reg[UREG_I1] = value;
		break;
	case 904:
		cregs->u_reg[UREG_I2] = value;
		break;
	case 908:
		cregs->u_reg[UREG_I3] = value;
		break;
	case 912:
		cregs->u_reg[UREG_I4] = value;
		break;
	case 916:
		cregs->u_reg[UREG_I5] = value;
		break;
	case 920:
		cregs->u_reg[UREG_I6] = value;
		break;
	case 924:
		cregs->u_reg[UREG_I7] = value;
		break;
	case 940:
		cregs->u_reg[UREG_I0] = value;
		break;
	case 944:
		cregs->u_reg[UREG_I1] = value;
		break;

		/* Rest of them are completely unsupported or "no-touch". */
	default:
		goto failure;
	}
success:
	pt_succ_return(regs, 0);
	return;
failure:
	pt_error_return(regs, EIO);
	return;
}

asmlinkage void do_ptrace(struct pt_regs *regs)
{
	unsigned long request = regs->u_regs[UREG_I0];
	unsigned long pid = regs->u_regs[UREG_I1];
	unsigned long addr = regs->u_regs[UREG_I2];
	unsigned long data = regs->u_regs[UREG_I3];
	unsigned long addr2 = regs->u_regs[UREG_I4];
	struct task_struct *child;

	/* PTRACE_TRACEME
         * 	This request is the only one used by  the  traced  pro-
	 * 	cess;  it  declares that the process is to be traced by
         * 	its parent.   All  the  other  arguments  are  ignored.
         * 	Peculiar  results  will  ensue  if  the parent does not
         * 	expect to trace the child.
	 */
	if(request == PTRACE_TRACEME) {
		/* are we already being traced? */
		if (current->flags & PF_PTRACED) {
			pt_error_return(regs, EPERM);
			return;
		}
		/* set the ptrace bit in the process flags. */
		current->flags |= PF_PTRACED;
		pt_succ_return(regs, 0);
		return;
	}
	if(pid == 1) {
		pt_error_return(regs, EPERM);
		return;
	}
	if(!(child = get_task(pid))) {
		pt_error_return(regs, ESRCH);
		return;
	}

	/* PTRACE_ATTACH
	 * 	Attach to the process identified by  the  pid  argument
         * 	and  begin  tracing it.  PTRACE_ATTACH causes a SIGSTOP
         * 	to be sent to process pid.  Process pid does  not  have
         * 	to  be a child of the requestor, but the requestor must
         * 	have permission to send process pid a  signal  and  the
         * 	effective  user  IDs of the requesting process and pro-
         * 	cess pid must match.
	 */
	if(request == PTRACE_ATTACH) {
		if(child == current) {
			/* Try this under SunOS/Solaris, bwa haha
			 * You'll never be able to kill the process. ;-)
			 */
			pt_error_return(regs, EPERM);
			return;
		}
		if((!child->dumpable ||
		    (current->uid != child->euid) ||
		    (current->uid != child->uid) ||
		    (current->gid != child->egid) ||
		    (current->gid != child->gid)) && !suser()) {
			pt_error_return(regs, EPERM);
			return;
		}
		/* the same process cannot be attached many times */
		if (child->flags & PF_PTRACED) {
			pt_error_return(regs, EPERM);
			return;
		}
		child->flags |= PF_TRACED;
		if(child->p_pptr != current) {
			REMOVE_LINKS(child);
			child->p_pptr = current;
			SET_LINKS(child);
		}
		send_sig(SIGSTOP, child, 1);
		pt_succ_return(regs, 0);
		return;
	}
	if(!(child->flags & PF_PTRACED)) {
		pt_error_return(ESRCH);
		return;
	}
	if(child->state != TASK_STOPPED) {
		if(request != PTRACE_KILL) {
			pt_error_return(regs, ESRCH);
			return;
		}
	}
	if(child->p_ptr != current) {
		pt_error_return(regs, ESRCH);
		return;
	}
	switch(request) {
		/* PTRACE_PEEKTEXT
		 * PTRACE_PEEKDATA
		 *	The word in the traced process's address space at  addr
		 * 	is  returned.   If  the instruction and data spaces are
		 * 	separate  (for  example,  historically  on  a  PDP-11),
		 * 	request  PTRACE_PEEKTEXT  indicates  instruction  space
		 * 	while PTRACE_PEEKDATA indicates data space.  Otherwise,
		 * 	either  request  may  be used, with equal results; addr
		 * 	must be a multiple of 4 on a Sun-4 system.   The  child
		 * 	must be stopped.  The input data and addr2 are ignored.
		 */
		case PTRACE_PEEKTEXT: /* read word at location addr. */ 
		case PTRACE_PEEKDATA: {
			unsigned long tmp;
			int res;

			/* Non-word alignment _not_ allowed on Sparc. */
			if(addr & (sizeof(unsigned long) - 1)) {
				pt_error_return(regs, EINVAL);
				return;
			}
			res = read_long(child, addr, &tmp);
			if (res < 0) {
				pt_error_return(regs, -res);
				return;
			}
			res = verify_area(VERIFY_WRITE, (void *) data, sizeof(long));
			if (!res) {
				put_fs_long(tmp,(unsigned long *) data);
				pt_succ_return(regs, res);
				return;
			}
			pt_error_return(regs, -res);
			return;
		}

		/* PTRACE_PEEKUSER
		 * 	The  word  of  the  system's  per-process   data   area
		 * 	corresponding  to  addr  is  returned.   addr must be a
		 * 	valid  offset  within  the  kernel's  per-process  data
		 * 	pages.   This  space  contains  the registers and other
		 * 	information about the process; its  layout  corresponds
		 * 	to the user structure in the system (see <sys/user.h>).
		 */
	case PTRACE_PEEKUSER:
		read_sunos_user(regs, addr, child);
		return;

		/* PTRACE_POKEUSER
		 * 	The process's system data are written, as  it  is  read
		 * 	with request PTRACE_PEEKUSER.  Only a few locations can
		 * 	be written in this  way:  the  general  registers,  the
		 * 	floating  point  and status registers, and certain bits
		 * 	of the processor status word.
		 */
	case PTRACE_POKEUSER:
		write_sunos_user(regs, addr, child);
		return;

		/* PTRACE_POKETEXT
		 * PTRACE_POKEDATA
		 * 	The given data are written at the word in the process's
		 * 	address  space  corresponding  to addr.  addr must be a
		 * 	multiple of 4 on a Sun-4 system.  No  useful  value  is
		 * 	returned.   If  the  instruction  and  data  spaces are
		 * 	separate, request PTRACE_PEEKTEXT indicates instruction
		 * 	space  while PTRACE_PEEKDATA indicates data space.  The
		 * 	PTRACE_POKETEXT request must be used to  write  into  a
		 * 	process's  text  space even if the instruction and data
		 * 	spaces are not separate.
		 */
		case PTRACE_POKETEXT: /* write the word at location addr. */
	        case PTRACE_POKEDATA: {
			int res;

			/* Non-word alignment _not_ allowed on Sparc. */
			if(addr & (sizeof(unsigned long) - 1)) {
				pt_error_return(regs, EINVAL);
				return;
			}
			res = write_long(child, addr, data);
			if(res < 0)
				pt_error_return(regs, -res);
			else
				pt_succ_return(regs, res);
			return;
		}

		/* PTRACE_SYSCALL
		 * 	Execution continues as in  request  PTRACE_CONT;  until
		 * 	the  process makes a system call.  The process receives
		 * 	a SIGTRAP signal and stops.  At this  point  the  argu-
		 * 	ments  to  the system call may be inspected in the pro-
		 * 	cess user structure using the PTRACE_PEEKUSER  request.
		 * 	The system call number is available in place of the 8th
		 * 	argument.  Continuing with another PTRACE_SYSCALL  will
		 * 	stop  the process again at the completion of the system
		 * 	call.  At this point the result of the system call  and
		 * 	error value may be inspected in the process user struc-
		 * 	ture.
		 */
		case PTRACE_SYSCALL: /* continue and stop at (return from) syscall */

			/* PTRACE_CONT
			 * 	The data argument is taken as a signal number  and  the
			 * 	child's  execution  continues at location addr as if it
			 * 	had incurred that signal.  Normally the  signal  number
			 * 	will  be  either  0  to  indicate  that the signal that
			 * 	caused the  stop  should  be  ignored,  or  that  value
			 * 	fetched  out  of  the  process's image indicating which
			 * 	signal caused the stop.  If addr is (int *)1 then  exe-
			 * 	cution continues from where it stopped.  addr must be a
			 * 	multiple of 4 on a Sun-4 system.
			 */
		case PTRACE_CONT: { /* restart after signal. */
			long tmp;

			if ((unsigned long) data > NSIG)
				return -EIO;
			if (request == PTRACE_SYSCALL)
				child->flags |= PF_TRACESYS;
			else
				child->flags &= ~PF_TRACESYS;
			child->exit_code = data;
			wake_up_process(child);
			pt_succ_return(regs, 0);
			return;
		}

/*
 * make the child exit.  Best I can do is send it a sigkill. 
 * perhaps it should be put in the status that it wants to 
 * exit.
 */
		case PTRACE_KILL: {
			long tmp;

			if (child->state == TASK_ZOMBIE) {	/* already dead */
				pt_succ_return(regs, 0);
				return;
			}
			wake_up_process(child);
			child->exit_code = SIGKILL;
			pt_succ_return(regs, 0);
			return;
		}

		case PTRACE_DETACH: { /* detach a process that was attached. */
			long tmp;

			if ((unsigned long) data > NSIG) {
				pt_error_return(regs, EIO);
				return;
			}
			child->flags &= ~(PF_PTRACED|PF_TRACESYS);
			wake_up_process(child);
			child->exit_code = data;
			REMOVE_LINKS(child);
			child->p_pptr = child->p_opptr;
			SET_LINKS(child);
			pt_succ_return(regs, 0);
			return;
		}

		/* PTRACE_DUMPCORE unsupported... */

		default:
			pt_error_return(regs, EIO);
			return;
	}
}

asmlinkage void syscall_trace(void)
{
	if ((current->flags & (PF_PTRACED|PF_TRACESYS))
			!= (PF_PTRACED|PF_TRACESYS))
		return;
	current->exit_code = SIGTRAP;
	current->state = TASK_STOPPED;
	notify_parent(current);
	schedule();
	/*
	 * this isn't the same as continuing with a signal, but it will do
	 * for normal use.  strace only continues with a signal if the
	 * stopping signal is not SIGTRAP.  -brl
	 */
	if (current->exit_code)
		current->signal |= (1 << (current->exit_code - 1));
	current->exit_code = 0;
}
