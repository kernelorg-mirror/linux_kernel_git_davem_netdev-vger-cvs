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
	$(CC) $(CFLAGS) -DKERNELBASE=$(KERNELBASE) -c -o $*.o $<
.S.s:
	$(CC) -D__ASSEMBLY__ -traditional -E -o $*.o $<
.S.o:
	$(CC) -D__ASSEMBLY__ -traditional -c -o $*.o $<


ZLINKFLAGS = -T ../vmlinux.lds -Ttext 0x00800000
GZIP_FLAGS = -v9

SYSTEM = $(TOPDIR)/vmlinux
OBJECTS := head.o inflate.o unzip.o misc.o vreset.o kbd.o
CFLAGS = -O2 -DSTDC_HEADERS -I$(TOPDIR)/include
OBJCOPY = $(CROSS_COMPILE)objcopy
OBJCOPY_ARGS = -O elf32-powerpc


all:	$(TOPDIR)/zImage

mkprep : mkprep.c
	$(HOSTCC) -DKERNELBASE=$(KERNELBASE) -o mkprep mkprep.c

piggyback : piggyback.c
	$(HOSTCC) -DKERNELBASE=$(KERNELBASE) -o piggyback piggyback.c

find_name : find_name.c
	$(HOSTCC) -DKERNELBASE=$(KERNELBASE) -o find_name find_name.c

floppy: $(TOPDIR)/vmlinux zImage 
	dd if=zImage of=/dev/fd0H1440 bs=64b

floppy.initrd: $(TOPDIR)/vmlinux zImage 
	dd if=zImage.initrd of=/dev/fd0H1440 bs=64b

znetboot : zImage mkprep
	cp zImage /usr/local/tftpboot/vmlinux

znetboot.initrd : zImage.initrd mkprep
	cp $(TOPDIR)/zImage.initrd /usr/local/tftpboot/vmlinux

zvmlinux: $(OBJECTS) $(SYSTEM) mkprep  find_name vmlinux.gz piggyback
	$(LD) $(ZLINKFLAGS) -o zvmlinux.tmp $(OBJECTS)
	$(OBJCOPY) $(OBJCOPY_ARGS) --add-section=image=vmlinux.gz \
		zvmlinux.tmp $@
	rm zvmlinux.tmp
	./piggyback < vmlinux.gz | $(AS) -o piggy.o
	$(LD) $(ZLINKFLAGS) -o $@.chrp $(OBJECTS) piggy.o
	rm -f piggy.o

zImage: zvmlinux mkprep
	./mkprep -pbp zvmlinux zImage
	cp zvmlinux.chrp zImage.chrp

zImage.initrd: zvmlinux.initrd mkprep
	./mkprep -pbp zvmlinux.initrd zImage.initrd
	cp zvmlinux.initrd.chrp zImage.initrd.chrp

vmlinux.gz: $(TOPDIR)/vmlinux
	dd bs=64k skip=1 if=$(TOPDIR)/vmlinux | gzip -vf9 - > vmlinux.gz

# just here to match coffboot/Makefile
vmlinux.coff:


zvmlinux.initrd: zvmlinux
	$(OBJCOPY) $(OBJCOPY_ARGS) --add-section=initrd=ramdisk.image.gz \
		zvmlinux $@

clean:
	rm -f vmlinux* znetboot* zImage* zvmlinux* mkprep find_name
	rm -f {zImage*,znetboot*,zvmlinux*,vmlinux*}

fastdep:
	$(TOPDIR)/scripts/mkdep *.[Sch] > .depend

dep:
	$(CPP) -M *.S *.c > .depend

