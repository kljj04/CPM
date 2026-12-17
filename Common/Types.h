// Common/Types.h
// CPM_CLI Project
// Copyright (C) 2026 CPM_CLI Developer kljj04

#pragma once

#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#undef CONST
#undef STATIC
#undef EXTERN
#undef INLINE
#undef VOLATILE
#undef CONSTEXPR
#undef NULLPTR
#undef NULL
#undef TRUE
#undef FALSE
#undef PACKED
#undef MS_ABI
#undef SYSV_ABI
#undef NORETURN
#undef ASM
#undef STATIC_ASSERT
#undef UINT128_MAX
#undef INT128_MAX
#undef INT128_MIN
#undef UINTN_MAX
#undef INTN_MAX
#undef INTN_MIN
#undef SIZE_MAX_VAL
#undef SSIZE_MAX
#undef SSIZE_MIN
#undef INT8_CONST
#undef INT16_CONST
#undef INT32_CONST
#undef INT64_CONST
#undef UINT8_CONST
#undef UINT16_CONST
#undef UINT32_CONST
#undef UINT64_CONST
#undef INTMAX_CONST
#undef UINTMAX_CONST

#define CONST                             const
#define STATIC                            static
#define EXTERN                            extern
#define INLINE                            inline
#define VOLATILE                          volatile
#define CONSTEXPR                         constexpr
#define NULLPTR                           nullptr
#define NULL                              ((VOID *) 0)
#define TRUE                              ((BOOLEAN) 1)
#define FALSE                             ((BOOLEAN) 0)
#define PACKED                            __attribute__((packed))
#define MS_ABI                            __attribute__((ms_abi))
#define SYSV_ABI                          __attribute__((sysv_abi))
#define NORETURN                          __attribute__((noreturn))
#define ASM                               __asm__ volatile
#define STATIC_ASSERT(Condition, Message) _Static_assert(Condition, Message)

typedef int8_t             INT8, SINT8;
typedef int16_t            INT16, SINT16;
typedef int32_t            INT32, SINT32;
typedef int64_t            INT64, SINT64;
typedef signed __int128    INT128, SINT128;
typedef uint8_t            UINT8;
typedef uint16_t           UINT16;
typedef uint32_t           UINT32;
typedef uint64_t           UINT64;
typedef unsigned __int128  UINT128;
typedef int_least8_t       LEASTINT8;
typedef int_least16_t      LEASTINT16;
typedef int_least32_t      LEASTINT32;
typedef int_least64_t      LEASTINT64;
typedef uint_least8_t      LEASTUINT8;
typedef uint_least16_t     LEASTUINT16;
typedef uint_least32_t     LEASTUINT32;
typedef uint_least64_t     LEASTUINT64;
typedef int_fast8_t        FASTINT8;
typedef int_fast16_t       FASTINT16;
typedef int_fast32_t       FASTINT32;
typedef int_fast64_t       FASTINT64;
typedef uint_fast8_t       FASTUINT8;
typedef uint_fast16_t      FASTUINT16;
typedef uint_fast32_t      FASTUINT32;
typedef uint_fast64_t      FASTUINT64;
typedef long               LONG;
typedef unsigned long      ULONG;
typedef long long          LLONG;
typedef unsigned long long ULLONG;
typedef intptr_t           INTPTR;
typedef uintptr_t          UINTPTR;
typedef intmax_t           INTMAX;
typedef uintmax_t          UINTMAX;
typedef ptrdiff_t          PTRDIFF;
typedef size_t             SIZE;
typedef UINTPTR            UINTN;
typedef INTPTR             INTN;
typedef void               VOID;
typedef UINT8              BOOLEAN;
typedef char               CHAR8;
typedef UINT16             CHAR16;
typedef _Float16           FLOAT16;
typedef float              FLOAT32;
typedef double             FLOAT64;
typedef VOID              *PVOID;
typedef CONST VOID        *PCVOID;
typedef VOID             **PPVOID;
typedef UINT8             *PUINT8;
typedef UINT16            *PUINT16;
typedef UINT32            *PUINT32;
typedef UINT64            *PUINT64;
typedef CONST UINT8       *PCUINT8;
typedef CONST UINT16      *PCUINT16;
typedef CONST UINT32      *PCUINT32;
typedef CONST UINT64      *PCUINT64;
typedef CHAR8             *PCHAR8;
typedef CHAR16            *PCHAR16;
typedef CONST CHAR8       *PCCHAR8;
typedef CONST CHAR16      *PCCHAR16;
typedef CHAR8             *STRING8;
typedef CHAR16            *STRING16;
typedef CONST CHAR8       *CSTRING8;
typedef CONST CHAR16      *CSTRING16;
#ifdef __linux__
typedef pid_t   PID;
typedef uid_t   UID;
typedef gid_t   GID;
typedef off_t   OFFSET;
typedef ssize_t SSIZE;
#else
typedef INT64 OFFSET;
typedef INTN  SSIZE;
#endif
typedef INT64 LOFFSET;
typedef INT64 OFFSET64;

#define BITINT(N) _BitInt(N)

#define UINTN_MAX    UINTPTR_MAX
#define INTN_MAX     INTPTR_MAX
#define INTN_MIN     INTPTR_MIN
#define SIZE_MAX_VAL SIZE_MAX
#define SSIZE_MAX    INTPTR_MAX
#define SSIZE_MIN    INTPTR_MIN

#define INT8_CONST(Value)    INT8_C(Value)
#define INT16_CONST(Value)   INT16_C(Value)
#define INT32_CONST(Value)   INT32_C(Value)
#define INT64_CONST(Value)   INT64_C(Value)
#define UINT8_CONST(Value)   UINT8_C(Value)
#define UINT16_CONST(Value)  UINT16_C(Value)
#define UINT32_CONST(Value)  UINT32_C(Value)
#define UINT64_CONST(Value)  UINT64_C(Value)
#define INTMAX_CONST(Value)  INTMAX_C(Value)
#define UINTMAX_CONST(Value) UINTMAX_C(Value)

#define UINT128_MAX (((UINT128) UINT64_MAX << 64) | (UINT128) UINT64_MAX)
#define INT128_MAX  ((INT128) (UINT128_MAX >> 1))
#define INT128_MIN  (-INT128_MAX - 1)

#define INT(N)  _BitInt(N)
#define UINT(N) unsigned _BitInt(N)

#define SMAX(N) ((INT(N))(UMAX(N) >> 1))
#define SMIN(N) ((INT(N))(-SMAX(N) - 1))
#define UMAX(N) ((UINT(N)) - 1)
#define UMIN(N) ((UINT(N)) 0)

#define TLOCAL thread_local
#define AUTO   auto