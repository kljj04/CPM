// CPM/Source/Windows/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <windows.h>
#include <direct.h>
#include <errno.h>
#include <Platform.h>

INT32 WindowsCreateDirectory(CSTRING8 Path)
{
    if (_mkdir(Path) != 0 && errno != EEXIST)
    {
        return -1;
    }

    return 0;
}

BOOLEAN WindowsFileExists(CSTRING8 Path)
{
    UINT32 Attributes = GetFileAttributesA(Path);

    return Attributes != INVALID_FILE_ATTRIBUTES && !(Attributes & FILE_ATTRIBUTE_DIRECTORY);
}

BOOLEAN WindowsDirectoryExists(CSTRING8 Path)
{
    UINT32 Attributes = GetFileAttributesA(Path);

    return Attributes != INVALID_FILE_ATTRIBUTES && !(Attributes & FILE_ATTRIBUTE_DIRECTORY);
}