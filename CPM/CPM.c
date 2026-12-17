// CPM.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Help.h>
#include <Init.h>
#include <Build.h>

INT32 Main(INT32 ArgC, CHAR8 **ArgV)
{
    if (ArgC == 1)
    {
        return CPMPrintHelp();
    }

    if (strcmp(ArgV[1], "init") == 0)
    {
        return CPMInit();
    }

    if (strcmp(ArgV[1], "build") == 0 && ArgC == 2)
    {
        return CPMBuild();
    }

    fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Unknown command '%s'.\n", ArgV[1]);
    return CPM_USAGE;
}
