// CPM/Source/Pack.c
// CPM Project

#ifdef _WIN32
#include <windows.h>
#endif
#include <dirent.h>
#include <sys/stat.h>
#include <StdInc.h>
#include <Texts.h>
#include <Pack.h>
#include <Progress.h>
#include <archive.h>
#include <archive_entry.h>

typedef enum
{
    PACK_MISSING,
    PACK_FILE,
    PACK_DIRECTORY,
    PACK_UNSUPPORTED
} PACK_FILE_TYPE;

STATIC PACK_FILE_TYPE PackType(CSTRING8 Path, struct stat *Info)
{
#ifdef _WIN32
    DWORD Attributes = GetFileAttributesA(Path);
    if (Attributes == INVALID_FILE_ATTRIBUTES)
    {
        return PACK_MISSING;
    }
    if (Attributes & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        return PACK_UNSUPPORTED;
    }
    if (stat(Path, Info) != 0)
    {
        return PACK_MISSING;
    }
#else
    if (lstat(Path, Info) != 0)
    {
        return PACK_MISSING;
    }
#endif
    return S_ISDIR(Info->st_mode) ? PACK_DIRECTORY : S_ISREG(Info->st_mode) ? PACK_FILE : PACK_UNSUPPORTED;
}

STATIC BOOLEAN Ignored(CSTRING8 Name, BOOLEAN Root)
{
    if (strcmp(Name, ".git") == 0 || strcmp(Name, ".env") == 0 || strncmp(Name, ".env.", 5) == 0 || strcmp(Name, ".cpm-session") == 0 || strcmp(Name, ".idea") == 0 || strcmp(Name, ".vscode") == 0)
    {
        return TRUE;
    }
    return Root && (strcmp(Name, "Build") == 0 || strcmp(Name, "Logs") == 0 || strcmp(Name, "CPM_PACKAGES") == 0 || strcmp(Name, ".cpm") == 0 || strcmp(Name, ".cpm-publish.tar.gz") == 0 || strcmp(Name, "CPM.cfg.publish.tmp") == 0);
}

STATIC BOOLEAN ValidComponent(CSTRING8 Text, USIZE Length)
{
    if (!Length || Length > 255 || Text[Length - 1] == ' ' || Text[Length - 1] == '.')
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Length; Index++)
    {
        UINT8 Byte = (UINT8) Text[Index];
        if (Byte < 32 || Byte == 127 || strchr("\\:<>\"|?*", Byte))
        {
            return FALSE;
        }
    }

    CHAR8 Base[5] = {0};
    USIZE Index   = 0;
    while (Index < Length && Index < sizeof(Base) - 1 && Text[Index] != '.')
    {
        UINT8 Byte    = (UINT8) Text[Index];
        Base[Index++] = Byte >= 'a' && Byte <= 'z' ? Byte - 'a' + 'A' : Byte;
    }
    if (Index < Length && Text[Index] != '.')
    {
        return TRUE;
    }
    return strcmp(Base, "CON") != 0 && strcmp(Base, "PRN") != 0 && strcmp(Base, "AUX") != 0 && strcmp(Base, "NUL") != 0 && !(Index == 4 && (memcmp(Base, "COM", 3) == 0 || memcmp(Base, "LPT", 3) == 0) && Base[3] >= '0' && Base[3] <= '9');
}

STATIC BOOLEAN NormalizePackPath(CPM_STRING *Path, BOOLEAN Binary)
{
    if (!Path->Length || Path->Data[0] == '/' || Path->Data[0] == '\\')
    {
        return FALSE;
    }

    CPM_STRING Normal = {0};
    BOOLEAN    Result = TRUE;
    for (CSTRING8 Start = Path->Data; Result && *Start;)
    {
        USIZE Length = strcspn(Start, "/\\");
        if (Length && !(Length == 1 && *Start == '.'))
        {
            CHAR8 Part[256];
            Result = ValidComponent(Start, Length);
            if (Result)
            {
                memcpy(Part, Start, Length);
                Part[Length] = '\0';
                Result       = (!Ignored(Part, !Normal.Length) || (Binary && !Normal.Length && strcmp(Part, "Build") == 0)) && (!Normal.Length || CPStringAppend(&Normal, "/")) && CPStringInsert(&Normal, Normal.Length, Start, Length);
            }
            if (Result)
            {
                struct stat    Info;
                PACK_FILE_TYPE Type = PackType(Normal.Data, &Info);
                CSTRING8       Rest = Start + Length;
                Rest += strspn(Rest, "/\\");
                Result = Type == PACK_DIRECTORY || (Type == PACK_FILE && !*Rest);
            }
        }
        Start += Length;
        if (*Start)
        {
            Start++;
        }
    }

    if (Result && !Normal.Length)
    {
        Result = CPStringAppend(&Normal, ".");
    }
    if (Result)
    {
        CPStringFree(Path);
        *Path = Normal;
    }
    else
    {
        CPStringFree(&Normal);
    }
    return Result;
}

BOOLEAN CPMPackPath(CPM_STRING *Path)
{
    return NormalizePackPath(Path, FALSE);
}

BOOLEAN CPMPackBinaryPath(CPM_STRING *Path)
{
    return NormalizePackPath(Path, TRUE);
}

STATIC BOOLEAN SelectPath(CSTRING8 Path, CONST CPM_PATH_LIST *List, BOOLEAN Directory)
{
    USIZE Length = strlen(Path);
    for (USIZE Index = 0; Index < List->Count; Index++)
    {
        CSTRING8 Item       = List->Items[Index].Data;
        USIZE    ItemLength = List->Items[Index].Length;
        if (strcmp(Item, ".") == 0 || (Length >= ItemLength && memcmp(Item, Path, ItemLength) == 0 && (Length == ItemLength || Path[ItemLength] == '/')) || (Directory && ItemLength > Length && memcmp(Item, Path, Length) == 0 && Item[Length] == '/'))
        {
            return TRUE;
        }
    }
    return FALSE;
}

STATIC la_ssize_t WriteArchive(struct archive *Writer, PVOID Context, PCVOID Data, USIZE Length)
{
    CPM_PACK *Pack = Context;
    if (Length > CPM_COMPRESSED_LIMIT - Pack->Compressed)
    {
        Pack->TooLarge = TRUE;
        archive_set_error(Writer, EFBIG, "Archive exceeds 95 MB");
        return -1;
    }
    if (fwrite(Data, 1, Length, Pack->File) != Length)
    {
        archive_set_error(Writer, errno, "Cannot write archive");
        return -1;
    }
    Pack->Compressed += Length;
    return (la_ssize_t) Length;
}

STATIC BOOLEAN AddEntry(struct archive *Writer, CPM_PACK *Pack, CSTRING8 Path, PACK_FILE_TYPE Type, CONST struct stat *Info)
{
    BOOLEAN Directory = Type == PACK_DIRECTORY;
    if (++Pack->Count > 100000 || (!Directory && (Info->st_size < 0 || (UINT64) Info->st_size > CPM_CONTENT_LIMIT - Pack->Uncompressed)))
    {
        fputs(GetText(TEXT_PACKAGE_EXCEEDS_THE_SIZE_OR_FILE_COUNT_LIMIT), stderr);
        return FALSE;
    }
    UINT64 Remaining = Directory ? 0 : (UINT64) Info->st_size;
    Pack->Uncompressed += Remaining;
    if (!Writer)
    {
        return TRUE;
    }
    FILE *Input = Directory ? NULLPTR : fopen(Path, "rb");
    if (!Directory && !Input)
    {
        return FALSE;
    }
    struct archive_entry *Entry  = archive_entry_new();
    BOOLEAN               Result = Entry != NULLPTR;
    if (Entry)
    {
        archive_entry_set_pathname(Entry, Path);
        archive_entry_set_filetype(Entry, Directory ? AE_IFDIR : AE_IFREG);
        archive_entry_set_perm(Entry, Directory || (Info->st_mode & 0111) || (Pack->LinuxBinary && strcmp(Path, Pack->LinuxBinary) == 0) ? 0755 : 0644);
        archive_entry_set_mtime(Entry, Info->st_mtime, 0);
        archive_entry_set_size(Entry, (la_int64_t) Remaining);
        Result = archive_write_header(Writer, Entry) == ARCHIVE_OK;
        archive_entry_free(Entry);
    }

    while (Result && Remaining)
    {
        CHAR8 Buffer[16384];
        USIZE Amount = Remaining < sizeof(Buffer) ? (USIZE) Remaining : sizeof(Buffer);
        USIZE Length = fread(Buffer, 1, Amount, Input);
        Result       = Length == Amount && archive_write_data(Writer, Buffer, Length) == (la_ssize_t) Length;
        Remaining -= Length;
        Pack->Processed += Length;
        CPProgressUpdate(Pack->Progress, Pack->Processed, Pack->Total);
    }
    if (Input)
    {
        Result = fclose(Input) == 0 && Result;
    }
    return Result && archive_write_finish_entry(Writer) == ARCHIVE_OK;
}

STATIC BOOLEAN LoadIgnorePatterns(struct archive *Matcher)
{
    struct stat Info;
    PACK_FILE_TYPE Type = PackType(".cpmignore", &Info);
    if (Type == PACK_MISSING)
    {
        return TRUE;
    }
    if (Type != PACK_FILE)
    {
        return FALSE;
    }
    FILE *File = fopen(".cpmignore", "rb");
    if (!File)
    {
        return FALSE;
    }

    BOOLEAN Result = TRUE;
    CHAR8 Line[4096];
    while (Result && fgets(Line, sizeof(Line), File))
    {
        USIZE Length = strlen(Line);
        if (Length == sizeof(Line) - 1 && Line[Length - 1] != '\n')
        {
            Result = FALSE;
            break;
        }
        while (Length && strchr(" \t\r\n", Line[Length - 1]))
        {
            Line[--Length] = '\0';
        }
        CSTRING8 Pattern = Line + strspn(Line, " \t");
        if (*Pattern && *Pattern != '#')
        {
            Result = archive_match_exclude_pattern(Matcher, Pattern) == ARCHIVE_OK;
        }
    }
    Result = Result && !ferror(File);
    return fclose(File) == 0 && Result;
}

STATIC INT32 IgnorePackagePath(struct archive *Matcher, CSTRING8 Path, PACK_FILE_TYPE Type)
{
    if (strcmp(Path, "CPM.cfg") == 0)
    {
        return 0;
    }
    struct archive_entry *Entry = archive_entry_new();
    if (!Entry)
    {
        return -1;
    }
    archive_entry_set_pathname(Entry, Path);
    archive_entry_set_filetype(Entry, Type == PACK_DIRECTORY ? AE_IFDIR : AE_IFREG);
    INT32 Excluded = archive_match_path_excluded(Matcher, Entry);
    archive_entry_free(Entry);
    return Excluded;
}

STATIC BOOLEAN WalkProject(struct archive *Writer, CPM_PACK *Pack, CSTRING8 Root, USIZE Depth)
{
    if (Depth == 64)
    {
        return FALSE;
    }
    DIR *Directory = opendir(*Root ? Root : ".");
    if (!Directory)
    {
        return FALSE;
    }

    BOOLEAN        Result = TRUE;
    struct dirent *Entry;
    while (Result && (Entry = readdir(Directory)))
    {
        CSTRING8 Name = Entry->d_name;
        if (strcmp(Name, ".") == 0 || strcmp(Name, "..") == 0 || Ignored(Name, !*Root))
        {
            continue;
        }

        CPM_STRING Path = {0};
        Result          = (!*Root || (CPStringAppend(&Path, Root) && CPStringAppend(&Path, "/"))) && CPStringAppend(&Path, Name);
        if (Result)
        {
            struct stat    Info;
            PACK_FILE_TYPE Type = PackType(Path.Data, &Info);
            INT32 Excluded = Type == PACK_FILE || Type == PACK_DIRECTORY ? IgnorePackagePath(Pack->Ignore, Path.Data, Type) : 1;
            Result = Excluded >= 0;
            BOOLEAN ExplicitBinary = (Pack->WindowsBinary && strcmp(Path.Data, Pack->WindowsBinary) == 0) ||
                                     (Pack->LinuxBinary && strcmp(Path.Data, Pack->LinuxBinary) == 0);
            if (!ExplicitBinary && Excluded == 0 && (!Pack->Module || strcmp(Path.Data, "CPM.cfg") == 0 || strcmp(Path.Data, "README") == 0 || strcmp(Path.Data, "README.md") == 0 || SelectPath(Path.Data, &Pack->Config->Includes, Type == PACK_DIRECTORY) || SelectPath(Path.Data, &Pack->Config->Sources, Type == PACK_DIRECTORY) || SelectPath(Path.Data, &Pack->Config->Files, Type == PACK_DIRECTORY)))
            {
                Result = ValidComponent(Name, strlen(Name)) && AddEntry(Writer, Pack, Path.Data, Type, &Info);
                if (Result && Type == PACK_DIRECTORY)
                {
                    Result = WalkProject(Writer, Pack, Path.Data, Depth + 1);
                }
                if (!Result)
                {
                    fprintf(stderr, GetText(TEXT_CANNOT_PACKAGE_PATH), Path.Data);
                }
            }
        }
        CPStringFree(&Path);
    }
    closedir(Directory);
    return Result;
}

STATIC BOOLEAN AddBinary(struct archive *Writer, CPM_PACK *Pack, CSTRING8 Path)
{
    if (!Path)
    {
        return TRUE;
    }
    struct stat Info;
    if (PackType(Path, &Info) != PACK_FILE || !Info.st_size)
    {
        fprintf(stderr, GetText(TEXT_CANNOT_PACKAGE_PATH), Path);
        return FALSE;
    }
    return AddEntry(Writer, Pack, Path, PACK_FILE, &Info);
}

STATIC BOOLEAN PackProject(struct archive *Writer, CPM_PACK *Pack)
{
    BOOLEAN Same = Pack->WindowsBinary && Pack->LinuxBinary && strcmp(Pack->WindowsBinary, Pack->LinuxBinary) == 0;
    return WalkProject(Writer, Pack, "", 0) &&
           (Same || AddBinary(Writer, Pack, Pack->WindowsBinary)) &&
           AddBinary(Writer, Pack, Pack->LinuxBinary);
}

STATIC BOOLEAN CreateArchive(CSTRING8 Destination, CONST CPM_CONFIG *Config, CSTRING8 Windows, CSTRING8 Linux)
{
    CPM_PACK Pack = {.Config = Config, .Module = strcmp(Config->Type.Data, "Module") == 0,
                     .WindowsBinary = Windows, .LinuxBinary = Linux};
    Pack.Ignore = archive_match_new();
    if (!Pack.Ignore)
    {
        return FALSE;
    }
    if (!LoadIgnorePatterns(Pack.Ignore))
    {
        fputs(GetText(TEXT_CANNOT_READ_CPM_IGNORE), stderr);
        archive_match_free(Pack.Ignore);
        return FALSE;
    }
    if (!PackProject(NULLPTR, &Pack))
    {
        archive_match_free(Pack.Ignore);
        return FALSE;
    }

    FILE *File = CPOpenPrivate(Destination);
    if (!File)
    {
        perror(Destination);
        archive_match_free(Pack.Ignore);
        return FALSE;
    }

    CPM_PROGRESS Progress;
    Pack.File         = File;
    Pack.Progress     = &Progress;
    Pack.Total        = Pack.Uncompressed;
    Pack.Uncompressed = 0;
    Pack.Count        = 0;
    CPProgressStart(&Progress, GetText(Pack.Module ? TEXT_PACKING_MODULE : TEXT_PACKING_PROJECT));
    struct archive *Writer = archive_write_new();
    BOOLEAN         Result = Writer && archive_write_add_filter_gzip(Writer) == ARCHIVE_OK && archive_write_set_format_pax_restricted(Writer) == ARCHIVE_OK && archive_write_open(Writer, &Pack, NULLPTR, WriteArchive, NULLPTR) == ARCHIVE_OK;
    if (Result)
    {
        Result = PackProject(Writer, &Pack);
        Result = archive_write_close(Writer) == ARCHIVE_OK && Result;
    }
    if (Writer)
    {
        if (!Result && archive_error_string(Writer))
        {
            fprintf(stderr, GetText(TEXT_CANNOT_CREATE_ARCHIVE), archive_error_string(Writer));
        }
        Result = archive_write_free(Writer) == ARCHIVE_OK && Result;
    }
    archive_match_free(Pack.Ignore);
    Result = fclose(File) == 0 && Result && Pack.Compressed && !Pack.TooLarge;
    CPProgressFinish(&Progress, Result);
    if (!Result)
    {
        remove(Destination);
    }
    return Result;
}

BOOLEAN CPMCreateArchive(CSTRING8 Destination, CONST CPM_CONFIG *Config)
{
    CPM_INI Ini = {0};
    if (CPMIniLoad(&Ini, "CPM.cfg", NULLPTR) != CPM_INI_OK)
    {
        return FALSE;
    }
    CSTRING8 Windows = CPMIniGet(&Ini, "Install", "WindowsBinary");
    CSTRING8 Linux = CPMIniGet(&Ini, "Install", "LinuxBinary");
    BOOLEAN Module = strcmp(Config->Type.Data, "Module") == 0;
    BOOLEAN Result = CreateArchive(Destination, Config, !Module && Windows && *Windows ? Windows : NULLPTR,
                                   !Module && Linux && *Linux ? Linux : NULLPTR);
    CPMIniFree(&Ini);
    return Result;
}
