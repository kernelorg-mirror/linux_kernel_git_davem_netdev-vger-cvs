#
# Makefile for ppc-specific library files..
#

.S.o:
	$(CC) -D__ASSEMBLY__ -c $< -o $*.o

O_TARGET = lib.o
O_OBJS  = checksum.o string.o

ifeq ($(CONFIG_PMAC),y)
O_OBJS += strcase.o
endif

include $(TOPDIR)/Rules.make
