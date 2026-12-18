// Common/Hash.h
// CPM Project

#pragma once

#include <StdInc.h>

typedef struct
{
    UINT32 State[8];
    UINT8  Block[64];
    UINT64 Bytes;
    USIZE  Used;
} CPM_SHA256;

VOID    CPMHashInit(CPM_SHA256 *Hash);
VOID    CPMHashUpdate(CPM_SHA256 *Hash, PCVOID Data, USIZE Length);
VOID    CPMHashFinish(CPM_SHA256 *Hash, UINT8 Digest[32]);
BOOLEAN CPMHashFile(FILE *File, UINT8 Digest[32]);
VOID    CPMHashHex(CONST UINT8 Digest[32], CHAR8 Hex[65]);
