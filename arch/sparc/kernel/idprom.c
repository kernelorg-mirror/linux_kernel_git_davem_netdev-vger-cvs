/* idprom.c: Routines to load the idprom into kernel addresses and
 *           interpret the data contained within.
 *
 * Because they use the IDPROM's machine type field, some of the
 * virtual address cache probings on the sun4c are done here.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/types.h>
#include <asm/openprom.h>
#include <asm/idprom.h>
#include <asm/asi.h>       /* ldb_sun4m_bypass() */
#include <asm/machines.h>  /* Fun with Sun released architectures. */

struct idp_struct *idprom;
static struct idp_struct idprom_buff;

/* The address of the EEPROM */
int    eeprom_address;

/* Here is the master table of Sun machines which use some implementation
 * of the Sparc CPU and have a meaningful IDPROM machtype value that we
 * know about.  See asm-sparc/machines.h for imperical constants.
 */
struct Sun_Machine_Models Sun_Machines[NUM_SUN_MACHINES] = {
/* First, Sun4's */
{ "Sun 4/200 Series", (SM_SUN4 | SM_4_260) },
{ "Sun 4/100 Series", (SM_SUN4 | SM_4_110) },
{ "Sun 4/300 Series", (SM_SUN4 | SM_4_330) },
{ "Sun 4/400 Series", (SM_SUN4 | SM_4_470) },
/* Now, Sun4c's */
{ "Sun4c SparcStation 1", (SM_SUN4C | SM_4C_SS1) },
{ "Sun4c SparcStation IPC", (SM_SUN4C | SM_4C_IPC) },
{ "Sun4c SparcStation 1+", (SM_SUN4C | SM_4C_SS1PLUS) },
{ "Sun4c SparcStation SLC", (SM_SUN4C | SM_4C_SLC) },
{ "Sun4c SparcStation 2", (SM_SUN4C | SM_4C_SS2) },
{ "Sun4c SparcStation ELC", (SM_SUN4C | SM_4C_ELC) },
{ "Sun4c SparcStation IPX", (SM_SUN4C | SM_4C_IPX) },
/* Finally, early Sun4m's */
{ "Sun4m SparcSystem 600", (SM_SUN4M | SM_4M_SS60) },
{ "Sun4m ??? SS50 ???", (SM_SUN4M | SM_4M_SS50) },
{ "Sun4m ??? SS40 ???", (SM_SUN4M | SM_4M_SS40) },
/* One entry for the OBP arch's which are sun4d, sun4e, and newer sun4m's */
{ "Sun4M OBP based system", (SM_SUN4M_OBP | 0x0) } };

void
sparc_display_systype(unsigned char machtyp)
{
	int i;

	for(i = 0; i<NUM_SUN_MACHINES; i++) {
		if(Sun_Machines[i].id_machtype == machtyp) {
			printk("Machine: %s\n", Sun_Machines[i].name);
			break;
		}
	}
	if(i == NUM_SUN_MACHINES)
		printk("Uh oh, IDPROM had bogus id_machtype value <%x>\n", machtyp);
	return;
}

extern int num_segmaps, num_contexts;

/* #define DEBUG_GET_IDPROM */

void get_idprom(void)
{
  int eeprom_node;
  
  eeprom_node = find_node (prom_nextchild (prom_node_root), "eeprom");
  if(eeprom_node != 0) {
#ifdef DEBUG_GET_IDPROM
	  printk("EEPROM node: 0x%x\n", eeprom_node);
#endif
	  eeprom_address = prom_getint (eeprom_node, "address");
	  idprom = (struct idp_struct *) (eeprom_address + IDPROM_OFFSET);
  } else if(prom_getprop(prom_node_root,"idprom", &idprom_buff, 
			 sizeof(struct idp_struct)) >= 0) {
	  /* P3: idprom is usually short. Aurora - 16 bytes. */
	  idprom = &idprom_buff;
  } else {
	  printk("cannot find IDPROM.\n");
  }

  sparc_display_systype(idprom->id_machtype);

  printk("Ethernet address: %x:%x:%x:%x:%x:%x\n",
	 idprom->id_eaddr[0], idprom->id_eaddr[1], idprom->id_eaddr[2],
	 idprom->id_eaddr[3], idprom->id_eaddr[4], idprom->id_eaddr[5]);

  return;
}

/* find_vac_size() returns the number of bytes in the VAC (virtual
 * address cache) on this machine.
 */

int
find_vac_size(void)
{
  int vac_prop_len;
  int vacsize = 0;
  int node_root;

  node_root = prom_nextnode(0);
  vac_prop_len = prom_proplen(node_root, "vac-size");
  if(vac_prop_len != -1) {
    vacsize = prom_getint(node_root, "vac-size");
    return vacsize;
  } else {
    switch(idprom->id_machtype) {
    case (SM_SUN4C | SM_4C_SS1):     /* SparcStation1 */
    case (SM_SUN4C | SM_4C_IPC):     /* SparcStation IPX */
    case (SM_SUN4C | SM_4C_SS1PLUS): /* SparcStation1+ */
    case (SM_SUN4C | SM_4C_SLC):     /* SparcStation SLC */
    case (SM_SUN4C | SM_4C_SS2):     /* SparcStation2 Cache-Chip BUG! */
    case (SM_SUN4C | SM_4C_ELC):     /* SparcStation ELC */
    case (SM_SUN4C | SM_4C_IPX):     /* SparcStation IPX */
      return 65536;
    default:
      printk("find_vac_size: Can't determine size of VAC, bailing out...\n");
      halt();
      break;
    }
  };
}

/* find_vac_linesize() returns the size in bytes of the VAC linesize */ 

int
find_vac_linesize(void)
{
  int vac_prop_len;
  int node_root;

  node_root = prom_nextnode(0);
  vac_prop_len =prom_proplen(node_root, "vac-linesize");

  if(vac_prop_len != -1)
    return prom_getint(node_root, "vac-linesize");
  else {
    switch(idprom->id_machtype) {
    case (SM_SUN4C | SM_4C_SS1):     /* SparcStation1 */
    case (SM_SUN4C | SM_4C_IPC):     /* SparcStation IPC */
    case (SM_SUN4C | SM_4C_SS1PLUS): /* SparcStation1+ */
    case (SM_SUN4C | SM_4C_SLC):     /* SparcStation SLC */
      return 16;
    case (SM_SUN4C | SM_4C_SS2):     /* SparcStation2 Cache-Chip BUG! */
    case (SM_SUN4C | SM_4C_ELC):     /* SparcStation ELC */
    case (SM_SUN4C | SM_4C_IPX):     /* SparcStation IPX */
      return 32;
    default:
      printk("find_vac_linesize: Can't determine VAC linesize, bailing out...\n");
      halt();
      break;
    }
  };
}

int
find_vac_hwflushes(void)
{
  register int len, node_root;
  int tmp1, tmp2;

  node_root = prom_nextnode(0);

  /* Sun 4/75 has typo in prom_node, it's a dash instead of an underscore
   * in the property name. :-(
   */
  len = prom_getprop(node_root, "vac_hwflush", (char *) &tmp1, sizeof(int));
  if(len != 4) tmp1=0;
  len = prom_getprop(node_root, "vac-hwflush", (char *) &tmp2, sizeof(int));
  if(len != 4) tmp2=0;

  if((tmp1==0) && (tmp2==0)) {
	  printk("find_vac_hwflushes: Cannot probe for value...\n");
	  halt();
  }

  return (tmp1|tmp2);
}

