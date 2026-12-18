// CPM/Source/Windows/Line.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <windows.h>
#include <StdInc.h>
#include <Line.h>

BOOLEAN CPWriteText(CSTRING8 Text, USIZE Count)
{
    WCHAR Wide[256];
    while (Count)
    {
        USIZE Size = Count > 256 ? 256 : Count;
        while (Size && Size < Count && ((UINT8) Text[Size] & 0xC0) == 0x80)
        {
            Size--;
        }
        INT32 Length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Text, (INT32) Size, Wide, 256);
        DWORD Written;
        if (!Length || !WriteConsoleW(GetStdHandle(STD_OUTPUT_HANDLE), Wide, Length, &Written, NULLPTR) || Written != (DWORD) Length)
        {
            return FALSE;
        }
        Text += Size;
        Count -= Size;
    }
    return TRUE;
}

STATIC BOOLEAN EditLine(HANDLE Input, HANDLE Output, CPM_STRING *Line)
{
    USIZE Cursor = Line->Length;
    if (Cursor)
    {
        CONSOLE_SCREEN_BUFFER_INFO Info;
        if (!GetConsoleScreenBufferInfo(Output, &Info) || !CPEdit(Line, &Cursor, CP_END, "", 0, Info.dwSize.X))
        {
            return FALSE;
        }
    }

    WCHAR High = 0;
    while (TRUE)
    {
        INPUT_RECORD Record;
        DWORD        Read;
        if (!ReadConsoleInputW(Input, &Record, 1, &Read) || !Read)
        {
            return FALSE;
        }
        if (Record.EventType != KEY_EVENT || !Record.Event.KeyEvent.bKeyDown)
        {
            continue;
        }
        KEY_EVENT_RECORD Event     = Record.Event.KeyEvent;
        WCHAR            Character = Event.uChar.UnicodeChar;
        CHAR8            Text[4];
        INT32            Count = 0;
        CP_KEY           Key;
        if (Character == 3)
        {
            return FALSE;
        }
        if (Event.wVirtualKeyCode == VK_RETURN)
        {
            return TRUE;
        }
        if (Event.wVirtualKeyCode == VK_LEFT)
        {
            Key = CP_LEFT;
        }
        else if (Event.wVirtualKeyCode == VK_RIGHT)
        {
            Key = CP_RIGHT;
        }
        else if (Event.wVirtualKeyCode == VK_HOME || Character == 1)
        {
            Key = CP_HOME;
        }
        else if (Event.wVirtualKeyCode == VK_END || Character == 5)
        {
            Key = CP_END;
        }
        else if (Event.wVirtualKeyCode == VK_BACK)
        {
            Key = CP_BACKSPACE;
        }
        else if (Event.wVirtualKeyCode == VK_DELETE)
        {
            Key = CP_DELETE;
        }
        else if (Character >= 32 && Character != 127)
        {
            if (Character >= 0xD800 && Character <= 0xDBFF)
            {
                High = Character;
                continue;
            }
            WCHAR   Pair[] = {High, Character};
            BOOLEAN Joined = High && Character >= 0xDC00 && Character <= 0xDFFF;
            High           = 0;
            Count          = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, Joined ? Pair : &Character, Joined ? 2 : 1, Text, sizeof(Text), NULLPTR, NULLPTR);
            if (!Count)
            {
                continue;
            }
            Key = CP_TEXT;
        }
        else
        {
            continue;
        }
        High = 0;
        CONSOLE_SCREEN_BUFFER_INFO Info;
        if (!GetConsoleScreenBufferInfo(Output, &Info))
        {
            return FALSE;
        }
        for (UINT32 Index = 0; Index < Event.wRepeatCount; Index++)
        {
            if (!CPEdit(Line, &Cursor, Key, Text, Count, Info.dwSize.X))
            {
                return FALSE;
            }
        }
    }
}

BOOLEAN CPConsoleRead(CPM_STRING *Line)
{
    HANDLE Input  = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE Output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  Original;
    DWORD  Mode;
    if (!GetConsoleMode(Input, &Original) || !GetConsoleMode(Output, &Mode))
    {
        return CPReadStream(Line);
    }
    if (!SetConsoleMode(Input, Original & ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT | ENABLE_VIRTUAL_TERMINAL_INPUT)))
    {
        return FALSE;
    }
    BOOLEAN Result   = CPWriteText("\0337", 2) && EditLine(Input, Output, Line);
    BOOLEAN Restored = SetConsoleMode(Input, Original);
    return CPWriteText("\r\n", 2) && Restored && Result;
}
