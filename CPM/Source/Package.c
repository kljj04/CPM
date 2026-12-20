// CPM/Source/Package.c
// CPM Project

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#endif
#include <dirent.h>
#include <sys/stat.h>
#include <StdInc.h>
#include <Texts.h>
#include <Package.h>
#include <Auth.h>
#include <Config.h>
#include <Build.h>
#include <List.h>
#include <archive.h>
#include <archive_entry.h>
#include <curl/curl.h>
#include <Hash.h>
#include <Progress.h>

STATIC BOOLEAN ValidName(CSTRING8 Text, USIZE Length)
{
    if (!Length || Length > 100 || Text[0] == '.')
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Length; Index++)
    {
        CHAR8 Byte = Text[Index];
        if (!((Byte >= 'a' && Byte <= 'z') || (Byte >= 'A' && Byte <= 'Z') || (Byte >= '0' && Byte <= '9') || strchr("_-.+", Byte)))
        {
            return FALSE;
        }
    }
    return TRUE;
}

STATIC BOOLEAN ReadIdentity(CSTRING8 Text, CPM_PACKAGE_ID *Id)
{
    CSTRING8 Name    = strchr(Text, '/');
    CSTRING8 Version = Name ? strchr(Name + 1, '/') : NULLPTR;
    if (!Version || !ValidName(Text, (USIZE) (Name - Text)) || !ValidName(Name + 1, (USIZE) (Version - Name - 1)) || !ValidName(Version + 1, strlen(Version + 1)))
    {
        return FALSE;
    }

    memcpy(Id->Author, Text, (USIZE) (Name - Text));
    memcpy(Id->Name, Name + 1, (USIZE) (Version - Name - 1));
    strcpy(Id->Version, Version + 1);
    CPM_VERSION Parsed;
    return CPMVersionParse(Id->Version, &Parsed);
}

STATIC USIZE ReceivePackage(CHAR8 *Buffer, USIZE Size, USIZE Count, PVOID Context)
{
    CPM_DOWNLOAD *Download = Context;
    if (!Size || Count > (CPM_DOWNLOAD_LIMIT - Download->Length) / Size)
    {
        return 0;
    }
    USIZE Written = fwrite(Buffer, 1, Size * Count, Download->File);
    Download->Length += Written;
    return Written;
}

STATIC USIZE ReadPackageHeader(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    CPM_DOWNLOAD *Download = Context;
    USIZE         Length   = Size * Count;
    CSTRING8 ReceiptKey = "X-CPM-Download-Receipt:";
    USIZE Prefix = strlen(ReceiptKey);
    if (Length >= Prefix && curl_strnequal(Data, ReceiptKey, Prefix))
    {
        USIZE Start = Prefix;
        while (Start < Length && (Data[Start] == ' ' || Data[Start] == '\t'))
        {
            Start++;
        }
        USIZE End = Length;
        while (End > Start && (Data[End - 1] == '\r' || Data[End - 1] == '\n'))
        {
            End--;
        }
        if (End - Start == 32)
        {
            CHAR8 Receipt[33] = {0};
            memcpy(Receipt, Data + Start, 32);
            if (strspn(Receipt, "0123456789abcdef") == 32)
            {
                memcpy(Download->Receipt, Receipt, sizeof(Receipt));
            }
        }
        return Length;
    }
    CSTRING8      Key      = "X-CPM-SHA256:";
    if (Length >= 13)
    {
        BOOLEAN Match = TRUE;
        for (USIZE Index = 0; Index < 13; Index++)
        {
            if (tolower((UINT8) Data[Index]) != tolower((UINT8) Key[Index]))
            {
                Match = FALSE;
                break;
            }
        }
        if (Match)
        {
            if (Download->HasExpected)
            {
                Download->InvalidHash = TRUE;
            }
            Download->HasExpected = TRUE;
            USIZE Start           = 13;
            while (Start < Length && (Data[Start] == ' ' || Data[Start] == '\t'))
            {
                Start++;
            }
            if (Start + 64 > Length)
            {
                Download->InvalidHash = TRUE;
            }
            else
            {
                for (USIZE Index = 0; Index < 64; Index++)
                {
                    CHAR8 Byte = Data[Start + Index];
                    if (!((Byte >= '0' && Byte <= '9') || (Byte >= 'a' && Byte <= 'f')))
                    {
                        Download->InvalidHash = TRUE;
                    }
                    Download->Expected[Index] = Byte;
                }
                Download->Expected[64] = '\0';
                for (USIZE Index = Start + 64; Index < Length; Index++)
                {
                    if (Data[Index] != '\r' && Data[Index] != '\n')
                    {
                        Download->InvalidHash = TRUE;
                    }
                }
            }
        }
    }
    return Length;
}

STATIC INT32 DownloadProgress(PVOID Context, curl_off_t Total, curl_off_t Received, curl_off_t UploadTotal, curl_off_t Uploaded)
{
    (void) UploadTotal;
    (void) Uploaded;
    if (Total > 0 && Received >= 0)
    {
        CPProgressUpdate(Context, (UINT64) Received, (UINT64) Total);
    }
    return 0;
}

STATIC FILE *DownloadRoute(CONST CPM_PACKAGE_ID *Id, CHAR8 *Receipt)
{
    BOOLEAN Versions = Receipt == NULLPTR;
    if (Receipt)
    {
        *Receipt = '\0';
    }
    CSTRING8 Base = CPMRegistryURL();

    CPM_STRING URL = {0};
    CHAR8      Route[340];
    if (Versions)
    {
        snprintf(Route, sizeof(Route), "/packages/%s/%s", Id->Author, Id->Name);
    }
    else
    {
        snprintf(Route, sizeof(Route), "/packages/%s/%s/%s", Id->Author, Id->Name, Id->Version);
    }
    USIZE Length = strlen(Base);
    while (Length && Base[Length - 1] == '/')
    {
        Length--;
    }
    if (!CPStringInsert(&URL, 0, Base, Length) || !CPStringAppend(&URL, Route))
    {
        CPStringFree(&URL);
        return NULLPTR;
    }

    CPM_DOWNLOAD Download = {.File = tmpfile()};
    CURL        *Curl     = curl_easy_init();
    if (!Curl || !Download.File)
    {
        if (Curl)
        {
            curl_easy_cleanup(Curl);
        }
        if (Download.File)
        {
            fclose(Download.File);
        }
        CPStringFree(&URL);
        return NULLPTR;
    }

    curl_easy_setopt(Curl, CURLOPT_URL, URL.Data);
    curl_easy_setopt(Curl, CURLOPT_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(Curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(Curl, CURLOPT_TIMEOUT, 120L);
    curl_easy_setopt(Curl, CURLOPT_WRITEFUNCTION, ReceivePackage);
    curl_easy_setopt(Curl, CURLOPT_WRITEDATA, &Download);
    CPM_PROGRESS Progress;
    struct curl_slist *Headers = NULLPTR;
    if (!Versions)
    {
        Headers = curl_slist_append(NULLPTR, "X-CPM-Count-On-Success: 1");
        if (!Headers)
        {
            curl_easy_cleanup(Curl);
            CPStringFree(&URL);
            fclose(Download.File);
            return NULLPTR;
        }
        curl_easy_setopt(Curl, CURLOPT_HTTPHEADER, Headers);
        curl_easy_setopt(Curl, CURLOPT_HEADERFUNCTION, ReadPackageHeader);
        curl_easy_setopt(Curl, CURLOPT_HEADERDATA, &Download);
        CPProgressStart(&Progress, GetText(TEXT_DOWNLOADING_PACKAGE));
        curl_easy_setopt(Curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(Curl, CURLOPT_XFERINFOFUNCTION, DownloadProgress);
        curl_easy_setopt(Curl, CURLOPT_XFERINFODATA, &Progress);
    }
    CURLcode Status     = curl_easy_perform(Curl);
    LONG     HttpStatus = 0;
    curl_easy_getinfo(Curl, CURLINFO_RESPONSE_CODE, &HttpStatus);
    curl_easy_cleanup(Curl);
    curl_slist_free_all(Headers);
    CPStringFree(&URL);
    BOOLEAN Received = Status == CURLE_OK && HttpStatus == 200 && fflush(Download.File) == 0;
    if (!Versions)
    {
        CPProgressFinish(&Progress, Received);
    }
    if (!Received)
    {
        fprintf(stderr, GetText(TEXT_DOWNLOAD_FAILED_FOR_HTTP), Id->Author, Id->Name, Id->Version, HttpStatus, curl_easy_strerror(Status));
        fclose(Download.File);
        return NULLPTR;
    }
    if (!Versions)
    {
        CPM_PROGRESS Progress;
        CPProgressStart(&Progress, GetText(TEXT_VERIFYING_PACKAGE_INTEGRITY));
        CPM_SHA256 Hash;
        CPMHashInit(&Hash);
        UINT8   Buffer[8192];
        USIZE   Count, Verified = 0;
        BOOLEAN Readable = fseek(Download.File, 0, SEEK_SET) == 0;
        while (Readable && (Count = fread(Buffer, 1, sizeof(Buffer), Download.File)))
        {
            CPMHashUpdate(&Hash, Buffer, Count);
            Verified += Count;
            CPProgressUpdate(&Progress, Verified, Download.Length);
        }
        Readable = Readable && !ferror(Download.File) && Verified == Download.Length;
        UINT8 Digest[32];
        CHAR8 Actual[65];
        CPMHashFinish(&Hash, Digest);
        CPMHashHex(Digest, Actual);
        BOOLEAN VerifiedHash = Readable && Download.HasExpected && !Download.InvalidHash && strcmp(Download.Expected, Actual) == 0;
        CPProgressFinish(&Progress, VerifiedHash);
        if (!VerifiedHash)
        {
            fprintf(stderr, GetText(TEXT_PACKAGE_HASH_MISMATCH), Id->Author, Id->Name, Id->Version);
            fclose(Download.File);
            return NULLPTR;
        }
    }
    if (Receipt)
    {
        memcpy(Receipt, Download.Receipt, sizeof(Download.Receipt));
    }
    rewind(Download.File);
    return Download.File;
}

STATIC USIZE DiscardDownloadResponse(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    (void) Data;
    (void) Context;
    return Size * Count;
}

STATIC VOID ConfirmDownload(CSTRING8 Receipt)
{
    if (!*Receipt)
    {
        return;
    }

    CSTRING8 Base = CPMRegistryURL();
    USIZE Length = strlen(Base);
    while (Length && Base[Length - 1] == '/')
    {
        Length--;
    }
    CPM_STRING URL = {0};
    CURL *Client = curl_easy_init();
    LONG Status = 0;
    if (Client && Length && CPStringInsert(&URL, 0, Base, Length) &&
        CPStringAppend(&URL, "/api/cli/download-complete/") && CPStringAppend(&URL, Receipt))
    {
        curl_easy_setopt(Client, CURLOPT_URL, URL.Data);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_POSTFIELDS, "");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 3L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 5L);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, DiscardDownloadResponse);
        if (curl_easy_perform(Client) == CURLE_OK)
        {
            curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        }
    }
    curl_easy_cleanup(Client);
    CPStringFree(&URL);
    if (Status != 204)
    {
        fputs(GetText(TEXT_COULD_NOT_CONFIRM_DOWNLOAD), stderr);
    }
}

STATIC BOOLEAN ReservedName(CSTRING8 Start, USIZE Length)
{
    CHAR8 Base[5] = {0};
    USIZE Index   = 0;
    while (Index < Length && Index < sizeof(Base) - 1 && Start[Index] != '.')
    {
        CHAR8 Byte    = Start[Index];
        Base[Index++] = Byte >= 'a' && Byte <= 'z' ? Byte - 'a' + 'A' : Byte;
    }
    if (Index < Length && Start[Index] != '.')
    {
        return FALSE;
    }
    return strcmp(Base, "CON") == 0 || strcmp(Base, "PRN") == 0 || strcmp(Base, "AUX") == 0 || strcmp(Base, "NUL") == 0 || (Index == 4 && (memcmp(Base, "COM", 3) == 0 || memcmp(Base, "LPT", 3) == 0) && Base[3] >= '0' && Base[3] <= '9');
}

STATIC BOOLEAN SafeArchivePath(CSTRING8 Path)
{
    if (!Path || !*Path || *Path == '/')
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
        if (!(Length == 1 && *Path == '.') && (Path[Length - 1] == ' ' || Path[Length - 1] == '.' || ReservedName(Path, Length)))
        {
            return FALSE;
        }
        for (USIZE Index = 0; Index < Length; Index++)
        {
            if ((UINT8) Path[Index] < 32 || strchr("\\:<>\"|?*", Path[Index]))
            {
                return FALSE;
            }
        }
        Path += Length;
        if (*Path)
        {
            Path++;
        }
    }
    return TRUE;
}

STATIC CSTRING8 StripDot(CSTRING8 Path)
{
    while (Path[0] == '.' && Path[1] == '/')
    {
        Path += 2;
    }
    return Path;
}

STATIC BOOLEAN IsSelected(CSTRING8 Path, CONST CPM_PATH_LIST *List, BOOLEAN Directory)
{
    for (USIZE Index = 0; Index < List->Count; Index++)
    {
        CSTRING8 Item   = StripDot(List->Items[Index].Data);
        USIZE    Length = strlen(Item);
        while (Length && Item[Length - 1] == '/')
        {
            Length--;
        }
        USIZE PathLength = strlen(Path);
        while (PathLength && Path[PathLength - 1] == '/')
        {
            PathLength--;
        }
        if (!Length || (Length == 1 && *Item == '.') || (PathLength >= Length && memcmp(Path, Item, Length) == 0 && (PathLength == Length || Path[Length] == '/')) || (Directory && PathLength < Length && memcmp(Path, Item, PathLength) == 0 && Item[PathLength] == '/'))
        {
            return TRUE;
        }
    }
    return FALSE;
}

STATIC BOOLEAN JoinPath(CPM_STRING *Path, CSTRING8 Root, CSTRING8 Name)
{
    return CPStringAppend(Path, Root) && CPStringAppend(Path, "/") && CPStringAppend(Path, Name);
}

STATIC BOOLEAN ExtractPackage(FILE *File, CSTRING8 Root, CONST CPM_CONFIG *Filter)
{
    if (fseek(File, 0, SEEK_END) != 0)
    {
        return FALSE;
    }
    LONG Compressed = ftell(File);
    if (Compressed < 0 || fseek(File, 0, SEEK_SET) != 0)
    {
        return FALSE;
    }
    CPM_PROGRESS Progress;
    CPProgressStart(&Progress, GetText(TEXT_EXTRACTING_PACKAGE));
    struct archive *Reader = archive_read_new();
    struct archive *Writer = archive_write_disk_new();
    BOOLEAN         Result = Reader && Writer;
    if (Result)
    {
        Result = archive_read_support_filter_gzip(Reader) == ARCHIVE_OK && archive_read_support_format_tar(Reader) == ARCHIVE_OK && archive_read_open_FILE(Reader, File) == ARCHIVE_OK && archive_write_disk_set_options(Writer, ARCHIVE_EXTRACT_SECURE_SYMLINKS | ARCHIVE_EXTRACT_SECURE_NODOTDOT | ARCHIVE_EXTRACT_SECURE_NOABSOLUTEPATHS | ARCHIVE_EXTRACT_NO_OVERWRITE) == ARCHIVE_OK;
    }
    UINT64                Total = 0;
    USIZE                 Count = 0;
    struct archive_entry *Entry;
    INT32                 Status = ARCHIVE_FATAL;
    while (Result && (Status = archive_read_next_header(Reader, &Entry)) == ARCHIVE_OK)
    {
        la_int64_t Read = archive_filter_bytes(Reader, -1);
        if (Read > 0)
        {
            CPProgressUpdate(&Progress, (UINT64) Read, (UINT64) Compressed);
        }
        CSTRING8 Name = archive_entry_pathname(Entry);
        INT32    Type = archive_entry_filetype(Entry);
        INT64    Size = archive_entry_size(Entry);
        if (++Count > 100000 || !SafeArchivePath(Name) || archive_entry_hardlink(Entry) || archive_entry_symlink(Entry) || (Type != AE_IFREG && Type != AE_IFDIR) || Size < 0 || (UINT64) Size > CPM_ARCHIVE_LIMIT - Total)
        {
            Result = FALSE;
            break;
        }
        Total += (UINT64) Size;
        Name = StripDot(Name);
        if (!*Name || strcmp(Name, ".") == 0)
        {
            Result = Type == AE_IFDIR;
            continue;
        }

        if (Filter && strcmp(Name, "CPM.cfg") != 0 && !IsSelected(Name, &Filter->Includes, Type == AE_IFDIR) && !IsSelected(Name, &Filter->Sources, Type == AE_IFDIR) && !IsSelected(Name, &Filter->Files, Type == AE_IFDIR))
        {
            continue;
        }

        CPM_STRING Target = {0};
        Result            = JoinPath(&Target, Root, Name);
        if (Result)
        {
            archive_entry_set_pathname(Entry, Target.Data);
            archive_entry_set_perm(Entry, Type == AE_IFDIR ? 0755 : (archive_entry_perm(Entry) & 0111) ? 0755 : 0644);
            Result = archive_write_header(Writer, Entry) == ARCHIVE_OK;
        }
        while (Result)
        {
            CONST VOID *Data;
            USIZE       Length;
            la_int64_t  Offset;
            INT32       DataStatus = archive_read_data_block(Reader, &Data, &Length, &Offset);
            if (DataStatus == ARCHIVE_EOF)
            {
                break;
            }
            Result = DataStatus == ARCHIVE_OK && archive_write_data_block(Writer, Data, Length, Offset) == ARCHIVE_OK;
            Read = archive_filter_bytes(Reader, -1);
            if (Read > 0)
            {
                CPProgressUpdate(&Progress, (UINT64) Read, (UINT64) Compressed);
            }
        }
        Result = Result && archive_write_finish_entry(Writer) == ARCHIVE_OK;
        CPStringFree(&Target);
    }
    Result = Result && Status == ARCHIVE_EOF;
    if (Writer && archive_write_free(Writer) != ARCHIVE_OK)
    {
        Result = FALSE;
    }
    if (Reader)
    {
        archive_read_free(Reader);
    }
    CPProgressFinish(&Progress, Result);
    return Result;
}

STATIC BOOLEAN RemoveTree(CSTRING8 Path)
{
#ifdef _WIN32
    DWORD Attributes = GetFileAttributesA(Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        return FALSE;
    }
    if (!(Attributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        return remove(Path) == 0;
    }
    if (Attributes & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        return _rmdir(Path) == 0;
    }
#else
    struct stat Info;
    if (lstat(Path, &Info) != 0)
    {
        return FALSE;
    }
    if (!S_ISDIR(Info.st_mode))
    {
        return unlink(Path) == 0;
    }
#endif

    DIR *Directory = opendir(Path);
    if (!Directory)
    {
        return FALSE;
    }
    BOOLEAN        Result = TRUE;
    struct dirent *Entry;
    while ((Entry = readdir(Directory)))
    {
        if (strcmp(Entry->d_name, ".") == 0 || strcmp(Entry->d_name, "..") == 0)
        {
            continue;
        }
        CPM_STRING Child = {0};
        if (!JoinPath(&Child, Path, Entry->d_name) || !RemoveTree(Child.Data))
        {
            Result = FALSE;
        }
        CPStringFree(&Child);
    }
    closedir(Directory);
#ifdef _WIN32
    return _rmdir(Path) == 0 && Result;
#else
    return rmdir(Path) == 0 && Result;
#endif
}

STATIC BOOLEAN CreateStage(CSTRING8 Path)
{
#ifdef _WIN32
    return _mkdir(Path) == 0;
#else
    return mkdir(Path, 0700) == 0;
#endif
}

STATIC BOOLEAN ReadManifest(FILE *File, CPM_INI *Ini)
{
    rewind(File);
    struct archive *Reader = archive_read_new();
    if (!Reader)
    {
        return FALSE;
    }

    BOOLEAN               Result = FALSE;
    struct archive_entry *Entry;
    if (archive_read_support_filter_gzip(Reader) == ARCHIVE_OK && archive_read_support_format_tar(Reader) == ARCHIVE_OK && archive_read_open_FILE(Reader, File) == ARCHIVE_OK)
    {
        while (archive_read_next_header(Reader, &Entry) == ARCHIVE_OK)
        {
            CSTRING8 Name = archive_entry_pathname(Entry);
            if (!Name || strcmp(StripDot(Name), "CPM.cfg") != 0)
            {
                continue;
            }
            INT64 Size = archive_entry_size(Entry);
            if (Size <= 0 || Size > 1024 * 1024 || archive_entry_filetype(Entry) != AE_IFREG || archive_entry_hardlink(Entry))
            {
                break;
            }
            CPM_STRING Data = {0};
            if (CPStringReserve(&Data, (USIZE) Size))
            {
                USIZE Offset = 0;
                while (Offset < (USIZE) Size)
                {
                    la_ssize_t Read = archive_read_data(Reader, Data.Data + Offset, (USIZE) Size - Offset);
                    if (Read <= 0)
                    {
                        break;
                    }
                    Offset += (USIZE) Read;
                }
                Result = Offset == (USIZE) Size && !memchr(Data.Data, '\0', Offset) && CPMIniParse(Ini, Data.Data, Offset, NULLPTR) == CPM_INI_OK;
            }
            CPStringFree(&Data);
            break;
        }
    }
    archive_read_free(Reader);
    return Result;
}

STATIC BOOLEAN LoadInstallFilter(FILE *File, CONST CPM_PACKAGE_ID *Id, CPM_CONFIG *Filter, BOOLEAN *ProjectOnly)
{
    CPM_INI  Ini     = {0};
    BOOLEAN  Result  = ReadManifest(File, &Ini);
    CSTRING8 Type    = CPMIniGet(&Ini, "Package", "Type");
    CSTRING8 Author  = CPMIniGet(&Ini, "Package", "Author");
    CSTRING8 Name    = CPMIniGet(&Ini, "Package", "Name");
    CSTRING8 Version = CPMIniGet(&Ini, "Package", "Version");
    Result = Result && Author && Name && Version && strcmp(Author, Id->Author) == 0 &&
             strcmp(Name, Id->Name) == 0 && strcmp(Version, Id->Version) == 0;
    *ProjectOnly = Result && Type && strcmp(Type, "Project") == 0;
    Result = Result && Type && (strcmp(Type, "Module") == 0 || strcmp(Type, "Both") == 0);
    if (Result)
    {
        Result = CPMPathsParse(&Filter->Includes, CPMIniGet(&Ini, "Paths", "Includes")) && CPMPathsParse(&Filter->Sources, CPMIniGet(&Ini, "Paths", "Sources")) && CPMPathsParse(&Filter->Files, CPMIniGet(&Ini, "Paths", "Files"));
    }
    if (Result)
    {
        CONST CPM_PATH_LIST *Lists[] = {&Filter->Includes, &Filter->Sources, &Filter->Files};
        for (USIZE List = 0; List < sizeof(Lists) / sizeof(*Lists); List++)
        {
            for (USIZE Index = 0; Index < Lists[List]->Count; Index++)
            {
                Result = Result && SafeArchivePath(Lists[List]->Items[Index].Data);
            }
        }
    }
    CPMIniFree(&Ini);
    if (!Result)
    {
        fputs(GetText(*ProjectOnly ? TEXT_CANNOT_INSTALL_PROJECT_AS_MODULE : TEXT_CANNOT_INSTALL_PACKAGE_EXPECTED_A_MATCHING_MODULE_OR), stderr);
    }
    return Result;
}

STATIC INT32 CompareVersions(CSTRING8 Left, CSTRING8 Right)
{
    CPM_VERSION A, B;
    CPMVersionParse(Left, &A);
    CPMVersionParse(Right, &B);
    if (A.Major != B.Major)
    {
        return A.Major > B.Major ? 1 : -1;
    }
    if (A.Minor != B.Minor)
    {
        return A.Minor > B.Minor ? 1 : -1;
    }
    return (A.Patch > B.Patch) - (A.Patch < B.Patch);
}

STATIC BOOLEAN SafeIdentity(CONST CPM_PACKAGE_ID *Id)
{
    USIZE NameLength   = strlen(Id->Name);
    USIZE AuthorLength = strlen(Id->Author);
    return NameLength && AuthorLength && !ReservedName(Id->Name, NameLength) && !ReservedName(Id->Author, AuthorLength) && Id->Name[NameLength - 1] != '.' && Id->Author[AuthorLength - 1] != '.';
}

STATIC CPM_PACKAGE_NODE *GetNode(CPM_PACKAGE_PLAN *Plan, CONST CPM_PACKAGE_ID *Id)
{
    for (USIZE Index = 0; Index < Plan->Count; Index++)
    {
        CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
        if (strcmp(Node->Id.Author, Id->Author) == 0 && strcmp(Node->Id.Name, Id->Name) == 0)
        {
            Node->Active = TRUE;
            return Node;
        }
    }
    if (Plan->Count == CPM_MAX_PACKAGES)
    {
        fputs(GetText(TEXT_DEPENDENCY_GRAPH_IS_TOO_LARGE), stderr);
        return NULLPTR;
    }

    CPM_PACKAGE_NODE *Node = &Plan->Nodes[Plan->Count++];
    Node->Id               = *Id;
    Node->Active           = TRUE;
    return Node;
}

STATIC BOOLEAN RequirePackage(CPM_PACKAGE_PLAN *Plan, CONST CPM_PACKAGE_ID *Id, BOOLEAN Minimum)
{
    CPM_PACKAGE_NODE *Node = GetNode(Plan, Id);
    if (!Node)
    {
        return FALSE;
    }
    if (Minimum)
    {
        if (!Node->Minimum[0] || CompareVersions(Id->Version, Node->Minimum) > 0)
        {
            strcpy(Node->Minimum, Id->Version);
        }
    }
    else if (Node->Exact[0])
    {
        Node->ConflictingExact |= strcmp(Node->Exact, Id->Version) != 0;
    }
    else
    {
        strcpy(Node->Exact, Id->Version);
    }
    return TRUE;
}

STATIC BOOLEAN ReadDependencies(CPM_PACKAGE_PLAN *Plan, CONST CPM_INI *Ini, CONST CPM_PACKAGE_ID *Replace, CPM_PACKAGE_NODE *Owner)
{
    for (USIZE Index = 0; Index < Ini->Count; Index++)
    {
        CONST CPM_INI_ENTRY *Entry = &Ini->Entries[Index];
        if (strcmp(Entry->Section.Data, "Dependencies") != 0)
        {
            continue;
        }

        CSTRING8 Requirement = Entry->Value.Data;
        BOOLEAN  Minimum     = strncmp(Requirement, ">=", 2) == 0;
        if (Minimum)
        {
            Requirement += 2;
        }
        else if (*Requirement == '=')
        {
            Requirement++;
        }
        Requirement += strspn(Requirement, " \t");

        CHAR8          Identity[340];
        INT32          Length = snprintf(Identity, sizeof(Identity), "%s/%s", Entry->Key.Data, Requirement);
        CPM_PACKAGE_ID Id     = {0};
        if (Length < 0 || (USIZE) Length >= sizeof(Identity) || !ReadIdentity(Identity, &Id) || !SafeIdentity(&Id))
        {
            fprintf(stderr, GetText(TEXT_INVALID_DEPENDENCY), Entry->Key.Data, Entry->Value.Data);
            return FALSE;
        }
        if (Replace && strcmp(Replace->Author, Id.Author) == 0 && strcmp(Replace->Name, Id.Name) == 0)
        {
            continue;
        }
        if (!RequirePackage(Plan, &Id, Minimum))
        {
            return FALSE;
        }
        if (Owner)
        {
            CPM_PACKAGE_NODE *Dependency = GetNode(Plan, &Id);
            Owner->Dependencies |= UINT64_CONST(1) << (Dependency - Plan->Nodes);
        }
    }
    return TRUE;
}

STATIC BOOLEAN HasConflict(CONST CPM_PACKAGE_NODE *Node)
{
    return Node->ConflictingExact || (Node->Exact[0] && Node->Minimum[0] && CompareVersions(Node->Exact, Node->Minimum) < 0);
}

STATIC BOOLEAN MatchesVersion(CONST CPM_PACKAGE_NODE *Node, CSTRING8 Version)
{
    return (!Node->Exact[0] || strcmp(Version, Node->Exact) == 0) && (!Node->Minimum[0] || CompareVersions(Version, Node->Minimum) >= 0);
}

STATIC BOOLEAN ChooseVersion(CPM_PACKAGE_PLAN *Plan, CPM_PACKAGE_NODE *Node, BOOLEAN Conflict)
{
    if (!Conflict && Node->Exact[0])
    {
        strcpy(Node->Preferred, Node->Exact);
        return TRUE;
    }

    if (Conflict)
    {
        fprintf(stderr, GetText(TEXT_VERSION_CONFLICT), Node->Id.Author, Node->Id.Name);
        if (Node->Exact[0])
        {
            fprintf(stderr, GetText(TEXT_EXACT_REQUIREMENT), Node->Exact, Node->ConflictingExact ? GetText(TEXT_AND_ANOTHER_EXACT_VERSION) : "");
        }
        if (Node->Minimum[0])
        {
            fprintf(stderr, GetText(TEXT_MINIMUM_REQUIREMENT), Node->Minimum);
        }
    }

    CHAR8 Versions[CPM_MAX_VERSIONS][101];
    USIZE Count = 0;
    FILE *List  = DownloadRoute(&Node->Id, NULLPTR);
    if (List)
    {
        CHAR8 Line[128];
        while (fgets(Line, sizeof(Line), List))
        {
            Line[strcspn(Line, "\r\n")] = '\0';
            CPM_VERSION Parsed;
            if (strlen(Line) >= sizeof(Versions[0]) || !CPMVersionParse(Line, &Parsed))
            {
                continue;
            }
            if (!Conflict)
            {
                if (MatchesVersion(Node, Line) && (!Count || CompareVersions(Line, Versions[0]) > 0))
                {
                    strcpy(Versions[0], Line);
                    Count = 1;
                }
            }
            else if (Count < CPM_MAX_VERSIONS)
            {
                strcpy(Versions[Count++], Line);
            }
        }
        fclose(List);
    }

    if (!Conflict && Count)
    {
        strcpy(Node->Preferred, Versions[0]);
        return TRUE;
    }
    if (!Conflict)
    {
        if (!List)
        {
            return FALSE;
        }
        fprintf(stderr, GetText(TEXT_VERSION_CONFLICT_NO_RELEASE_SATISFIES), Node->Id.Author, Node->Id.Name, Node->Minimum);
        return ChooseVersion(Plan, Node, TRUE);
    }

    for (USIZE Index = 0; Index < Count; Index++)
    {
        printf("%zu. %s %s\n", Index + 1, Node->Id.Name, Versions[Index]);
    }
    printf(GetText(TEXT_DO_NOT_INSTALL_CANCEL_INSTALLATION_SELECT_VERSION), Count + 1, Node->Id.Name);
    CPM_STRING Input  = {0};
    BOOLEAN    Read   = CPReadLine(&Input);
    CHAR8     *End    = NULLPTR;
    ULONG      Choice = Read ? strtoul(Input.Data, &End, 10) : 0;
    BOOLEAN    Result = Choice && Choice <= Count + 1 && End && !*End;
    CPStringFree(&Input);
    if (!Result)
    {
        return FALSE;
    }

    Node->Override = TRUE;
    Node->Skip     = Choice == Count + 1;
    if (!Node->Skip)
    {
        strcpy(Node->Preferred, Versions[Choice - 1]);
    }
    Plan->LastConflict = Node - Plan->Nodes;
    fprintf(stderr, GetText(TEXT_MAY_LEAVE_DEPENDENCY_REQUIREMENTS_UNSATISFIED), Node->Skip ? GetText(TEXT_SKIPPING_THIS_PACKAGE) : Node->Preferred);
    return TRUE;
}

STATIC VOID ResetPlan(CPM_PACKAGE_PLAN *Plan)
{
    for (USIZE Index = 0; Index < Plan->Count; Index++)
    {
        CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
        if (Node->File)
        {
            fclose(Node->File);
            Node->File = NULLPTR;
        }
        Node->Active           = FALSE;
        Node->ConflictingExact = FALSE;
        Node->Exact[0]         = '\0';
        Node->Minimum[0]       = '\0';
        Node->Dependencies     = 0;
    }
}

STATIC BOOLEAN IsLocalDirectory(CSTRING8 Path);

STATIC BOOLEAN ReadInstalledPackages(CPM_PACKAGE_PLAN *Plan, CONST CPM_PACKAGE_ID *Requested, CSTRING8 Path, USIZE Depth, FILE *Lock)
{
    DIR *Directory = opendir(Path);
    if (!Directory)
    {
        return FALSE;
    }

    BOOLEAN        Result = TRUE;
    struct dirent *Entry;
    while (Result && (Entry = readdir(Directory)))
    {
        if (!ValidName(Entry->d_name, strlen(Entry->d_name)))
        {
            continue;
        }
        if (Requested && Depth == 1 && strcmp(Entry->d_name, Requested->Name) == 0 && strcmp(Path + strlen("CPM_PACKAGES/"), Requested->Author) == 0)
        {
            continue;
        }
        CPM_VERSION Version;
        if (Depth == 2 && !CPMVersionParse(Entry->d_name, &Version))
        {
            continue;
        }
        CPM_STRING Child = {0};
        Result           = JoinPath(&Child, Path, Entry->d_name);
        if (Result && IsLocalDirectory(Child.Data))
        {
            if (Depth < 2)
            {
                Result = ReadInstalledPackages(Plan, Requested, Child.Data, Depth + 1, Lock);
            }
            else if (Lock)
            {
                CSTRING8 Key = Path + strlen("CPM_PACKAGES/");
                Result = fprintf(Lock, "%s = %s\n", Key, Entry->d_name) >= 0;
            }
            else
            {
                CPM_INI Installed = {0};
                Result            = CPStringAppend(&Child, "/CPM.cfg") && CPMIniLoad(&Installed, Child.Data, NULLPTR) == CPM_INI_OK && ReadDependencies(Plan, &Installed, NULLPTR, NULLPTR);
                if (!Result)
                {
                    fprintf(stderr, GetText(TEXT_CANNOT_READ_INSTALLED_PACKAGE_METADATA), Child.Data);
                }
                CPMIniFree(&Installed);
            }
        }
        CPStringFree(&Child);
    }
    closedir(Directory);
    return Result;
}

STATIC VOID UpdatePackageLock(VOID)
{
    if (!CPDirectoryExists(".cpm") && CPCreateDirectory(".cpm") != 0)
    {
        fputs(GetText(TEXT_CANNOT_WRITE_PACKAGE_LOCK), stderr);
        return;
    }
    FILE *Lock = fopen(CPM_LOCK_TEMP, "wx");
    if (!Lock)
    {
        fputs(GetText(TEXT_CANNOT_WRITE_PACKAGE_LOCK), stderr);
        return;
    }
    BOOLEAN Result = fputs("[Dependencies]\n", Lock) >= 0 &&
                     ReadInstalledPackages(NULLPTR, NULLPTR, "CPM_PACKAGES", 0, Lock);
    Result = fclose(Lock) == 0 && Result;
    if (!Result || !CPReplaceFile(CPM_LOCK_TEMP, CPM_LOCK_PATH))
    {
        remove(CPM_LOCK_TEMP);
        fputs(GetText(TEXT_CANNOT_WRITE_PACKAGE_LOCK), stderr);
    }
}

STATIC VOID PreferLockedVersion(CPM_PACKAGE_NODE *Node, CONST CPM_INI *Lock)
{
    if (Node->Preferred[0] || Node->Override || HasConflict(Node))
    {
        return;
    }

    CHAR8 Key[204];
    snprintf(Key, sizeof(Key), "%s/%s", Node->Id.Author, Node->Id.Name);
    CSTRING8 Version = CPMIniGet(Lock, "Dependencies", Key);
    CPM_VERSION Parsed;
    if (Version && ValidName(Version, strlen(Version)) && CPMVersionParse(Version, &Parsed) && MatchesVersion(Node, Version))
    {
        strcpy(Node->Preferred, Version);
    }
}

STATIC BOOLEAN VisitDependency(CONST CPM_PACKAGE_PLAN *Plan, USIZE Index, UINT8 State[CPM_MAX_PACKAGES], USIZE Stack[CPM_MAX_PACKAGES], USIZE Depth)
{
    CONST CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
    if (!Node->Active || Node->Skip || !Node->File || State[Index] == 2)
    {
        return TRUE;
    }
    if (State[Index] == 1)
    {
        USIZE First = 0;
        while (First < Depth && Stack[First] != Index)
        {
            First++;
        }
        fputs(GetText(TEXT_DEPENDENCY_CYCLE), stderr);
        for (USIZE Step = First; Step < Depth; Step++)
        {
            CONST CPM_PACKAGE_ID *Id = &Plan->Nodes[Stack[Step]].Id;
            fprintf(stderr, "%s/%s -> ", Id->Author, Id->Name);
        }
        fprintf(stderr, "%s/%s\n", Node->Id.Author, Node->Id.Name);
        return FALSE;
    }

    State[Index] = 1;
    Stack[Depth] = Index;
    for (USIZE Child = 0; Child < Plan->Count; Child++)
    {
        if ((Node->Dependencies & (UINT64_CONST(1) << Child)) && !VisitDependency(Plan, Child, State, Stack, Depth + 1))
        {
            return FALSE;
        }
    }
    State[Index] = 2;
    return TRUE;
}

STATIC BOOLEAN CheckDependencyCycles(CONST CPM_PACKAGE_PLAN *Plan)
{
    UINT8 State[CPM_MAX_PACKAGES] = {0};
    USIZE Stack[CPM_MAX_PACKAGES];
    for (USIZE Index = 0; Index < Plan->Count; Index++)
    {
        if (!VisitDependency(Plan, Index, State, Stack, 0))
        {
            return FALSE;
        }
    }
    return TRUE;
}

STATIC BOOLEAN ResolvePlan(CPM_PACKAGE_PLAN *Plan, CONST CPM_PACKAGE_ID *Requested, CONST CPM_INI *Project, CONST CPM_INI *Lock, BOOLEAN Updating)
{
    for (USIZE Attempt = 0; Attempt < CPM_MAX_PACKAGES; Attempt++)
    {
        ResetPlan(Plan);
        if ((Requested && !RequirePackage(Plan, Requested, FALSE)) || !ReadDependencies(Plan, Project, Requested, NULLPTR) || (Requested && !ReadInstalledPackages(Plan, Requested, "CPM_PACKAGES", 0, NULLPTR)))
        {
            return FALSE;
        }

        BOOLEAN Retry = FALSE;
        for (;;)
        {
            CPM_PACKAGE_NODE *Next = NULLPTR;
            for (USIZE Index = 0; Index < Plan->Count; Index++)
            {
                CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
                if (!Node->Active || Node->Skip)
                {
                    continue;
                }
                if (Updating && HasConflict(Node))
                {
                    fprintf(stderr, GetText(TEXT_VERSION_CONFLICT), Node->Id.Author, Node->Id.Name);
                    return FALSE;
                }
                if (Node->File && !Node->Override && (HasConflict(Node) || !MatchesVersion(Node, Node->Id.Version)))
                {
                    if (!ChooseVersion(Plan, Node, HasConflict(Node)))
                    {
                        return FALSE;
                    }
                    Retry = TRUE;
                    break;
                }
                if (!Node->File && !Next)
                {
                    Next = Node;
                }
            }
            if (Retry)
            {
                break;
            }
            if (!Next)
            {
                return CheckDependencyCycles(Plan);
            }

            PreferLockedVersion(Next, Lock);
            if (!Next->Override && (HasConflict(Next) || !Next->Preferred[0] || !MatchesVersion(Next, Next->Preferred)))
            {
                if (!ChooseVersion(Plan, Next, HasConflict(Next)))
                {
                    return FALSE;
                }
            }
            if (Next->Skip)
            {
                continue;
            }

            strcpy(Next->Id.Version, Next->Preferred);
            Next->File     = DownloadRoute(&Next->Id, Next->Receipt);
            CPM_INI Ini    = {0};
            BOOLEAN Result = Next->File && ReadManifest(Next->File, &Ini) && ReadDependencies(Plan, &Ini, NULLPTR, Next);
            CPMIniFree(&Ini);
            if (!Result)
            {
                return FALSE;
            }
        }
    }
    fputs(GetText(TEXT_DEPENDENCY_RESOLUTION_DID_NOT_CONVERGE), stderr);
    return FALSE;
}

STATIC BOOLEAN Exists(CSTRING8 Path)
{
#ifdef _WIN32
    return GetFileAttributesA(Path) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat Info;
    return lstat(Path, &Info) == 0;
#endif
}

STATIC BOOLEAN IsLocalDirectory(CSTRING8 Path)
{
#ifdef _WIN32
    DWORD Attributes = GetFileAttributesA(Path);
    return Attributes != INVALID_FILE_ATTRIBUTES && (Attributes & FILE_ATTRIBUTE_DIRECTORY) && !(Attributes & FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat Info;
    return lstat(Path, &Info) == 0 && S_ISDIR(Info.st_mode);
#endif
}

STATIC BOOLEAN EnsureDirectory(CSTRING8 Path)
{
    return CPCreateDirectory(Path) == 0 && IsLocalDirectory(Path);
}

STATIC BOOLEAN FindInstalledVersion(CSTRING8 Parent, CPM_PACKAGE_NODE *Node)
{
    DIR *Directory = opendir(Parent);
    if (!Directory)
    {
        return FALSE;
    }

    BOOLEAN        Result = TRUE;
    struct dirent *Entry;
    while ((Entry = readdir(Directory)))
    {
        CPM_VERSION Version;
        if (!CPMVersionParse(Entry->d_name, &Version))
        {
            continue;
        }
        if (Node->Previous[0])
        {
            fprintf(stderr, GetText(TEXT_MULTIPLE_INSTALLED_VERSIONS_FOUND_IN), Parent);
            Result = FALSE;
            break;
        }
        snprintf(Node->Previous, sizeof(Node->Previous), "%s/%s", Parent, Entry->d_name);
        if (!IsLocalDirectory(Node->Previous))
        {
            Result = FALSE;
            break;
        }
    }
    closedir(Directory);
    return Result;
}

STATIC BOOLEAN StagePackage(CPM_PACKAGE_NODE *Node, BOOLEAN *ProjectOnly)
{
    CHAR8 Author[128];
    CHAR8 Parent[256];
    snprintf(Author, sizeof(Author), "CPM_PACKAGES/%s", Node->Id.Author);
    snprintf(Parent, sizeof(Parent), "%s/%s", Author, Node->Id.Name);
    Node->Previous[0] = '\0';
    if (!EnsureDirectory(Author) || !EnsureDirectory(Parent) || !FindInstalledVersion(Parent, Node))
    {
        return FALSE;
    }
    snprintf(Node->Destination, sizeof(Node->Destination), "%s/%s", Parent, Node->Id.Version);
    snprintf(Node->Stage, sizeof(Node->Stage), "%s/.cpm-part", Parent);
    snprintf(Node->Backup, sizeof(Node->Backup), "%s/.cpm-backup", Parent);

    if (Exists(Node->Backup))
    {
        fprintf(stderr, GetText(TEXT_AN_INSTALLATION_BACKUP_IS_STILL_PRESENT), Node->Backup);
        return FALSE;
    }

    CPM_CONFIG Filter = {0};
    BOOLEAN    Result = LoadInstallFilter(Node->File, &Node->Id, &Filter, ProjectOnly) && CreateStage(Node->Stage);
    if (Result)
    {
        Node->Staged = TRUE;
        Result       = ExtractPackage(Node->File, Node->Stage, &Filter);
    }
    CPMConfigFree(&Filter);
    return Result;
}

STATIC BOOLEAN CommitPlan(CPM_PACKAGE_PLAN *Plan)
{
    for (USIZE Index = 0; Index < Plan->Count; Index++)
    {
        CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
        if (!Node->Staged)
        {
            continue;
        }
        if (Node->Previous[0])
        {
            if (!IsLocalDirectory(Node->Previous) || Exists(Node->Backup) || rename(Node->Previous, Node->Backup) != 0)
            {
                return FALSE;
            }
            Node->BackedUp = TRUE;
        }
        if (Exists(Node->Destination) || rename(Node->Stage, Node->Destination) != 0)
        {
            return FALSE;
        }
        Node->Staged    = FALSE;
        Node->Installed = TRUE;
    }
    return TRUE;
}

STATIC BOOLEAN FinishPlan(CPM_PACKAGE_PLAN *Plan, BOOLEAN Keep)
{
    BOOLEAN Result = TRUE;
    for (USIZE Index = Plan->Count; Index > 0;)
    {
        CPM_PACKAGE_NODE *Node = &Plan->Nodes[--Index];
        if (Node->Staged)
        {
            Result       = RemoveTree(Node->Stage) && Result;
            Node->Staged = FALSE;
        }
        if (!Keep && Node->Installed)
        {
            Result = RemoveTree(Node->Destination) && Result;
        }
        if (Node->BackedUp)
        {
            BOOLEAN Changed = Keep ? RemoveTree(Node->Backup) : rename(Node->Backup, Node->Previous) == 0;
            Result          = Result && Changed;
        }
        Node->BackedUp  = FALSE;
        Node->Installed = FALSE;
    }
    if (!Result)
    {
        fputs(GetText(TEXT_COULD_NOT_FINISH_PACKAGE_CLEANUP_CHECK_CPM_PACKAGES), stderr);
    }
    return Result;
}

STATIC BOOLEAN CheckInstalledSymbols(CONST CPM_INI *Project, BOOLEAN Required)
{
    CSTRING8 Command = CPMIniGet(Project, "Build", "Command");
    CSTRING8 System = CPMIniGet(Project, "Build", "System");
    CSTRING8 Type = CPMIniGet(Project, "Package", "Type");
    if (!Command || !*Command || !System || (strcmp(System, "Makefile") != 0 && strcmp(System, "CMake") != 0) ||
        (Type && strcmp(Type, "Module") == 0))
    {
        fputs(GetText(TEXT_SYMBOL_CHECK_SKIPPED), stderr);
        return !Required;
    }
    puts(GetText(TEXT_CHECKING_SYMBOL_CONFLICTS));
    fflush(stdout);
    if (CPMBuild() != CPM_SUCCESS)
    {
        fputs(GetText(TEXT_SYMBOL_CHECK_FAILED), stderr);
        return FALSE;
    }
    puts(GetText(TEXT_SYMBOL_CHECK_PASSED));
    return TRUE;
}

STATIC BOOLEAN SelectLatestUpdates(CPM_INI *Project, CONST CPM_PACKAGE_ID *Only, BOOLEAN *Changed)
{
    BOOLEAN Found = FALSE;
    for (USIZE Index = 0; Index < Project->Count; Index++)
    {
        CPM_INI_ENTRY *Entry = &Project->Entries[Index];
        if (strcmp(Entry->Section.Data, "Dependencies") != 0)
        {
            continue;
        }
        CHAR8 Identity[214];
        INT32 Length = snprintf(Identity, sizeof(Identity), "%s/0.0.0", Entry->Key.Data);
        CPM_PACKAGE_ID Id = {0};
        if (Length < 0 || (USIZE) Length >= sizeof(Identity) || !ReadIdentity(Identity, &Id) || !SafeIdentity(&Id))
        {
            return FALSE;
        }
        if (Only && (strcmp(Only->Author, Id.Author) != 0 || strcmp(Only->Name, Id.Name) != 0))
        {
            continue;
        }

        Found = TRUE;
        FILE *Versions = DownloadRoute(&Id, NULLPTR);
        if (!Versions)
        {
            return FALSE;
        }
        CHAR8 Latest[101] = {0}, Line[128];
        while (fgets(Line, sizeof(Line), Versions))
        {
            USIZE Size = strcspn(Line, "\r\n");
            Line[Size] = '\0';
            CPM_VERSION Version;
            if (ValidName(Line, Size) && CPMVersionParse(Line, &Version) &&
                (!*Latest || CompareVersions(Line, Latest) > 0))
            {
                strcpy(Latest, Line);
            }
        }
        BOOLEAN Valid = !ferror(Versions) && *Latest;
        fclose(Versions);
        if (!Valid)
        {
            return FALSE;
        }
        if (strcmp(Entry->Value.Data, Latest) != 0)
        {
            CPM_STRING Version = {0};
            if (!CPStringAppend(&Version, Latest))
            {
                CPStringFree(&Version);
                return FALSE;
            }
            CPStringFree(&Entry->Value);
            Entry->Value = Version;
            *Changed = TRUE;
        }
    }
    if (!Found && Only)
    {
        fprintf(stderr, GetText(TEXT_PACKAGE_IS_NOT_INSTALLED_OR_DECLARED), Only->Name);
        return FALSE;
    }
    return TRUE;
}

STATIC INT32 InstallPackages(CONST CPM_PACKAGE_ID *Requested, BOOLEAN CheckBuild, BOOLEAN Updating, CONST CPM_PACKAGE_ID *Only, BOOLEAN SkipBuild)
{
    CPM_INI Project = {0};
    if (CPMIniLoad(&Project, "CPM.cfg", NULLPTR) != CPM_INI_OK || !EnsureDirectory("CPM_PACKAGES"))
    {
        CPMIniFree(&Project);
        fputs(GetText(TEXT_RUN_INSTALL_FROM_A_CPM_PROJECT_DIRECTORY), stderr);
        return CPM_ERROR;
    }

    BOOLEAN Changed = FALSE;
    if (Updating && !SelectLatestUpdates(&Project, Only, &Changed))
    {
        CPMIniFree(&Project);
        return CPM_ERROR;
    }

    CPM_PACKAGE_PLAN *Plan = calloc(1, sizeof(*Plan));
    if (!Plan)
    {
        CPMIniFree(&Project);
        return CPM_ERROR;
    }

    CPM_INI Lock = {0};
    if ((!Updating || Only) && (CPFileExists(CPM_LOCK_PATH) || CPDirectoryExists(CPM_LOCK_PATH)) &&
        CPMIniLoad(&Lock, CPM_LOCK_PATH, NULLPTR) != CPM_INI_OK)
    {
        fputs(GetText(TEXT_CANNOT_READ_PACKAGE_LOCK), stderr);
        CPMIniFree(&Lock);
        free(Plan);
        CPMIniFree(&Project);
        return CPM_ERROR;
    }

    Plan->LastConflict = -1;
    INT32 Result       = CPM_ERROR;
    while (ResolvePlan(Plan, Requested, &Project, &Lock, Updating))
    {
        BOOLEAN Staged  = TRUE;
        USIZE   Changes = 0;
        BOOLEAN ProjectOnly = FALSE;
        for (USIZE Index = 0; Index < Plan->Count && Staged; Index++)
        {
            CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
            if (Node->Active && !Node->Skip)
            {
                Staged = StagePackage(Node, &ProjectOnly);
                Changes++;
            }
        }
        if (!Staged || !CommitPlan(Plan))
        {
            if (!ProjectOnly)
            {
                fputs(GetText(TEXT_COULD_NOT_INSTALL_PACKAGE_FILES), stderr);
            }
            FinishPlan(Plan, FALSE);
            break;
        }
        CPMWarnHeaderConflicts();
        if (!Changes)
        {
            if (CheckBuild && !CheckInstalledSymbols(&Project, TRUE))
            {
                break;
            }
            puts(GetText(TEXT_NO_PACKAGES_INSTALLED));
            UpdatePackageLock();
            CPMPrintAvailableHeaders();
            Result = CPM_SUCCESS;
            break;
        }

        CPM_STRING BuildConfig = {0}, BuildBackup = {0};
        BOOLEAN    HadBuildConfig = FALSE;
        if (!CPMUpdateExplicitConfig(&BuildConfig, &BuildBackup, &HadBuildConfig))
        {
            CPStringFree(&BuildConfig);
            CPStringFree(&BuildBackup);
            FinishPlan(Plan, FALSE);
            break;
        }

        if (!SkipBuild && !CheckInstalledSymbols(&Project, CheckBuild))
        {
            BOOLEAN RestoredConfig = CPMFinishExplicitConfig(&BuildConfig, &BuildBackup, HadBuildConfig, FALSE);
            CPStringFree(&BuildConfig);
            CPStringFree(&BuildBackup);
            if (!FinishPlan(Plan, FALSE) || !RestoredConfig)
            {
                break;
            }
            fputs(GetText(TEXT_BUILD_FAILED_PACKAGE_CHANGES_ROLLED_BACK), stderr);
            if (Updating || CheckBuild || Plan->LastConflict < 0 || !ChooseVersion(Plan, &Plan->Nodes[Plan->LastConflict], TRUE))
            {
                break;
            }
            continue;
        }

        CONST CPM_PACKAGE_NODE *Root = &Plan->Nodes[0];
        if ((Updating && Changed && !CPMRecordUpdatedDependencies(&Project)) ||
            (Requested && Root->Installed && !CPMRecordDependency(Root->Id.Author, Root->Id.Name, Root->Id.Version)))
        {
            fputs(GetText(TEXT_COULD_NOT_UPDATE_DEPENDENCIES_IN_CPM_CFG), stderr);
            if (!CPMFinishExplicitConfig(&BuildConfig, &BuildBackup, HadBuildConfig, FALSE))
            {
                fputs(GetText(TEXT_COULD_NOT_RESTORE_THE_PREVIOUS_BUILD_CONFIGURATION), stderr);
            }
            CPStringFree(&BuildConfig);
            CPStringFree(&BuildBackup);
            FinishPlan(Plan, FALSE);
            break;
        }

        BOOLEAN KeptConfig = CPMFinishExplicitConfig(&BuildConfig, &BuildBackup, HadBuildConfig, TRUE);
        CPStringFree(&BuildConfig);
        CPStringFree(&BuildBackup);
        if (FinishPlan(Plan, TRUE) && KeptConfig)
        {
            for (USIZE Index = 0; Index < Plan->Count; Index++)
            {
                CONST CPM_PACKAGE_NODE *Node = &Plan->Nodes[Index];
                if (Node->Active && !Node->Skip)
                {
                    ConfirmDownload(Node->Receipt);
                }
            }
            puts(GetText(TEXT_INSTALLED_PACKAGES_IN_CPM_PACKAGES));
            UpdatePackageLock();
            CPMPrintAvailableHeaders();
            Result = CPM_SUCCESS;
        }
        break;
    }

    ResetPlan(Plan);
    free(Plan);
    CPMIniFree(&Lock);
    CPMIniFree(&Project);
    return Result;
}

STATIC INT32 ClonePackage(CONST CPM_PACKAGE_ID *Id)
{
    if (Exists(Id->Name))
    {
        fprintf(stderr, GetText(TEXT_DESTINATION_ALREADY_EXISTS), Id->Name);
        return CPM_ERROR;
    }
    CHAR8 Receipt[33];
    FILE *File = DownloadRoute(Id, Receipt);
    if (!File)
    {
        return CPM_ERROR;
    }

    CHAR8 Stage[128];
    snprintf(Stage, sizeof(Stage), "%s.cpm-part", Id->Name);
    BOOLEAN Result = CreateStage(Stage);
    if (Result)
    {
        Result = ExtractPackage(File, Stage, NULLPTR) && !Exists(Id->Name) && rename(Stage, Id->Name) == 0;
        if (!Result && !RemoveTree(Stage))
        {
            fprintf(stderr, GetText(TEXT_COULD_NOT_REMOVE), Stage);
        }
    }
    fclose(File);
    if (!Result)
    {
        fputs(GetText(TEXT_PACKAGE_COULD_NOT_BE_UNPACKED), stderr);
        return CPM_ERROR;
    }
    ConfirmDownload(Receipt);
    printf(GetText(TEXT_CLONED_INTO), Id->Name);
    return CPM_SUCCESS;
}

STATIC USIZE WriteRegistryText(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    return fwrite(Data, Size, Count, Context) * Size;
}

STATIC BOOLEAN ReadRegistryText(CSTRING8 Route, CSTRING8 Identity, FILE *Output)
{
    CURL *Client = curl_easy_init();
    CPM_STRING Address = {0};
    CSTRING8 Base = CPMRegistryURL();
    USIZE Length = strlen(Base);
    while (Length && Base[Length - 1] == '/')
    {
        Length--;
    }
    LONG Status = 0;
    BOOLEAN Result = FALSE;
    if (Client && Length && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, Length) &&
        CPStringAppend(&Address, Route) && (!Identity || CPStringAppend(&Address, Identity)))
    {
        curl_easy_setopt(Client, CURLOPT_URL, Address.Data);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, WriteRegistryText);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, Output);
        CURLcode Code = curl_easy_perform(Client);
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        Result = Code == CURLE_OK && Status == 200 && fseek(Output, 0, SEEK_SET) == 0;
    }
    curl_easy_cleanup(Client);
    CPStringFree(&Address);
    if (!Result)
    {
        fprintf(stderr, GetText(TEXT_REGISTRY_PACKAGE_LOOKUP_FAILED), Status);
    }
    return Result;
}

INT32 CPMResolveIdentity(CSTRING8 Identity, BOOLEAN NameOnly, CPM_PACKAGE_ID *Id)
{
    if (Identity && *Identity == '@')
    {
        Identity++;
    }
    CHAR8 Exact[310];
    INT32 Length = Identity ? snprintf(Exact, sizeof(Exact), "%s%s", Identity, NameOnly ? "/0.0.0" : "") : -1;
    if (Length <= 0 || (USIZE) Length >= sizeof(Exact) || !ReadIdentity(Exact, Id))
    {
        fputs(GetText(NameOnly ? TEXT_USAGE_CPM_REMOVE_AUTHOR_PACKAGE : TEXT_USE_AUTHOR_PACKAGE_MAJOR_MINOR_PATCH), stderr);
        return CPM_USAGE;
    }
    CHAR8 Handle[101];
    strcpy(Handle, Id->Author);
    FILE *Output = tmpfile();
    if (!Output)
    {
        return CPM_ERROR;
    }
    CHAR8 Line[512];
    BOOLEAN Result = ReadRegistryText("/api/cli/package/", NameOnly ? Handle : Identity, Output) &&
                     fgets(Line, sizeof(Line), Output);
    fclose(Output);
    if (!Result)
    {
        return CPM_ERROR;
    }
    CHAR8 *Metadata = strchr(Line, '\t');
    if (Metadata)
    {
        *Metadata = '\0';
    }
    if (!ValidName(Line, strlen(Line)))
    {
        return CPM_ERROR;
    }
    strcpy(Id->Author, Line);
    return SafeIdentity(Id) ? CPM_SUCCESS : CPM_USAGE;
}

INT32 CPMInfo(CSTRING8 Identity)
{
    if (Identity && *Identity == '@')
    {
        Identity++;
    }
    CSTRING8 Name = Identity ? strchr(Identity, '/') : NULLPTR;
    CPM_PACKAGE_ID Id = {0};
    CHAR8 Exact[310];
    INT32 Length = Name && !strchr(Name + 1, '/') ? snprintf(Exact, sizeof(Exact), "%s/0.0.0", Identity) : -1;
    if (Length <= 0 || (USIZE) Length >= sizeof(Exact) || !ReadIdentity(Exact, &Id))
    {
        fputs(GetText(TEXT_USAGE_CPM_INFO), stderr);
        return CPM_USAGE;
    }
    FILE *Output = tmpfile();
    if (!Output)
    {
        return CPM_ERROR;
    }
    CHAR8 Line[512];
    BOOLEAN Result = ReadRegistryText("/api/cli/package/", Identity, Output) && fgets(Line, sizeof(Line), Output);
    CHAR8 *Type = Result ? strchr(Line, '\t') : NULLPTR;
    CHAR8 *Downloads = Type ? strchr(Type + 1, '\t') : NULLPTR;
    CHAR8 *Description = Downloads ? strchr(Downloads + 1, '\t') : NULLPTR;
    if (!Description)
    {
        fclose(Output);
        return CPM_ERROR;
    }
    *Type++ = '\0';
    *Downloads++ = '\0';
    *Description++ = '\0';
    Description[strcspn(Description, "\r\n")] = '\0';
    printf(GetText(TEXT_PACKAGE_INFO), Identity, Type, Downloads, Description);
    puts(GetText(TEXT_AVAILABLE_VERSIONS));
    BOOLEAN Valid = TRUE;
    CHAR8 Version[104];
    while (fgets(Version, sizeof(Version), Output))
    {
        USIZE Size = strcspn(Version, "\r\n");
        CPM_VERSION Parsed;
        if (!Version[Size] || !ValidName(Version, Size))
        {
            Valid = FALSE;
            break;
        }
        Version[Size] = '\0';
        if (!CPMVersionParse(Version, &Parsed))
        {
            Valid = FALSE;
            break;
        }
        printf("    %s\n", Version);
    }
    Valid = Valid && !ferror(Output);
    fclose(Output);
    return Valid ? CPM_SUCCESS : CPM_ERROR;
}

STATIC INT32 ResolveLatestInstall(CSTRING8 Identity, CPM_PACKAGE_ID *Id)
{
    CSTRING8 Plain = *Identity == '@' ? Identity + 1 : Identity;
    CHAR8 Exact[310];
    INT32 Length = snprintf(Exact, sizeof(Exact), "%s/0.0.0", Plain);
    CPM_PACKAGE_ID Parsed = {0};
    if (Length <= 0 || (USIZE) Length >= sizeof(Exact) || !ReadIdentity(Exact, &Parsed))
    {
        fputs(GetText(TEXT_USAGE_CPM_INSTALL_IDENTITY), stderr);
        return CPM_USAGE;
    }
    FILE *Output = tmpfile();
    if (!Output)
    {
        return CPM_ERROR;
    }
    CHAR8 Line[512];
    BOOLEAN Result = ReadRegistryText("/api/cli/package/", Plain, Output) && fgets(Line, sizeof(Line), Output);
    fclose(Output);
    CHAR8 *Separator = Result ? strchr(Line, '\t') : NULLPTR;
    if (!Separator || !ValidName(Line, (USIZE) (Separator - Line)))
    {
        return CPM_ERROR;
    }
    *Separator = '\0';
    Length = snprintf(Exact, sizeof(Exact), "%s/%s", Plain, Line);
    if (Length <= 0 || (USIZE) Length >= sizeof(Exact))
    {
        return CPM_ERROR;
    }
    return CPMResolveIdentity(Exact, FALSE, Id);
}

INT32 CPMPackage(CSTRING8 Identity, BOOLEAN Clone, BOOLEAN CheckBuild)
{
    if (!Identity && !Clone)
    {
        return InstallPackages(NULLPTR, CheckBuild, FALSE, NULLPTR, FALSE);
    }
    CPM_PACKAGE_ID Id = {0};
    CSTRING8 Separator = Identity ? strchr(Identity, '/') : NULLPTR;
    BOOLEAN Latest = !Clone && Separator && !strchr(Separator + 1, '/');
    INT32 Status = Latest ? ResolveLatestInstall(Identity, &Id) : CPMResolveIdentity(Identity, FALSE, &Id);
    if (Status != CPM_SUCCESS)
    {
        return Status;
    }
    return Clone ? ClonePackage(&Id) : InstallPackages(&Id, CheckBuild, FALSE, NULLPTR, FALSE);
}

STATIC BOOLEAN CopyGlobalExecutable(FILE *File, CSTRING8 Binary, CSTRING8 Destination)
{
    rewind(File);
    struct archive *Reader = archive_read_new();
    if (!Reader)
    {
        return FALSE;
    }

    BOOLEAN Result = archive_read_support_filter_gzip(Reader) == ARCHIVE_OK &&
                     archive_read_support_format_tar(Reader) == ARCHIVE_OK &&
                     archive_read_open_FILE(Reader, File) == ARCHIVE_OK;
    struct archive_entry *Entry;
    BOOLEAN Found = FALSE;
    FILE *Output = NULLPTR;
    while (Result && archive_read_next_header(Reader, &Entry) == ARCHIVE_OK)
    {
        CSTRING8 Name = archive_entry_pathname(Entry);
        if (!Name || strcmp(StripDot(Name), StripDot(Binary)) != 0)
        {
            continue;
        }

        Found = TRUE;
        INT64 Size = archive_entry_size(Entry);
        Result = archive_entry_filetype(Entry) == AE_IFREG && !archive_entry_hardlink(Entry) &&
                 !archive_entry_symlink(Entry) && Size > 0 && (UINT64) Size <= CPM_ARCHIVE_LIMIT;
#ifndef _WIN32
        Result = Result && (archive_entry_perm(Entry) & 0111);
#endif
        if (!Result)
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_BINARY_INVALID), Binary);
            break;
        }
        Output = CPOpenPrivate(Destination);
        if (!Output)
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_FILE_CREATE_FAILED), Destination, strerror(errno));
        }
        Result = Output != NULLPTR;
        CHAR8 Buffer[8192];
        while (Result && Size > 0)
        {
            USIZE Amount = Size < (INT64) sizeof(Buffer) ? (USIZE) Size : sizeof(Buffer);
            la_ssize_t Count = archive_read_data(Reader, Buffer, Amount);
            if (Count <= 0)
            {
                fprintf(stderr, GetText(TEXT_GLOBAL_BINARY_INVALID), Binary);
                Result = FALSE;
                break;
            }
            Result = fwrite(Buffer, 1, (USIZE) Count, Output) == (USIZE) Count;
            if (!Result)
            {
                fprintf(stderr, GetText(TEXT_GLOBAL_FILE_WRITE_FAILED), Destination, strerror(errno));
            }
            Size -= Count;
        }
        break;
    }
    archive_read_free(Reader);
    if (!Found)
    {
        fprintf(stderr, GetText(TEXT_GLOBAL_BINARY_MISSING), Binary);
    }
    if (Output)
    {
#ifndef _WIN32
        Result = Result && fchmod(fileno(Output), 0755) == 0;
#endif
        if (fclose(Output) != 0)
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_FILE_WRITE_FAILED), Destination, strerror(errno));
            Result = FALSE;
        }
        if (!Result)
        {
            remove(Destination);
        }
    }
    return Found && Result;
}

STATIC BOOLEAN GlobalDirectory(CSTRING8 Path, BOOLEAN Create, BOOLEAN Report)
{
    if (!Create)
    {
        return IsLocalDirectory(Path);
    }
    INT32 Status = CPCreateDirectory(Path);
    if (Status == 0 && IsLocalDirectory(Path))
    {
        return TRUE;
    }
    if (Report)
    {
        if (Status == 0)
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_DIRECTORY_INVALID), Path);
        }
        else
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_FILE_CREATE_FAILED), Path, strerror(errno));
        }
    }
    return FALSE;
}

STATIC BOOLEAN GlobalPaths(CONST CPM_PACKAGE_ID *Id, BOOLEAN Create, BOOLEAN Report, CPM_STRING *Bin, CPM_STRING *Record, CPM_STRING *Lock)
{
    CSTRING8 Home = CPUserDirectory();
    CPM_STRING Work = {0}, Records = {0};
    if ((!Home || !*Home) && Report)
    {
        fputs(GetText(TEXT_GLOBAL_HOME_MISSING), stderr);
    }
    BOOLEAN Result = Home && *Home && JoinPath(&Work, Home, ".cpm") &&
                     GlobalDirectory(Work.Data, Create, Report) &&
                     JoinPath(Lock, Work.Data, ".global-build") && JoinPath(&Records, Work.Data, "global");
    if (Result)
    {
        Result = GlobalDirectory(Records.Data, Create, Report) &&
                 CPStringAppend(&Records, "/") && CPStringAppend(&Records, Id->Author) &&
                 GlobalDirectory(Records.Data, Create, Report) &&
                 JoinPath(Record, Records.Data, Id->Name);
    }
#ifdef _WIN32
    Result = Result && CPStringAppend(Bin, Work.Data);
#else
    Result = Result && JoinPath(Bin, Home, ".local") &&
             GlobalDirectory(Bin->Data, Create, Report);
#endif
    Result = Result && CPStringAppend(Bin, "/bin") && GlobalDirectory(Bin->Data, Create, Report);
    CPStringFree(&Records);
    CPStringFree(&Work);
    return Result;
}

BOOLEAN CPMValidInstallBinary(CSTRING8 Path, BOOLEAN Windows)
{
    if (!SafeArchivePath(Path))
    {
        return FALSE;
    }
    CSTRING8 Name = strrchr(Path, '/');
    Name = Name ? Name + 1 : Path;
    USIZE Length = strlen(Name);
    return ValidName(Name, Length) && (!Windows || (Length > 4 && curl_strnequal(Name + Length - 4, ".exe", 4)));
}

STATIC BOOLEAN ReadGlobalRecord(CSTRING8 Record, CHAR8 Base[102], CHAR8 Version[102])
{
    FILE *Entry = fopen(Record, "rb");
    if (!Entry)
    {
        return FALSE;
    }
    BOOLEAN Valid = fgets(Base, 102, Entry) != NULLPTR;
    if (Valid)
    {
        CHAR8 *Newline = strchr(Base, '\n');
        if (Newline)
        {
            *Newline = '\0';
            CHAR8 Value[102];
            CPM_VERSION Parsed;
            Valid = fgets(Value, sizeof(Value), Entry) && feof(Entry) && CPMVersionParse(Value, &Parsed);
            if (Valid && Version)
            {
                strcpy(Version, Value);
            }
        }
        else
        {
            Valid = feof(Entry) != 0;
        }
    }
    fclose(Entry);
    return Valid && ValidName(Base, strlen(Base)) && SafeArchivePath(Base);
}

STATIC BOOLEAN WriteGlobalRecord(CSTRING8 Record, CSTRING8 Base, CSTRING8 Version)
{
    FILE *Entry = CPOpenPrivate(Record);
    if (!Entry)
    {
        return FALSE;
    }
    BOOLEAN Written = fprintf(Entry, "%s\n%s", Base, Version) > 0;
    Written = fclose(Entry) == 0 && Written;
    if (!Written)
    {
        remove(Record);
    }
    return Written;
}

STATIC BOOLEAN RunningGlobalCPM(CSTRING8 Path)
{
#ifdef _WIN32
    CHAR8 Module[32768];
    DWORD Length = GetModuleFileNameA(NULLPTR, Module, sizeof(Module));
    DWORD Attributes = GetFileAttributesA(Path);
    if (!Length || Length >= sizeof(Module) || Attributes == INVALID_FILE_ATTRIBUTES ||
        (Attributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)))
    {
        return FALSE;
    }
    CHAR8 *Absolute = _fullpath(NULLPTR, Path, 0);
    if (Absolute)
    {
        for (CHAR8 *Character = Absolute; *Character; Character++)
        {
            if (*Character == '/')
            {
                *Character = '\\';
            }
        }
    }
    BOOLEAN Match = Absolute && _stricmp(Module, Absolute) == 0;
    free(Absolute);
    return Match;
#else
    struct stat Running, Installed;
    return stat("/proc/self/exe", &Running) == 0 && lstat(Path, &Installed) == 0 &&
           S_ISREG(Installed.st_mode) && Running.st_dev == Installed.st_dev && Running.st_ino == Installed.st_ino;
#endif
}

VOID CPMRegisterGlobalSelf(VOID)
{
    CSTRING8 Home = CPUserDirectory();
#ifdef _WIN32
    CSTRING8 Relative = ".cpm/bin/cpm.exe";
    CSTRING8 Base = "cpm.exe";
#else
    CSTRING8 Relative = ".local/bin/cpm";
    CSTRING8 Base = "cpm";
#endif
    CPM_STRING Path = {0}, Bin = {0}, Record = {0}, Lock = {0};
    CPM_PACKAGE_ID Id = {.Author = "kljj04", .Name = "CPM-CLI"};
    if (Home && *Home && JoinPath(&Path, Home, Relative) && RunningGlobalCPM(Path.Data) &&
        GlobalPaths(&Id, TRUE, FALSE, &Bin, &Record, &Lock) && !Exists(Record.Data) && CreateStage(Lock.Data))
    {
        if (RunningGlobalCPM(Path.Data))
        {
            WriteGlobalRecord(Record.Data, Base, CPM_VERSION_STRING);
        }
        RemoveTree(Lock.Data);
    }
    CPStringFree(&Lock);
    CPStringFree(&Record);
    CPStringFree(&Bin);
    CPStringFree(&Path);
}

STATIC BOOLEAN ReplaceGlobalExecutable(FILE *Archive, CSTRING8 Binary, CSTRING8 Destination, CSTRING8 Lock)
{
    CPM_STRING Temporary = {0};
    BOOLEAN Result = JoinPath(&Temporary, Lock, "executable") && CopyGlobalExecutable(Archive, Binary, Temporary.Data);
    if (Result)
    {
#ifdef _WIN32
        Result = MoveFileExA(Temporary.Data, Destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
        if (!Result)
        {
            CPM_STRING Previous = {0};
            if (CPStringAppend(&Previous, Destination) && CPStringAppend(&Previous, ".cpm-previous") &&
                (!Exists(Previous.Data) || unlink(Previous.Data) == 0) &&
                MoveFileExA(Destination, Previous.Data, MOVEFILE_WRITE_THROUGH))
            {
                Result = MoveFileExA(Temporary.Data, Destination, MOVEFILE_WRITE_THROUGH) != 0;
                if (Result)
                {
                    unlink(Previous.Data);
                }
                else
                {
                    MoveFileExA(Previous.Data, Destination, MOVEFILE_WRITE_THROUGH);
                }
            }
            CPStringFree(&Previous);
        }
#else
        Result = rename(Temporary.Data, Destination) == 0;
#endif
    }
    CPStringFree(&Temporary);
    return Result;
}

STATIC INT32 InstallGlobal(CSTRING8 Identity, BOOLEAN Update)
{
    CPM_PACKAGE_ID Id = {0};
    CSTRING8 Slash = Identity ? strchr(Identity, '/') : NULLPTR;
    INT32 Result = Slash && !strchr(Slash + 1, '/') ? ResolveLatestInstall(Identity, &Id) :
                   CPMResolveIdentity(Identity, FALSE, &Id);
    if (Result != CPM_SUCCESS)
    {
        return Result;
    }

    if (Update && strcmp(Id.Author, "kljj04") == 0 && strcmp(Id.Name, "CPM-CLI") == 0 &&
        CompareVersions(Id.Version, CPM_VERSION_STRING) <= 0)
    {
        CPM_STRING Path = {0};
#ifdef _WIN32
        CSTRING8 Relative = ".cpm/bin/cpm.exe";
#else
        CSTRING8 Relative = ".local/bin/cpm";
#endif
        CSTRING8 Home = CPUserDirectory();
        BOOLEAN Current = Home && *Home && JoinPath(&Path, Home, Relative) && RunningGlobalCPM(Path.Data);
        CPStringFree(&Path);
        if (Current)
        {
            printf(GetText(TEXT_GLOBAL_ALREADY_CURRENT), Id.Author, Id.Name, CPM_VERSION_STRING);
            return CPM_SUCCESS;
        }
    }

    CPM_STRING Bin = {0}, Record = {0}, Lock = {0}, Destination = {0};
    CPM_INI Ini = {0};
    FILE *Archive = NULLPTR;
    CHAR8 Receipt[33], Previous[102], PreviousVersion[102] = {0};
    BOOLEAN Ready = GlobalPaths(&Id, !Update, TRUE, &Bin, &Record, &Lock);
    BOOLEAN Locked = Ready && CreateStage(Lock.Data);
    BOOLEAN Installed = FALSE;
    Result = CPM_ERROR;
    if (!Locked)
    {
        if (Ready)
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_LOCK_FAILED), Lock.Data, strerror(errno));
        }
        else
        {
            fputs(GetText(TEXT_GLOBAL_INSTALL_FAILED), stderr);
        }
        goto Cleanup;
    }
    if (Update)
    {
        if (!ReadGlobalRecord(Record.Data, Previous, PreviousVersion))
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_NOT_INSTALLED), Id.Author, Id.Name);
            goto Cleanup;
        }
        if (!JoinPath(&Destination, Bin.Data, Previous))
        {
            goto Cleanup;
        }
        if (PreviousVersion[0] && CompareVersions(PreviousVersion, Id.Version) >= 0 && Exists(Destination.Data))
        {
            printf(GetText(TEXT_GLOBAL_ALREADY_CURRENT), Id.Author, Id.Name, PreviousVersion);
            Result = CPM_SUCCESS;
            goto Cleanup;
        }
    }

    Archive = DownloadRoute(&Id, Receipt);
    if (!Archive)
    {
        goto Cleanup;
    }
    BOOLEAN Valid = ReadManifest(Archive, &Ini);
#ifdef _WIN32
    CSTRING8 Binary = CPMIniGet(&Ini, "Install", "WindowsBinary");
    BOOLEAN Windows = TRUE;
#else
    CSTRING8 Binary = CPMIniGet(&Ini, "Install", "LinuxBinary");
    BOOLEAN Windows = FALSE;
#endif
    if (!Binary)
    {
        Binary = CPMIniGet(&Ini, "Install", "Binary");
    }
    CSTRING8 Type = CPMIniGet(&Ini, "Package", "Type");
    CSTRING8 Author = CPMIniGet(&Ini, "Package", "Author");
    CSTRING8 Package = CPMIniGet(&Ini, "Package", "Name");
    CSTRING8 Version = CPMIniGet(&Ini, "Package", "Version");
    const char *Base = Binary ? strrchr(Binary, '/') : NULLPTR;
    Base = Base ? Base + 1 : Binary;
    Valid = Valid && Type && (strcmp(Type, "Project") == 0 || strcmp(Type, "Both") == 0) &&
            Author && Package && Version && strcmp(Author, Id.Author) == 0 &&
            strcmp(Package, Id.Name) == 0 && strcmp(Version, Id.Version) == 0 &&
            CPMValidInstallBinary(Binary, Windows);
    if (!Valid)
    {
        fputs(GetText(TEXT_GLOBAL_BINARY_NOT_DECLARED), stderr);
        goto Cleanup;
    }

    if (Update || JoinPath(&Destination, Bin.Data, Base))
    {
        if (Update)
        {
            if (strcmp(Previous, Base) != 0)
            {
                fputs(GetText(TEXT_GLOBAL_UPDATE_CHANGED_NAME), stderr);
            }
            else
            {
                CPM_STRING NextRecord = {0};
                if (JoinPath(&NextRecord, Lock.Data, "record") && WriteGlobalRecord(NextRecord.Data, Base, Id.Version))
                {
                    Installed = ReplaceGlobalExecutable(Archive, Binary, Destination.Data, Lock.Data);
                    if (Installed)
                    {
#ifdef _WIN32
                        BOOLEAN Recorded = MoveFileExA(NextRecord.Data, Record.Data, MOVEFILE_REPLACE_EXISTING) != 0;
#else
                        BOOLEAN Recorded = rename(NextRecord.Data, Record.Data) == 0;
#endif
                        if (!Recorded)
                        {
                            fprintf(stderr, GetText(TEXT_CANNOT_UPDATE_GLOBAL_RECORD), Record.Data);
                        }
                    }
                }
                CPStringFree(&NextRecord);
            }
        }
        else if (Exists(Destination.Data) || Exists(Record.Data))
        {
            fprintf(stderr, GetText(TEXT_GLOBAL_BINARY_ALREADY_EXISTS), Destination.Data);
        }
        else if (CopyGlobalExecutable(Archive, Binary, Destination.Data))
        {
            Installed = WriteGlobalRecord(Record.Data, Base, Id.Version);
            if (!Installed)
            {
                fprintf(stderr, GetText(TEXT_GLOBAL_FILE_WRITE_FAILED), Record.Data, strerror(errno));
                remove(Destination.Data);
            }
        }
    }
    if (Installed)
    {
        ConfirmDownload(Receipt);
        if (Update)
        {
            printf("%s/%s %s -> %s\n", Id.Author, Id.Name,
                   PreviousVersion[0] ? PreviousVersion : GetText(TEXT_GLOBAL_UNKNOWN_VERSION), Id.Version);
        }
        else
        {
            printf(GetText(TEXT_GLOBAL_BINARY_INSTALLED), Destination.Data);
        }
    }
    else
    {
        fputs(GetText(TEXT_GLOBAL_INSTALL_FAILED), stderr);
    }
    Result = Installed ? CPM_SUCCESS : CPM_ERROR;

Cleanup:
    if (Locked && !RemoveTree(Lock.Data))
    {
        fprintf(stderr, GetText(TEXT_COULD_NOT_REMOVE), Lock.Data);
    }
    CPStringFree(&Destination);
    CPStringFree(&Lock);
    CPStringFree(&Record);
    CPStringFree(&Bin);
    CPMIniFree(&Ini);
    if (Archive)
    {
        fclose(Archive);
    }
    return Result;
}

INT32 CPMInstallGlobal(CSTRING8 Identity)
{
    return InstallGlobal(Identity, FALSE);
}

INT32 CPMUpdateGlobal(CSTRING8 Identity)
{
    if (Identity)
    {
        if (!strchr(Identity, '/') || strchr(strchr(Identity, '/') + 1, '/'))
        {
            fputs(GetText(TEXT_USAGE_CPM_GLOBAL_UPDATE), stderr);
            return CPM_USAGE;
        }
        return InstallGlobal(Identity, TRUE);
    }

    CSTRING8 Home = CPUserDirectory();
    CPM_STRING Root = {0};
    if (!Home || !JoinPath(&Root, Home, ".cpm/global"))
    {
        CPStringFree(&Root);
        return CPM_ERROR;
    }

    DIR *Authors = IsLocalDirectory(Root.Data) ? opendir(Root.Data) : NULLPTR;
    BOOLEAN Found = FALSE;
    INT32 Result = CPM_SUCCESS;
    if (Authors)
    {
        struct dirent *Author;
        while ((Author = readdir(Authors)))
        {
            if (!ValidName(Author->d_name, strlen(Author->d_name)))
            {
                continue;
            }
            CPM_STRING Directory = {0};
            DIR *Packages = JoinPath(&Directory, Root.Data, Author->d_name) && IsLocalDirectory(Directory.Data) ?
                            opendir(Directory.Data) : NULLPTR;
            if (Packages)
            {
                struct dirent *Package;
                while ((Package = readdir(Packages)))
                {
                    if (!ValidName(Package->d_name, strlen(Package->d_name)))
                    {
                        continue;
                    }
                    CHAR8 Name[202];
                    snprintf(Name, sizeof(Name), "%s/%s", Author->d_name, Package->d_name);
                    Found = TRUE;
                    if (InstallGlobal(Name, TRUE) != CPM_SUCCESS)
                    {
                        Result = CPM_ERROR;
                    }
                }
                closedir(Packages);
            }
            CPStringFree(&Directory);
        }
        closedir(Authors);
    }
    CPStringFree(&Root);
    if (!Found)
    {
        fputs(GetText(TEXT_GLOBAL_UPDATE_EMPTY), stdout);
    }
    return Result;
}

INT32 CPMRemoveGlobal(CSTRING8 Identity)
{
    CPM_PACKAGE_ID Id = {0};
    if (Identity && *Identity == '@')
    {
        Identity++;
    }
    CHAR8 Exact[310];
    INT32 Length = Identity ? snprintf(Exact, sizeof(Exact), "%s/0.0.0", Identity) : -1;
    if (Length <= 0 || (USIZE) Length >= sizeof(Exact) || !ReadIdentity(Exact, &Id) || !SafeIdentity(&Id))
    {
        fputs(GetText(TEXT_USAGE_CPM_GLOBAL_REMOVE), stderr);
        return CPM_USAGE;
    }

    CPM_STRING Bin = {0}, Record = {0}, Lock = {0}, Destination = {0};
    BOOLEAN Ready = GlobalPaths(&Id, FALSE, FALSE, &Bin, &Record, &Lock);
    BOOLEAN Locked = Ready && CreateStage(Lock.Data);
    BOOLEAN Removed = FALSE;
    CHAR8 Base[102];
    BOOLEAN Recorded = Locked && ReadGlobalRecord(Record.Data, Base, NULLPTR);
    if (Recorded && JoinPath(&Destination, Bin.Data, Base) &&
        (!Exists(Destination.Data) || unlink(Destination.Data) == 0))
    {
        Removed = remove(Record.Data) == 0;
    }
    if (!Ready || (Locked && !Recorded))
    {
        fprintf(stderr, GetText(TEXT_GLOBAL_NOT_INSTALLED), Id.Author, Id.Name);
    }
    else if (Removed)
    {
        printf(GetText(TEXT_GLOBAL_REMOVED), Destination.Data);
    }
    else
    {
        fprintf(stderr, GetText(TEXT_COULD_NOT_REMOVE), Destination.Data ? Destination.Data : Identity);
    }
    if (Locked)
    {
        RemoveTree(Lock.Data);
    }
    CPStringFree(&Destination);
    CPStringFree(&Lock);
    CPStringFree(&Record);
    CPStringFree(&Bin);
    return Removed ? CPM_SUCCESS : CPM_ERROR;
}

INT32 CPMUpdate(CSTRING8 Identity)
{
    CPM_PACKAGE_ID Id = {0};
    if (Identity)
    {
        INT32 Status = CPMResolveIdentity(Identity, TRUE, &Id);
        if (Status != CPM_SUCCESS)
        {
            return Status;
        }
    }
    return InstallPackages(NULLPTR, FALSE, TRUE, Identity ? &Id : NULLPTR, FALSE);
}

INT32 CPMRemove(CSTRING8 Identity)
{
    CPM_PACKAGE_ID Id = {0};
    INT32 Status = CPMResolveIdentity(Identity, TRUE, &Id);
    if (Status != CPM_SUCCESS)
    {
        return Status;
    }

    CPM_INI Project = {0};
    if (CPMIniLoad(&Project, "CPM.cfg", NULLPTR) != CPM_INI_OK)
    {
        fputs(GetText(TEXT_RUN_REMOVE_FROM_A_CPM_PROJECT_DIRECTORY), stderr);
        return CPM_ERROR;
    }

    CHAR8 Key[204], Author[128], Parent[256];
    snprintf(Key, sizeof(Key), "%s/%s", Id.Author, Id.Name);
    snprintf(Author, sizeof(Author), "CPM_PACKAGES/%s", Id.Author);
    snprintf(Parent, sizeof(Parent), "%s/%s", Author, Id.Name);
    BOOLEAN Declared = CPMIniGet(&Project, "Dependencies", Key) != NULLPTR;
    CPMIniFree(&Project);

    CPM_PACKAGE_NODE Installed = {0};
    if (Exists("CPM_PACKAGES") && !IsLocalDirectory("CPM_PACKAGES"))
    {
        return CPM_ERROR;
    }
    if (Exists(Author) && !IsLocalDirectory(Author))
    {
        return CPM_ERROR;
    }
    if (Exists(Parent) && (!IsLocalDirectory(Parent) || !FindInstalledVersion(Parent, &Installed)))
    {
        return CPM_ERROR;
    }
    if (!Declared && !Installed.Previous[0])
    {
        fprintf(stderr, GetText(TEXT_PACKAGE_IS_NOT_INSTALLED_OR_DECLARED), Key);
        return CPM_USAGE;
    }

    CPM_PACKAGE_PLAN *Plan = calloc(1, sizeof(*Plan));
    if (!Plan)
    {
        return CPM_ERROR;
    }
    BOOLEAN Checked  = !IsLocalDirectory("CPM_PACKAGES") || ReadInstalledPackages(Plan, &Id, "CPM_PACKAGES", 0, NULLPTR);
    BOOLEAN Required = FALSE;
    for (USIZE Index = 0; Index < Plan->Count; Index++)
    {
        CONST CPM_PACKAGE_ID *Other = &Plan->Nodes[Index].Id;
        if (strcmp(Other->Author, Id.Author) == 0 && strcmp(Other->Name, Id.Name) == 0)
        {
            Required = TRUE;
            break;
        }
    }
    free(Plan);
    if (!Checked || Required)
    {
        if (Required)
        {
            fprintf(stderr, GetText(TEXT_CANNOT_REMOVE_ANOTHER_INSTALLED_PACKAGE_REQUIRES_IT), Key);
        }
        return CPM_ERROR;
    }

    CHAR8 Backup[384];
    snprintf(Backup, sizeof(Backup), "%s/.cpm-remove", Parent);
    BOOLEAN Moved = Installed.Previous[0] != '\0';
    if (Moved && (Exists(Backup) || rename(Installed.Previous, Backup) != 0))
    {
        fprintf(stderr, GetText(TEXT_COULD_NOT_MOVE_INSTALLED_PACKAGE), Key);
        return CPM_ERROR;
    }

    CPM_STRING BuildConfig = {0}, BuildBackup = {0};
    BOOLEAN    HadBuildConfig = FALSE;
    BOOLEAN    Updated        = !Moved || CPMUpdateExplicitConfig(&BuildConfig, &BuildBackup, &HadBuildConfig);
    BOOLEAN    Result         = Updated && (!Declared || CPMRecordDependency(Id.Author, Id.Name, NULLPTR));
    BOOLEAN    Finalized      = !Updated || CPMFinishExplicitConfig(&BuildConfig, &BuildBackup, HadBuildConfig, Result);
    if (!Finalized)
    {
        fputs(GetText(TEXT_COULD_NOT_FINALIZE_GENERATED_BUILD_CONFIGURATION), stderr);
        if (!Result)
        {
            fputs(GetText(TEXT_CHECK_THE_BUILD_CONFIGURATION_BACKUP), stderr);
        }
    }
    CPStringFree(&BuildConfig);
    CPStringFree(&BuildBackup);
    if (!Result)
    {
        if (Moved && rename(Backup, Installed.Previous) != 0)
        {
            fprintf(stderr, GetText(TEXT_COULD_NOT_RESTORE_BACKUP_REMAINS_AT), Key, Backup);
        }
        fputs(GetText(TEXT_COULD_NOT_FINISH_PACKAGE_REMOVAL), stderr);
        return CPM_ERROR;
    }

    if (Moved && !RemoveTree(Backup))
    {
        fprintf(stderr, GetText(TEXT_REMOVED_PACKAGE_FROM_THE_BUILD_BUT_COULD_NOT), Backup);
        return CPM_ERROR;
    }
    if (!Finalized)
    {
        return CPM_ERROR;
    }
    UpdatePackageLock();
    printf(GetText(TEXT_REMOVED), Key);
    return CPM_SUCCESS;
}
