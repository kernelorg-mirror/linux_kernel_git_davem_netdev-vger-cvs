#ifndef _PPC_INIT_H
#define _PPC_INIT_H

#if 0/*__GNUC__ > 2 || __GNUC_MINOR__ >= 90*/ /* egcs */
#define __init __attribute__ ((__section__ (".text.init")))
#define __initdata __attribute__ ((__section__ (".data.init")))
#define __initfunc(__arginit) \
	__arginit __init; \
	__arginit

#define __pmac __attribute__ ((__section__ (".text.pmac")))
#define __pmacdata __attribute__ ((__section__ (".data.pmac")))
#define __pmacfunc(__argpmac) \
	__argpmac __pmac; \
	__argpmac
	
#define __prep __attribute__ ((__section__ (".text.prep")))
#define __prepdata __attribute__ ((__section__ (".data.prep")))
#define __prepfunc(__argprep) \
	__argprep __prep; \
	__argprep
	
#define __INIT		.section	".text.init",#alloc,#execinstr
#define __FINIT	.previous
#define __INITDATA	.section	".data.init",#alloc,#write

#else /* not egcs */

#define __init
#define __initdata
#define __initfunc(x) x
	
#define __INIT
#define __FINIT
#define __INITDATA
	
#define __pmac
#define __pmacdata
#define __pmacfunc(x) x
	
#define __prep
#define __prepdata
#define __prepfunc(x) x
#endif /* egcs */
#endif
