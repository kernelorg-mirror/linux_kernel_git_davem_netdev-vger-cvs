/* <hack>
   This is just a huge ugly hack to get things compiled.
   Hopefully will disappear quickly, once we get everything
   to compile... */
	.text
	.align	8
	.globl	ROOT_DEV
ROOT_DEV:	retl;nop

	.globl	_stext
_stext:	retl;nop

	.globl	bad_trap
bad_trap:	retl;nop

	.globl	bad_trap_tl1
bad_trap_tl1:	retl;nop

	.globl	bdflush
bdflush:	retl;nop

	.globl	breakpoint_trap
breakpoint_trap:	retl;nop

	.globl	buff_setup
buff_setup:	retl;nop

	.globl	buffer_init
buffer_init:	retl;nop

	.globl	change_root
change_root:	retl;nop

	.globl	console_init
console_init:	retl;nop

	.globl	console_loglevel
console_loglevel:	retl;nop

	.globl	console_restore_palette
console_restore_palette:	retl;nop

	.globl	current_set
current_set:	retl;nop

	.globl	do_cee
do_cee:	retl;nop

	.globl	do_cee_tl1
do_cee_tl1:	retl;nop

	.globl	do_dae
do_dae:	retl;nop

	.globl	do_dae_tl1
do_dae_tl1:	retl;nop

	.globl	do_dax
do_dax:	retl;nop

	.globl	do_dax_tl1
do_dax_tl1:	retl;nop

	.globl	do_div0
do_div0:	retl;nop

	.globl	do_div0_tl1
do_div0_tl1:	retl;nop

	.globl	do_execve
do_execve:	retl;nop

	.globl	do_fpdis
do_fpdis:	retl;nop

	.globl	do_fpdis_tl1
do_fpdis_tl1:	retl;nop

	.globl	do_fpieee
do_fpieee:	retl;nop

	.globl	do_fpieee_tl1
do_fpieee_tl1:	retl;nop

	.globl	do_fpother
do_fpother:	retl;nop

	.globl	do_fpother_tl1
do_fpother_tl1:	retl;nop

	.globl	do_iae
do_iae:	retl;nop

	.globl	do_iae_tl1
do_iae_tl1:	retl;nop

	.globl	do_iax
do_iax:	retl;nop

	.globl	do_iax_tl1
do_iax_tl1:	retl;nop

	.globl	do_ill
do_ill:	retl;nop

	.globl	do_ill_tl1
do_ill_tl1:	retl;nop

	.globl	do_irq
do_irq:	retl;nop

	.globl	do_irq_tl1
do_irq_tl1:	retl;nop

	.globl	do_ivec
do_ivec:	retl;nop

	.globl	do_ivec_tl1
do_ivec_tl1:	retl;nop

	.globl	do_lddfmna
do_lddfmna:	retl;nop

	.globl	do_lddfmna_tl1
do_lddfmna_tl1:	retl;nop

	.globl	do_mna
do_mna:	retl;nop

	.globl	do_mna_tl1
do_mna_tl1:	retl;nop

	.globl	do_paw
do_paw:	retl;nop

	.globl	do_paw_tl1
do_paw_tl1:	retl;nop

	.globl	do_privact
do_privact:	retl;nop

	.globl	do_privop
do_privop:	retl;nop

	.globl	do_stdfmna
do_stdfmna:	retl;nop

	.globl	do_stdfmna_tl1
do_stdfmna_tl1:	retl;nop

	.globl	do_tof
do_tof:	retl;nop

	.globl	do_tof_tl1
do_tof_tl1:	retl;nop

	.globl	do_vaw
do_vaw:	retl;nop

	.globl	do_vaw_tl1
do_vaw_tl1:	retl;nop

	.globl	dquot_init
dquot_init:	retl;nop

	.globl	eth_setup
eth_setup:	retl;nop

	.globl	file_table_init
file_table_init:	retl;nop

	.globl	floppy_setup
floppy_setup:	retl;nop

	.globl	getcc
getcc:	retl;nop

	.globl	getname
getname:	retl;nop

	.globl	indirect_syscall
indirect_syscall:	retl;nop

	.globl	init_IRQ
init_IRQ:	retl;nop

	.globl	init_task
init_task:	retl;nop

	.globl	initrd_below_start_ok
initrd_below_start_ok:	retl;nop

	.globl	initrd_start
initrd_start:	retl;nop

	.globl	inode_init
inode_init:	retl;nop

	.globl	install_linux_ticker
install_linux_ticker:	retl;nop

	.globl	install_obp_ticker
install_obp_ticker:	retl;nop

	.globl	ipc_init
ipc_init:	retl;nop

	.globl	jiffies
jiffies:	retl;nop

	.globl	kmalloc_init
kmalloc_init:	retl;nop

	.globl	kmem_cache_init
kmem_cache_init:	retl;nop

	.globl	kmem_cache_sizes_init
kmem_cache_sizes_init:	retl;nop

	.globl	kswapd
kswapd:	retl;nop

	.globl	linux32_syscall
linux32_syscall:	retl;nop

	.globl	linux64_syscall
linux64_syscall:	retl;nop

	.globl	memcmp
memcmp:	retl;nop

	.globl	mount_initrd
mount_initrd:	retl;nop

	.globl	name_cache_init
name_cache_init:	retl;nop

	.globl	netbsd_syscall
netbsd_syscall:	retl;nop

	.globl	no_scroll
no_scroll:	retl;nop

	.globl	panic
panic:	retl;nop

	.globl	panic_setup
panic_setup:	retl;nop

	.globl	printk
printk:	retl;nop

	.globl	prof_buffer
prof_buffer:	retl;nop

	.globl	prof_len
prof_len:	retl;nop

	.globl	prof_shift
prof_shift:	retl;nop

	.globl	pseudo_root
pseudo_root:	retl;nop

	.globl	putname
putname:	retl;nop

	.globl	rd_doload
rd_doload:	retl;nop

	.globl	rd_image_start
rd_image_start:	retl;nop

	.globl	rd_prompt
rd_prompt:	retl;nop

	.globl	rd_size
rd_size:	retl;nop

	.globl	reboot_command
reboot_command:	retl;nop

	.globl	reserve_setup
reserve_setup:	retl;nop

	.globl	sbus_init
sbus_init:	retl;nop

	.globl	sched_init
sched_init:	retl;nop

	.globl	schedule
schedule:	retl;nop

	.globl	scsi_luns_setup
scsi_luns_setup:	retl;nop

	.globl	serial_console
serial_console:	retl;nop

	.globl	set_palette
set_palette:	retl;nop

	.globl	setcc
setcc:	retl;nop

	.globl	sock_init
sock_init:	retl;nop

	.globl	solaris_syscall
solaris_syscall:	retl;nop

	.globl	sparc64_dtlb_fault
sparc64_dtlb_fault:	retl;nop

	.globl	sparc64_dtlb_refbit_catch
sparc64_dtlb_refbit_catch:	retl;nop

	.globl	sparc64_itlb_refbit_catch
sparc64_itlb_refbit_catch:	retl;nop

	.globl	st_setup
st_setup:	retl;nop

	.globl	sunos_syscall
sunos_syscall:	retl;nop

	.globl	swap_setup
swap_setup:	retl;nop

	.globl	sysctl_init
sysctl_init:	retl;nop

	.globl	time_init
time_init:	retl;nop

	.globl	trap_init
trap_init:	retl;nop

	.globl	vma_init
vma_init:	retl;nop
 
	.globl	proc_root_init
proc_root_init:	retl;nop
 
	.globl	show_free_areas
show_free_areas:	retl;nop

	.globl	sys_sync
sys_sync:	retl;nop

	.globl	breakpoint
breakpoint:	retl;nop

	.globl	get_cpuid
get_cpuid:	retl;nop

	.globl	mmu_info
mmu_info:	retl;nop

	.globl	linux_num_cpus
linux_num_cpus:	retl;nop

	.globl	halt
halt:	retl;nop

	.globl	rs_kgdb_hook
rs_kgdb_hook:	retl;nop

	.globl	console_fb_path
console_fb_path:	retl;nop

	.globl	initrd_end
initrd_end:	retl;nop

	.globl	sun_serial_setup
sun_serial_setup:	retl;nop

	.globl	__down
__down:	retl;nop

	.globl	__get_free_pages
__get_free_pages:	retl;nop

	.globl	__up
__up:	retl;nop

	.globl	bh_active
bh_active:	retl;nop

	.globl	buffermem
buffermem:	retl;nop

	.globl	ctx_free
ctx_free:	.skip	16

	.globl	ctx_list_pool
ctx_list_pool:	.skip	16

	.globl	ctx_used
ctx_used:	.skip	16

	.globl	die_if_kernel
die_if_kernel:	retl;nop

	.globl	do_no_page
do_no_page:	retl;nop

	.globl	do_wp_page
do_wp_page:	retl;nop

	.globl	free_pages
free_pages:	retl;nop

	.globl	free_pages_high
free_pages_high:	retl;nop

	.globl	free_pages_low
free_pages_low:	retl;nop

	.globl	handle_mm_fault
handle_mm_fault:	retl;nop

	.globl	high_memory
high_memory:	retl;nop

	.globl	interruptible_sleep_on
interruptible_sleep_on:	retl;nop

	.globl	kfree
kfree:	retl;nop

	.globl	kmalloc
kmalloc:	retl;nop

	.globl	load_mmu
load_mmu:	retl;nop

	.globl	max_mapnr
max_mapnr:	retl;nop

	.globl	mem_map
mem_map:	retl;nop

	.globl	min_free_pages
min_free_pages:	retl;nop

	.globl	nr_free_pages
nr_free_pages:	retl;nop

	.globl	nr_swap_pages
nr_swap_pages:	retl;nop

	.globl	num_physpages
num_physpages:	retl;nop

	.globl	oom
oom:	retl;nop

	.globl	send_sig
send_sig:	retl;nop

	.globl	show_buffers
show_buffers:	retl;nop

	.globl	show_net_buffers
show_net_buffers:	retl;nop

	.globl	swap_free
swap_free:	retl;nop

	.globl	task
task:	retl;nop

	.globl	wake_up
wake_up:	retl;nop

