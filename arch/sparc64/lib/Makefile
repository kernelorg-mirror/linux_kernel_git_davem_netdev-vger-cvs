# $Id: Makefile,v 1.2 1997-03-10 05:22:18 davem Exp $
# Makefile for Sparc library files..
#

CFLAGS := $(CFLAGS) -ansi

OBJS  = memset.o blockops.o

lib.a: $(OBJS)
	$(AR) rcs lib.a $(OBJS)
	sync

blockops.o: blockops.S
	$(CC) -ansi -c -o blockops.o blockops.S

memset.o: memset.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o memset.o memset.S

locks.o: locks.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o locks.o locks.S

dep:

include $(TOPDIR)/Rules.make
