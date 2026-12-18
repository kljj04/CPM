// Common/Progress.h
// CPM Project

#pragma once

#include <StdInc.h>

typedef struct
{
    CSTRING8 Label;
    INT32    Percent;
    BOOLEAN  Interactive;
    BOOLEAN  Color;
} CPM_PROGRESS;

VOID CPProgressStart(CPM_PROGRESS *Progress, CSTRING8 Label);
VOID CPProgressUpdate(CPM_PROGRESS *Progress, UINT64 Done, UINT64 Total);
VOID CPProgressFinish(CPM_PROGRESS *Progress, BOOLEAN Success);
