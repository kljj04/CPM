// CPM/Source/Linux/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <sys/stat.h>
#include <errno.h>
#include <Platform.h>
#include <stdio.h>

INT32 LinuxCreateDirectory(CSTRING8 Path)
{
    if (mkdir(Path, 0755) != 0 && errno != EEXIST)
    {
        return -1;
    }

    return 0;
}

BOOLEAN LinuxFileExists(CSTRING8 Path)
{
    struct stat Stat;

    if (stat(Path, &Stat) != 0)
    {
        return FALSE;
    }

    return S_ISREG(Stat.st_mode);
}

BOOLEAN LinuxDirectoryExists(CSTRING8 Path)
{
    struct stat Stat;

    if (stat(Path, &Stat) != 0)
    {
        return FALSE;
    }

    return S_ISDIR(Stat.st_mode);
}