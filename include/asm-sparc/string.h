/* string.h: External definitions for optimized assembly string
 *           routines for the Linux Kernel.
 *
 * Copyright (C) 1995 David S. Miller (davem@caip.rutgers.edu)
 */

#ifndef _SPARC_STRING_H
#define _SPARC_STRING_H

extern __inline__ size_t strlen(const char * str)
{
  const char *sc;

  for (sc = str; *sc != '\0'; ++sc)
    /* nothing */;
  return sc - str;

#if 0
  register size_t retval;

  __asm__ __volatile__("or %%g0, %1, %%g1\n\t"
		       "ldsb [%%g1], %%g2\n\t"
		       "cmp %%g2, 0x0\n\t"
		       "be,a 2f\n\t"
		       "or %%g0, %%g0, %0\n\t"
		       "add %%g1, 0x1, %%g1\n\t"
		       "1: ldsb [%%g1], %%g2\n\t"
		       "cmp %%g2, 0x0\n\t"
		       "bne,a 1b\n\t"
		       "add %%g1, 0x1, %%g1\n\t"
		       "sub %%g1, %1, %0\n\t"
		       "2:" :
		       "=r" (retval) :
		       "r" (str) :
		       "g1", "g2");

  return retval;
#endif
}

/* Eric Youngdale wrote this strcmp() 05/04/95 */
extern __inline__ int strcmp(const char* str1, const char* str2)
{
  register signed char __res;

  while (1) {
    if ((__res = *str1 - *str2++) != 0 || !*str1++)
      break;
  }

  return __res;

#if 0
  register unsigned int tmp1=0, tmp2=0;
  register int retval=0;

  __asm__ __volatile__("b 1f\n\t"
		       "     ldsb [%1],%3\n\t"
		       "3:   ldsb [%2],%4\n\t"
		       "     cmp %4,0\n\t"
		       "     be 2f\n\t"
		       "     cmp %3,%4\n\t"
		       "     be 4f\n\t"
		       "     add %1,1,%1\n\t"
		       "     b 5f\n\t"
		       "     sub %3,%4,%0\n\t"
		       "4:   ldsb [%1],%3\n\t"
		       "     add %2,1,%2\n\t"
		       "1:   cmp %3,0\n\t"
		       "     bne 3b\n\t"
		       "     ldsb [%1],%3\n\t"
		       "2:   ldsb [%1],%3\n\t"
		       "     ldsb [%2],%1\n\t"
		       "     sub %3,%1,%0\n\t"
		       "5:\n\t" :
		       "=r" (retval), "=r" (str1), "=r" (str2),
		       "=r" (tmp1), "=r" (tmp2) :
		       "0" (retval), "1" (str1), "2" (str2),
		       "3" (tmp1), "4" (tmp2));

  return retval;
#endif
}

extern __inline__ int strncmp(const char* str1, const char* str2, size_t strlen)
{
  register signed char __res = 0;

  while (strlen) {
    if ((__res = *str1 - *str2++) != 0 || !*str1++)
      break;
    strlen--;
  }

  return __res;

#if 0
  register int retval;

  __asm__ __volatile__("cmp %3, 0x0\n\t"
		       "be 2f\n\t"
		       "or %%g0, %%g0, %%o3\n\t"
		       "or %%g0, %1, %0\n\t"
		       "or %%g0, %2, %%o1\n\t"
		       "or %%g0, %3, %%o2\n\t"
		       "ldub [%0], %%g3\n\t"
		       "1: ldub [%%o1], %%g2\n\t"
		       "sub %%g3, %%g2, %%g2\n\t"
		       "or %%g0, %%g2, %%o3\n\t"
		       "sll %%g2, 24, %%g2\n\t"
		       "cmp %%g2, 0x0\n\t"
		       "bne 2f\n\t"
		       "add %%o1, 0x1, %%o1\n\t"
		       "cmp %%g3, 0x0\n\t"
		       "be 2f\n\t"
		       "add %0, 0x1, %0\n\t"
		       "addcc %%o2, -1, %%o2\n\t"
		       "bne,a 1b\n\t"
		       "ldub [%0], %%g3\n\t"
		       "2: sll %%o3, 24, %0\n\t"
		       "sra %0, 24, %0\n\t" :
		       "=r" (retval) :
		       "r" (str1), "r" (str2), "r" (strlen) :
		       "o1", "o2", "o3", "g2", "g3");
  return retval;
#endif
}


extern __inline__ char *strcpy(char* dest, const char* source)
{
  char *tmp = dest;

  while ((*dest++ = *source++) != '\0')
    /* nothing */;
  return tmp;

#if 0
  register char *retval=0;

  __asm__ __volatile__("or %%g0, %2, %0\n\t"
		       "ldub [%1], %%g3\n\t"
		       "1: stb %%g3, [%2]\n\t"
		       "add %1, 0x1, %1\n\t"
		       "add %2, 0x1, %2\n\t"
		       "cmp %%g3, 0x0\n\t"
		       "bne,a 1b\n\t"
		       "ldub [%1], %%g3\n\t" :
		       "=r" (retval), "=r" (source), "=r" (dest) :
		       "0" (retval), "1" (source), "2" (dest) :
		       "g3");

  return retval;
#endif
}

extern __inline__ char *strncpy(char *dest, const char *source, size_t cpylen)
{
  char *tmp = dest;

  while (cpylen-- && (*dest++ = *source++) != '\0')
    /* nothing */;

  return tmp;

#if 0
  register char tmp=0;
  register char *retval=0;

  __asm__ __volatile__("or %%g0, %1, %0\n\t"
		       "1: cmp %4, 0x0\n\t"
		       "be 2f\n\t"
		       "ldub [%1], %3\n\t"
		       "add %1, 0x1, %1\n\t"
		       "stb %3, [%2]\n\t"
		       "sub %4, 0x1, %4\n\t"
		       "ba 1b\n\t"
		       "add %2, 0x1, %2\n\t" :
		       "=r" (retval), "=r" (dest), "=r" (source), 
		       "=r"(tmp), "=r" (cpylen) :
		       "0" (retval), "1" (dest), "2" (source), 
		       "3" (tmp), "4" (cpylen));

  return retval;
#endif
}

extern __inline__ char *strcat(char *dest, const char *src)
{
  char *tmp = dest;

  while (*dest)
    dest++;
  while ((*dest++ = *src++) != '\0')
    ;

  return tmp;

#if 0
  register char *retval = 0;
  register char temp=0;

  __asm__ __volatile__("or %%g0, %1, %0\n\t"
		       "1: ldub [%1], %3\n\t"
		       "cmp %3, 0x0\n\t"
		       "bne,a 1b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "2: ldub [%2], %3\n\t"
		       "stb %3, [%1]\n\t"
		       "add %1, 0x1, %1\n\t"
		       "cmp %3, 0x0\n\t"
		       "bne 2b\n\t"
		       "add %2, 0x1, %2\n\t" :
		       "=r" (retval), "=r" (dest), "=r" (src), "=r" (temp) :
		       "0" (retval), "1" (dest), "2" (src), "3" (temp));

  return retval;
#endif
}

extern __inline__ char *strncat(char *dest, const char *src, size_t len)
{
  char *tmp = dest;

  if (len) {
    while (*dest)
      dest++;
    while ((*dest++ = *src++)) {
      if (--len == 0)
	break;
    }
  }

  return tmp;

#if 0
  register char *retval;
  register char temp=0;

  __asm__ __volatile__("or %%g0, %1, %0\n\t"
		       "1: ldub [%1], %3\n\t"
		       "cmp %3, 0x0\n\t"
		       "bne,a 1b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "2: ldub [%2], %3\n\t"
		       "stb %3, [%1]\n\t"
		       "add %1, 0x1, %1\n\t"
		       "add %3, -1, %3\n\t"
		       "cmp %3, 0x0\n\t"
		       "bne 2b\n\t"
		       "add %2, 0x1, %2\n\t" :
		       "=r" (retval), "=r" (dest), "=r" (src),
		       "=r" (len), "=r" (temp) :
		       "0" (retval), "1" (dest), "2" (src), "3" (len), "4" (temp));

  return retval;
#endif
}

extern __inline__ char *strchr(const char *src, int c)
{
  for(; *src != c; ++src)
    if (*src == '\0')
      return NULL;
  return (char *) src;

#if 0
  register char *retval;

  __asm__ __volatile__("or %%g0, %2, %%g1\n\t"
		       "or %%g0, %1, %0\n\t"
		       "sll %%g1, 24, %%g1\n\t"
		       "ldsb [%0], %%g3\n\t"
		       "b 3f\n\t"
		       "sra %%g1, 24, %%g1\n\t"
		       "1: cmp %%g4, 0x0\n\t"
		       "bne 2f\n\t"
		       "add %0, 0x1, %0\n\t"
		       "b 4f\n\t"
		       "or %%g0, %%g0, %0\n\t"
		       "2: ldsb [%0], %%g3\n\t"
		       "3: cmp %%g3, %%g1\n\t"
		       "bne 1b\n\t"
		       "ldub [%0], %%g4\n\t"
		       "4:" :
		       "=r" (retval) :
		       "r" (src), "r" (c) :
		       "g1", "g3", "g4");


  return retval;
#endif
}

extern __inline__ char *strpbrk(const char *cs, const char *ct)
{
  const char *sc1,*sc2;

  for( sc1 = cs; *sc1 != '\0'; ++sc1) {
    for( sc2 = ct; *sc2 != '\0'; ++sc2) {
      if (*sc1 == *sc2)
	return (char *) sc1;
    }
  }
  return NULL;

#if 0
  register char temp1, temp2;
  register char *scratch;
  register char *trick;

  __asm__ __volatile__("or %%g0, %1, %4\n\t"
		       "1: ldub [%0], %2\n\t"
		       "2: ldub [%1], %3\n\t"
		       "cmp %3, %2\n\t"
		       "be 3f\n\t"
		       "nop\n\t"
		       "cmp %3, 0x0\n\t"
		       "bne 2b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "or %%g0, %4, %1\n\t"
		       "b 1b\n\t"
		       "add %0, 0x1, %0\n\t"
		       "3: or %%g0, %0, %5\n\t" :
		       "=r" (cs) :
		       "0" (cs), "r" (ct), "r" (temp1=0), "r" (temp2=0),
		       "r" (scratch=0), "r" (trick=0));

  return trick;
#endif
}

      
extern __inline__ size_t strspn(const char *s, const char *accept)
{
  const char *p;
  const char *a;
  size_t count = 0;

  for (p = s; *p != '\0'; ++p) {
    for (a = accept; *a != '\0'; ++a) {
      if (*p == *a)
	break;
    }
    if (*a == '\0')
      return count;
    ++count;
  }

  return count;

#if 0
  register char temp1, temp2;
  register char* scratch;
  register size_t trick;

  __asm__ __volatile__("or %%g0, %1, %4\n\t"
		       "1: ldub [%0], %2\n\t"
		       "2: ldub [%1], %3\n\t"
		       "cmp %3, 0x0\n\t"
		       "be 3f\n\t"
		       "cmp %3, %2\n\t"
		       "bne 2b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "add %0, 0x1, %0\n\t"
		       "b 1b\n\t"
		       "add %5, 0x1, %5\n\t"
		       "3: or %%g0, %0, %4\n\t" :
		       "=r" (s) :
		       "r" (accept), "r" (temp1=0), "r" (temp2=0), 
		       "r" (scratch=0), "r" (trick=0), "0" (s));

  return trick;
#endif
}

extern __inline__ char *strtok(char *s, const char *ct)
{
  char *sbegin, *send;

  sbegin  = s ? s : ___strtok;
  if (!sbegin) {
    return NULL;
  }
  sbegin += strspn(sbegin,ct);
  if (*sbegin == '\0') {
    ___strtok = NULL;
    return( NULL );
  }
  send = strpbrk( sbegin, ct);
  if (send && *send != '\0')
    *send++ = '\0';
  ___strtok = send;
  return (sbegin);

#if 0
  static char* old; /* frob this kludge for now */
  register char *tok;

  if (s == (char *) 0)
    {
      if (old == (char *) 0)
	{
	  return (char *) 0;
	}
      else
	s = old;
    }

  s += strspn(s, ct);
  if(*s == '\0')
    {
      old = (char *) 0;
      return (char *) 0;
    }

  tok = s;
  s = strpbrk(tok, ct);
  if (s == (char *) 0)
    old = (char *) 0;
  else
    {
      *s = '\0';
      old = s + 1;
    }
  return tok;
#endif
}
	

extern __inline__ void *memset(void *src, int c, size_t count)
{
  char *xs = (char *) src;

  while (count--)
    *xs++ = c;

  return src;

#if 0
  register void *retval = 0;

  __asm__ __volatile__("b 2f\n\t"
		       "or %%g0, %1, %0\n\t"
		       "1: add %1, 0x1, %1\n\t"
		       "2: add %3, -1, %3\n\t"
		       "cmp %3, -1\n\t"
		       "bne,a 1b\n\t"
		       "stb %2, [%1]\n\t" :
		       "=r" (retval), "=r" (src), "=r" (c), "=r" (count) :
		       "0" (retval), "1" (src), "2" (c), "3" (count));

  return retval;
#endif
}

extern __inline__ void *memcpy(void *dest, const void *src, size_t count)
{
  char *tmp = (char *) dest, *s = (char *) src;

  while (count--)
    *tmp++ = *s++;

  return dest;

#if 0
  register void *retval = 0;
  register char tmp = 0;

  __asm__ __volatile__("or %%g0, %1, %0\n\t"
		       "add %3, -1, %3\n\t"
		       "cmp %3, -1\n\t"
		       "be 2f\n\t"
		       "1: ldub [%2], %4\n\t"
		       "add %2, 0x1, %2\n\t"
		       "add %3, -1, %3\n\t"
		       "cmp %3, -1\n\t"
		       "stb %4, [%1]\n\t"
		       "bne 1b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "2: " :
		       "=r" (retval), "=r" (dest), "=r" (src), 
		       "=r" (count), "=r" (tmp) :
		       "0" (retval), "1" (dest), "2" (src), 
		       "3" (count), "4" (tmp));

  return retval;
#endif
}

extern __inline__ void *memmove(void *dest, const void *src, size_t count)
{
  char *tmp, *s;

  if (dest <= src) {
    tmp = (char *) dest;
    s = (char *) src;
    while (count--)
      *tmp++ = *s++;
  }
  else {
    tmp = (char *) dest + count;
    s = (char *) src + count;
    while (count--)
      *--tmp = *--s;
  }

  return dest;

#if 0
  register void *retval = 0;
  register char tmp = 0;

  __asm__ __volatile__("or %%g0, %1, %1\n\t"
		       "add %3, -1, %3\n\t"
		       "cmp %3, -1\n\t"
		       "be 2f\n\t"
		       "1: ldub [%2], %4\n\t"
		       "add %2, 0x1, %2\n\t"
		       "add %3, -1, %3\n\t"
		       "cmp %3, -1\n\t"
		       "stb %4, [%1]\n\t"
		       "bne 1b\n\t"
		       "add %1, 0x1, %1\n\t"
		       "2: " :
		       "=r" (retval), "=r" (dest), "=r" (src), 
		       "=r" (count), "=r" (tmp) :
		       "0" (retval), "1" (dest), "2" (src), 
		       "3" (count), "4" (tmp));

  return retval;
#endif
}

extern __inline__ int memcmp(const void *cs, const void *ct, size_t count)
{
  const unsigned char *su1, *su2;
  signed char res = 0;

  for( su1 = cs, su2 = ct; 0 < count; ++su1, ++su2, count--)
    if ((res = *su1 - *su2) != 0)
      break;
  return res;

#if 0
  register int retval;
  register unsigned long tmp1, tmp2;

  __asm__ __volatile__("or %%g0, %1, %0\n\t"
		       "cmp %3, 0x0\n\t"
		       "ble,a 3f\n\t"
		       "or %%g0, %%g0, %0\n\t"
		       "1: ldub [%1], %4\n\t"
		       "ldub [%2], %5\n\t"
		       "cmp %4, %5\n\t"
		       "be,a 2f\n\t"
		       "add %1, 0x1, %1\n\t"
		       "bgeu 3f\n\t"
		       "or %%g0, 0x1, %0\n\t"
		       "b 3f\n\t"
		       "or %%g0, -1, %0\n\t"
		       "2: add %3, -1, %3\n\t"
		       "cmp %3, 0x0\n\t"
		       "bg 1b\n\t"
		       "add %2, 0x1, %2\n\t"
		       "or %%g0, %%g0, %0\n\t"
		       "3: " :
		       "=r" (retval) :
		       "r" (cs), "r" (ct), "r" (count), 
		       "r" (tmp1=0), "r" (tmp2=0));

  return retval;
#endif
}

#endif /* !(_SPARC_STRING_H) */
