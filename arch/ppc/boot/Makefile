#
# arch/ppc/boot/Makefile
#
# This file is subject to the terms and conditions of the GNU General Public
# License.  See the file "COPYING" in the main directory of this archive
# for more details.
#
# Copyright (C) 1994 by Linus Torvalds
# Adapted for PowerPC by Gary Thomas
# modified by Cort (cort@cs.nmt.edu)
#

.c.s:
	$(CC) $(CFLAGS) -S -o $*.s $<
.s.o:
	$(AS) -o $*.o $<
.c.o:
	$(CC) $(CFLAGS) -c -o $*.o $<
.S.s:
	$(CC) -D__ASSEMBLY__ -traditional -E -o $*.o $<
.S.o:
	$(CC) -D__ASSEMBLY__ -traditional -c -o $*.o $<


ZLINKFLAGS = -T ../vmlinux.lds -Ttext 0x00800000
GZIP_FLAGS = -v9

SYSTEM = $(TOPDIR)/vmlinux
OBJECTS = head.o inflate.o unzip.o misc.o vreset.o kbd.o
CFLAGS = -O2 -DSTDC_HEADERS -I$(TOPDIR)/include
OBJCOPY = objcopy
OBJCOPY_ARGS = -O elf32-powerpc


all:	$(TOPDIR)/zImage

mkprep : mkprep.c
	$(HOSTCC) $(CFLAGSINC) -o mkprep mkprep.c

find_name : find_name.c
	$(HOSTCC) $(CFLAGSINC) -o find_name find_name.c

piggyback: piggyback.c
	$(HOSTCC) $(CFLAGS) -o piggyback piggyback.c

floppy: $(TOPDIR)/vmlinux zImage 
	dd if=$(TOPDIR)/zImage of=/dev/fd0H1440 bs=64b

znetboot : zvmlinux mkprep
#	mkprep zvmlinux $(TOPDIR)/znetboot
	cp zvmlinux $(TOPDIR)/znetboot
	cp $(TOPDIR)/znetboot /usr/local/tftpboot/vmlinux

znetboot.initrd : zvmlinux.initrd mkprep
#	mkprep zvmlinux.initrd $(TOPDIR)/znetboot.initrd
	cp zvmlinux.initrd $(TOPDIR)/znetboot.initrd
	cp $(TOPDIR)/znetboot.initrd /usr/local/tftpboot/vmlinux

zImage: zvmlinux mkprep
	mkprep -pbp zvmlinux $(TOPDIR)/zImage

zvmlinux: $(OBJECTS) $(SYSTEM) mkprep  find_name
	mkprep $(TOPDIR)/vmlinux -|gzip ${GZIP_FLAGS}|mkprep -asm - -|$(AS) -o piggy.o
	$(LD) $(ZLINKFLAGS) -o zvmlinux $(OBJECTS) piggy.o
	rm -f piggy.o

zvmlinux.initrd: zvmlinux
	$(OBJCOPY) $(OBJCOPY_ARGS) --add-section=initrd=ramdisk.image.gz \
		zvmlinux $@

clean:
	rm -f piggyback zvmlinux* mkprep find_name
	rm -f $(TOPDIR)/{zImage*,znetboot*,zvmlinux*}

fastdep:
	$(TOPDIR)/scripts/mkdep *.[Sch] > .depend

dep:
	$(CPP) -M *.S *.c > .depend

