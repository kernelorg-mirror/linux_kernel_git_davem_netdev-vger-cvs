/* Routines to test for presence/absence of hardware registers:
 * see arch/m68k/mm/hwtest.c.
 * These are both defined as __initfunc, so don't use them outside the
 * initialisation sequence!
 *  -- PMM <pmaydell@chiark.greenend.org.uk> 05/1998
 */
 
extern int hwreg_present(volatile void *regp);
extern int hwreg_write(volatile void *regp, unsigned short val);

