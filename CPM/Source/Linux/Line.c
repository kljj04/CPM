// CPM/Source/Linux/Line.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Line.h>
#include <poll.h>
#include <sys/ioctl.h>

BOOLEAN CPWriteText(CSTRING8 Text, USIZE Count)
{
    return fwrite(Text, 1, Count, stdout) == Count && !fflush(stdout);
}

STATIC INT32 ReadByte(BOOLEAN Timed)
{
    struct pollfd Input = {STDIN_FILENO, POLLIN, 0};
    if (Timed && poll(&Input, 1, 60) == 0)
    {
        return -2;
    }
    UINT8 Byte;
    return read(STDIN_FILENO, &Byte, 1) == 1 ? Byte : -1;
}

STATIC USIZE ConsoleColumns(VOID)
{
    struct winsize Window = {0};
    ioctl(STDOUT_FILENO, TIOCGWINSZ, &Window);
    return Window.ws_col ? Window.ws_col : 80;
}

STATIC BOOLEAN EditLine(CPM_STRING *Line)
{
    USIZE Cursor = Line->Length;
    if (Cursor && !CPEdit(Line, &Cursor, CP_END, "", 0, ConsoleColumns()))
    {
        return FALSE;
    }

    INT32 Pending = -1;
    while (TRUE)
    {
        INT32 Byte = Pending >= 0 ? Pending : ReadByte(FALSE);
        Pending    = -1;
        CP_KEY Key;
        CHAR8  Text[4];
        USIZE  Count = 0;
        if (Byte < 0 || Byte == 3 || Byte == 4)
        {
            return FALSE;
        }
        if (Byte == '\n' || Byte == '\r')
        {
            return TRUE;
        }
        if (Byte == 27)
        {
            INT32 Code = ReadByte(TRUE);
            if (Code != '[' && Code != 'O')
            {
                Pending = Code;
                continue;
            }
            INT32 First = ReadByte(TRUE);
            Code        = First;
            while (Code >= 32 && Code < 64)
            {
                Code = ReadByte(TRUE);
            }
            if (Code == 'D')
            {
                Key = CP_LEFT;
            }
            else if (Code == 'C')
            {
                Key = CP_RIGHT;
            }
            else if (Code == 'H' || (Code == '~' && (First == '1' || First == '7')))
            {
                Key = CP_HOME;
            }
            else if (Code == 'F' || (Code == '~' && (First == '4' || First == '8')))
            {
                Key = CP_END;
            }
            else if (Code == '~' && First == '3')
            {
                Key = CP_DELETE;
            }
            else
            {
                continue;
            }
        }
        else if (Byte == 1)
        {
            Key = CP_HOME;
        }
        else if (Byte == 5)
        {
            Key = CP_END;
        }
        else if (Byte == 8 || Byte == 127)
        {
            Key = CP_BACKSPACE;
        }
        else if (Byte >= 32 && (Byte < 128 || (Byte >= 0xC2 && Byte <= 0xF4)))
        {
            Key     = CP_TEXT;
            Text[0] = (CHAR8) Byte;
            Count   = Byte < 128 ? 1 : Byte < 224 ? 2 : Byte < 240 ? 3 : 4;
            for (USIZE Index = 1; Index < Count; Index++)
            {
                INT32 Part = ReadByte(FALSE);
                if (Part < 128 || Part > 191)
                {
                    if (Part < 0)
                    {
                        return FALSE;
                    }
                    Pending = Part;
                    break;
                }
                Text[Index] = (CHAR8) Part;
            }
            if (Pending >= 0)
            {
                continue;
            }
            if ((Byte == 0xE0 && (UINT8) Text[1] < 0xA0) || (Byte == 0xED && (UINT8) Text[1] >= 0xA0) || (Byte == 0xF0 && (UINT8) Text[1] < 0x90) || (Byte == 0xF4 && (UINT8) Text[1] >= 0x90))
            {
                continue;
            }
        }
        else
        {
            continue;
        }

        if (!CPEdit(Line, &Cursor, Key, Text, Count, ConsoleColumns()))
        {
            return FALSE;
        }
    }
}

BOOLEAN CPConsoleRead(CPM_STRING *Line)
{
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))
    {
        return CPReadStream(Line);
    }
    struct termios Original;
    if (tcgetattr(STDIN_FILENO, &Original))
    {
        return FALSE;
    }
    struct termios Mode = Original;
    Mode.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    Mode.c_iflag &= ~(IXON | ISTRIP);
    Mode.c_cc[VMIN]  = 1;
    Mode.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &Mode))
    {
        return FALSE;
    }
    BOOLEAN Result = CPWriteText("\0337", 2) && EditLine(Line);
    INT32   Status;
    do
    {
        Status = tcsetattr(STDIN_FILENO, TCSANOW, &Original);
    } while (Status && errno == EINTR);
    return CPWriteText("\n", 1) && !Status && Result;
}
