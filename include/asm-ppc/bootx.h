/*
 * This file describes the structure passed from the BootX application
 * (for MacOS) when it is used to boot Linux.
 *
 * Written by Benjamin Herrenschmidt.
 */
#ifndef __ASM_BOOTX_H__
#define __ASM_BOOTX_H__

/*
 * Here are the boot informations that are passed to the bootstrap
 * Note that the kernel arguments and the device tree are appended
 * at the end of this structure.
 */
typedef struct boot_infos
{
	/* Version of this structure */
	unsigned long	version;

	/* backward compatible down to version */
	unsigned long	compatible_version;

	void*		phys_me;	/* phys address of this structure */
	void*		phys_stack;	/* phys stack bottom (128k bytes) */
	void*		phys_kernel;	/* phys address of kernel image */
	
	/* The device tree (internal addresses relative to the beginning
	 * of the tree, device tree offset relative to the beginning
	 * of this structure).
	 */
	unsigned long	deviceTreeOffset;	/* Device tree offset */
	unsigned long	deviceTreeSize;		/* Size of the device tree */
		
	/* Some infos about the current MacOS display */
	unsigned long	dispDeviceRect[4];	/* left,top,right,bottom */
	unsigned long	dispDeviceDepth;	/* (8, 16 or 32) */
	unsigned char*	dispDeviceBase;		/* base address (physical) */
	unsigned long	dispDeviceRowBytes;	/* rowbytes (in bytes) */
 
	/* Optional offset in the registry to the current MacOS display.
	 * WARNING: Can (and will for BootX 0.1) be 0.
	 */
	void*		dispDeviceRegEntryOffset;

	/* Optional pointer to boot ramdisk (physical address) */
	void*		ramDisk;	/* Optional ramdisk image (or NULL) */
	unsigned long	ramDiskSize;	/* size of ramdisk image */
	
	/* Offset to kernel command line arguments */
	unsigned long	kernelParamsOffset;
	
} boot_infos_t;

#endif
