// CPM/Source/Publish.c
// CPM Project

#include <curl/curl.h>
#include <StdInc.h>
#include <Texts.h>
#include <Config.h>
#include <Publish.h>
#include <Package.h>
#include <Auth.h>
#include <Pack.h>

typedef enum
{
    VERSION_CHECK_ERROR,
    VERSION_CHECK_AVAILABLE,
    VERSION_CHECK_PUBLISHED
} CPM_VERSION_CHECK;

STATIC BOOLEAN ValidPackagePart(CSTRING8 Part)
{
    if (!Part || !*Part || *Part == '.' || strlen(Part) > 100)
    {
        return FALSE;
    }
    return strspn(Part, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+-") == strlen(Part);
}

STATIC BOOLEAN EnsureHistoryDirectory(VOID)
{
    return (CPDirectoryExists(".cpm") || (CPCreateDirectory(".cpm") == 0 && CPDirectoryExists(".cpm")));
}

STATIC CPM_VERSION_CHECK CheckLocalVersion(CONST CPM_CONFIG *Config)
{
    if (!EnsureHistoryDirectory())
    {
        fputs(GetText(TEXT_CANNOT_ACCESS_LOCAL_PUBLISH_HISTORY), stderr);
        return VERSION_CHECK_ERROR;
    }

    FILE *File = fopen(".cpm/PublishedVersions", "r");
    if (!File)
    {
        if (errno == ENOENT)
        {
            return VERSION_CHECK_AVAILABLE;
        }
        fputs(GetText(TEXT_CANNOT_ACCESS_LOCAL_PUBLISH_HISTORY), stderr);
        return VERSION_CHECK_ERROR;
    }

    CHAR8             Identity[340];
    INT32             Length = snprintf(Identity, sizeof(Identity), "%s/%s/%s\n", Config->Author.Data, Config->Name.Data, Config->Version.Data);
    CPM_VERSION_CHECK Result = Length > 0 && (USIZE) Length < sizeof(Identity) ? VERSION_CHECK_AVAILABLE : VERSION_CHECK_ERROR;
    CHAR8             Line[340];
    while (Result == VERSION_CHECK_AVAILABLE && fgets(Line, sizeof(Line), File))
    {
        USIZE LineLength = strlen(Line);
        if (!LineLength || Line[LineLength - 1] != '\n')
        {
            Result = VERSION_CHECK_ERROR;
            break;
        }
        if (strcmp(Line, Identity) == 0)
        {
            Result = VERSION_CHECK_PUBLISHED;
        }
    }
    BOOLEAN ReadError = ferror(File) != 0;
    if (fclose(File) != 0 || ReadError)
    {
        Result = VERSION_CHECK_ERROR;
    }

    if (Result == VERSION_CHECK_PUBLISHED)
    {
        fprintf(stderr, GetText(TEXT_PACKAGE_VERSION_USED_LOCALLY), Config->Author.Data, Config->Name.Data, Config->Version.Data);
    }
    else if (Result == VERSION_CHECK_ERROR)
    {
        fputs(GetText(TEXT_CANNOT_ACCESS_LOCAL_PUBLISH_HISTORY), stderr);
    }
    return Result;
}

STATIC BOOLEAN RecordLocalVersion(CONST CPM_CONFIG *Config)
{
    FILE *File = EnsureHistoryDirectory() ? fopen(".cpm/PublishedVersions", "a") : NULLPTR;
    if (!File)
    {
        return FALSE;
    }
    BOOLEAN Result = fprintf(File, "%s/%s/%s\n", Config->Author.Data, Config->Name.Data, Config->Version.Data) > 0;
    return fclose(File) == 0 && Result;
}

STATIC CPM_VERSION_CHECK CheckPublishedVersion(CONST CPM_CONFIG *Config)
{
    if (!ValidPackagePart(Config->Author.Data) || !ValidPackagePart(Config->Name.Data) || !ValidPackagePart(Config->Version.Data))
    {
        fputs(GetText(TEXT_INVALID_AUTHOR_PACKAGE_NAME_OR_VERSION_IN_CPM), stderr);
        return VERSION_CHECK_ERROR;
    }

    CPM_VERSION_CHECK Local = CheckLocalVersion(Config);
    if (Local != VERSION_CHECK_AVAILABLE)
    {
        return Local;
    }

    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }

    CPM_STRING        Address = {0};
    CURL             *Client  = curl_easy_init();
    CURLcode          Code    = CURLE_URL_MALFORMAT;
    LONG              Status  = 0;
    CPM_VERSION_CHECK Result  = VERSION_CHECK_ERROR;
    if (Client && BaseLength && BaseLength < 4000 && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, "/packages/") && CPStringAppend(&Address, Config->Author.Data) && CPStringAppend(&Address, "/") && CPStringAppend(&Address, Config->Name.Data) && CPStringAppend(&Address, "/") && CPStringAppend(&Address, Config->Version.Data))
    {
        curl_easy_setopt(Client, CURLOPT_URL, Address.Data);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_NOBODY, 1L);
        Code = curl_easy_perform(Client);
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        if (Code == CURLE_OK && Status == 404)
        {
            Result = VERSION_CHECK_AVAILABLE;
        }
        else if (Code == CURLE_OK && (Status == 200 || Status == 410))
        {
            Result = VERSION_CHECK_PUBLISHED;
        }
    }

    if (Result == VERSION_CHECK_PUBLISHED)
    {
        fprintf(stderr, GetText(TEXT_PACKAGE_VERSION_ALREADY_PUBLISHED), Config->Author.Data, Config->Name.Data, Config->Version.Data);
    }
    else if (Result == VERSION_CHECK_ERROR)
    {
        fprintf(stderr, GetText(TEXT_CANNOT_CHECK_PUBLISHED_VERSION), Status, curl_easy_strerror(Code));
    }
    curl_easy_cleanup(Client);
    CPStringFree(&Address);
    return Result;
}

STATIC BOOLEAN ReadPaths(CONST CPM_INI *Ini, CSTRING8 Key, CPM_STRING *Input, CPM_PATH_LIST *Paths)
{
    CSTRING8 Previous = CPMIniGet(Ini, "Paths", Key);
    printf("%s = ", Key);
    if (!CPReadLineWithInitial(Input, Previous))
    {
        return FALSE;
    }

    CSTRING8 Text = Input->Data;
    if (Text && strcmp(Text, "-") == 0)
    {
        Text = "";
    }
    if (!CPMPathsParse(Paths, Text))
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Paths->Count; Index++)
    {
        if (!CPMPackPath(&Paths->Items[Index]))
        {
            fprintf(stderr, GetText(TEXT_INVALID_OR_EXCLUDED_PROJECT_PATH), Paths->Items[Index].Data);
            return FALSE;
        }
    }
    return TRUE;
}

STATIC BOOLEAN ReadInstallBinary(CONST CPM_INI *Ini, CSTRING8 Key, BOOLEAN Windows, CPM_STRING *Result)
{
    CSTRING8 Initial = CPMIniGet(Ini, "Install", Key);
    CSTRING8 Legacy = CPMIniGet(Ini, "Install", "Binary");
    if (!Initial && CPMValidInstallBinary(Legacy, Windows))
    {
        Initial = Legacy;
    }
    fputs(GetText(Windows ? TEXT_WINDOWS_INSTALL_BINARY : TEXT_LINUX_INSTALL_BINARY), stdout);
    if (!CPReadLineWithInitial(Result, Initial))
    {
        return FALSE;
    }
    if (!Result->Length || strcmp(Result->Data, "-") == 0)
    {
        CPStringFree(Result);
        return TRUE;
    }
    if (Windows)
    {
        for (USIZE Index = 0; Index < Result->Length; Index++)
        {
            if (Result->Data[Index] == '\\')
            {
                Result->Data[Index] = '/';
            }
        }
    }
    if (!CPMValidInstallBinary(Result->Data, Windows) || !CPMPackBinaryPath(Result))
    {
        fprintf(stderr, GetText(TEXT_INVALID_INSTALL_BINARY), Result->Data);
        return FALSE;
    }
    return TRUE;
}

STATIC BOOLEAN WritePaths(FILE *File, CSTRING8 Key, CONST CPM_PATH_LIST *Paths)
{
    if (fprintf(File, "%s =", Key) < 0)
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Paths->Count; Index++)
    {
        if (fprintf(File, "%s%s", Index ? ", " : " ", Paths->Items[Index].Data) < 0)
        {
            return FALSE;
        }
    }
    return fputc('\n', File) != EOF;
}

STATIC BOOLEAN IsPathsKey(CSTRING8 Line)
{
    CSTRING8 Equal = strchr(Line, '=');
    if (!Equal)
    {
        return FALSE;
    }
    while (Equal > Line && isspace((UINT8) Equal[-1]))
    {
        Equal--;
    }
    USIZE Length = (USIZE) (Equal - Line);
    return (Length == 7 && memcmp(Line, "Sources", 7) == 0) || (Length == 8 && memcmp(Line, "Includes", 8) == 0) || (Length == 5 && memcmp(Line, "Files", 5) == 0);
}

STATIC BOOLEAN RewritePublishConfig(FILE *Source, FILE *Output, CONST CPM_PATH_LIST *Includes, CONST CPM_PATH_LIST *Sources, CONST CPM_PATH_LIST *Files, CONST CPM_STRING *Windows, CONST CPM_STRING *Linux)
{
    CPM_STRING Line             = {0};
    BOOLEAN    InPaths          = FALSE;
    BOOLEAN    InInstall        = FALSE;
    BOOLEAN    InstallWritten   = FALSE;
    BOOLEAN    Written          = FALSE;
    BOOLEAN    EndedWithNewline = TRUE;
    BOOLEAN    Result           = TRUE;
    INT32      Byte;
    while (Result && (Byte = fgetc(Source)) != EOF)
    {
        do
        {
            CHAR8 Character = (CHAR8) Byte;
            Result          = CPStringInsert(&Line, Line.Length, &Character, 1);
        } while (Result && Byte != '\n' && (Byte = fgetc(Source)) != EOF);
        if (!Result)
        {
            break;
        }

        CSTRING8 Text = Line.Data + strspn(Line.Data, " \t");
        if (*Text == '[')
        {
            CSTRING8 End  = strchr(Text, ']');
            CSTRING8 Name = Text + 1;
            Name += strspn(Name, " \t");
            InPaths = End && End >= Name && End - Name >= 5 && memcmp(Name, "Paths", 5) == 0 && Name + 5 + strspn(Name + 5, " \t") == End;
            InInstall = End && End >= Name && End - Name >= 7 && memcmp(Name, "Install", 7) == 0 &&
                        Name + 7 + strspn(Name + 7, " \t") == End;
        }

        CSTRING8 Equal = strchr(Text, '=');
        USIZE KeyLength = Equal ? (USIZE) (Equal - Text) : 0;
        while (KeyLength && (Text[KeyLength - 1] == ' ' || Text[KeyLength - 1] == '\t'))
        {
            KeyLength--;
        }
        BOOLEAN BinaryKey = (KeyLength == 13 && memcmp(Text, "WindowsBinary", 13) == 0) ||
                            (KeyLength == 11 && memcmp(Text, "LinuxBinary", 11) == 0);
        if (!(Includes && InPaths && IsPathsKey(Text)) && !(Windows && InInstall && BinaryKey))
        {
            Result           = fwrite(Line.Data, 1, Line.Length, Output) == Line.Length;
            EndedWithNewline = Line.Length && Line.Data[Line.Length - 1] == '\n';
        }
        if (Result && Includes && InPaths && *Text == '[' && !Written)
        {
            Result           = (EndedWithNewline || fputc('\n', Output) != EOF) && WritePaths(Output, "Includes", Includes) && WritePaths(Output, "Sources", Sources) && WritePaths(Output, "Files", Files);
            Written          = TRUE;
            EndedWithNewline = TRUE;
        }
        if (Result && Windows && InInstall && *Text == '[' && !InstallWritten)
        {
            Result = (EndedWithNewline || fputc('\n', Output) != EOF) &&
                     fprintf(Output, "WindowsBinary = %s\nLinuxBinary = %s\n",
                             Windows->Data ? Windows->Data : "", Linux->Data ? Linux->Data : "") >= 0;
            InstallWritten = TRUE;
            EndedWithNewline = TRUE;
        }
        Line.Length  = 0;
        Line.Data[0] = '\0';
    }

    Result = Result && !ferror(Source);
    if (Result && Includes && !Written)
    {
        Result = (EndedWithNewline || fputc('\n', Output) != EOF) && fputs("\n[Paths]\n", Output) != EOF && WritePaths(Output, "Includes", Includes) && WritePaths(Output, "Sources", Sources) && WritePaths(Output, "Files", Files);
    }
    if (Result && Windows && !InstallWritten && (Windows->Length || Linux->Length))
    {
        Result = fprintf(Output, "\n[Install]\nWindowsBinary = %s\nLinuxBinary = %s\n",
                         Windows->Data ? Windows->Data : "", Linux->Data ? Linux->Data : "") >= 0;
    }
    CPStringFree(&Line);
    return Result;
}

STATIC BOOLEAN SavePublishConfig(CONST CPM_PATH_LIST *Includes, CONST CPM_PATH_LIST *Sources, CONST CPM_PATH_LIST *Files, CONST CPM_STRING *Windows, CONST CPM_STRING *Linux)
{
    CSTRING8 Path      = "CPM.cfg";
    CSTRING8 Temporary = "CPM.cfg.publish.tmp";
    FILE    *Source    = fopen(Path, "rb");
    if (!Source)
    {
        return FALSE;
    }
    FILE *Output = fopen(Temporary, "wbx");
    if (!Output)
    {
        fclose(Source);
        return FALSE;
    }

    BOOLEAN Result = RewritePublishConfig(Source, Output, Includes, Sources, Files, Windows, Linux);
    fclose(Source);
    if (fclose(Output) != 0)
    {
        Result = FALSE;
    }
    if (!Result || !CPReplaceFile(Temporary, Path))
    {
        remove(Temporary);
        return FALSE;
    }
    return TRUE;
}

INT32 CPMPublish(VOID)
{
    CPM_STRING Token = {0};
    if (!CPMLoadSession(&Token))
    {
        fputs(GetText(TEXT_RUN_CPM_AUTH_LOGIN_BEFORE_PUBLISHING), stderr);
        return CPM_ERROR;
    }
    CPStringFree(&Token);

    CPM_INI Ini = {0};
    if (CPMIniLoad(&Ini, "CPM.cfg", NULLPTR) != CPM_INI_OK)
    {
        fputs(GetText(TEXT_CANNOT_READ_CPM_CFG), stderr);
        return CPM_ERROR;
    }

    CPM_CONFIG Existing   = {0};
    BOOLEAN    Loaded     = CPMConfigLoad(&Existing, "CPM.cfg");
    BOOLEAN    Available  = Loaded && CheckPublishedVersion(&Existing) == VERSION_CHECK_AVAILABLE;
    BOOLEAN    NeedsPaths = Loaded && strcmp(Existing.Type.Data, "Project") != 0;
    BOOLEAN    AskBinary = Loaded && strcmp(Existing.Type.Data, "Module") != 0;
    if (!Loaded)
    {
        fputs(GetText(TEXT_CANNOT_LOAD_CPM_CFG), stderr);
    }
    CPMConfigFree(&Existing);
    if (!Available)
    {
        CPMIniFree(&Ini);
        return CPM_ERROR;
    }

    CPM_STRING    Input    = {0};
    CPM_PATH_LIST Includes = {0}, Sources = {0}, Files = {0};

    CPM_STRING Windows = {0}, Linux = {0};
    BOOLEAN Result = TRUE;
    if (NeedsPaths)
    {
        puts(GetText(TEXT_ENTER_COMMA_SEPARATED_PROJECT_PATHS_EDIT_THE_CURRENT));
        Result = ReadPaths(&Ini, "Includes", &Input, &Includes) && ReadPaths(&Ini, "Sources", &Input, &Sources) && ReadPaths(&Ini, "Files", &Input, &Files);
    }
    if (Result && AskBinary)
    {
        puts(GetText(TEXT_PUBLISH_INSTALL_BINARY_GUIDE));
        Result = ReadInstallBinary(&Ini, "WindowsBinary", TRUE, &Windows) &&
                 ReadInstallBinary(&Ini, "LinuxBinary", FALSE, &Linux);
    }
    if (Result && (NeedsPaths || AskBinary) &&
        !SavePublishConfig(NeedsPaths ? &Includes : NULLPTR, &Sources, &Files, AskBinary ? &Windows : NULLPTR, &Linux))
    {
        fputs(GetText(TEXT_CANNOT_UPDATE_CPM_CFG), stderr);
        Result = FALSE;
    }
    CPStringFree(&Windows);
    CPStringFree(&Linux);
    CPMPathsFree(&Files);
    CPMPathsFree(&Sources);
    CPMPathsFree(&Includes);
    CPStringFree(&Input);
    CPMIniFree(&Ini);
    if (!Result)
    {
        return CPM_ERROR;
    }

    CPDiscardPendingInput();

    CSTRING8   Archive = ".cpm-publish.tar.gz";
    CPM_CONFIG Config  = {0};
    Result             = CPMConfigLoad(&Config, "CPM.cfg") && CPMCreateArchive(Archive, &Config);
    CPMConfigFree(&Config);
    if (!Result)
    {
        fputs(GetText(TEXT_COULD_NOT_CREATE_THE_PACKAGE_ARCHIVE), stderr);
        CPDiscardPendingInput();
        return CPM_ERROR;
    }

    INT32 Status = CPMPublishArchive(Archive);
    if (remove(Archive) != 0)
    {
        fprintf(stderr, GetText(TEXT_COULD_NOT_REMOVE_2), Archive);
    }
    CPDiscardPendingInput();
    return Status;
}

STATIC VOID PrintPublishedPackageURL(CONST CPM_CONFIG *Config)
{
    CSTRING8 Base = CPMRegistryURL();
    USIZE Length = strlen(Base);
    while (Length && Base[Length - 1] == '/')
    {
        Length--;
    }

    CHAR8 *Author = curl_easy_escape(NULLPTR, Config->Author.Data, 0);
    CHAR8 *Name = curl_easy_escape(NULLPTR, Config->Name.Data, 0);
    if (Length && Length <= INT32_MAX && Author && Name)
    {
        printf("%.*s/package/%s/%s\n", (INT32) Length, Base, Author, Name);
    }
    curl_free(Author);
    curl_free(Name);
}

INT32 CPMPublishArchive(CSTRING8 Path)
{
    CPM_CONFIG Config = {0};
    if (!CPMConfigLoad(&Config, "CPM.cfg"))
    {
        fputs(GetText(TEXT_CANNOT_LOAD_CPM_CFG), stderr);
        return CPM_ERROR;
    }

    BOOLEAN Result = FALSE;
    if (CheckPublishedVersion(&Config) == VERSION_CHECK_AVAILABLE)
    {
        CHAR8 Route[340];
        snprintf(Route, sizeof(Route), "/packages/%s/%s/%s", Config.Author.Data, Config.Name.Data, Config.Version.Data);
        Result = CPMUploadArchive(Route, Path);
    }
    if (Result)
    {
        if (RecordLocalVersion(&Config))
        {
            puts(GetText(TEXT_PACKAGE_PUBLISHED));
            PrintPublishedPackageURL(&Config);
        }
        else
        {
            fputs(GetText(TEXT_PUBLISHED_BUT_CANNOT_RECORD_VERSION), stderr);
            Result = FALSE;
        }
    }
    CPMConfigFree(&Config);
    CPDiscardPendingInput();
    return Result ? CPM_SUCCESS : CPM_ERROR;
}
