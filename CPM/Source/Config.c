// CPM/Source/Config.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Config.h>

STATIC BOOLEAN IsSpace(CHAR8 Character)
{
    return Character == ' ' || Character == '\t' || Character == '\r' || Character == '\n';
}

STATIC CSTRING8 TrimStart(CSTRING8 Text, USIZE *Length)
{
    while (*Length && IsSpace(*Text))
    {
        Text++;
        (*Length)--;
    }
    return Text;
}

STATIC VOID TrimEnd(CSTRING8 Text, USIZE *Length)
{
    while (*Length && IsSpace(Text[*Length - 1]))
    {
        (*Length)--;
    }
}

STATIC BOOLEAN StringAssign(CPM_STRING *String, CSTRING8 Text, USIZE Length)
{
    String->Length = 0;
    if (!CPStringReserve(String, Length))
    {
        return FALSE;
    }
    if (Length)
    {
        memcpy(String->Data, Text, Length);
    }
    String->Data[Length] = '\0';
    String->Length       = Length;
    return TRUE;
}

STATIC BOOLEAN StringEquals(CSTRING8 Left, CSTRING8 Right)
{
    return Left && Right && strcmp(Left, Right) == 0;
}

STATIC BOOLEAN INIAppend(CPM_INI *Ini, CSTRING8 Section, USIZE SectionLength, CSTRING8 Key, USIZE KeyLength, CSTRING8 Value, USIZE ValueLength)
{
    if (Ini->Count == Ini->Capacity)
    {
        USIZE Capacity = Ini->Capacity ? Ini->Capacity * 2 : 8;
        if (Capacity < Ini->Capacity || Capacity > SIZE_MAX / sizeof(CPM_INI_ENTRY))
        {
            return FALSE;
        }
        CPM_INI_ENTRY *Entries = realloc(Ini->Entries, Capacity * sizeof(CPM_INI_ENTRY));
        if (!Entries)
        {
            return FALSE;
        }
        Ini->Entries  = Entries;
        Ini->Capacity = Capacity;
    }

    CPM_INI_ENTRY Entry = {0};
    if (!StringAssign(&Entry.Section, Section, SectionLength) || !StringAssign(&Entry.Key, Key, KeyLength) || !StringAssign(&Entry.Value, Value, ValueLength))
    {
        CPStringFree(&Entry.Section);
        CPStringFree(&Entry.Key);
        CPStringFree(&Entry.Value);
        return FALSE;
    }
    Ini->Entries[Ini->Count++] = Entry;
    return TRUE;
}

VOID CPMIniFree(CPM_INI *Ini)
{
    if (!Ini)
    {
        return;
    }
    for (USIZE Index = 0; Index < Ini->Count; Index++)
    {
        CPStringFree(&Ini->Entries[Index].Section);
        CPStringFree(&Ini->Entries[Index].Key);
        CPStringFree(&Ini->Entries[Index].Value);
    }
    free(Ini->Entries);
    *Ini = (CPM_INI) {0};
}

CPM_INI_RESULT CPMIniParse(CPM_INI *Ini, CSTRING8 Text, USIZE Length, USIZE *ErrorLine)
{
    if (ErrorLine)
    {
        *ErrorLine = 0;
    }
    if (!Ini || (!Text && Length))
    {
        return CPM_INI_INVALID_ARGUMENT;
    }

    CPM_INI        Parsed     = {0};
    CPM_STRING     Section    = {0};
    USIZE          Offset     = 0;
    USIZE          LineNumber = 1;
    CPM_INI_RESULT Result     = CPM_INI_OK;

    while (Offset < Length)
    {
        USIZE LineStart = Offset;
        while (Offset < Length && Text[Offset] != '\n')
        {
            Offset++;
        }
        USIZE LineLength = Offset - LineStart;
        if (Offset < Length)
        {
            Offset++;
        }
        CSTRING8 Line = Text + LineStart;
        Line          = TrimStart(Line, &LineLength);
        TrimEnd(Line, &LineLength);

        if (LineLength && Line[0] != ';' && !(LineLength >= 2 && Line[0] == '/' && Line[1] == '/'))
        {
            if (Line[0] == '[')
            {
                if (LineLength < 3 || Line[LineLength - 1] != ']')
                {
                    Result = CPM_INI_SYNTAX_ERROR;
                    break;
                }
                CSTRING8 NewSection       = Line + 1;
                USIZE    NewSectionLength = LineLength - 2;
                NewSection                = TrimStart(NewSection, &NewSectionLength);
                TrimEnd(NewSection, &NewSectionLength);
                if (!NewSectionLength || !StringAssign(&Section, NewSection, NewSectionLength))
                {
                    Result = NewSectionLength ? CPM_INI_OUT_OF_MEMORY : CPM_INI_SYNTAX_ERROR;
                    break;
                }
            }
            else
            {
                USIZE KeyLength = 0;
                while (KeyLength < LineLength && Line[KeyLength] != '=')
                {
                    KeyLength++;
                }
                if (!KeyLength || KeyLength == LineLength)
                {
                    Result = CPM_INI_SYNTAX_ERROR;
                    break;
                }
                CSTRING8 Key = Line;
                Key          = TrimStart(Key, &KeyLength);
                TrimEnd(Key, &KeyLength);
                if (!KeyLength)
                {
                    Result = CPM_INI_SYNTAX_ERROR;
                    break;
                }
                USIZE ValueOffset = 0;
                while (ValueOffset < LineLength && Line[ValueOffset] != '=')
                {
                    ValueOffset++;
                }
                CSTRING8 Value       = Line + ValueOffset + 1;
                USIZE    ValueLength = LineLength - ValueOffset - 1;
                Value                = TrimStart(Value, &ValueLength);
                TrimEnd(Value, &ValueLength);
                if (!INIAppend(&Parsed, Section.Data ? Section.Data : "", Section.Length, Key, KeyLength, Value, ValueLength))
                {
                    Result = CPM_INI_OUT_OF_MEMORY;
                    break;
                }
            }
        }
        LineNumber++;
    }

    if (Result != CPM_INI_OK)
    {
        if (ErrorLine)
        {
            *ErrorLine = LineNumber;
        }
        CPMIniFree(&Parsed);
        CPStringFree(&Section);
        return Result;
    }
    CPStringFree(&Section);
    CPMIniFree(Ini);
    *Ini = Parsed;
    return CPM_INI_OK;
}

CPM_INI_RESULT CPMIniLoad(CPM_INI *Ini, CSTRING8 Path, USIZE *ErrorLine)
{
    if (!Ini || !Path)
    {
        return CPM_INI_INVALID_ARGUMENT;
    }
    FILE *File = fopen(Path, "rb");
    if (!File)
    {
        return CPM_INI_INVALID_ARGUMENT;
    }
    CPM_STRING     Text = {0};
    CHAR8          Chunk[1024];
    CPM_INI_RESULT Result = CPM_INI_OK;
    while (fgets(Chunk, sizeof(Chunk), File))
    {
        if (!CPStringAppend(&Text, Chunk))
        {
            Result = CPM_INI_OUT_OF_MEMORY;
            break;
        }
    }
    if (ferror(File))
    {
        Result = CPM_INI_INVALID_ARGUMENT;
    }
    fclose(File);
    if (Result == CPM_INI_OK)
    {
        Result = CPMIniParse(Ini, Text.Data ? Text.Data : "", Text.Length, ErrorLine);
    }
    CPStringFree(&Text);
    return Result;
}

CSTRING8 CPMIniGet(CONST CPM_INI *Ini, CSTRING8 Section, CSTRING8 Key)
{
    if (!Ini || !Section || !Key)
    {
        return NULLPTR;
    }
    for (USIZE Index = Ini->Count; Index > 0; Index--)
    {
        CPM_INI_ENTRY *Entry = &Ini->Entries[Index - 1];
        if (StringEquals(Entry->Section.Data, Section) && StringEquals(Entry->Key.Data, Key))
        {
            return Entry->Value.Data;
        }
    }
    return NULLPTR;
}

STATIC BOOLEAN ConfigField(CPM_STRING *Destination, CONST CPM_INI *Ini, CSTRING8 Section, CSTRING8 Key, BOOLEAN Required)
{
    CSTRING8 Value = CPMIniGet(Ini, Section, Key);
    if (!Value)
    {
        return !Required;
    }
    return CPStringAppend(Destination, Value);
}

BOOLEAN CPMPathsParse(CPM_PATH_LIST *Paths, CSTRING8 Text)
{
    if (!Text || !*Text)
    {
        return TRUE;
    }

    USIZE Capacity = 1;
    for (CSTRING8 Cursor = Text; *Cursor; Cursor++)
    {
        if (*Cursor == ',')
        {
            Capacity++;
        }
    }

    Paths->Items = calloc(Capacity, sizeof(*Paths->Items));
    if (!Paths->Items)
    {
        return FALSE;
    }

    for (CSTRING8 Start = Text; Start;)
    {
        CSTRING8 Comma  = strchr(Start, ',');
        USIZE    Length = Comma ? (USIZE) (Comma - Start) : strlen(Start);
        CSTRING8 Path   = TrimStart(Start, &Length);
        TrimEnd(Path, &Length);
        if (Length)
        {
            if (!StringAssign(&Paths->Items[Paths->Count], Path, Length))
            {
                return FALSE;
            }
            Paths->Count++;
        }
        Start = Comma ? Comma + 1 : NULLPTR;
    }
    return TRUE;
}

VOID CPMPathsFree(CPM_PATH_LIST *Paths)
{
    for (USIZE Index = 0; Index < Paths->Count; Index++)
    {
        CPStringFree(&Paths->Items[Index]);
    }
    free(Paths->Items);
    *Paths = (CPM_PATH_LIST) {0};
}

STATIC BOOLEAN ConfigBuildValid(CONST CPM_CONFIG *Config)
{
    if (StringEquals(Config->Type.Data, "Module"))
    {
        return TRUE;
    }
    if (!StringEquals(Config->Type.Data, "Project") && !StringEquals(Config->Type.Data, "Both"))
    {
        return FALSE;
    }

    CSTRING8 System     = Config->BuildSystem.Data;
    CSTRING8 HeaderMode = Config->HeaderMode.Data;

    if (StringEquals(System, "Manual"))
    {
        return StringEquals(HeaderMode, "Manual") && !Config->BuildPath.Length;
    }

    return (StringEquals(System, "Makefile") || StringEquals(System, "CMake")) && (StringEquals(HeaderMode, "Explicit") || StringEquals(HeaderMode, "CPM")) && Config->BuildPath.Length;
}

VOID CPMConfigFree(CPM_CONFIG *Config)
{
    if (!Config)
    {
        return;
    }
    CPStringFree(&Config->Name);
    CPStringFree(&Config->Author);
    CPStringFree(&Config->Version);
    CPStringFree(&Config->Description);
    CPStringFree(&Config->Type);
    CPStringFree(&Config->BuildSystem);
    CPStringFree(&Config->HeaderMode);
    CPStringFree(&Config->BuildPath);
    CPStringFree(&Config->BuildCommand);
    CPMPathsFree(&Config->Sources);
    CPMPathsFree(&Config->Includes);
    CPMPathsFree(&Config->Files);
    Config->ParsedVersion = (CPM_VERSION) {0};
}

BOOLEAN CPMConfigLoad(CPM_CONFIG *Config, CSTRING8 Path)
{
    if (!Config || !Path)
    {
        return FALSE;
    }
    CPM_INI    Ini    = {0};
    CPM_CONFIG Parsed = {0};
    BOOLEAN    Result = CPMIniLoad(&Ini, Path, NULLPTR) == CPM_INI_OK && ConfigField(&Parsed.Name, &Ini, "Package", "Name", TRUE) && ConfigField(&Parsed.Author, &Ini, "Package", "Author", TRUE) && ConfigField(&Parsed.Version, &Ini, "Package", "Version", TRUE) && ConfigField(&Parsed.Description, &Ini, "Package", "Description", FALSE) && ConfigField(&Parsed.Type, &Ini, "Package", "Type", FALSE) && (Parsed.Type.Data || CPStringAppend(&Parsed.Type, "Project")) && ConfigField(&Parsed.BuildSystem, &Ini, "Build", "System", FALSE) && ConfigField(&Parsed.HeaderMode, &Ini, "Build", "HeaderMode", FALSE) && ConfigField(&Parsed.BuildPath, &Ini, "Build", "Path", FALSE) && ConfigField(&Parsed.BuildCommand, &Ini, "Build", "Command", FALSE) && CPMPathsParse(&Parsed.Sources, CPMIniGet(&Ini, "Paths", "Sources")) && CPMPathsParse(&Parsed.Includes, CPMIniGet(&Ini, "Paths", "Includes")) && CPMPathsParse(&Parsed.Files, CPMIniGet(&Ini, "Paths", "Files"));
    CPMIniFree(&Ini);
    if (!Result || !CPMVersionParse(Parsed.Version.Data, &Parsed.ParsedVersion) || !ConfigBuildValid(&Parsed))
    {
        CPMConfigFree(&Parsed);
        return FALSE;
    }
    CPMConfigFree(Config);
    *Config = Parsed;
    return TRUE;
}

BOOLEAN CPMVersionParse(CSTRING8 Text, CPM_VERSION *Version)
{
    if (!Text || !Version)
    {
        return FALSE;
    }
    CPM_VERSION Parsed  = {0};
    UINT32     *Parts[] = {&Parsed.Major, &Parsed.Minor, &Parsed.Patch};
    CSTRING8    Cursor  = Text;
    for (USIZE Part = 0; Part < 3; Part++)
    {
        if (!isdigit((UINT8) *Cursor))
        {
            return FALSE;
        }
        UINT64 Value = 0;
        while (isdigit((UINT8) *Cursor))
        {
            Value = Value * 10 + (UINT8) (*Cursor - '0');
            if (Value > UINT32_MAX)
            {
                return FALSE;
            }
            Cursor++;
        }
        *Parts[Part] = (UINT32) Value;
        if (Part < 2)
        {
            if (*Cursor != '.')
            {
                return FALSE;
            }
            Cursor++;
        }
    }
    if (*Cursor)
    {
        return FALSE;
    }
    *Version = Parsed;
    return TRUE;
}

STATIC BOOLEAN RecordDependencyAt(CSTRING8 Path, CSTRING8 Author, CSTRING8 Name, CSTRING8 Version)
{
    CSTRING8 Temporary = "CPM.cfg.install.tmp";
    CHAR8    Key[204];
    INT32    KeyLength = snprintf(Key, sizeof(Key), "%s/%s", Author, Name);
    if (KeyLength <= 0 || (USIZE) KeyLength >= sizeof(Key))
    {
        return FALSE;
    }

    FILE *Source = fopen(Path, "rb");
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

    CPM_STRING Line           = {0};
    BOOLEAN    Result         = TRUE;
    BOOLEAN    InDependencies = FALSE;
    BOOLEAN    Written        = FALSE;
    BOOLEAN    Newline        = TRUE;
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

        USIZE    Length = Line.Length;
        CSTRING8 Text   = TrimStart(Line.Data, &Length);
        TrimEnd(Text, &Length);
        BOOLEAN Section   = Length > 1 && Text[0] == '[' && Text[Length - 1] == ']';
        BOOLEAN WriteLine = TRUE;
        if (Section)
        {
            Text++;
            Length -= 2;
            Text = TrimStart(Text, &Length);
            TrimEnd(Text, &Length);
            InDependencies = Length == sizeof("Dependencies") - 1 && memcmp(Text, "Dependencies", Length) == 0;
        }
        else if (InDependencies && Length && *Text != ';')
        {
            CSTRING8 Equal = memchr(Text, '=', Length);
            if (Equal)
            {
                USIZE EntryLength = (USIZE) (Equal - Text);
                TrimEnd(Text, &EntryLength);
                WriteLine = EntryLength != (USIZE) KeyLength || memcmp(Text, Key, EntryLength) != 0;
            }
        }
        if (WriteLine)
        {
            Result  = fwrite(Line.Data, 1, Line.Length, Output) == Line.Length;
            Newline = Line.Data[Line.Length - 1] == '\n';
        }
        if (Result && Version && Section && InDependencies && !Written)
        {
            Result  = (Newline || fputc('\n', Output) != EOF) && fprintf(Output, "%s = %s\n", Key, Version) >= 0;
            Written = TRUE;
            Newline = TRUE;
        }
        Line.Length  = 0;
        Line.Data[0] = '\0';
    }

    Result = Result && !ferror(Source);
    if (Result && Version && !Written)
    {
        Result = (Newline || fputc('\n', Output) != EOF) && fprintf(Output, "\n[Dependencies]\n%s = %s\n", Key, Version) >= 0;
    }
    CPStringFree(&Line);
    fclose(Source);
    Result = fclose(Output) == 0 && Result;
    if (!Result || !CPReplaceFile(Temporary, Path))
    {
        remove(Temporary);
        return FALSE;
    }
    return TRUE;
}

BOOLEAN CPMRecordDependency(CSTRING8 Author, CSTRING8 Name, CSTRING8 Version)
{
    return RecordDependencyAt("CPM.cfg", Author, Name, Version);
}

BOOLEAN CPMRecordUpdatedDependencies(CONST CPM_INI *Project)
{
    CSTRING8 Stage = "CPM.cfg.update.tmp";
    FILE *Source = fopen("CPM.cfg", "rb");
    if (!Source)
    {
        return FALSE;
    }
    FILE *Output = fopen(Stage, "wbx");
    if (!Output)
    {
        fclose(Source);
        return FALSE;
    }

    BOOLEAN Result = TRUE;
    CHAR8 Buffer[8192];
    USIZE Count;
    while (Result && (Count = fread(Buffer, 1, sizeof(Buffer), Source)) != 0)
    {
        Result = fwrite(Buffer, 1, Count, Output) == Count;
    }
    Result = !ferror(Source) && Result;
    fclose(Source);
    Result = fclose(Output) == 0 && Result;

    for (USIZE Index = 0; Result && Index < Project->Count; Index++)
    {
        CONST CPM_INI_ENTRY *Entry = &Project->Entries[Index];
        if (strcmp(Entry->Section.Data, "Dependencies") != 0)
        {
            continue;
        }
        CSTRING8 Slash = strchr(Entry->Key.Data, '/');
        CHAR8 Author[101];
        if (!Slash || Slash - Entry->Key.Data >= (INTN) sizeof(Author))
        {
            Result = FALSE;
            break;
        }
        USIZE Length = (USIZE) (Slash - Entry->Key.Data);
        memcpy(Author, Entry->Key.Data, Length);
        Author[Length] = '\0';
        Result = RecordDependencyAt(Stage, Author, Slash + 1, Entry->Value.Data);
    }
    Result = Result && CPReplaceFile(Stage, "CPM.cfg");
    if (!Result)
    {
        remove(Stage);
    }
    return Result;
}
