#
# Makefile for the kernel Plug-and-Play device drivers.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definitions are now inherited from the
# parent makes..
#
# Note 3! Plug and Play is the Borg.  We have assimilated some other
# drivers in the `char', `net' and `scsi' directories, but left them
# there to allay suspicion.

SUB_DIRS     := 
MOD_SUB_DIRS :=
ALL_SUB_DIRS := isa

L_TARGET := pnp.a
MX_OBJS  :=
LX_OBJS  := 
MI_OBJS  :=
MIX_OBJS :=

ifeq ($(CONFIG_PNP_PARPORT),y)
  LX_OBJS += parport_probe.o
else
  ifeq ($(CONFIG_PNP_PARPORT),m)
    MX_OBJS += parport_probe.o
  endif
endif

ifeq ($(CONFIG_PNP_DRV),y)
  LX_OBJS += main.o misc.o registry.o resource.o config.o
  ifeq ($(CONFIG_PNP_SYSCTL),y)
    LX_OBJS += sysctl.o kerneld.o
  endif
else
  ifeq ($(CONFIG_PNP_DRV),m)
    M_OBJS += pnp_mod.o
    PNP_OBJS := main.o misc.o registry.o resource.o
    ifeq ($(CONFIG_PNP_SYSCTL),y)
      PNP_OBJS += sysctl.o kerneld.o
    endif
  endif
endif

ifeq ($(CONFIG_PNP_LEGACY),y)
  LX_OBJS += pnp_legacy.o
else
  ifeq ($(CONFIG_PNP_LEGACY),m)
    MX_OBJS += pnp_legacy.o
  endif
endif

ifeq ($(CONFIG_PNP_ISA),y)
  L_OBJS += isa/isa.o
  SUB_DIRS += isa
else
  ifeq ($(CONFIG_PNP_ISA),m)
    MOD_SUB_DIRS += isa
  endif
endif

include $(TOPDIR)/Rules.make

pnp_mod.o: $(PNP_OBJS)
	$(LD) $(LD_RFLAG) -r -o $@ $(PNP_OBJS)
