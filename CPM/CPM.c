
// CPM.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <Types.h>
#include <Color.h>
#include <Platform.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

STATIC BOOLEAN ReadLine(CHAR8 *Buffer, size_t Size)
{
    if (fgets(Buffer, Size, stdin) == NULLPTR)
    {
        return FALSE;
    }

    size_t Length = strcspn(Buffer, "\r\n");

    if (Buffer[Length] == '\0')
    {
        INT32 Character = getchar();

        if (Character != '\n' && Character != EOF)
        {
            while ((Character = getchar()) != '\n' && Character != EOF)
            {
            }

            return FALSE;
        }
    }

    Buffer[Length] = '\0';
    return TRUE;
}

INT32 Main(INT32 ArgC, CHAR8 **ArgV)
{
    if (ArgC == 1)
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

        return 0;
    }

    if (strcmp(ArgV[1], "init") == 0)
    {
        CHAR8  Buffer[256];
        CHAR8  Name[256];
        CHAR8  Author[256];
        CHAR8  Version[256];
        CHAR8  Description[256];
        FILE  *File = NULLPTR;
        LONG   Choice;
        CHAR8 *EndPtr;

        printf(COLOR_INFO "Initializing a new project..." ANSI_RESET "\n");

        if (FileExists("CPM.cfg"))
        {
            printf(COLOR_WARN "CPM.cfg file already exists. Overwrite? [y/N]: " ANSI_RESET);

            if (!ReadLine(Buffer, sizeof(Buffer)))
            {
                goto Fail;
            }

            if (strcmp(Buffer, "y") != 0 && strcmp(Buffer, "Y") != 0)
            {
                printf(COLOR_WARN "Aborting project initialization." ANSI_RESET "\n");
                return 1;
            }
        }

        if (DirectoryExists("CPM_PACKAGES"))
        {
            fprintf(stderr, COLOR_ERROR "Error: CPM_PACKAGES directory already exists." ANSI_RESET "\n");
            return 1;
        }

        printf("Project Name: ");

        if (!ReadLine(Name, sizeof(Name)))
        {
            goto Fail;
        }

        printf("Author: ");

        if (!ReadLine(Author, sizeof(Author)))
        {
            goto Fail;
        }

        printf("Version: ");

        if (!ReadLine(Version, sizeof(Version)))
        {
            goto Fail;
        }

        printf("Description: ");

        if (!ReadLine(Description, sizeof(Description)))
        {
            goto Fail;
        }

        printf("\nBuild Configuration\n"
               "1. Makefile (Generate CPM.makefile with -I flags)\n"
               "2. Makefile (Generate CPM.makefile with cpm list headers)\n"
               "3. CMake (Generate CPM.cmake with -I flags)\n"
               "4. CMake (Generate CPM.cmake with cpm list headers)\n"
               "5. Manual\n"
               "\nSelect build configuration (1-5): ");

        if (!ReadLine(Buffer, sizeof(Buffer)))
        {
            goto Fail;
        }

        Choice = strtol(Buffer, &EndPtr, 10);

        if (EndPtr == Buffer || *EndPtr != '\0' || Choice < 1 || Choice > 5)
        {
            fprintf(stderr, COLOR_ERROR "Error: Invalid choice." ANSI_RESET "\n");
            goto Fail;
        }

        if (CreateDirectory("CPM_PACKAGES") != 0)
        {
            goto Fail;
        }

        File = fopen("CPM.cfg", "w");

        if (File == NULLPTR)
        {
            goto Fail;
        }

        if (fprintf(File, "[Package]\nName = %s\nAuthor = %s\nVersion = %s\nDescription = %s\n\n[Build]\n", Name, Author, Version, Description) < 0)
        {
            goto Fail;
        }

        switch (Choice)
        {
            case 1:
                if (fprintf(File, "System = Makefile\nHeaderMode = Explicit\n") < 0)
                {
                    goto Fail;
                }
                break;

            case 2:
                if (fprintf(File, "System = Makefile\nHeaderMode = CPM\n") < 0)
                {
                    goto Fail;
                }
                break;

            case 3:
                if (fprintf(File, "System = CMake\nHeaderMode = Explicit\n") < 0)
                {
                    goto Fail;
                }
                break;

            case 4:
                if (fprintf(File, "System = CMake\nHeaderMode = CPM\n") < 0)
                {
                    goto Fail;
                }
                break;

            case 5:
                if (fprintf(File, "System = Manual\nHeaderMode = Manual\n") < 0)
                {
                    goto Fail;
                }
                break;
        }

        if (fclose(File) != 0)
        {
            File = NULLPTR;
            goto Fail;
        }

        File = NULLPTR;

        printf(COLOR_SUCCESS "Project initialized successfully!" ANSI_RESET "\n");
        return 0;

    Fail:
        if (File != NULLPTR)
        {
            fclose(File);
        }

        fprintf(stderr, COLOR_ERROR "Error: Failed to initialize the project." ANSI_RESET "\n");
        return 1;
    }

    return 0;
}
