// Common/Platform.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <StdInc.h>

INT32   LinuxCreateDirectory(CSTRING8 Path);
INT32   WindowsCreateDirectory(CSTRING8 Path);
BOOLEAN LinuxFileExists(CSTRING8 Path);
BOOLEAN WindowsFileExists(CSTRING8 Path);
BOOLEAN LinuxDirectoryExists(CSTRING8 Path);
BOOLEAN WindowsDirectoryExists(CSTRING8 Path);

typedef struct
{
    CHAR8 *Data;
    USIZE  Length;
    USIZE  Capacity;
} CPM_STRING;

BOOLEAN CPStringReserve(CPM_STRING *String, USIZE Length);
BOOLEAN CPStringInsert(CPM_STRING *String, USIZE Position, CSTRING8 Text, USIZE Count);
BOOLEAN CPStringAppend(CPM_STRING *String, CSTRING8 Text);
VOID    CPStringFree(CPM_STRING *String);
BOOLEAN CPReadLine(CPM_STRING *Line);

STATIC INLINE INT32 CPCreateDirectory(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsCreateDirectory(Path);
#else
    return LinuxCreateDirectory(Path);
#endif
}

STATIC INLINE INT32 CPCreateFile(CSTRING8 Path)
{
    FILE *File = fopen(Path, "w");

    if (File == NULLPTR)
    {
        return -1;
    }

    if (fclose(File))
    {
        return -1;
    }

    return 0;
}

STATIC INLINE BOOLEAN CPFileExists(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsFileExists(Path);
#else
    return LinuxFileExists(Path);
#endif
}

STATIC INLINE BOOLEAN CPDirectoryExists(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsDirectoryExists(Path);
#else
    return LinuxDirectoryExists(Path);
#endif
}
