// CPM/Source/Search.c
// CPM Project

#include <curl/curl.h>
#include <StdInc.h>
#include <Texts.h>
#include <Auth.h>
#include <Search.h>

#define CPM_SEARCH_LIMIT          100
#define CPM_SEARCH_RESPONSE_LIMIT 65536

STATIC USIZE ReadSearch(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    CPM_STRING *Body = Context;
    if (!Size || Count > (CPM_SEARCH_RESPONSE_LIMIT - Body->Length) / Size)
    {
        return 0;
    }
    USIZE Length = Size * Count;
    return CPStringInsert(Body, Body->Length, Data, Length) ? Length : 0;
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
    return strspn(Row, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/_.+-") == IdentityLength && strspn(First + 1, "0123456789") == (USIZE) (Second - First - 1) && !memchr(Second + 1, '\r', (USIZE) (Third - Second - 1)) && ((TypeLength == 6 && strncmp(Third + 1, "Module", 6) == 0) || (TypeLength == 7 && strncmp(Third + 1, "Project", 7) == 0) || (TypeLength == 4 && strncmp(Third + 1, "Both", 4) == 0));
}

typedef struct
{
    CSTRING8 Identity;
    INT32    IdentityLength;
    CSTRING8 Downloads;
    INT32    DownloadLength;
    CSTRING8 Description;
    INT32    DescriptionLength;
    CSTRING8 Type;
    INT32    TypeLength;
} CPM_SEARCH_ROW;

STATIC VOID PrintRows(FILE *Output, CONST CPM_SEARCH_ROW *Rows, USIZE Start, USIZE End, BOOLEAN Color)
{
    for (USIZE Index = Start; Index < End; Index++)
    {
        CONST CPM_SEARCH_ROW *Row = &Rows[Index];
        fprintf(Output, GetText(TEXT_DOWNLOADS), Color ? COLOR_PKG : "", Row->IdentityLength, Row->Identity, Color ? ANSI_RESET : "", Row->TypeLength, Row->Type, Row->DescriptionLength, Row->Description, Row->DownloadLength, Row->Downloads);
    }
}

STATIC VOID PrintTruncation(FILE *Output, BOOLEAN Truncated)
{
    if (Truncated)
    {
        fputs(GetText(TEXT_SHOWING_THE_FIRST_RESULTS_USE_A_MORE_SPECIFIC), Output);
    }
}

STATIC INT32 PrintSearch(CONST CPM_STRING *Body, BOOLEAN NoPager)
{
    if (!Body->Length)
    {
        puts(GetText(TEXT_NO_MATCHING_PACKAGES));
        return CPM_SUCCESS;
    }

    CPM_SEARCH_ROW Rows[CPM_SEARCH_LIMIT];
    USIZE          Count     = 0;
    BOOLEAN        Truncated = FALSE;
    CSTRING8       End       = Body->Data + Body->Length;
    for (CHAR8 *Row = Body->Data; Row < End;)
    {
        CHAR8 *Newline = memchr(Row, '\n', (USIZE) (End - Row));
        if (!Newline || !ReadRow(Row, (USIZE) (Newline - Row)))
        {
            fputs(GetText(TEXT_INVALID_SEARCH_RESPONSE), stderr);
            return CPM_ERROR;
        }
        if (Count == CPM_SEARCH_LIMIT)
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

    FILE *Output = stdout;
    if (!NoPager && CPIsInteractive())
    {
#ifdef _WIN32
        Output = _popen("more", "w");
#else
        CSTRING8 Terminal = getenv("TERM");
        if (Terminal && strcmp(Terminal, "dumb") != 0)
        {
            Output = popen("less -R -S -+F", "w");
        }
#endif
        if (!Output)
        {
            Output = stdout;
        }
    }
    PrintRows(Output, Rows, 0, Count, IsColorEnabled(stdout));
    PrintTruncation(Output, Truncated);
    if (Output != stdout)
    {
#ifdef _WIN32
        return _pclose(Output) == 0 ? CPM_SUCCESS : CPM_ERROR;
#else
        return pclose(Output) == 0 ? CPM_SUCCESS : CPM_ERROR;
#endif
    }
    return fflush(stdout) == 0 ? CPM_SUCCESS : CPM_ERROR;
}

INT32 CPMSearch(CSTRING8 Keyword, BOOLEAN NoPager)
{
    USIZE Length = strlen(Keyword);
    if (!Length || Length > 120 || strspn(Keyword, " ") == Length || strpbrk(Keyword, "\r\n\t"))
    {
        fputs(GetText(TEXT_USAGE_CPM_SEARCH_KEYWORD_NO_PAGER_UP_TO), stderr);
        return CPM_USAGE;
    }

    CURL *Client = curl_easy_init();
    if (!Client)
    {
        return CPM_ERROR;
    }
    CHAR8   *Escaped    = curl_easy_escape(Client, Keyword, (INT32) Length);
    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }

    CPM_STRING Address = {0}, Body = {0};
    INT32      Result = CPM_ERROR;
    if (Escaped && BaseLength && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, "/search?q=") && CPStringAppend(&Address, Escaped))
    {
        curl_easy_setopt(Client, CURLOPT_URL, Address.Data);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, ReadSearch);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Body);
        CURLcode Code   = curl_easy_perform(Client);
        LONG     Status = 0;
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        if (Code == CURLE_OK && Status == 200)
        {
            Result = PrintSearch(&Body, NoPager);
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
