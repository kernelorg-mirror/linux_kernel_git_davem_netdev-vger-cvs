#
# Makefile for the linux Sparc-specific parts of the memory manager.
#
# Note! Dependencies are done automagically by 'make dep', which also
# removes any old dependencies. DON'T put your own dependencies here
# unless it's something special (ie not a .c file).
#
# Note 2! The CFLAGS definition is now in the main makefile...

.c.o:
	$(CC) $(CFLAGS) -c $<
.s.o:
	$(AS) -o $*.o $<
.S.s:
	$(CPP) -D__ASSEMBLY__ -ansi $< -o $*.s
.S.o:
	$(CC) -D__ASSEMBLY__ -ansi -c $< -o $*.o

# Note that s4ctlb.o _must_ be the last object file

OBJS	= fault.o vac-flush.o init.o sun4c.o srmmu.o loadmmu.o mbus.o \
	  s4ctlb.o

mm.o: $(OBJS)
	$(LD) -r -o mm.o $(OBJS)

modules:

dep:
	$(CPP) -M *.c > .depend
