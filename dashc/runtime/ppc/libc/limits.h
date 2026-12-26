#ifndef DASH_LIMITS_H
#define DASH_LIMITS_H
#define CHAR_BIT 8
#define INT_MAX __INT_MAX__
#define INT_MIN (-INT_MAX - 1)
#define UINT_MAX (INT_MAX * 2U + 1)
#define SHRT_MAX __SHRT_MAX__
#define LONG_MAX __LONG_MAX__
#define LONG_MIN (-LONG_MAX - 1L)
#define ULONG_MAX (LONG_MAX * 2UL + 1)
#define USHRT_MAX (SHRT_MAX * 2 + 1)
#endif
