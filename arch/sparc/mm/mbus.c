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

	printk("MMU REGISTER\n");
	printk("IMPL<%01x> VERS<%01x> SYSCNTRL<%04x> PSO<%d> RESV<%02x> NOFAULT<%d> ENABLE<%d>\n",
	       impl, vers, syscntrl, (int) pso, resv, (int) nofault, (int) enable);

	mod_typ = impl; mod_rev = vers;
	switch(mod_typ) {
	case MBUS_VIKING:
		printk("This is a VIKING Module %s\n",
		       (mod_rev == VIKING_REV_12 ? "V1.2" : (mod_rev == VIKING_REV_2 ?
							     "V2.x" : "V3.0")));
		break;
	case MBUS_ROSS:
		printk("This is a ROSS Module %s\n",
		       (mod_rev == ROSS_604_REV_CDE ? "604 Rev c, d, or e" :
			(mod_rev == ROSS_604_REV_F ? "604 Rev f" :
			 (mod_rev == ROSS_605 ? "605 Rev a, a.1, or a.2" :
			  "605 Rev b"))));
		break;
	default:
		printk("I don't know about module impl %d vers %d\n",
		       (int) mod_typ, (int) mod_rev);
		break;
	};

	printk("Boot processor ID %d Module ID %d (%s MBUS)\n",
	       get_cpuid(), get_modid(), (get_modid() == 0x8 ? "Level 1" : "Level 2"));

	return;
}
