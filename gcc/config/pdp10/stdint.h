/* C99 integer types for the freestanding PDP-10 GCC target. */
#ifndef _PDP10_STDINT_H
#define _PDP10_STDINT_H

#include <limits.h>

#if CHAR_BIT != 9
#error "stdint.h requires nine-bit target bytes"
#endif

/* The standard exact widths 8, 16, 32 and 64 are unavailable.
   In particular, native long long has 71 value/sign bits in two
   36-bit words, not 64 bits.  Do not advertise padded types as
   exact-width types. */
typedef signed char int_least8_t;
typedef unsigned char uint_least8_t;
typedef short int_least16_t;
typedef unsigned short uint_least16_t;
typedef int int_least32_t;
typedef unsigned int uint_least32_t;
typedef long long int_least64_t;
typedef unsigned long long uint_least64_t;

typedef int int_fast8_t;
typedef unsigned int uint_fast8_t;
typedef int int_fast16_t;
typedef unsigned int uint_fast16_t;
typedef int int_fast32_t;
typedef unsigned int uint_fast32_t;
typedef long long int_fast64_t;
typedef unsigned long long uint_fast64_t;

typedef long long intmax_t;
typedef unsigned long long uintmax_t;

/* Both native word and byte pointers have a 36-bit representation. */
typedef int intptr_t;
typedef unsigned int uintptr_t;

/* Use the compiler's limits definitions, including the selected
   native 71-bit or raw 72-bit long long model.  Narrow integer
   limits and constant macros have the promoted type int. */
#define INT_LEAST8_MIN SCHAR_MIN
#define INT_LEAST8_MAX SCHAR_MAX
#define UINT_LEAST8_MAX UCHAR_MAX
#define INT_LEAST16_MIN SHRT_MIN
#define INT_LEAST16_MAX SHRT_MAX
#define UINT_LEAST16_MAX USHRT_MAX
#define INT_LEAST32_MIN INT_MIN
#define INT_LEAST32_MAX INT_MAX
#define UINT_LEAST32_MAX UINT_MAX
#define INT_LEAST64_MAX __LONG_LONG_MAX__
#define INT_LEAST64_MIN (-INT_LEAST64_MAX - 1LL)
#define UINT_LEAST64_MAX (INT_LEAST64_MAX * 2ULL + 1ULL)

#define INT_FAST8_MIN INT_MIN
#define INT_FAST8_MAX INT_MAX
#define UINT_FAST8_MAX UINT_MAX
#define INT_FAST16_MIN INT_MIN
#define INT_FAST16_MAX INT_MAX
#define UINT_FAST16_MAX UINT_MAX
#define INT_FAST32_MIN INT_MIN
#define INT_FAST32_MAX INT_MAX
#define UINT_FAST32_MAX UINT_MAX
#define INT_FAST64_MIN INT_LEAST64_MIN
#define INT_FAST64_MAX INT_LEAST64_MAX
#define UINT_FAST64_MAX UINT_LEAST64_MAX

#define INTMAX_MIN INT_LEAST64_MIN
#define INTMAX_MAX INT_LEAST64_MAX
#define UINTMAX_MAX UINT_LEAST64_MAX
#define INTPTR_MIN INT_MIN
#define INTPTR_MAX INT_MAX
#define UINTPTR_MAX UINT_MAX

/* GCC's bare target uses long for ptrdiff_t and unsigned long
   for size_t; unlike int, these limits carry the long suffix. */
#define PTRDIFF_MIN LONG_MIN
#define PTRDIFF_MAX LONG_MAX
#define SIZE_MAX ULONG_MAX
#define WCHAR_MIN INT_MIN
#define WCHAR_MAX INT_MAX
/* The freestanding library supplies neither signal.h nor wchar.h.
   No optional sig_atomic_t or wint_t interface is invented here. */

#define INT8_C(v) v
#define UINT8_C(v) v
#define INT16_C(v) v
#define UINT16_C(v) v
#define INT32_C(v) v
#define UINT32_C(v) v ## U
#define INT64_C(v) v ## LL
#define UINT64_C(v) v ## ULL
#define INTMAX_C(v) v ## LL
#define UINTMAX_C(v) v ## ULL

#endif
