// CPM/Source/Init.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Texts.h>
#include <Init.h>
#include <List.h>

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
    if (!CPDefaultBuildCommand(Command, IsMakefile(Config->Mode), Config->BuildPath.Data, Config->BuildPath.Length))
    {
        return FALSE;
    }

    printf(GetText(TEXT_BUILD_COMMAND), Command->Data);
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

    fputs(GetText(TEXT_PACKAGE_INFORMATION), stdout);

    if (!ReadField(GetText(TEXT_PROJECT_NAME), &Config->Name))
    {
        return FALSE;
    }

    if (!ReadField(GetText(TEXT_AUTHOR), &Config->Author))
    {
        return FALSE;
    }

    if (!ReadField(GetText(TEXT_VERSION), &Config->Version))
    {
        return FALSE;
    }

    if (!ReadField(GetText(TEXT_DESCRIPTION), &Config->Description))
    {
        return FALSE;
    }

    fputs(GetText(TEXT_PROJECT_TYPE_MODULE_PROJECT_BOTH), stdout);
    if (!ReadField(GetText(TEXT_SELECT_PROJECT_TYPE), Buffer))
    {
        return FALSE;
    }

    Choice = strtol(Buffer->Data, &EndPtr, 10);
    if (EndPtr == Buffer->Data || *EndPtr != '\0' || Choice < 1 || Choice > 3)
    {
        fputs(GetText(TEXT_INVALID_PROJECT_TYPE), stderr);
        return FALSE;
    }

    CSTRING8 Types[] = {"Module", "Project", "Both"};
    Config->Type     = Types[Choice - 1];
    if (Choice == 1)
    {
        Config->Mode = BUILD_MANUAL;
        return TRUE;
    }

    fputs(GetText(TEXT_BUILD_CONFIGURATION_MAKEFILE_GENERATE_CPMCONF_MK_WITH_I), stdout);

    if (!ReadField(GetText(TEXT_SELECT_BUILD_CONFIGURATION), Buffer))
    {
        return FALSE;
    }

    Choice = strtol(Buffer->Data, &EndPtr, 10);

    if (EndPtr == Buffer->Data || *EndPtr != '\0' || Choice < 1 || Choice > 5)
    {
        fputs(GetText(TEXT_INVALID_CHOICE), stderr);
        return FALSE;
    }

    Config->Mode = (CPM_BUILD_MODE) Choice;

    if (Config->Mode == BUILD_MANUAL)
    {
        return TRUE;
    }

    if (!ReadField(IsMakefile(Config->Mode) ? GetText(TEXT_MAKEFILE_PATH) : GetText(TEXT_CMAKELISTS_TXT_PATH), &Config->BuildPath))
    {
        return FALSE;
    }

    if (!Config->BuildPath.Length || strpbrk(Config->BuildPath.Data, "\r\n") ||
        strchr("/\\", Config->BuildPath.Data[Config->BuildPath.Length - 1]) ||
        CPDirectoryExists(Config->BuildPath.Data) || !ResolveGeneratePath(Config) ||
        strcmp(Config->BuildPath.Data, Config->GeneratePath.Data) == 0)
    {
        fputs(GetText(TEXT_INVALID_BUILD_FILE_PATH), stderr);
        return FALSE;
    }

    if (!CPFileExists(Config->BuildPath.Data))
    {
        printf(GetText(TEXT_CREATE_MISSING_BUILD_FILE), Config->BuildPath.Data);
        if (!CPReadLine(Buffer))
        {
            return FALSE;
        }
        if (Buffer->Length && strcmp(Buffer->Data, "y") != 0 && strcmp(Buffer->Data, "Y") != 0)
        {
            Config->Cancelled = TRUE;
            return FALSE;
        }
        Config->CreateBuildFile = TRUE;
    }

    if (!ReadBuildCommand(Config, Buffer))
    {
        return FALSE;
    }

    if (CPFileExists(Config->GeneratePath.Data) || CPDirectoryExists(Config->GeneratePath.Data))
    {
        fprintf(stderr, GetText(TEXT_ALREADY_EXISTS), Config->GeneratePath.Data);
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

    if (fprintf(File, "[Package]\nName = %s\nAuthor = %s\nVersion = %s\nDescription = %s\nType = %s\n", Config->Name.Data, Config->Author.Data, Config->Version.Data, Config->Description.Data, Config->Type) < 0)
    {
        Result = FALSE;
    }

    if (Result && strcmp(Config->Type, "Module") != 0)
    {
        Result = fprintf(File, "\n[Build]\nSystem = %s\nHeaderMode = %s\n", System, HeaderMode) >= 0;
    }

    if (Result && Config->Mode != BUILD_MANUAL)
    {
        if (fprintf(File, "Path = %s\nCommand = %s\n", Config->BuildPath.Data, Config->BuildCommand.Data) < 0)
        {
            Result = FALSE;
        }
    }

    if (Result && strcmp(Config->Type, "Project") != 0 && fprintf(File, "\n[Paths]\nSources =\nIncludes =\nFiles =\n") < 0)
    {
        Result = FALSE;
    }

    if (Result && fprintf(File, "\n[Dependencies]\n") < 0)
    {
        Result = FALSE;
    }

    if (fclose(File) != 0)
    {
        Result = FALSE;
    }

    return Result;
}

STATIC BOOLEAN GenerateBuildConfig(CONST CPM_INIT_CONFIG *Config)
{
    FILE *File = fopen(Config->GeneratePath.Data, "wx");
    if (!File)
    {
        return FALSE;
    }
    BOOLEAN Result = CPMWriteBuildConfig(File, IsMakefile(Config->Mode), IsExplicit(Config->Mode));
    Result         = fclose(File) == 0 && Result;
    if (!Result)
    {
        remove(Config->GeneratePath.Data);
    }
    return Result;
}

STATIC BOOLEAN EnsureBuildParent(CPM_STRING *Path)
{
    for (USIZE Index = 1; Index + 1 < Path->Length; Index++)
    {
        CHAR8 Separator = Path->Data[Index];
        if (Separator != '/' && Separator != '\\')
        {
            continue;
        }
#ifdef _WIN32
        if (Index == 2 && Path->Data[1] == ':')
        {
            continue;
        }
#endif
        Path->Data[Index] = '\0';
        BOOLEAN Ready = CPDirectoryExists(Path->Data) || CPCreateDirectory(Path->Data) == 0;
        Path->Data[Index] = Separator;
        if (!Ready)
        {
            return FALSE;
        }
    }
    return TRUE;
}

STATIC BOOLEAN GenerateBuildFile(CPM_INIT_CONFIG *Config)
{
    if (!EnsureBuildParent(&Config->BuildPath))
    {
        return FALSE;
    }
    FILE *File = fopen(Config->BuildPath.Data, "wx");
    if (!File)
    {
        return FALSE;
    }

    BOOLEAN Result;
    if (IsMakefile(Config->Mode))
    {
        Result = fputs(".DEFAULT_GOAL := all\n\ninclude ", File) >= 0;
        for (CSTRING8 Byte = Config->GeneratePath.Data; Result && *Byte; Byte++)
        {
            CHAR8 Character = *Byte;
#ifdef _WIN32
            if (Character == '\\')
            {
                Character = '/';
            }
#endif
            if (Character == ' ' || Character == '#' || Character == '\t')
            {
                Result = fputc('\\', File) != EOF;
            }
            else if (Character == '$')
            {
                Result = fputc('$', File) != EOF;
            }
            Result = Result && fputc(Character, File) != EOF;
        }
        Result = Result && fputs("\n\n.PHONY: all\nall:\n", File) >= 0;
    }
    else
    {
        Result = fputs("cmake_minimum_required(VERSION 3.20)\n"
                       "project(CPMProject LANGUAGES C)\n\n"
                       "include(\"${CMAKE_CURRENT_LIST_DIR}/CPMCONF.cmake\")\n", File) >= 0;
    }
    Result = fclose(File) == 0 && Result;
    if (!Result)
    {
        remove(Config->BuildPath.Data);
    }
    return Result;
}

INT32 CPMInit(VOID)
{
    CPM_INIT_CONFIG Config           = {0};
    CPM_STRING      Buffer           = {0};
    INT32           Result           = CPM_ERROR;
    BOOLEAN         BuildFileCreated = FALSE;
    BOOLEAN         TemplateCreated  = FALSE;

    if (CPDirectoryExists("CPM_PACKAGES") || CPFileExists("CPM_PACKAGES"))
    {
        fputs(GetText(TEXT_CPM_PACKAGES_ALREADY_EXISTS), stderr);
        return CPM_ERROR;
    }

    if (CPDirectoryExists("CPM.cfg"))
    {
        fputs(GetText(TEXT_CPM_CFG_IS_A_DIRECTORY), stderr);
        return CPM_ERROR;
    }

    if (CPFileExists("CPM.cfg"))
    {
        fputs(GetText(TEXT_CPM_CFG_FILE_ALREADY_EXISTS_OVERWRITE_Y_N), stdout);

        if (!CPReadLine(&Buffer))
        {
            goto Fail;
        }

        if (strcmp(Buffer.Data, "y") != 0 && strcmp(Buffer.Data, "Y") != 0)
        {
            fputs(GetText(TEXT_ABORTING_PROJECT_INITIALIZATION), stdout);
            goto Cleanup;
        }
    }

    fputs(GetText(TEXT_INITIALIZING_A_NEW_PROJECT), stdout);

    if (!ReadConfig(&Config, &Buffer))
    {
        if (Config.Cancelled)
        {
            fputs(GetText(TEXT_ABORTING_PROJECT_INITIALIZATION), stdout);
            Result = CPM_SUCCESS;
            goto Cleanup;
        }
        goto Fail;
    }

    if (Config.Mode != BUILD_MANUAL)
    {
        if (Config.CreateBuildFile)
        {
            TemplateCreated = GenerateBuildFile(&Config);
            if (!TemplateCreated)
            {
                goto Fail;
            }
        }
        BuildFileCreated = GenerateBuildConfig(&Config);
        if (!BuildFileCreated)
        {
            goto Fail;
        }
    }

    if (CPCreateDirectory("CPM_PACKAGES") != 0 || CPCreateDirectory(".cpm") != 0 || !CPDirectoryExists(".cpm"))
    {
        goto Fail;
    }

    if (!GenerateConfig(&Config))
    {
        goto Fail;
    }

    fputs(GetText(TEXT_GENERATED_CPM_CFG), stdout);
    fputs(GetText(TEXT_CREATED_CPM_PACKAGES), stdout);
    fputs(GetText(TEXT_CREATED_CPM_HISTORY), stdout);

    if (TemplateCreated)
    {
        printf(GetText(TEXT_GENERATED), Config.BuildPath.Data);
    }
    if (BuildFileCreated)
    {
        printf(GetText(TEXT_GENERATED), Config.GeneratePath.Data);
    }

    fputs(GetText(TEXT_PROJECT_INITIALIZED_SUCCESSFULLY), stdout);

    Result = CPM_SUCCESS;
    goto Cleanup;

Fail:
    if (TemplateCreated)
    {
        remove(Config.BuildPath.Data);
    }
    if (BuildFileCreated)
    {
        remove(Config.GeneratePath.Data);
    }

    fputs(GetText(TEXT_FAILED_TO_INITIALIZE_THE_PROJECT), stderr);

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
