/* <hack>
   This is just a huge ugly hack to get things compiled.
   Hopefully will disappear quickly, once we get everything
   to compile... */
	.text
	.align	8
	.globl	ctx_free
ctx_free:	.skip	16
	.globl	ctx_list_pool
ctx_list_pool:	.skip	16
	.globl	ctx_used
ctx_used:	.skip	16
	.globl ROOT_DEV
ROOT_DEV: retl; nop
	.globl __copy_user
__copy_user: retl; nop
	.globl __strncpy_from_user
__strncpy_from_user: retl; nop
	.globl _stext
_stext: retl; nop
	.globl bad_trap
bad_trap: retl; nop
	.globl bad_trap_tl1
bad_trap_tl1: retl; nop
	.globl bdf_prm
bdf_prm: retl; nop
	.globl bdflush
bdflush: retl; nop
	.globl bdflush_max
bdflush_max: retl; nop
	.globl bdflush_min
bdflush_min: retl; nop
	.globl binfmt_java_appletviewer
binfmt_java_appletviewer: retl; nop
	.globl binfmt_java_interpreter
binfmt_java_interpreter: retl; nop
	.globl blk_size
blk_size: retl; nop
	.globl blkdev_open
blkdev_open: retl; nop
	.globl bmap
bmap: retl; nop
	.globl breakpoint
breakpoint: retl; nop
	.globl breakpoint_trap
breakpoint_trap: retl; nop
	.globl brw_page
brw_page: retl; nop
	.globl buffer_init
buffer_init: retl; nop
	.globl buffermem
buffermem: retl; nop
	.globl change_root
change_root: retl; nop
	.globl close_fp
close_fp: retl; nop
	.globl console_fb_path
console_fb_path: retl; nop
	.globl console_init
console_init: retl; nop
	.globl console_restore_palette
console_restore_palette: retl; nop
	.globl create_proc_entry
create_proc_entry: retl; nop
	.globl destroy_context
destroy_context: retl; nop
	.globl die_if_kernel
die_if_kernel: retl; nop
	.globl disassociate_ctty
disassociate_ctty: retl; nop
	.globl do_cee
do_cee: retl; nop
	.globl do_cee_tl1
do_cee_tl1: retl; nop
	.globl do_dae
do_dae: retl; nop
	.globl do_dae_tl1
do_dae_tl1: retl; nop
	.globl do_dax
do_dax: retl; nop
	.globl do_dax_tl1
do_dax_tl1: retl; nop
	.globl do_div0
do_div0: retl; nop
	.globl do_div0_tl1
do_div0_tl1: retl; nop
	.globl do_execve
do_execve: retl; nop
	.globl do_fpdis
do_fpdis: retl; nop
	.globl do_fpdis_tl1
do_fpdis_tl1: retl; nop
	.globl do_fpieee
do_fpieee: retl; nop
	.globl do_fpieee_tl1
do_fpieee_tl1: retl; nop
	.globl do_fpother
do_fpother: retl; nop
	.globl do_fpother_tl1
do_fpother_tl1: retl; nop
	.globl do_gettimeofday
do_gettimeofday: retl; nop
	.globl do_iae
do_iae: retl; nop
	.globl do_iae_tl1
do_iae_tl1: retl; nop
	.globl do_iax
do_iax: retl; nop
	.globl do_iax_tl1
do_iax_tl1: retl; nop
	.globl do_ill
do_ill: retl; nop
	.globl do_ill_tl1
do_ill_tl1: retl; nop
	.globl do_irq
do_irq: retl; nop
	.globl do_irq_tl1
do_irq_tl1: retl; nop
	.globl do_ivec
do_ivec: retl; nop
	.globl do_ivec_tl1
do_ivec_tl1: retl; nop
	.globl do_lddfmna
do_lddfmna: retl; nop
	.globl do_lddfmna_tl1
do_lddfmna_tl1: retl; nop
	.globl do_mna
do_mna: retl; nop
	.globl do_mna_tl1
do_mna_tl1: retl; nop
	.globl do_paw
do_paw: retl; nop
	.globl do_paw_tl1
do_paw_tl1: retl; nop
	.globl do_privact
do_privact: retl; nop
	.globl do_privop
do_privop: retl; nop
	.globl do_settimeofday
do_settimeofday: retl; nop
	.globl do_signal
do_signal: retl; nop
	.globl do_stdfmna
do_stdfmna: retl; nop
	.globl do_stdfmna_tl1
do_stdfmna_tl1: retl; nop
	.globl do_tof
do_tof: retl; nop
	.globl do_tof_tl1
do_tof_tl1: retl; nop
	.globl do_unblank_screen
do_unblank_screen: retl; nop
	.globl do_vaw
do_vaw: retl; nop
	.globl do_vaw_tl1
do_vaw_tl1: retl; nop
	.globl dquot_init
dquot_init: retl; nop
	.globl eth_setup
eth_setup: retl; nop
	.globl file_fsync
file_fsync: retl; nop
	.globl file_table_init
file_table_init: retl; nop
	.globl floppy_setup
floppy_setup: retl; nop
	.globl get_cpuid
get_cpuid: retl; nop
	.globl getcc
getcc: retl; nop
	.globl getname
getname: retl; nop
	.globl halt
halt: retl; nop
	.globl indirect_syscall
indirect_syscall: retl; nop
	.globl init_IRQ
init_IRQ: retl; nop
	.globl initrd_below_start_ok
initrd_below_start_ok: retl; nop
	.globl initrd_end
initrd_end: retl; nop
	.globl initrd_start
initrd_start: retl; nop
	.globl inode_init
inode_init: retl; nop
	.globl install_linux_ticker
install_linux_ticker: retl; nop
	.globl install_obp_ticker
install_obp_ticker: retl; nop
	.globl ipc_init
ipc_init: retl; nop
	.globl iput
iput: retl; nop
	.globl is_read_only
is_read_only: retl; nop
	.globl kdevname
kdevname: retl; nop
	.globl kerneld_exit
kerneld_exit: retl; nop
	.globl linux32_syscall
linux32_syscall: retl; nop
	.globl linux64_syscall
linux64_syscall: retl; nop
	.globl linux_num_cpus
linux_num_cpus: retl; nop
	.globl ll_rw_swap_file
ll_rw_swap_file: retl; nop
	.globl load_mmu
load_mmu: retl; nop
	.globl locks_mandatory_locked
locks_mandatory_locked: retl; nop
	.globl max_files
max_files: retl; nop
	.globl max_inodes
max_inodes: retl; nop
	.globl memcmp
memcmp: retl; nop
	.globl mmu_info
mmu_info: retl; nop
	.globl mount_initrd
mount_initrd: retl; nop
	.globl name_cache_init
name_cache_init: retl; nop
	.globl namei
namei: retl; nop
	.globl net_table
net_table: retl; nop
	.globl netbsd_syscall
netbsd_syscall: retl; nop
	.globl no_scroll
no_scroll: retl; nop
	.globl nr_files
nr_files: retl; nop
	.globl nr_inodes
nr_inodes: retl; nop
	.globl open_namei
open_namei: retl; nop
	.globl proc_match
proc_match: retl; nop
	.globl proc_root_init
proc_root_init: retl; nop
	.globl proc_sys_root
proc_sys_root: retl; nop
	.globl proc_unregister
proc_unregister: retl; nop
	.globl pseudo_root
pseudo_root: retl; nop
	.globl putname
putname: retl; nop
	.globl rd_doload
rd_doload: retl; nop
	.globl rd_image_start
rd_image_start: retl; nop
	.globl rd_prompt
rd_prompt: retl; nop
	.globl rd_size
rd_size: retl; nop
	.globl refile_buffer
refile_buffer: retl; nop
	.globl rs_kgdb_hook
rs_kgdb_hook: retl; nop
	.globl sbus_init
sbus_init: retl; nop
	.globl scsi_luns_setup
scsi_luns_setup: retl; nop
	.globl sem_exit
sem_exit: retl; nop
	.globl serial_console
serial_console: retl; nop
	.globl set_blocksize
set_blocksize: retl; nop
	.globl set_palette
set_palette: retl; nop
	.globl set_writetime
set_writetime: retl; nop
	.globl setcc
setcc: retl; nop
	.globl shm_swap
shm_swap: retl; nop
	.globl show_buffers
show_buffers: retl; nop
	.globl show_net_buffers
show_net_buffers: retl; nop
	.globl sock_init
sock_init: retl; nop
	.globl solaris_syscall
solaris_syscall: retl; nop
	.globl sparc64_dtlb_fault
sparc64_dtlb_fault: retl; nop
	.globl sparc64_dtlb_refbit_catch
sparc64_dtlb_refbit_catch: retl; nop
	.globl sparc64_itlb_refbit_catch
sparc64_itlb_refbit_catch: retl; nop
	.globl spitfire_get_new_context
spitfire_get_new_context: retl; nop
	.globl st_setup
st_setup: retl; nop
	.globl sun_serial_setup
sun_serial_setup: retl; nop
	.globl sunos_syscall
sunos_syscall: retl; nop
	.globl swapper_pg_dir
swapper_pg_dir: retl; nop
	.globl switch_to
switch_to: retl; nop
	.globl sys_sync
sys_sync: retl; nop
	.globl time_init
time_init: retl; nop
	.globl tq_disk
tq_disk: retl; nop
	.globl trap_init
trap_init: retl; nop
	.globl try_to_free_buffer
try_to_free_buffer: retl; nop
