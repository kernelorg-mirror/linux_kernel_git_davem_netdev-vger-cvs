/* $Id: p1275.c,v 1.2 1997-02-25 20:00:17 jj Exp $
 * p1275.c: Sun IEEE 1275 PROM low level interface routines
 *
 * Copyright (C) 1996,1997 Jakub Jelinek (jj@sunsite.mff.cuni.cz)
 */

#include <linux/config.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/string.h>

#include <asm/openprom.h>
#include <asm/oplib.h>
#include <asm/spitfire.h>
#include <asm/system.h>

#define p1275sect __attribute__ ((__section__ (".p1275")))

static void (*prom_cif_handler)(long *) p1275sect;
static unsigned long prom_cif_stack;
static void (*prom_do_it)(void);
static unsigned long prom_args [23] p1275sect;
static char prom_buffer [4096] p1275sect;

static void prom_doit (void) p1275sect;

static void prom_doit (void)
{
	__asm__ __volatile__ ("
	save	%0, -0xc0, %%sp;
	mov	%%g4, %%l0
	mov	%%g6, %%l1
	call	%1;
	 mov	%2, %%o0;
	mov	%%l0, %%g4
	mov	%%l1, %%g6
	restore;
	" : : "r" (prom_cif_stack), "r" (prom_cif_handler), "r" (prom_args) :
	"g1", "g2", "g3", "g5", "g7");
}

long p1275_cmd (char *service, long fmt, ...)
{
	char *p = prom_buffer, *q;
	unsigned long flags;
	int nargs, nrets, i;
	va_list list;
	long attrs, x;
	long ctx = 0;
	
	save_and_cli(flags);
	ctx = spitfire_get_primary_context ();
	if (ctx) {
		flushw_user ();
		spitfire_set_primary_context (0);
	}
	prom_args[0] = (unsigned long)p;		/* service */
	strcpy (p, service);
	p = strchr (p, 0) + 1;
	prom_args[1] = nargs = (fmt & 0x0f);		/* nargs */
	prom_args[2] = nrets = ((fmt & 0xf0) >> 4); 	/* nrets */
	attrs = (fmt & (~0xff));
	va_start(list, fmt);
	for (i = 0; i < nargs; i++, attrs >>= 3) {
		switch (attrs & 0x7) {
		case P1275_ARG_NUMBER:
			prom_args[i + 3] = va_arg(list, long); break;
		case P1275_ARG_IN_STRING:
			strcpy (p, va_arg(list, char *));
			prom_args[i + 3] = (unsigned long)p;
			p = strchr (p, 0) + 1;
			break;
		case P1275_ARG_OUT_BUF:
			(void) va_arg(list, char *);
			prom_args[i + 3] = (unsigned long)p;
			x = va_arg(list, long);
			i++; attrs >>= 3;
			p += (int)x;
			prom_args[i + 3] = x;
			break;
		case P1275_ARG_IN_BUF:
			q = va_arg(list, char *);
			prom_args[i + 3] = (unsigned long)p;
			x = va_arg(list, long);
			i++; attrs >>= 3;
			p += (int)x;
			memcpy (p, q, (int)x);
			prom_args[i + 3] = x;
			break;
		case P1275_ARG_OUT_32B:
			(void) va_arg(list, char *);
			prom_args[i + 3] = (unsigned long)p;
			p += 32;
			break;
		case P1275_ARG_IN_FUNCTION:
			/* FIXME: This should make a function in our <4G
			 * section, which will call the argument,
			 * so that PROM can call it.
			 */
			prom_args[i + 3] = va_arg(list, long); break;
		}
	}
	va_end(list);
	(*prom_do_it)();
	attrs = fmt & (~0xff);
	va_start(list, fmt);
	for (i = 0; i < nargs; i++, attrs >>= 3) {
		switch (attrs & 0x7) {
		case P1275_ARG_NUMBER:
		case P1275_ARG_IN_STRING:
		case P1275_ARG_IN_FUNCTION:
		case P1275_ARG_IN_BUF:
			break;
		case P1275_ARG_OUT_BUF:
			p = va_arg(list, char *);
			x = va_arg(list, long);
			memcpy (p, (char *)prom_args[i + 3], (int)x);
			i++; attrs >>= 3;
			break;
		case P1275_ARG_OUT_32B:
			p = va_arg(list, char *);
			memcpy (p, (char *)prom_args[i + 3], 32);
			break;
		}
	}
	va_end(list);
	x = prom_args [nargs + 3];
	if (ctx)
		spitfire_set_primary_context (ctx);
	restore_flags(flags);
	return x;
}

void prom_cif_init(void *cif_handler, void *cif_stack)
{
	prom_cif_handler = (void (*)(long *))cif_handler;
	prom_cif_stack = (unsigned long)cif_stack;
        prom_do_it = prom_doit;
}
