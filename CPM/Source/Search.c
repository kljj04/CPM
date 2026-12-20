// CPM/Source/Search.c
// CPM Project

#include <curl/curl.h>
#include <StdInc.h>
#include <Texts.h>
#include <Auth.h>
#include <Search.h>
#ifdef _WIN32
#include <conio.h>
#include <windows.h>
#include <Line.h>
#endif

STATIC USIZE ReadRows(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context, USIZE Limit)
{
    CPM_STRING *Body = Context;
    if (!Size || Count > (Limit - Body->Length) / Size)
    {
        return 0;
    }
    USIZE Length = Size * Count;
    return CPStringInsert(Body, Body->Length, Data, Length) ? Length : 0;
}

STATIC USIZE ReadSearch(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    return ReadRows(Data, Size, Count, Context, CPM_SEARCH_RESPONSE_LIMIT);
}

STATIC USIZE ReadCatalog(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    return ReadRows(Data, Size, Count, Context, CPM_CATALOG_RESPONSE_LIMIT);
}

STATIC BOOLEAN ReadRow(CHAR8 *Row, USIZE Length)
{
    CHAR8 *End    = Row + Length;
    CHAR8 *First  = memchr(Row, '\t', Length);
    CHAR8 *Second = First ? memchr(First + 1, '\t', (USIZE) (End - First - 1)) : NULLPTR;
    CHAR8 *Third  = Second ? memchr(Second + 1, '\t', (USIZE) (End - Second - 1)) : NULLPTR;
    if (!First || !Second || !Third || First == Row || First + 1 == Second || Third + 1 == End)
    {
        return FALSE;
    }
    USIZE IdentityLength = (USIZE) (First - Row);
    USIZE TypeLength     = (USIZE) (End - Third - 1);
    return strspn(Row + (*Row == '@'), "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/_.+-") + (*Row == '@') == IdentityLength && strspn(First + 1, "0123456789") == (USIZE) (Second - First - 1) && !memchr(Second + 1, '\r', (USIZE) (Third - Second - 1)) && ((TypeLength == 6 && strncmp(Third + 1, "Module", 6) == 0) || (TypeLength == 7 && strncmp(Third + 1, "Project", 7) == 0) || (TypeLength == 4 && strncmp(Third + 1, "Both", 4) == 0));
}

STATIC VOID PrintRows(FILE *Output, CONST CPM_SEARCH_ROW *Rows, USIZE Start, USIZE End, BOOLEAN Color)
{
    for (USIZE Index = Start; Index < End; Index++)
    {
        CONST CPM_SEARCH_ROW *Row = &Rows[Index];
        fprintf(Output, GetText(TEXT_DOWNLOADS), Color ? COLOR_PKG : "", Row->IdentityLength, Row->Identity, Color ? ANSI_RESET : "", Row->TypeLength, Row->Type, Row->DescriptionLength, Row->Description, Row->DownloadLength, Row->Downloads);
    }
}

#ifdef _WIN32
STATIC BOOLEAN PrintConsoleRows(CONST CPM_SEARCH_ROW *Rows, USIZE Count, BOOLEAN NoPager, BOOLEAN Truncated)
{
    CONSOLE_SCREEN_BUFFER_INFO Info;
    DWORD InputMode;
    BOOLEAN Paging = !NoPager && GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &InputMode) &&
                     GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &Info);
    USIZE PageSize = Paging && Info.srWindow.Bottom > Info.srWindow.Top ?
                     (USIZE) (Info.srWindow.Bottom - Info.srWindow.Top) : 1;
    USIZE Remaining = PageSize;
    BOOLEAN Color = IsColorEnabled(stdout);
    CPM_STRING Line = {0};
    CSTRING8 Format = GetText(TEXT_DOWNLOADS);
    BOOLEAN Result = TRUE;
    BOOLEAN Quit = FALSE;

    for (USIZE Index = 0; Result && Index < Count; Index++)
    {
        if (Paging && !Remaining)
        {
            CSTRING8 Prompt = GetText(TEXT_WINDOWS_PAGER_PROMPT);
            Result = CPWriteText(Prompt, strlen(Prompt));
            if (!Result)
            {
                break;
            }

            wint_t Key;
            do
            {
                Key = _getwch();
                if (Key == 0 || Key == 0xE0)
                {
                    _getwch();
                }
            } while (Key != ' ' && Key != '\r' && Key != 'q' && Key != 'Q' && Key != 27 && Key != WEOF);

            Result = CPWriteText("\n", 1);
            if (Key == 'q' || Key == 'Q' || Key == 27 || Key == WEOF)
            {
                Quit = TRUE;
                break;
            }
            Remaining = Key == '\r' ? 1 : PageSize;
        }

        CONST CPM_SEARCH_ROW *Row = &Rows[Index];
        USIZE Capacity = (USIZE) Row->IdentityLength + Row->TypeLength + Row->DescriptionLength + Row->DownloadLength +
                         strlen(Format) + strlen(COLOR_PKG) + strlen(ANSI_RESET);
        Result = Result && CPStringReserve(&Line, Capacity);
        if (Result)
        {
            INT32 Length = snprintf(Line.Data, Line.Capacity, Format, Color ? COLOR_PKG : "", Row->IdentityLength, Row->Identity,
                                   Color ? ANSI_RESET : "", Row->TypeLength, Row->Type, Row->DescriptionLength, Row->Description,
                                   Row->DownloadLength, Row->Downloads);
            Result = Length > 0 && (USIZE) Length < Line.Capacity && CPWriteText(Line.Data, (USIZE) Length);
        }
        if (Paging)
        {
            Remaining--;
        }
    }
    if (Result && Truncated && !Quit)
    {
        CSTRING8 Notice = GetText(TEXT_SHOWING_THE_FIRST_RESULTS_USE_A_MORE_SPECIFIC);
        Result = CPWriteText(Notice, strlen(Notice));
    }
    CPStringFree(&Line);
    return Result;
}
#endif

STATIC VOID PrintTruncation(FILE *Output, BOOLEAN Truncated)
{
    if (Truncated)
    {
        fputs(GetText(TEXT_SHOWING_THE_FIRST_RESULTS_USE_A_MORE_SPECIFIC), Output);
    }
}

STATIC INT32 PrintSearch(CONST CPM_STRING *Body, BOOLEAN NoPager, BOOLEAN Catalog)
{
    if (!Body->Length)
    {
#ifdef _WIN32
        DWORD Mode;
        if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &Mode))
        {
            CSTRING8 Message = GetText(TEXT_NO_MATCHING_PACKAGES);
            return CPWriteText(Message, strlen(Message)) && CPWriteText("\n", 1) ? CPM_SUCCESS : CPM_ERROR;
        }
#endif
        puts(GetText(TEXT_NO_MATCHING_PACKAGES));
        return CPM_SUCCESS;
    }

    USIZE Limit = CPM_SEARCH_LIMIT;
    if (Catalog)
    {
        Limit = 0;
        for (USIZE Index = 0; Index < Body->Length; Index++)
        {
            Limit += Body->Data[Index] == '\n';
        }
    }
    CPM_SEARCH_ROW *Rows = malloc((Limit ? Limit : 1) * sizeof(*Rows));
    if (!Rows)
    {
        return CPM_ERROR;
    }
    USIZE          Count     = 0;
    BOOLEAN        Truncated = FALSE;
    CSTRING8       End       = Body->Data + Body->Length;
    for (CHAR8 *Row = Body->Data; Row < End;)
    {
        CHAR8 *Newline = memchr(Row, '\n', (USIZE) (End - Row));
        if (!Newline || !ReadRow(Row, (USIZE) (Newline - Row)))
        {
            free(Rows);
            fputs(GetText(TEXT_INVALID_SEARCH_RESPONSE), stderr);
            return CPM_ERROR;
        }
        if (Count == Limit)
        {
            Truncated = TRUE;
            break;
        }
        CHAR8 *Tab    = memchr(Row, '\t', (USIZE) (Newline - Row));
        CHAR8 *Second = memchr(Tab + 1, '\t', (USIZE) (Newline - Tab - 1));
        CHAR8 *Third  = memchr(Second + 1, '\t', (USIZE) (Newline - Second - 1));
        Rows[Count++] = (CPM_SEARCH_ROW) {.Identity = Row, .IdentityLength = (INT32) (Tab - Row), .Downloads = Tab + 1, .DownloadLength = (INT32) (Second - Tab - 1), .Description = Second + 1, .DescriptionLength = (INT32) (Third - Second - 1), .Type = Third + 1, .TypeLength = (INT32) (Newline - Third - 1)};
        Row           = Newline + 1;
    }

#ifdef _WIN32
    DWORD Mode;
    if (GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &Mode))
    {
        BOOLEAN Printed = PrintConsoleRows(Rows, Count, NoPager, Truncated);
        free(Rows);
        return Printed ? CPM_SUCCESS : CPM_ERROR;
    }
#else
    FILE *Output = stdout;
    if (!NoPager && CPIsInteractive())
    {
        CSTRING8 Terminal = getenv("TERM");
        if (Terminal && strcmp(Terminal, "dumb") != 0)
        {
            Output = popen(Catalog ? "less -R -S -F -X" : "less -R -S -+F", "w");
        }
        if (!Output)
        {
            Output = stdout;
        }
    }
#endif
#ifdef _WIN32
    FILE *Output = stdout;
#endif
    PrintRows(Output, Rows, 0, Count, IsColorEnabled(stdout));
    free(Rows);
    PrintTruncation(Output, Truncated);
#ifndef _WIN32
    if (Output != stdout)
    {
        return pclose(Output) == 0 ? CPM_SUCCESS : CPM_ERROR;
    }
#endif
    return fflush(stdout) == 0 ? CPM_SUCCESS : CPM_ERROR;
}

STATIC INT32 FetchSearch(CSTRING8 Keyword, BOOLEAN NoPager)
{
    BOOLEAN Catalog = Keyword == NULLPTR;
    USIZE Length = Catalog ? 0 : strlen(Keyword);
    CURL *Client = curl_easy_init();
    if (!Client)
    {
        return CPM_ERROR;
    }
    CHAR8   *Escaped    = Catalog ? NULLPTR : curl_easy_escape(Client, Keyword, (INT32) Length);
    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }

    CPM_STRING Address = {0}, Body = {0};
    INT32      Result = CPM_ERROR;
    if ((Catalog || Escaped) && BaseLength && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, Catalog ? "/api/cli/packages" : "/search?q=") && (Catalog || CPStringAppend(&Address, Escaped)))
    {
        curl_easy_setopt(Client, CURLOPT_URL, Address.Data);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, Catalog ? ReadCatalog : ReadSearch);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Body);
        CURLcode Code   = curl_easy_perform(Client);
        LONG     Status = 0;
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        if (Code == CURLE_OK && Status == 200)
        {
            Result = PrintSearch(&Body, NoPager, Catalog);
        }
        else
        {
            fprintf(stderr, GetText(TEXT_SEARCH_FAILED_HTTP), Status, curl_easy_strerror(Code));
        }
    }
    else
    {
        fputs(GetText(TEXT_CANNOT_CONSTRUCT_THE_REGISTRY_SEARCH_URL), stderr);
    }

    curl_free(Escaped);
    CPStringFree(&Body);
    CPStringFree(&Address);
    curl_easy_cleanup(Client);
    return Result;
}

INT32 CPMSearch(CSTRING8 Keyword, BOOLEAN NoPager)
{
    USIZE Length = strlen(Keyword);
    if (!Length || Length > 120 || strspn(Keyword, " ") == Length || strpbrk(Keyword, "\r\n\t"))
    {
        fputs(GetText(TEXT_USAGE_CPM_SEARCH_KEYWORD_NO_PAGER_UP_TO), stderr);
        return CPM_USAGE;
    }

    return FetchSearch(Keyword, NoPager);
}

INT32 CPMListPackages(BOOLEAN NoPager)
{
    return FetchSearch(NULLPTR, NoPager);
}
