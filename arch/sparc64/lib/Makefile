# $Id: Makefile,v 1.4 1997-03-11 17:37:01 jj Exp $
# Makefile for Sparc library files..
#

CFLAGS := $(CFLAGS) -ansi

OBJS  = memset.o blockops.o locks.o memcpy.o strlen.o strncmp.o

lib.a: $(OBJS)
	$(AR) rcs lib.a $(OBJS)
	sync

blockops.o: blockops.S
	$(CC) -ansi -c -o blockops.o blockops.S

memset.o: memset.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o memset.o memset.S

memcpy.o: memcpy.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o memcpy.o memcpy.S

strlen.o: strlen.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o strlen.o strlen.S

strncmp.o: strncmp.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o strncmp.o strncmp.S

locks.o: locks.S
	$(CC) -D__ASSEMBLY__ -ansi -c -o locks.o locks.S

dep:

include $(TOPDIR)/Rules.make
