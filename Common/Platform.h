// Common/Platform.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <StdInc.h>

#ifndef _WIN32
#include <sys/wait.h>
#endif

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

BOOLEAN  CPStringReserve(CPM_STRING *String, USIZE Length);
BOOLEAN  CPStringInsert(CPM_STRING *String, USIZE Position, CSTRING8 Text, USIZE Count);
BOOLEAN  CPStringAppend(CPM_STRING *String, CSTRING8 Text);
VOID     CPStringFree(CPM_STRING *String);
BOOLEAN  CPReadLine(CPM_STRING *Line);
BOOLEAN  CPReadSecret(CPM_STRING *Line);
CSTRING8 CPUserDirectory(VOID);
BOOLEAN  CPSystemKorean(VOID);
BOOLEAN  CPComputerName(CPM_STRING *Name);
FILE    *CPOpenPrivate(CSTRING8 Path);
BOOLEAN  CPReadLineWithInitial(CPM_STRING *Line, CSTRING8 Initial);
VOID     CPDiscardPendingInput(VOID);

#ifdef _WIN32
BOOLEAN WindowsReplaceFile(CSTRING8 From, CSTRING8 To);
#endif

STATIC INLINE BOOLEAN CPReplaceFile(CSTRING8 From, CSTRING8 To)
{
#ifdef _WIN32
    return WindowsReplaceFile(From, To);
#else
    return rename(From, To) == 0;
#endif
}

STATIC INLINE BOOLEAN CPIsInteractive(VOID)
{
#ifdef _WIN32
    return _isatty(_fileno(stdin)) && _isatty(_fileno(stdout));
#else
    return isatty(fileno(stdin)) && isatty(fileno(stdout));
#endif
}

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

STATIC INLINE BOOLEAN CPDefaultBuildCommand(CPM_STRING *Command, BOOLEAN Makefile, CSTRING8 Path, USIZE Length)
{
    if (!Makefile)
    {
        while (Length && Path[Length - 1] != '/' && Path[Length - 1] != '\\')
        {
            Length--;
        }
        if (!Length)
        {
            Path   = ".";
            Length = 1;
        }
    }

#ifdef _WIN32
    if (!CPStringAppend(Command, Makefile ? "make -f \"" : "cmake -S \""))
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Length; Index++)
    {
        CHAR8 Character = Path[Index] == '\\' ? '/' : Path[Index];
        if (!CPStringInsert(Command, Command->Length, &Character, 1))
        {
            return FALSE;
        }
    }
    CSTRING8 Options = Makefile ? "\" -j%NUMBER_OF_PROCESSORS%" : "\" -B build && cmake --build build --parallel";
#else
    if (!CPStringAppend(Command, Makefile ? "make -f '" : "cmake -S '"))
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Length; Index++)
    {
        CSTRING8 Character = Path + Index;
        CSTRING8 Text      = *Character == '\'' ? "'\\''" : Character;
        USIZE    Count     = Text == Character ? 1 : 4;
        if (!CPStringInsert(Command, Command->Length, Text, Count))
        {
            return FALSE;
        }
    }
    CSTRING8 Options = Makefile ? "' -j$(nproc)" : "' -B build && cmake --build build --parallel";
#endif
    return CPStringAppend(Command, Options);
}

STATIC INLINE INT32 CPBuildExitStatus(INT32 Status)
{
#ifdef _WIN32
    return Status;
#else
    if (WIFEXITED(Status))
    {
        return WEXITSTATUS(Status);
    }
    if (WIFSIGNALED(Status))
    {
        return 128 + WTERMSIG(Status);
    }
    return CPM_ERROR;
#endif
}
