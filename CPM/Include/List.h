// CPM/Include/List.h
// CPM Project

#pragma once

#include <StdInc.h>

typedef struct
{
    CPM_STRING *Items;
    USIZE       Count;
    USIZE       Capacity;
} LIST_PATHS;

INT32   CPMList(CSTRING8 Kind, CSTRING8 Format);
BOOLEAN CPMWriteBuildConfig(FILE *File, BOOLEAN Makefile, BOOLEAN Explicit);
BOOLEAN CPMUpdateExplicitConfig(CPM_STRING *Path, CPM_STRING *Backup, BOOLEAN *HadOriginal);
BOOLEAN CPMFinishExplicitConfig(CONST CPM_STRING *Path, CONST CPM_STRING *Backup, BOOLEAN HadOriginal, BOOLEAN Keep);

VOID CPMPrintAvailableHeaders(VOID);

VOID CPMWarnHeaderConflicts(VOID);
