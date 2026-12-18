// CPM/Source/Line.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Line.h>

STATIC BOOLEAN ReadStreamLine(CPM_STRING *Line)
{
    CHAR8 Chunk[1024];
    while (fgets(Chunk, sizeof(Chunk), stdin))
    {
        if (!CPStringAppend(Line, Chunk))
        {
            return FALSE;
        }
        if (Line->Length && Line->Data[Line->Length - 1] == '\n')
        {
            Line->Data[--Line->Length] = '\0';
            break;
        }
    }
    if (ferror(stdin) || (feof(stdin) && !Line->Length))
    {
        return FALSE;
    }
    if (Line->Length && Line->Data[Line->Length - 1] == '\r')
    {
        Line->Data[--Line->Length] = '\0';
    }
    return TRUE;
}

BOOLEAN CPReadStream(CPM_STRING *Line)
{
    CPM_STRING Input  = {0};
    BOOLEAN    Result = ReadStreamLine(&Input);
    if (Result && Input.Length)
    {
        CPStringFree(Line);
        *Line = Input;
    }
    else
    {
        CPStringFree(&Input);
    }
    return Result;
}

BOOLEAN CPReadLine(CPM_STRING *Line)
{
    return CPReadLineWithInitial(Line, "");
}

BOOLEAN CPReadLineWithInitial(CPM_STRING *Line, CSTRING8 Initial)
{
    if (!Line || !CPStringReserve(Line, 0))
    {
        return FALSE;
    }
    Line->Length  = 0;
    Line->Data[0] = '\0';
    if ((Initial && !CPStringAppend(Line, Initial)) || fflush(stdout) || !CPConsoleRead(Line))
    {
        Line->Length  = 0;
        Line->Data[0] = '\0';
        return FALSE;
    }
    return TRUE;
}

STATIC USIZE Previous(CSTRING8 Data, USIZE Position)
{
    if (Position)
    {
        do
        {
            Position--;
        } while (Position && ((UINT8) Data[Position] & 0xC0) == 0x80);
    }
    return Position;
}

STATIC USIZE Next(CSTRING8 Data, USIZE Position)
{
    if (Data[Position])
    {
        do
        {
            Position++;
        } while (((UINT8) Data[Position] & 0xC0) == 0x80);
    }
    return Position;
}

BOOLEAN CPEdit(CPM_STRING *Line, USIZE *Cursor, CP_KEY Key, CSTRING8 Text, USIZE Count, USIZE Columns)
{
    USIZE Start = *Cursor;
    USIZE End   = Start;
    switch (Key)
    {
        case CP_LEFT:
            *Cursor = Previous(Line->Data, Start);
            break;
        case CP_RIGHT:
            *Cursor = Next(Line->Data, Start);
            break;
        case CP_HOME:
            *Cursor = 0;
            break;
        case CP_END:
            *Cursor = Line->Length;
            break;
        case CP_BACKSPACE:
            Start = Previous(Line->Data, Start);
            break;
        case CP_DELETE:
            End = Next(Line->Data, End);
            break;
        case CP_TEXT:
            if (!CPStringInsert(Line, Start, Text, Count))
            {
                return FALSE;
            }
            *Cursor += Count;
            break;
    }
    if (Start != End)
    {
        memmove(Line->Data + Start, Line->Data + End, Line->Length - End + 1);
        Line->Length -= End - Start;
        *Cursor = Start;
    }

    USIZE Budget = Columns > 42 ? Columns - 42 : 8;
    Start        = *Cursor;
    while (Start)
    {
        USIZE Index = Previous(Line->Data, Start);
        USIZE Width = Start - Index == 1 ? 1 : 2;
        if (Width > Budget)
        {
            break;
        }
        Budget -= Width;
        Start = Index;
    }
    End = *Cursor;
    while (End < Line->Length)
    {
        USIZE Index = Next(Line->Data, End);
        USIZE Width = Index - End == 1 ? 1 : 2;
        if (Width > Budget)
        {
            break;
        }
        Budget -= Width;
        End = Index;
    }
    return CPWriteText("\0338\033[K", 5) && CPWriteText(Line->Data + Start, End - Start) && CPWriteText("\0338", 2) && CPWriteText(Line->Data + Start, *Cursor - Start);
}
