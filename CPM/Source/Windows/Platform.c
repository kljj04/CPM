// CPM/Source/Windows/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <direct.h>
#include <windows.h>
#include <Windows/Platform.h>
#include <StdInc.h>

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

VOID WindowsEnableANSI(VOID)
{
    HANDLE Handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  Mode;

    if (!GetConsoleMode(Handle, &Mode))
    {
        fprintf(stderr, "GetConsoleMode failed: %lu\n", GetLastError());
        return;
    }

    if (!SetConsoleMode(Handle, Mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
    {
        fprintf(stderr, "SetConsoleMode failed: %lu\n", GetLastError());
        return;
    }

    printf("ANSI enabled.\n");
}
