#!/bin/sh
#
# Try to determine the architecture for which we are about
# to build the Linux kernel for.  After the first detection
# we cache our findings in $(TOPDIR)/.arch which remains
# until the next 'make mrproper'.
#
# Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
#
OS_SYS=`uname -a | awk '{ print $1 }'`
OSVERS=`uname -a | awk '{ print $3 }'`
MACH=`uname -a | awk '{ print $11 }'`
ARCH=.arch

if [ ! -f ${ARCH} ]; then

	case "$OS_SYS" in
	SunOS)
		echo "sparc" >${ARCH}
		;;
	OSF1)
		echo "alpha" >${ARCH}
		;;
	Linux)
		case "$MACH" in
		i*86)
			echo "i386" >${ARCH}
			;;
		alpha)
			echo "alpha" >${ARCH}
			;;
		sparc)
			echo "sparc" >${ARCH}
			;;
		esac
	esac

fi

cat ${ARCH}
