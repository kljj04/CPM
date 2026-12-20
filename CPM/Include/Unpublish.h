// CPM/Include/Unpublish.h
// CPM Project

#pragma once

#include <StdInc.h>

typedef struct
{
    CHAR8 Data[340];
    USIZE Length;
} CPM_UNPUBLISH_RESPONSE;

INT32 CPMUnpublish(CSTRING8 Identity);
