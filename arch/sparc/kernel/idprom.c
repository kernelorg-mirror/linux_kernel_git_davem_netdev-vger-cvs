/* idprom.c: Routines to load the idprom into kernel addresses and
 *           interpret the data contained within.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#include <linux/kernel.h>

#include <asm/types.h>
#include <asm/openprom.h>
#include <asm/idprom.h>
#include <asm/asi.h>       /* ldb_sun4m_bypass() */

struct idp_struct *idprom;

/* The address of the EEPROM */
int    eeprom_address;

extern int num_segmaps, num_contexts;

void get_idprom(void)
{
  int eeprom_node;
  
  eeprom_node = find_node (prom_nextchild (prom_node_root), "eeprom");
  printk ("EEPROM node: 0x%x\n", eeprom_node);
  
  eeprom_address = prom_getint (eeprom_node, "address");
  idprom = (struct idp_struct *) (eeprom_address + IDPROM_OFFSET);

#ifdef SUN4M
  /* Do we need this code now? */
  if (idprom->id_eaddr[0] != 0x08 ||
      idprom->id_eaddr[1] != 0x00 ||
      idprom->id_eaddr[2] != 0x20)
    {
      /* This can't be the idprom, next try is sun4m */
      unsigned idp_addr;
      char* knl_idp_addr;
      int i;

      idp_addr = IDPROM_ADDR_M;
      knl_idp_addr = (char *) &idprom;

      for(i = 0; i<IDPROM_SIZE; i++)
	*knl_idp_addr++ = ldb_sun4m_bypass(idp_addr++);
    }
#endif
 
/* Enable the following while we are still debugging this stuff. */
#if 1
  printk("Ethernet address: %x:%x:%x:%x:%x:%x\n",
	 idprom->id_eaddr[0], idprom->id_eaddr[1], idprom->id_eaddr[2],
	 idprom->id_eaddr[3], idprom->id_eaddr[4], idprom->id_eaddr[5]);
#endif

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
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
    case 0x55:
    case 0x56:
    case 0x57:
      return 65536;
    default:
      return -1;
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
    case 0x51:
    case 0x52:
    case 0x53:
    case 0x54:
      return 16;
    case 0x55:
    case 0x56:
    case 0x57:
      return 32;
    default:
      return -1;
    }
  };
}

int
find_vac_hwflushes(void)
{
  register int len, node_root;
  int tmp1, tmp2;

  node_root = prom_nextnode(0);
  len = prom_proplen(node_root, "vac_hwflush");

#ifdef DEBUG_IDPROM
  printf("DEBUG: find_vac_hwflushes: proplen vac_hwflush=0x%x\n", len);
#endif

  /* Sun 4/75 has typo in prom_node, it's a dash instead of an underscore
   * in the property name. :-(
   */
  len |= prom_proplen(node_root, "vac-hwflush");

#ifdef DEBUG_IDPROM
  printf("DEBUG: find_vac_hwflushes: proplen vac-hwflush=0x%x\n", len);
#endif

  len = prom_getprop(node_root, "vac_hwflush", (char *) &tmp1, sizeof(int));
  if(len != 4) tmp1=0;
  len = prom_getprop(node_root, "vac-hwflush", (char *) &tmp2, sizeof(int));
  if(len != 4) tmp2=0;

  return (tmp1|tmp2);
}

void
find_mmu_num_segmaps(void)
{
  register int root_node;

  root_node = prom_nextnode(0);
  num_segmaps = prom_getint_default(root_node, "mmu-npmg", 128);

  return;
}

void
find_mmu_num_contexts(void)
{
  register int root_node;

  root_node = prom_nextnode(0);
  num_contexts = prom_getint_default(root_node, "mmu-nctx", 8);

  return;
}

