/*
 *	$Id$
 *
 *	Zorro Bus Services -- Exported Symbols
 *
 *	Copyright (C) 1998 Geert Uytterhoeven
 */

#include <linux/module.h>
#include <linux/zorro.h>

    /* Board configuration */

EXPORT_SYMBOL(zorro_find);
EXPORT_SYMBOL(zorro_get_board);
EXPORT_SYMBOL(zorro_config_board);
EXPORT_SYMBOL(zorro_unconfig_board);

    /* Z2 memory */

EXPORT_SYMBOL(zorro_unused_z2ram);

