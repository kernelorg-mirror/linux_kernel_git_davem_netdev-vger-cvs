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


L_TARGET := ide.a
L_OBJS   := 
M_OBJS   :=
MOD_LIST_NAME := NEW_BLOCK_MODULES
LX_OBJS :=
MX_OBJS :=

ifeq ($(CONFIG_NEW_BLK_DEV_FD),y)
L_OBJS += floppy.o
else
  ifeq ($(CONFIG_NEW_BLK_DEV_FD),m)
  M_OBJS += floppy.o
  endif
endif

ifeq ($(CONFIG_NEW_BLK_DEV_HD),y)
L_OBJS += hd.o
endif


include $(TOPDIR)/Rules.make
