# Makefile for making ELF bootable images for booting on CHRP
# using Open Firmware.
#
# Geert Uytterhoeven	September 1997
#
# Based on coffboot by Paul Mackerras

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

CFLAGS	= -O -fno-builtin -DSTDC_HEADERS -I$(TOPDIR)/include
LD_ARGS = -T ../vmlinux.lds -Ttext 0x00800000
SYSTEM = $(TOPDIR)/vmlinux

OBJS = crt0.o start.o main.o misc.o string.o zlib.o image.o # initrd.o
LIBS = $(TOPDIR)/lib/lib.a


all:	$(TOPDIR)/zImage

znetboot: zImage
#	cp zImage /tftpboot/vmlinux

znetboot.initrd: zImage.initrd
#	cp zImage.initrd /tftpboot/vmlinux

floppy:
	# copy to a msdos floppy?

floppy.initrd:
	# copy to a msdos floppy?

piggyback: piggyback.c
	$(HOSTCC) -DKERNELBASE=$(KERNELBASE) -o piggyback piggyback.c

elfextract: elfextract.c
	$(HOSTCC) $(CFLAGSINC) -o elfextract elfextract.c

vmlinux.gz: $(SYSTEM) elfextract
	./elfextract $(SYSTEM) | gzip -vf9 > vmlinux.gz

image.o: vmlinux.gz piggyback
	./piggyback image < vmlinux.gz | $(AS) -o image.o

#initrd.o: ramdisk.image.gz piggyback
#	./piggyback initrd < ramdisk.image.gz | $(AS) -o initrd.o

zImage: $(OBJS)
	$(LD) $(LD_ARGS) -o $@ $(OBJS) $(LIBS)

# just here to match coffboot/Makefile
vmlinux.coff:

vmlinux.coff.initrd:


clean:
	rm -f piggyback
	rm -f $(OBJS) elfextract vmlinux.gz zImage

fastdep:
	$(TOPDIR)/scripts/mkdep *.[Sch] > .depend

dep:
	$(CPP) -M *.S *.c > .depend

