#
# Makefile for the FPU Quad (long double) instruction emulation.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definition is now in the main makefile...

O_TARGET := math-emu.o
O_OBJS   := quad.o fabsq.o faddq.o fdivq.o fdmulq.o fitoq.o 		\
		fmovq.o fmulq.o fnegq.o fqtoi.o fqtox.o fsubq.o		\
		fxtoq.o fdtoq.o fstoq.o fqtos.o fqtod.o fsqrtq.o	\
		fcmpq.o fcmpeq.o udivmodti4.o

ifeq ($(CONFIG_FPUQUAD),m)
M_OBJS   := $(O_TARGET)
endif

.S.s:
	$(CPP) -D__ASSEMBLY__ -ansi $< -o $*.s

.S.o:
	$(CC) -D__ASSEMBLY__ -ansi -c $< -o $*.o

ifneq ($(CONFIG_FPUQUAD),y)
do_it_all:
endif

include $(TOPDIR)/Rules.make
