// CPM/Source/Linux/Platform.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <sys/stat.h>
#include <fcntl.h>
#include <StdInc.h>
#include <Line.h>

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

CSTRING8 CPUserDirectory(VOID)
{
    return getenv("HOME");
}

FILE *CPOpenPrivate(CSTRING8 Path)
{
    INT32 Descriptor = open(Path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (Descriptor < 0)
    {
        return NULLPTR;
    }
    FILE *File = fdopen(Descriptor, "wb");
    if (!File)
    {
        close(Descriptor);
        unlink(Path);
    }
    return File;
}

BOOLEAN CPReadSecret(CPM_STRING *Line)
{
    if (fflush(stdout))
    {
        return FALSE;
    }
    if (!isatty(STDIN_FILENO))
    {
        return CPReadStream(Line);
    }
    struct termios Original;
    if (tcgetattr(STDIN_FILENO, &Original) != 0)
    {
        return FALSE;
    }
    struct termios Mode = Original;
    Mode.c_lflag &= ~(ECHO | ISIG);
    if (tcsetattr(STDIN_FILENO, TCSANOW, &Mode) != 0)
    {
        return FALSE;
    }
    BOOLEAN Result   = CPReadStream(Line);
    BOOLEAN Restored = tcsetattr(STDIN_FILENO, TCSANOW, &Original) == 0;
    putchar('\n');
    return Result && Restored;
}

BOOLEAN CPSystemKorean(VOID)
{
    return FALSE;
}

VOID CPDiscardPendingInput(VOID)
{
    if (isatty(STDIN_FILENO))
    {
        tcflush(STDIN_FILENO, TCIFLUSH);
    }
}

BOOLEAN CPComputerName(CPM_STRING *Name)
{
    CHAR8 Text[256] = {0};
    return gethostname(Text, sizeof(Text) - 1) == 0 && CPStringAppend(Name, Text);
}
