#
# Makefile for the kernel block device drivers.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definition is now inherited from the
# parent makefile.
#

#
# Note : at this point, these files are compiled on all systems.
# In the future, some of these should be built conditionally.
#


SUB_DIRS     := block char both
MOD_SUB_DIRS := $(SUB_DIRS)
ALL_SUB_DIRS := $(SUB_DIRS)

L_TARGET := drivers.a
L_OBJS   := io_req.o interface.o gen_hd.o
M_OBJS   :=
MOD_LIST_NAME := NEW_BLOCK_MODULES
LX_OBJS :=
MX_OBJS :=

include $(TOPDIR)/Rules.make
