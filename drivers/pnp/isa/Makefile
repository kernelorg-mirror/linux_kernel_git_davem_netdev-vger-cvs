#
# Makefile for the kernel Plug-and-Play ISA handler.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definitions are now inherited from the
# parent makes..
#

SUB_DIRS     :=
MOD_SUB_DIRS := $(SUB_DIRS)
ALL_SUB_DIRS := $(SUB_DIRS)

O_TARGET :=
O_OBJS := isa_config.o isa_isolate.o isa_misc.o
OX_OBJS := isa_hdl.o
M_OBJS :=

ifeq ($(CONFIG_PNP_ISA),y)
  O_TARGET := isa.o
else
  ifeq ($(CONFIG_PNP_ISA),m)
    O_TARGET := pnp_isa.o
    M_OBJS := pnp_isa.o
  endif
endif

ifeq ($(CONFIG_PNP_ISA_COMPAT),y)
  O_OBJS += compat.o
endif

include $(TOPDIR)/Rules.make
