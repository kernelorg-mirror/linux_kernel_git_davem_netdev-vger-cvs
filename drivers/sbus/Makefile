#
# Makefile for the linux kernel.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definitions are now in the main makefile...

.c.s:
	$(CC) $(CFLAGS) -S $<
.s.o:
	$(AS) -c -o $*.o $<
.c.o:
	$(CC) $(CFLAGS) -c $<

OBJS := sbus.o dvma.o
SRCS := sbus.c dvma.c

all: sbus.a

sbus.a: $(OBJS)
	rm -f sbus.a
	$(AR) rcs sbus.a $(OBJS)
	sync

dep:
	$(CPP) -M *.c > .depend

modules:
dummy:

#
# include a dependency file if one exists
#
ifeq (.depend,$(wildcard .depend))
include .depend
endif
