#
# Makefile for the linux kernel.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definitions are now in the main makefile...

#.S.s:
#	$(CPP) -D__ASSEMBLY__ -ansi $< -o $*.s
.S.o:
	$(CC) -D__ASSEMBLY__ -ansi -c $< -o $*.o

all: kernel.o head.o
O_TARGET := kernel.o
O_OBJS   := entry.o traps.o irq.o process.o signal.o ioport.o setup.o \
	    idprom.o probe.o mp.o c_mp.o sys_sparc.o sparc-stub.o


#head.o: head.s

head.o: head.S
	$(CC) -D__ASSEMBLY__ -ansi -c $*.S -o $*.o
#	$(CPP) -D__KERNEL__ -D__ASSEMBLY__ -ansi -o $*.s $<

include $(TOPDIR)/Rules.make
