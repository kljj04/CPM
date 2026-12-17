// CPM/Source/Help.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Help.h>

INT32 CPMPrintHelp(VOID)
{
    printf(COLOR_BRAND "CPM" ANSI_RESET " - C Package Manager\n\n");

    printf(COLOR_INFO "Usage:" ANSI_RESET " cpm <command> [arguments]\n\n");

    printf(COLOR_BRAND "Commands:" ANSI_RESET "\n");
    printf(COLOR_INFO "  init" ANSI_RESET "       Initialize a new project\n");
    printf(COLOR_INFO "  build" ANSI_RESET "      Build the current project\n");
    printf(COLOR_INFO "  install" ANSI_RESET "    Install dependencies\n");
    printf(COLOR_INFO "  remove" ANSI_RESET "     Remove a package\n");
    printf(COLOR_INFO "  search" ANSI_RESET "     Search for packages\n");
    printf(COLOR_INFO "  help" ANSI_RESET "       Display this help message\n");

    printf("\n" COLOR_BRAND "Flags:" ANSI_RESET "\n");
    printf(COLOR_INFO "  -h, --help" ANSI_RESET "     Show this help message\n");
    printf(COLOR_INFO "  -v, --version" ANSI_RESET "  Show the version of CPM\n");

    return CPM_SUCCESS;
}
