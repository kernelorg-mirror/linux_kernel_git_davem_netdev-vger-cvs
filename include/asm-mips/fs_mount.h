/* $Id: fs_mount.h,v 1.1 1997-04-17 20:36:23 jj Exp $
 * fs_mount.h:  Definitions for mount structure conversions.
 *
 * Copyright (C) 1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

/* No conversions are actually needed on this platform: */
#define nfs_super_data_conv(__x) __x
#define ncp_super_data_conv(__x) __x
#define smb_super_data_conv(__x) __x
