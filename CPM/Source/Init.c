// CPM/Source/Init.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Init.h>

STATIC BOOLEAN ReadField(CSTRING8 Prompt, CPM_STRING *Buffer)
{
    printf(COLOR_PROMPT "%s" ANSI_RESET " ", Prompt);

    return CPReadLine(Buffer);
}

STATIC BOOLEAN IsMakefile(CPM_BUILD_MODE Mode)
{
    return Mode == BUILD_MAKEFILE_EXPLICIT || Mode == BUILD_MAKEFILE_CPM;
}

STATIC BOOLEAN IsExplicit(CPM_BUILD_MODE Mode)
{
    return Mode == BUILD_MAKEFILE_EXPLICIT || Mode == BUILD_CMAKE_EXPLICIT;
}

STATIC BOOLEAN ResolveGeneratePath(CPM_INIT_CONFIG *Config)
{
    USIZE Length          = Config->BuildPath.Length;
    USIZE DirectoryLength = 0;

    for (USIZE Index = 0; Index < Length; Index++)
    {
        if (Config->BuildPath.Data[Index] == '/' || Config->BuildPath.Data[Index] == '\\')
        {
            DirectoryLength = Index + 1;
        }
    }

    CSTRING8 FileName = IsMakefile(Config->Mode) ? "CPMCONF.mk" : "CPMCONF.cmake";

    return CPStringInsert(&Config->GeneratePath, 0, Config->BuildPath.Data, DirectoryLength) && CPStringAppend(&Config->GeneratePath, FileName);
}

STATIC BOOLEAN ReadBuildCommand(CPM_INIT_CONFIG *Config, CPM_STRING *Buffer)
{
    CPM_STRING *Command = &Config->BuildCommand;
    BOOLEAN Makefile = IsMakefile(Config->Mode);
    CSTRING8 Path = Config->BuildPath.Data;
    USIZE Length = Config->BuildPath.Length;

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
        CSTRING8 Text = *Character == '\'' ? "'\\''" : Character;
        USIZE Count = Text == Character ? 1 : 4;
        if (!CPStringInsert(Command, Command->Length, Text, Count))
        {
            return FALSE;
        }
    }
    CSTRING8 Options = Makefile ? "' -j$(nproc)" : "' -B build && cmake --build build --parallel";
#endif
    if (!CPStringAppend(Command, Options))
    {
        return FALSE;
    }

    printf(COLOR_PROMPT "Build Command [%s]:" ANSI_RESET " ", Command->Data);
    if (!CPReadLine(Buffer))
    {
        return FALSE;
    }

    if (Buffer->Length)
    {
        CPStringFree(Command);
        return CPStringAppend(Command, Buffer->Data);
    }
    return TRUE;
}

STATIC BOOLEAN ReadConfig(CPM_INIT_CONFIG *Config, CPM_STRING *Buffer)
{
    CHAR8 *EndPtr;
    LONG   Choice;

    printf("\n" COLOR_SECTION "Package Information" ANSI_RESET "\n\n");

    if (!ReadField("Project Name:", &Config->Name))
    {
        return FALSE;
    }

    if (!ReadField("Author:", &Config->Author))
    {
        return FALSE;
    }

    if (!ReadField("Version:", &Config->Version))
    {
        return FALSE;
    }

    if (!ReadField("Description:", &Config->Description))
    {
        return FALSE;
    }

    printf("\n" COLOR_SECTION "Build Configuration" ANSI_RESET "\n\n" COLOR_OPTION "1." ANSI_RESET " Makefile " COLOR_DIM "(Generate CPMCONF.mk with -I flags)" ANSI_RESET "\n" COLOR_OPTION "2." ANSI_RESET " Makefile " COLOR_DIM "(Generate CPMCONF.mk with cpm list headers)" ANSI_RESET "\n" COLOR_OPTION "3." ANSI_RESET " CMake " COLOR_DIM "(Generate CPMCONF.cmake with -I flags)" ANSI_RESET "\n" COLOR_OPTION "4." ANSI_RESET " CMake " COLOR_DIM "(Generate CPMCONF.cmake with cpm list headers)" ANSI_RESET "\n" COLOR_OPTION "5." ANSI_RESET " Manual\n\n");

    if (!ReadField("Select build configuration (1-5):", Buffer))
    {
        return FALSE;
    }

    Choice = strtol(Buffer->Data, &EndPtr, 10);

    if (EndPtr == Buffer->Data || *EndPtr != '\0' || Choice < 1 || Choice > 5)
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Invalid choice.\n");
        return FALSE;
    }

    Config->Mode = (CPM_BUILD_MODE) Choice;

    if (Config->Mode == BUILD_MANUAL)
    {
        return TRUE;
    }

    if (!ReadField(IsMakefile(Config->Mode) ? "Makefile Path:" : "CMakeLists.txt Path:", &Config->BuildPath))
    {
        return FALSE;
    }

    if (!CPFileExists(Config->BuildPath.Data))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Build file '%s' does not exist.\n", Config->BuildPath.Data);
        return FALSE;
    }

    if (!ReadBuildCommand(Config, Buffer))
    {
        return FALSE;
    }

    if (!ResolveGeneratePath(Config))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Invalid build file path.\n");
        return FALSE;
    }

    if (CPFileExists(Config->GeneratePath.Data) || CPDirectoryExists(Config->GeneratePath.Data))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " '%s' already exists.\n", Config->GeneratePath.Data);
        return FALSE;
    }

    return TRUE;
}

STATIC BOOLEAN GenerateConfig(CONST CPM_INIT_CONFIG *Config)
{
    FILE *File = fopen("CPM.cfg", "w");

    if (File == NULLPTR)
    {
        return FALSE;
    }

    CSTRING8 System     = "Manual";
    CSTRING8 HeaderMode = "Manual";

    if (Config->Mode != BUILD_MANUAL)
    {
        System     = IsMakefile(Config->Mode) ? "Makefile" : "CMake";
        HeaderMode = IsExplicit(Config->Mode) ? "Explicit" : "CPM";
    }

    BOOLEAN Result = TRUE;

    if (fprintf(File, "[Package]\nName = %s\nAuthor = %s\nVersion = %s\nDescription = %s\n\n[Build]\nSystem = %s\nHeaderMode = %s\n", Config->Name.Data, Config->Author.Data, Config->Version.Data, Config->Description.Data, System, HeaderMode) < 0)
    {
        Result = FALSE;
    }

    if (Result && Config->Mode != BUILD_MANUAL)
    {
        if (fprintf(File, "Path = %s\nCommand = %s\n", Config->BuildPath.Data, Config->BuildCommand.Data) < 0)
        {
            Result = FALSE;
        }
    }

    if (Result && fprintf(File, "\n[Paths]\nSources =\nIncludes =\n\n[Dependencies]\n") < 0)
    {
        Result = FALSE;
    }

    if (fclose(File) != 0)
    {
        Result = FALSE;
    }

    return Result;
}

STATIC BOOLEAN GenerateMakefile(CONST CPM_INIT_CONFIG *Config)
{
    FILE *File = fopen(Config->GeneratePath.Data, "wx");

    if (File == NULLPTR)
    {
        return FALSE;
    }

    BOOLEAN Result = TRUE;

    if (fprintf(File, "# Generated by CPM. DO NOT MODIFY THIS FILE.\n\n") < 0)
    {
        Result = FALSE;
    }

    if (Result)
    {
        if (Config->Mode == BUILD_MAKEFILE_EXPLICIT)
        {
            Result = fprintf(File, "CPM_INCLUDES =\nCPM_SOURCES =\n") >= 0;
        }
        else
        {
            Result = fprintf(File, "CPM_INCLUDES = $(shell cpm list headers)\nCPM_SOURCES = $(shell cpm list sources)\n") >= 0;
        }
    }

    if (fclose(File) != 0)
    {
        Result = FALSE;
    }

    if (!Result)
    {
        remove(Config->GeneratePath.Data);
    }

    return Result;
}

STATIC BOOLEAN GenerateCMake(CONST CPM_INIT_CONFIG *Config)
{
    FILE *File = fopen(Config->GeneratePath.Data, "wx");

    if (File == NULLPTR)
    {
        return FALSE;
    }

    BOOLEAN Result = TRUE;

    if (fprintf(File, "# Generated by CPM. DO NOT MODIFY THIS FILE.\n\n") < 0)
    {
        Result = FALSE;
    }

    if (Result)
    {
        if (Config->Mode == BUILD_CMAKE_EXPLICIT)
        {
            Result = fprintf(File, "set(CPM_INCLUDES \"\")\nset(CPM_SOURCES \"\")\n") >= 0;
        }
        else
        {
            Result = fprintf(File,
                             "execute_process(COMMAND cpm list headers WORKING_DIRECTORY \"${CMAKE_SOURCE_DIR}\" OUTPUT_VARIABLE CPM_INCLUDES OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)\n"
                             "execute_process(COMMAND cpm list sources WORKING_DIRECTORY \"${CMAKE_SOURCE_DIR}\" OUTPUT_VARIABLE CPM_SOURCES OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)\n"
                             "separate_arguments(CPM_INCLUDES NATIVE_COMMAND \"${CPM_INCLUDES}\")\n"
                             "separate_arguments(CPM_SOURCES NATIVE_COMMAND \"${CPM_SOURCES}\")\n") >= 0;
        }
    }

    if (fclose(File) != 0)
    {
        Result = FALSE;
    }

    if (!Result)
    {
        remove(Config->GeneratePath.Data);
    }

    return Result;
}

INT32 CPMInit(VOID)
{
    CPM_INIT_CONFIG Config           = {0};
    CPM_STRING Buffer           = {0};
    INT32      Result           = CPM_ERROR;
    BOOLEAN    BuildFileCreated = FALSE;

    if (CPDirectoryExists("CPM_PACKAGES") || CPFileExists("CPM_PACKAGES"))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " CPM_PACKAGES already exists.\n");
        return CPM_ERROR;
    }

    if (CPDirectoryExists("CPM.cfg"))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " CPM.cfg is a directory.\n");
        return CPM_ERROR;
    }

    if (CPFileExists("CPM.cfg"))
    {
        printf(COLOR_WARN "Warning:" ANSI_RESET " CPM.cfg file already exists. Overwrite? [y/N]: ");

        if (!CPReadLine(&Buffer))
        {
            goto Fail;
        }

        if (strcmp(Buffer.Data, "y") != 0 && strcmp(Buffer.Data, "Y") != 0)
        {
            printf(COLOR_INFO "Note:" ANSI_RESET " Aborting project initialization.\n");
            goto Cleanup;
        }
    }

    printf(COLOR_INFO "Note:" ANSI_RESET " Initializing a new project...\n");

    if (!ReadConfig(&Config, &Buffer))
    {
        goto Fail;
    }

    if (Config.Mode != BUILD_MANUAL)
    {
        if (IsMakefile(Config.Mode))
        {
            if (!GenerateMakefile(&Config))
            {
                goto Fail;
            }
        }
        else
        {
            if (!GenerateCMake(&Config))
            {
                goto Fail;
            }
        }

        BuildFileCreated = TRUE;
    }

    if (CPCreateDirectory("CPM_PACKAGES") != 0)
    {
        goto Fail;
    }

    if (!GenerateConfig(&Config))
    {
        goto Fail;
    }

    printf("\n" COLOR_INFO "Note:" ANSI_RESET " Generated " COLOR_PKG "CPM.cfg" ANSI_RESET "\n");
    printf(COLOR_INFO "Note:" ANSI_RESET " Created " COLOR_PKG "CPM_PACKAGES/" ANSI_RESET "\n");

    if (BuildFileCreated)
    {
        printf(COLOR_INFO "Note:" ANSI_RESET " Generated " COLOR_PKG "%s" ANSI_RESET "\n", Config.GeneratePath.Data);
    }

    printf("\n" COLOR_SUCCESS "Success:" ANSI_RESET " Project initialized successfully!\n");

    Result = CPM_SUCCESS;
    goto Cleanup;

Fail:
    if (BuildFileCreated)
    {
        remove(Config.GeneratePath.Data);
    }

    fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Failed to initialize the project.\n");

Cleanup:
    CPStringFree(&Buffer);
    CPStringFree(&Config.Name);
    CPStringFree(&Config.Author);
    CPStringFree(&Config.Version);
    CPStringFree(&Config.Description);
    CPStringFree(&Config.BuildPath);
    CPStringFree(&Config.BuildCommand);
    CPStringFree(&Config.GeneratePath);
    return Result;
}
