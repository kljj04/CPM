// CPM/Source/Windows/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <direct.h>
#include <windows.h>
#include <Windows/Platform.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <StdInc.h>
#include <Texts.h>
#include <Line.h>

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

    return Attributes != INVALID_FILE_ATTRIBUTES && (Attributes & FILE_ATTRIBUTE_DIRECTORY);
}

VOID WindowsEnableANSI(VOID)
{
    HANDLE Handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  Mode;
    if (GetConsoleMode(Handle, &Mode))
    {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleMode(Handle, Mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
}

BOOLEAN WindowsReplaceFile(CSTRING8 From, CSTRING8 To)
{
    return MoveFileExA(From, To, MOVEFILE_REPLACE_EXISTING) != 0;
}

CSTRING8 CPUserDirectory(VOID)
{
    return getenv("USERPROFILE");
}

FILE *CPOpenPrivate(CSTRING8 Path)
{
    INT32 Descriptor = _open(Path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (Descriptor < 0)
    {
        return NULLPTR;
    }
    FILE *File = _fdopen(Descriptor, "wb");
    if (!File)
    {
        _close(Descriptor);
        remove(Path);
    }
    return File;
}

BOOLEAN CPReadSecret(CPM_STRING *Line)
{
    HANDLE Input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD  Original;
    if (fflush(stdout))
    {
        return FALSE;
    }
    if (!GetConsoleMode(Input, &Original))
    {
        return CPReadStream(Line);
    }
    if (!SetConsoleMode(Input, (Original | ENABLE_LINE_INPUT) & ~ENABLE_ECHO_INPUT))
    {
        return FALSE;
    }
    BOOLEAN Result   = CPReadStream(Line);
    BOOLEAN Restored = SetConsoleMode(Input, Original);
    putchar('\n');
    return Result && Restored;
}

BOOLEAN CPSystemKorean(VOID)
{
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_KOREAN;
}

VOID CPDiscardPendingInput(VOID)
{
    HANDLE Input = GetStdHandle(STD_INPUT_HANDLE);
    DWORD  Mode;
    if (GetConsoleMode(Input, &Mode))
    {
        FlushConsoleInputBuffer(Input);
    }
}

BOOLEAN CPComputerName(CPM_STRING *Name)
{
    WCHAR Wide[256];
    CHAR8 Text[768];
    DWORD Length = sizeof(Wide) / sizeof(Wide[0]);
    if (!GetComputerNameExW(ComputerNamePhysicalDnsHostname, Wide, &Length))
    {
        return FALSE;
    }
    return WideCharToMultiByte(CP_UTF8, 0, Wide, -1, Text, sizeof(Text), NULLPTR, NULLPTR) > 0 && CPStringAppend(Name, Text);
}
