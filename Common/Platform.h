// Common/Platform.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <Types.h>
#include <stdio.h>

INT32   LinuxCreateDirectory(CSTRING8 Path);
INT32   WindowsCreateDirectory(CSTRING8 Path);
BOOLEAN LinuxFileExists(CSTRING8 Path);
BOOLEAN WindowsFileExists(CSTRING8 Path);
BOOLEAN LinuxDirectoryExists(CSTRING8 Path);
BOOLEAN WindowsDirectoryExists(CSTRING8 Path);

STATIC INLINE INT32 CreateDirectory(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsCreateDirectory(Path);
#else
    return LinuxCreateDirectory(Path);
#endif
}

STATIC INLINE INT32 CreateFile(CSTRING8 Path)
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

STATIC INLINE BOOLEAN FileExists(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsFileExists(Path);
#else
    return LinuxFileExists(Path);
#endif
}

STATIC INLINE BOOLEAN DirectoryExists(CSTRING8 Path)
{
#ifdef _WIN32
    return WindowsDirectoryExists(Path);
#else
    return LinuxDirectoryExists(Path);
#endif
}