// CPM/Source/List.c
// CPM Project

#ifdef _WIN32
#include <windows.h>
#endif
#include <dirent.h>
#include <sys/stat.h>
#include <StdInc.h>
#include <Texts.h>
#include <Config.h>
#include <List.h>

typedef enum
{
    LIST_MISSING,
    LIST_FILE,
    LIST_DIRECTORY
} LIST_FILE_TYPE;

typedef enum
{
    LIST_PLAIN,
    LIST_MAKEFILE,
    LIST_CMAKE,
    LIST_CMAKE_CONFIG
} LIST_FORMAT;

STATIC LIST_FILE_TYPE PathType(CSTRING8 Path)
{
#ifdef _WIN32
    DWORD Attributes = GetFileAttributesA(Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES || (Attributes & FILE_ATTRIBUTE_REPARSE_POINT))
    {
        return LIST_MISSING;
    }
    return Attributes & FILE_ATTRIBUTE_DIRECTORY ? LIST_DIRECTORY : LIST_FILE;
#else
    struct stat Info;
    if (lstat(Path, &Info) != 0)
    {
        return LIST_MISSING;
    }
    return S_ISDIR(Info.st_mode) ? LIST_DIRECTORY : S_ISREG(Info.st_mode) ? LIST_FILE : LIST_MISSING;
#endif
}

STATIC BOOLEAN JoinPath(CPM_STRING *Path, CSTRING8 Root, CSTRING8 Name)
{
    return CPStringAppend(Path, Root) && CPStringAppend(Path, "/") && CPStringAppend(Path, Name);
}

STATIC BOOLEAN SafeRelative(CSTRING8 Path)
{
    if (!Path || !*Path || *Path == '/' || strpbrk(Path, "\\:\n\r"))
    {
        return FALSE;
    }
    while (*Path)
    {
        USIZE Length = strcspn(Path, "/");
        if (!Length || (Length == 2 && memcmp(Path, "..", 2) == 0))
        {
            return FALSE;
        }
        Path += Length;
        if (*Path)
        {
            Path++;
        }
    }
    return TRUE;
}

STATIC BOOLEAN VerifyUnderRoot(CPM_STRING *Path, USIZE RootLength)
{
    for (USIZE Index = RootLength + 1; Index < Path->Length; Index++)
    {
        if (Path->Data[Index] == '/')
        {
            Path->Data[Index] = '\0';
            BOOLEAN Directory = PathType(Path->Data) == LIST_DIRECTORY;
            Path->Data[Index] = '/';
            if (!Directory)
            {
                return FALSE;
            }
        }
    }
    return TRUE;
}

STATIC BOOLEAN AddPath(LIST_PATHS *Paths, CSTRING8 Name)
{
    if (Paths->Count == Paths->Capacity)
    {
        USIZE Capacity = Paths->Capacity ? Paths->Capacity * 2 : 16;
        if (Capacity < Paths->Capacity || Capacity > SIZE_MAX / sizeof(*Paths->Items))
        {
            return FALSE;
        }
        CPM_STRING *Items = realloc(Paths->Items, Capacity * sizeof(*Items));
        if (!Items)
        {
            return FALSE;
        }
        Paths->Items    = Items;
        Paths->Capacity = Capacity;
    }

    CPM_STRING Item = {0};
    if (!CPStringAppend(&Item, Name))
    {
        CPStringFree(&Item);
        return FALSE;
    }
    Paths->Items[Paths->Count++] = Item;
    return TRUE;
}

STATIC VOID FreePaths(LIST_PATHS *Paths)
{
    for (USIZE Index = 0; Index < Paths->Count; Index++)
    {
        CPStringFree(&Paths->Items[Index]);
    }
    free(Paths->Items);
}

STATIC BOOLEAN IsSource(CSTRING8 Path)
{
    CSTRING8 Extension = strrchr(Path, '.');
    return Extension && (strcmp(Extension, ".c") == 0 || strcmp(Extension, ".s") == 0 || strcmp(Extension, ".S") == 0);
}

STATIC BOOLEAN GatherFiles(LIST_PATHS *Paths, CSTRING8 Path, USIZE Depth, USIZE IncludePrefix)
{
    LIST_FILE_TYPE Type = PathType(Path);
    if (Type == LIST_FILE)
    {
        if (!IncludePrefix)
        {
            return !IsSource(Path) || AddPath(Paths, Path);
        }
        CSTRING8 Extension = strrchr(Path, '.');
        BOOLEAN Header = Extension && (strcmp(Extension, ".h") == 0 || strcmp(Extension, ".H") == 0 ||
                                      strcmp(Extension, ".hh") == 0 || strcmp(Extension, ".hpp") == 0 ||
                                      strcmp(Extension, ".hxx") == 0 || strcmp(Extension, ".inc") == 0);
        return !Header || AddPath(Paths, Path + IncludePrefix);
    }
    if (Type != LIST_DIRECTORY)
    {
        return TRUE;
    }
    if (Depth == 64)
    {
        return FALSE;
    }
    DIR *Directory = opendir(Path);
    if (!Directory)
    {
        return FALSE;
    }
    BOOLEAN        Result = TRUE;
    struct dirent *Entry;
    while (Result && (Entry = readdir(Directory)))
    {
        if (strcmp(Entry->d_name, ".") != 0 && strcmp(Entry->d_name, "..") != 0)
        {
            CPM_STRING Child = {0};
            Result           = SafeRelative(Entry->d_name) && JoinPath(&Child, Path, Entry->d_name) && GatherFiles(Paths, Child.Data, Depth + 1, IncludePrefix);
            CPStringFree(&Child);
        }
    }
    closedir(Directory);
    return Result;
}

STATIC BOOLEAN GatherPackage(LIST_PATHS *Paths, CSTRING8 Root, BOOLEAN Headers)
{
    CPM_CONFIG Config   = {0};
    CPM_STRING Manifest = {0};
    BOOLEAN    Result   = JoinPath(&Manifest, Root, "CPM.cfg") && PathType(Manifest.Data) == LIST_FILE && CPMConfigLoad(&Config, Manifest.Data);
    CPStringFree(&Manifest);
    if (!Result)
    {
        fprintf(stderr, GetText(TEXT_CANNOT_READ_INSTALLED_PACKAGE_CONFIG), Root);
        return FALSE;
    }

    CONST CPM_PATH_LIST *Selected = Headers ? &Config.Includes : &Config.Sources;
    for (USIZE Index = 0; Result && Index < Selected->Count; Index++)
    {
        CSTRING8   Name = Selected->Items[Index].Data;
        CPM_STRING Path = {0};
        Result          = SafeRelative(Name) && JoinPath(&Path, Root, Name) && VerifyUnderRoot(&Path, strlen(Root));
        if (Result)
        {
            while (Path.Length && Path.Data[Path.Length - 1] == '/')
            {
                Path.Data[--Path.Length] = '\0';
            }
            LIST_FILE_TYPE Type = PathType(Path.Data);
            if (Type == LIST_MISSING)
            {
                fprintf(stderr, GetText(TEXT_PACKAGE_PATH_IS_MISSING), Path.Data);
                Result = FALSE;
            }
            else if (Headers)
            {
                if (Type == LIST_FILE)
                {
                    *strrchr(Path.Data, '/') = '\0';
                }
                Result = AddPath(Paths, Path.Data);
            }
            else
            {
                Result = GatherFiles(Paths, Path.Data, 0, 0);
            }
        }
        CPStringFree(&Path);
    }
    CPMConfigFree(&Config);
    return Result;
}

STATIC BOOLEAN GatherInstalled(LIST_PATHS *Paths, CSTRING8 Root, BOOLEAN Headers, USIZE Depth)
{
    LIST_FILE_TYPE Type = PathType(Root);
    if (Type != LIST_DIRECTORY)
    {
        return Depth == 0 && Type == LIST_MISSING && !CPDirectoryExists(Root) && !CPFileExists(Root);
    }
    DIR *Directory = opendir(Root);
    if (!Directory)
    {
        return FALSE;
    }
    BOOLEAN        Result      = TRUE;
    BOOLEAN        VersionSeen = FALSE;
    struct dirent *Entry;
    while (Result && (Entry = readdir(Directory)))
    {
        if (Entry->d_name[0] == '.')
        {
            continue;
        }
        CPM_VERSION Version;
        if (Depth == 2 && !CPMVersionParse(Entry->d_name, &Version))
        {
            continue;
        }
        CPM_STRING Path = {0};
        Result          = SafeRelative(Entry->d_name) && JoinPath(&Path, Root, Entry->d_name);
        if (Result && PathType(Path.Data) == LIST_DIRECTORY)
        {
            if (Depth == 2)
            {
                if (VersionSeen)
                {
                    fprintf(stderr, GetText(TEXT_MULTIPLE_INSTALLED_VERSIONS), Root);
                    Result = FALSE;
                }
                else
                {
                    VersionSeen = TRUE;
                    Result      = GatherPackage(Paths, Path.Data, Headers);
                }
            }
            else
            {
                Result = GatherInstalled(Paths, Path.Data, Headers, Depth + 1);
            }
        }
        CPStringFree(&Path);
    }
    closedir(Directory);
    return Result;
}

STATIC INT32 ComparePaths(PCVOID Left, PCVOID Right)
{
    CONST CPM_STRING *A = Left;
    CONST CPM_STRING *B = Right;
    return strcmp(A->Data, B->Data);
}

STATIC BOOLEAN PrintablePath(CSTRING8 Path, LIST_FORMAT Format)
{
    for (; *Path; Path++)
    {
        UINT8 Byte = (UINT8) *Path;
        if (Byte < 32 || (Format != LIST_PLAIN && strchr("\\;", Byte)))
        {
            return FALSE;
        }
        if (Format == LIST_MAKEFILE && Byte < 128 && !((Byte >= 'a' && Byte <= 'z') || (Byte >= 'A' && Byte <= 'Z') || (Byte >= '0' && Byte <= '9') || strchr(" /_-.+@", Byte)))
        {
            return FALSE;
        }
    }
    return TRUE;
}

VOID CPMWarnHeaderConflicts(VOID)
{
    puts(GetText(TEXT_CHECKING_HEADER_CONFLICTS));
    BOOLEAN Conflict = FALSE;
    LIST_PATHS Roots = {0}, Providers = {0};
    BOOLEAN Result = GatherInstalled(&Roots, "CPM_PACKAGES", TRUE, 0);
    if (Roots.Count)
    {
        qsort(Roots.Items, Roots.Count, sizeof(*Roots.Items), ComparePaths);
    }
    for (USIZE Index = 0; Result && Index < Roots.Count; Index++)
    {
        CSTRING8 Root = Roots.Items[Index].Data;
        if (Index && strcmp(Root, Roots.Items[Index - 1].Data) == 0)
        {
            continue;
        }
        LIST_PATHS Headers = {0};
        Result = GatherFiles(&Headers, Root, 0, strlen(Root) + 1);
        for (USIZE Header = 0; Result && Header < Headers.Count; Header++)
        {
            CSTRING8 Name = Headers.Items[Header].Data;
            if (!PrintablePath(Name, LIST_PLAIN) || !PrintablePath(Root, LIST_PLAIN))
            {
                continue;
            }

            CPM_STRING Entry = {0};
            Result = CPStringAppend(&Entry, Name) && CPStringAppend(&Entry, "\t") &&
                     CPStringAppend(&Entry, Root) && AddPath(&Providers, Entry.Data);
            CPStringFree(&Entry);
        }
        FreePaths(&Headers);
    }

    if (Result && Providers.Count > 1)
    {
        qsort(Providers.Items, Providers.Count, sizeof(*Providers.Items), ComparePaths);
        for (USIZE Index = 1; Index < Providers.Count; Index++)
        {
            CSTRING8 First = Providers.Items[Index - 1].Data;
            CSTRING8 Second = Providers.Items[Index].Data;
            CSTRING8 FirstRoot = strchr(First, '\t');
            CSTRING8 SecondRoot = strchr(Second, '\t');
            USIZE Length = (USIZE) (FirstRoot - First);
            if (Length == (USIZE) (SecondRoot - Second) && memcmp(First, Second, Length) == 0)
            {
                Conflict = TRUE;
                fprintf(stderr, GetText(TEXT_HEADER_NAME_CONFLICT), (INT32) Length, First, FirstRoot + 1, SecondRoot + 1);
            }
        }
    }
    if (!Result)
    {
        fputs(GetText(TEXT_HEADER_CHECK_INCOMPLETE), stderr);
    }
    else if (!Conflict)
    {
        puts(GetText(TEXT_HEADER_CHECK_PASSED));
    }
    FreePaths(&Providers);
    FreePaths(&Roots);
}

VOID CPMPrintAvailableHeaders(VOID)
{
    LIST_PATHS Roots = {0}, Headers = {0};
    BOOLEAN Result = GatherInstalled(&Roots, "CPM_PACKAGES", TRUE, 0);
    for (USIZE Index = 0; Result && Index < Roots.Count; Index++)
    {
        CSTRING8 Root = Roots.Items[Index].Data;
        Result = GatherFiles(&Headers, Root, 0, strlen(Root) + 1);
    }
    if (Result && Headers.Count)
    {
        qsort(Headers.Items, Headers.Count, sizeof(*Headers.Items), ComparePaths);
        puts(GetText(TEXT_AVAILABLE_HEADERS));
        for (USIZE Index = 0; Index < Headers.Count; Index++)
        {
            CSTRING8 Name = Headers.Items[Index].Data;
            if ((!Index || strcmp(Name, Headers.Items[Index - 1].Data) != 0) && PrintablePath(Name, LIST_PLAIN))
            {
                printf("    <%s>\n", Name);
            }
        }
    }
    FreePaths(&Roots);
    FreePaths(&Headers);
}

STATIC BOOLEAN WriteList(FILE *File, BOOLEAN Headers, LIST_FORMAT Format)
{
    LIST_PATHS Paths  = {0};
    BOOLEAN    Result = GatherInstalled(&Paths, "CPM_PACKAGES", Headers, 0);
    if (Result && Paths.Count)
    {
        qsort(Paths.Items, Paths.Count, sizeof(*Paths.Items), ComparePaths);
    }
    for (USIZE Index = 0; Result && Index < Paths.Count; Index++)
    {
        CSTRING8 Path = Paths.Items[Index].Data;
        if (Index && strcmp(Path, Paths.Items[Index - 1].Data) == 0)
        {
            continue;
        }
        if (!PrintablePath(Path, Format))
        {
            fprintf(stderr, GetText(TEXT_PATH_CANNOT_BE_REPRESENTED_IN_THE_SELECTED_OUTPUT), Path);
            Result = FALSE;
            break;
        }
        if (Format == LIST_MAKEFILE)
        {
            Result = (!Index || fputc(' ', File) != EOF) && (!Headers || fputs("-I", File) != EOF);
        }
        else if (Format == LIST_CMAKE)
        {
            Result = !Index || fputc(';', File) != EOF;
        }
        else if (Format == LIST_CMAKE_CONFIG)
        {
            Result = fputs("\n    \"", File) != EOF;
        }
        for (CSTRING8 Byte = Path; Result && *Byte; Byte++)
        {
            BOOLEAN Escape = (Format == LIST_MAKEFILE && *Byte == ' ') || (Format == LIST_CMAKE_CONFIG && (*Byte == '$' || *Byte == '"'));
            Result         = (!Escape || fputc('\\', File) != EOF) && fputc(*Byte, File) != EOF;
        }
        if (Result && Format == LIST_CMAKE_CONFIG)
        {
            Result = fputc('"', File) != EOF;
        }
        if (Result && Format == LIST_PLAIN)
        {
            Result = fputc('\n', File) != EOF;
        }
    }
    FreePaths(&Paths);
    return Result;
}

INT32 CPMList(CSTRING8 Kind, CSTRING8 Option)
{
    BOOLEAN     Headers = strcmp(Kind, "headers") == 0;
    LIST_FORMAT Format  = LIST_PLAIN;
    if (Option && strcmp(Option, "--makefile") == 0)
    {
        Format = LIST_MAKEFILE;
    }
    else if (Option && strcmp(Option, "--cmake") == 0)
    {
        Format = LIST_CMAKE;
    }
    else if (Option)
    {
        Kind = "";
    }
    if ((!Headers && strcmp(Kind, "sources") != 0) || !*Kind)
    {
        fputs(GetText(TEXT_USAGE_CPM_LIST_HEADERS_SOURCES_MAKEFILE_CMAKE), stderr);
        return CPM_USAGE;
    }
    return WriteList(stdout, Headers, Format) && fflush(stdout) == 0 ? CPM_SUCCESS : CPM_ERROR;
}

STATIC CSTRING8 GeneratedMarker = "# Generated by CPM. DO NOT MODIFY THIS FILE.";

BOOLEAN CPMWriteBuildConfig(FILE *File, BOOLEAN Makefile, BOOLEAN Explicit)
{
    if (fprintf(File, "%s\n\n", GeneratedMarker) < 0)
    {
        return FALSE;
    }
    if (Makefile)
    {
        if (!Explicit)
        {
            return fputs("CPM_INCLUDES = $(shell cpm paths headers --makefile)\nCPM_SOURCES = $(shell cpm paths sources --makefile)\n", File) != EOF;
        }
        return fputs("CPM_INCLUDES = ", File) != EOF && WriteList(File, TRUE, LIST_MAKEFILE) && fputs("\nCPM_SOURCES = ", File) != EOF && WriteList(File, FALSE, LIST_MAKEFILE) && fputc('\n', File) != EOF;
    }

    if (fputs("set(CPM_PROJECT_ROOT \"${CMAKE_CURRENT_LIST_DIR}\")\n"
              "while(NOT EXISTS \"${CPM_PROJECT_ROOT}/CPM.cfg\")\n"
              "    get_filename_component(CPM_PARENT \"${CPM_PROJECT_ROOT}\" DIRECTORY)\n"
              "    if(CPM_PARENT STREQUAL CPM_PROJECT_ROOT)\n"
              "        message(FATAL_ERROR \"Cannot locate CPM.cfg\")\n"
              "    endif()\n"
              "    set(CPM_PROJECT_ROOT \"${CPM_PARENT}\")\n"
              "endwhile()\n",
              File) == EOF)
    {
        return FALSE;
    }

    BOOLEAN Result;
    if (Explicit)
    {
        Result = fputs("set(CPM_INCLUDES", File) != EOF && WriteList(File, TRUE, LIST_CMAKE_CONFIG) && fputs(")\nset(CPM_SOURCES", File) != EOF && WriteList(File, FALSE, LIST_CMAKE_CONFIG) && fputs(")\n", File) != EOF;
    }
    else
    {
        Result = fputs("execute_process(COMMAND cpm paths headers --cmake WORKING_DIRECTORY \"${CPM_PROJECT_ROOT}\" OUTPUT_VARIABLE CPM_INCLUDES COMMAND_ERROR_IS_FATAL ANY)\n"
                       "execute_process(COMMAND cpm paths sources --cmake WORKING_DIRECTORY \"${CPM_PROJECT_ROOT}\" OUTPUT_VARIABLE CPM_SOURCES COMMAND_ERROR_IS_FATAL ANY)\n",
                       File) != EOF;
    }
    return Result && fputs("list(TRANSFORM CPM_INCLUDES PREPEND \"${CPM_PROJECT_ROOT}/\")\n"
                           "list(TRANSFORM CPM_SOURCES PREPEND \"${CPM_PROJECT_ROOT}/\")\n",
                           File) != EOF;
}

BOOLEAN CPMUpdateExplicitConfig(CPM_STRING *Path, CPM_STRING *Backup, BOOLEAN *HadOriginal)
{
    CPM_CONFIG Config = {0};
    if (!CPMConfigLoad(&Config, "CPM.cfg"))
    {
        return FALSE;
    }
    BOOLEAN Explicit = Config.HeaderMode.Data && strcmp(Config.HeaderMode.Data, "Explicit") == 0;
    if (!Explicit)
    {
        CPMConfigFree(&Config);
        return TRUE;
    }
    BOOLEAN Makefile  = strcmp(Config.BuildSystem.Data, "Makefile") == 0;
    USIZE   Directory = 0;
    for (USIZE Index = 0; Index < Config.BuildPath.Length; Index++)
    {
        if (Config.BuildPath.Data[Index] == '/' || Config.BuildPath.Data[Index] == '\\')
        {
            Directory = Index + 1;
        }
    }
    CPM_STRING Temporary = {0};
    BOOLEAN    Result    = CPStringInsert(Path, 0, Config.BuildPath.Data, Directory) && CPStringAppend(Path, Makefile ? "CPMCONF.mk" : "CPMCONF.cmake") && CPStringAppend(Backup, Path->Data) && CPStringAppend(Backup, ".cpm-backup") && CPStringAppend(&Temporary, Path->Data) && CPStringAppend(&Temporary, ".cpm-part");
    CPMConfigFree(&Config);

    if (Result && PathType(Path->Data) == LIST_FILE)
    {
        FILE *Original = fopen(Path->Data, "rb");
        CHAR8 Marker[128];
        Result = Original && fgets(Marker, sizeof(Marker), Original);
        if (Original)
        {
            fclose(Original);
        }
        if (Result)
        {
            Marker[strcspn(Marker, "\r\n")] = '\0';
            Result                          = strcmp(Marker, GeneratedMarker) == 0;
        }
        *HadOriginal = Result;
    }
    else if (Result)
    {
        Result = !CPFileExists(Path->Data) && !CPDirectoryExists(Path->Data);
    }

    FILE *File = Result ? fopen(Temporary.Data, "wx") : NULLPTR;
    if (File)
    {
        Result = CPMWriteBuildConfig(File, Makefile, TRUE);
        Result = fclose(File) == 0 && Result;
        if (Result && *HadOriginal)
        {
            Result = PathType(Backup->Data) == LIST_MISSING && !CPFileExists(Backup->Data) && !CPDirectoryExists(Backup->Data) && rename(Path->Data, Backup->Data) == 0;
        }
        if (Result && !CPReplaceFile(Temporary.Data, Path->Data))
        {
            if (*HadOriginal && !CPReplaceFile(Backup->Data, Path->Data))
            {
                fprintf(stderr, GetText(TEXT_ORIGINAL_BUILD_CONFIGURATION_REMAINS_AT), Backup->Data);
            }
            Result = FALSE;
        }
        if (!Result)
        {
            remove(Temporary.Data);
        }
    }
    else
    {
        Result = FALSE;
    }
    CPStringFree(&Temporary);
    if (!Result)
    {
        fprintf(stderr, GetText(TEXT_COULD_NOT_UPDATE_GENERATED_BUILD_CONFIGURATION), Path->Data ? Path->Data : "CPMCONF");
    }
    return Result;
}

BOOLEAN CPMFinishExplicitConfig(CONST CPM_STRING *Path, CONST CPM_STRING *Backup, BOOLEAN HadOriginal, BOOLEAN Keep)
{
    if (!Path->Length)
    {
        return TRUE;
    }
    if (Keep)
    {
        return !HadOriginal || remove(Backup->Data) == 0;
    }
    return HadOriginal ? CPReplaceFile(Backup->Data, Path->Data) : remove(Path->Data) == 0;
}
