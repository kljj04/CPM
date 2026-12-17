// CPM/Include/Line.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once
#include <StdInc.h>

typedef enum
{
    CP_LEFT,
    CP_RIGHT,
    CP_HOME,
    CP_END,
    CP_BACKSPACE,
    CP_DELETE,
    CP_TEXT
} CP_KEY;

BOOLEAN CPConsoleRead(CPM_STRING *Line);
BOOLEAN CPEdit(CPM_STRING *Line, USIZE *Cursor, CP_KEY Key, CSTRING8 Text, USIZE Count, USIZE Columns);
BOOLEAN CPWriteText(CSTRING8 Text, USIZE Count);
BOOLEAN CPReadStream(CPM_STRING *Line);
