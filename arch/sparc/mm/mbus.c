/* mbus.c: MBUS probing routines, called from kernel/probe.c
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/openprom.h>
#include <asm/page.h>
#include <asm/pgtable.h>
#include <asm/asi.h>
#include <asm/mbus.h>
#include <asm/viking.h>  /* Viking specific defines. */

/* #define DEBUG_MBUS */

void
probe_mbus(void)
{
	register unsigned int mreg;
	register int impl, vers, syscntrl, pso, resv, nofault, enable;
	register int mod_typ, mod_rev;

	mreg = srmmu_get_mmureg();
	impl = (mreg & SRMMU_CTREG_IMPL_MASK) >> SRMMU_CTREG_IMPL_SHIFT;
	vers = (mreg & SRMMU_CTREG_VERS_MASK) >> SRMMU_CTREG_VERS_SHIFT;
	syscntrl = (mreg & SRMMU_CTREG_SYSCNTRL_MASK) >> SRMMU_CTREG_SYSCNTRL_SHIFT;
	pso = (mreg & SRMMU_CTREG_PSO_MASK) >> SRMMU_CTREG_PSO_SHIFT;
	resv = (mreg & SRMMU_CTREG_RESV_MASK) >> SRMMU_CTREG_RESV_SHIFT;
	nofault = (mreg & SRMMU_CTREG_NOFAULT_MASK) >> SRMMU_CTREG_NOFAULT_SHIFT;
	enable = (mreg & SRMMU_CTREG_ENABLE_MASK) >> SRMMU_CTREG_ENABLE_SHIFT;

#ifdef DEBUG_MBUS
	printk("MMU REGISTER\n");
	printk("IMPL<%01x> VERS<%01x> SYSCNTRL<%04x> PSO<%d> RESV<%02x> NOFAULT<%d> ENABLE<%d>\n",
	       impl, vers, syscntrl, (int) pso, resv, (int) nofault, (int) enable);
#endif

	mod_typ = impl; mod_rev = vers;
	printk("MBUS: ");
	switch(mod_typ) {
	case MBUS_VIKING:
		if(mod_rev == VIKING_REV_12) {
			/* SPARCclassic's STP1010 may be produced under other name */
			printk("VIKING Module V1.2 or a STP1010\n");
		} else {
			printk("VIKING Module %s\n",
			       (mod_rev == VIKING_REV_2 ? "V2.x" : "V3.0"));
		}
		printk("Enabling Viking features...\n");
		mreg |= (VIKING_DCENABLE | VIKING_ICENABLE | VIKING_SBENABLE |
			 VIKING_TCENABLE | VIKING_DPENABLE);
		srmmu_set_mmureg(mreg);
		break;
	case MBUS_ROSS:
		printk("ROSS Module %s\n",
		       (mod_rev == ROSS_604_REV_CDE ? "604 Rev c, d, or e" :
			(mod_rev == ROSS_604_REV_F ? "604 Rev f" :
			 (mod_rev == ROSS_605 ? "605 Rev a, a.1, or a.2" :
			  "605 Rev b"))));
		/* Enable ROSS specific features here... */
		break;
	case MBUS_LSI:
		if(mod_rev == LSI_L64815) {
			printk("LSI L64815\n");
		} else {
			printk("LSI Logics module\n");
		}
		/* Enable LSI specific features here... */
		break;
	case MBUS_FMI:
		if(mod_rev == FMI_AURORA) {
			printk("Fujitsu MB86904 or higher\n");  /* MB86905 etc. */
		} else {
			printk("Fujitsu module\n");      /* TI,TMS390Z55 */
		}
		/* Enable Fujitsu specific features here... */
		break;
	default:
		printk("I don't know about module impl %d vers %d\n",
		       (int) mod_typ, (int) mod_rev);
		break;
	};

	/* AIEEE, should get this from the prom... */
	printk("Boot processor ID %d Module ID %d (%s MBUS)\n",
	       get_cpuid(), get_modid(), (get_modid() == 0x8 ? "Level 1" : "Level 2"));

	return;
}
