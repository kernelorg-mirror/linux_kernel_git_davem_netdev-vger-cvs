/* $Id: bootstr.c,v 1.7 1996-06-09 14:28:10 ecd Exp $
 * bootstr.c:  Boot string/argument acquisition from the PROM.
 *
 * Copyright(C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/config.h>
#include <asm/oplib.h>

#define DEBUG_PROM0_BOOTARGS 1

static char barg_buf[256];

char *
prom_getbootargs(void)
{
	int iter;
	char *cp;

	switch(prom_vers) {
	case PROM_V0:
		cp = barg_buf;
		for(iter = 0; iter < 8; iter++) {
			strcpy(cp, (*(romvec->pv_v0bootargs))->argv[iter]);
#ifdef DEBUG_PROM0_BOOTARGS
			*(cp + strlen(cp)) = 0;
			prom_printf("%s\n", cp);
#endif
			cp += strlen(cp); *cp++=' ';
		}
		*cp = 0;
#ifdef DEBUG_PROM0_BOOTARGS
		prom_printf("%s\n", barg_buf);
#endif
		break;
	case PROM_V2:
	case PROM_V3:
		cp = barg_buf;
		strcpy(cp, *romvec->pv_v2bootargs.bootargs);
		cp += strlen(cp);
		*cp = 0;
		break;
        case PROM_AP1000:
	  /*
	   * Get message from host boot process.
	   */
#if CONFIG_AP1000
                ap_getbootargs(barg_buf);
#endif          
                break;
	default:
		barg_buf[0] = 0;
		break;
	}
	return barg_buf;
}
