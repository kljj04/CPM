// CPM/Source/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>

BOOLEAN CPStringReserve(CPM_STRING *String, USIZE Length)
{
    if (Length == SIZE_MAX)
    {
        return FALSE;
    }
    if (Length < String->Capacity)
    {
        return TRUE;
    }

    USIZE Capacity = String->Capacity ? String->Capacity : 64;
    while (Capacity <= Length)
    {
        Capacity = Capacity > SIZE_MAX / 2 ? Length + 1 : Capacity * 2;
    }

    CHAR8 *Data = realloc(String->Data, Capacity);
    if (!Data)
    {
        return FALSE;
    }
    String->Data         = Data;
    String->Capacity     = Capacity;
    Data[String->Length] = '\0';
    return TRUE;
}

BOOLEAN CPStringInsert(CPM_STRING *String, USIZE Position, CSTRING8 Text, USIZE Count)
{
    if (Position > String->Length || Count > SIZE_MAX - String->Length || !Text)
    {
        return FALSE;
    }

    CHAR8 *Copy = NULLPTR;
    if (String->Data && (UINTPTR) Text - (UINTPTR) String->Data <= String->Length && Count)
    {
        Copy = malloc(Count);
        if (!Copy)
        {
            return FALSE;
        }
        memcpy(Copy, Text, Count);
        Text = Copy;
    }
    if (!CPStringReserve(String, String->Length + Count))
    {
        free(Copy);
        return FALSE;
    }
    CHAR8 *Start = String->Data + Position;
    memmove(Start + Count, Start, String->Length - Position + 1);
    if (Count)
    {
        memcpy(Start, Text, Count);
    }
    String->Length += Count;
    free(Copy);
    return TRUE;
}

BOOLEAN CPStringAppend(CPM_STRING *String, CSTRING8 Text)
{
    return Text && CPStringInsert(String, String->Length, Text, strlen(Text));
}

VOID CPStringFree(CPM_STRING *String)
{
    free(String->Data);
    *String = (CPM_STRING) {0};
}
