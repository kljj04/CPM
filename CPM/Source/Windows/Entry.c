// CPM/Source/Windows/Entry.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Windows/Platform.h>

EXTERN INT32 Main(INT32 ArgC, CHAR8 **ArgV);

INT32 main(INT32 ArgC, CHAR8 **ArgV)
{
    WindowsEnableANSI();
    return Main(ArgC, ArgV);
}