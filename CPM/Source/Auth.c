// CPM/Source/Auth.c
// CPM Project

#include <curl/curl.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <StdInc.h>
#include <Texts.h>
#include <Auth.h>
#include <Progress.h>
#include <Hash.h>

typedef struct
{
    CHAR8 Data[128];
    USIZE Length;
} CPM_AUTH_RESPONSE;

CSTRING8 CPMRegistryURL(VOID)
{
    CSTRING8 URL = getenv("CPM_REGISTRY_URL");
    return URL && *URL ? URL : "https://cpm.kljj04.me";
}

STATIC VOID ClearBytes(PVOID Data, USIZE Length)
{
    VOLATILE UINT8 *Bytes = Data;
    while (Length)
    {
        Bytes[--Length] = 0;
    }
}

STATIC BOOLEAN ValidToken(CSTRING8 Token)
{
    return strlen(Token) == 64 && strspn(Token, "0123456789abcdef") == 64;
}

STATIC BOOLEAN SessionPath(CPM_STRING *Path)
{
    CSTRING8 Override = getenv("CPM_SESSION_FILE");
    if (Override && *Override)
    {
        return CPStringAppend(Path, Override);
    }
    CSTRING8 Home = CPUserDirectory();
    return Home && *Home && CPStringAppend(Path, Home) && CPStringAppend(Path, "/.cpm-session");
}

BOOLEAN CPMLoadSession(CPM_STRING *Token)
{
    CPM_STRING Path = {0};
    FILE      *File = SessionPath(&Path) ? fopen(Path.Data, "rb") : NULLPTR;
    CPStringFree(&Path);
    if (!File)
    {
        return FALSE;
    }

    CHAR8   Registry[4096];
    CHAR8   Value[66] = {0};
    BOOLEAN Result    = FALSE;
    if (fgets(Registry, sizeof(Registry), File))
    {
        CHAR8 *Newline = strchr(Registry, '\n');
        if (Newline)
        {
            *Newline = '\0';
            Result   = strcmp(Registry, CPMRegistryURL()) == 0 && fgets(Value, sizeof(Value), File) && ValidToken(Value) && CPStringAppend(Token, Value);
        }
    }
    fclose(File);
    ClearBytes(Value, sizeof(Value));
    return Result;
}

STATIC BOOLEAN SaveSession(CSTRING8 Token)
{
    CPM_STRING Path = {0}, Temporary = {0};
    BOOLEAN    Result = SessionPath(&Path) && CPStringAppend(&Temporary, Path.Data) && CPStringAppend(&Temporary, ".tmp");
    if (Result)
    {
        FILE *File = CPOpenPrivate(Temporary.Data);
        if (!File)
        {
            Result = FALSE;
        }
        else
        {
            Result = fprintf(File, "%s\n%s", CPMRegistryURL(), Token) >= 0;
            Result = fclose(File) == 0 && Result;
            Result = Result && CPReplaceFile(Temporary.Data, Path.Data);
            if (!Result)
            {
                remove(Temporary.Data);
            }
        }
    }
    CPStringFree(&Temporary);
    CPStringFree(&Path);
    return Result;
}

STATIC BOOLEAN SafeRegistryURL(CURLU *URL)
{
    CHAR8  *Scheme = NULLPTR;
    CHAR8  *Host   = NULLPTR;
    BOOLEAN Result = curl_url_get(URL, CURLUPART_SCHEME, &Scheme, 0) == CURLUE_OK && curl_url_get(URL, CURLUPART_HOST, &Host, 0) == CURLUE_OK && (strcmp(Scheme, "https") == 0 || (strcmp(Scheme, "http") == 0 && strcmp(Host, "127.0.0.1") == 0));
    curl_free(Scheme);
    curl_free(Host);
    return Result;
}

STATIC USIZE ReceiveResponse(CHAR8 *Buffer, USIZE Size, USIZE Count, PVOID Context)
{
    CPM_AUTH_RESPONSE *Response = Context;
    if (!Size || Count > (sizeof(Response->Data) - 1 - Response->Length) / Size)
    {
        return 0;
    }
    USIZE Length = Size * Count;
    memcpy(Response->Data + Response->Length, Buffer, Length);
    Response->Length += Length;
    Response->Data[Response->Length] = '\0';
    return Length;
}

STATIC struct curl_slist *DeviceHeaders(CURL *Client)
{
#ifdef _WIN32
    struct curl_slist *Headers = curl_slist_append(NULLPTR, "X-CPM-OS: Windows");
#else
    struct curl_slist *Headers = curl_slist_append(NULLPTR, "X-CPM-OS: Linux");
#endif
    CPM_STRING Name = {0}, Header = {0};
    CHAR8     *Escaped = Headers && CPComputerName(&Name) && Name.Length ? curl_easy_escape(Client, Name.Data, (INT32) Name.Length) : NULLPTR;
    if (Escaped && CPStringAppend(&Header, "X-CPM-Computer: ") && CPStringAppend(&Header, Escaped))
    {
        struct curl_slist *Added = curl_slist_append(Headers, Header.Data);
        Headers                  = Added ? Added : Headers;
    }
    curl_free(Escaped);
    CPStringFree(&Header);
    CPStringFree(&Name);
    return Headers;
}

STATIC BOOLEAN SendAccount(BOOLEAN Register, CONST CPM_STRING *Body)
{
    CSTRING8 Base   = CPMRegistryURL();
    USIZE    Length = strlen(Base);
    while (Length && Base[Length - 1] == '/')
    {
        Length--;
    }

    CPM_STRING Address = {0};
    CURLU     *URL     = curl_url();
    CURL      *Client  = curl_easy_init();
    BOOLEAN    Result  = FALSE;
    if (URL && Client && Length < 4000 && CPStringInsert(&Address, 0, Base, Length) && CPStringAppend(&Address, Register ? "/register" : "/login") && curl_url_set(URL, CURLUPART_URL, Address.Data, CURLU_DISALLOW_USER) == CURLUE_OK && SafeRegistryURL(URL) && !strpbrk(Base, "\r\n?#"))
    {
        CPM_AUTH_RESPONSE Response = {0};
        curl_easy_setopt(Client, CURLOPT_CURLU, URL);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        struct curl_slist *Headers = Register ? NULLPTR : DeviceHeaders(Client);
        curl_easy_setopt(Client, CURLOPT_HTTPHEADER, Headers);
        curl_easy_setopt(Client, CURLOPT_POSTFIELDS, Body->Data);
        curl_easy_setopt(Client, CURLOPT_POSTFIELDSIZE, (LONG) Body->Length);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, ReceiveResponse);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Response);
        CURLcode Code   = curl_easy_perform(Client);
        LONG     Status = 0;
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        if (Code != CURLE_OK)
        {
            fprintf(stderr, GetText(TEXT_ACCOUNT_REQUEST_FAILED), curl_easy_strerror(Code));
        }
        else if (Status != (Register ? 201 : 200))
        {
            fprintf(stderr, GetText(TEXT_ACCOUNT_REQUEST_FAILED_HTTP), Status);
        }
        else if (!Register && (!ValidToken(Response.Data) || !SaveSession(Response.Data)))
        {
            fputs(GetText(TEXT_CANNOT_SAVE_THE_LOGIN_SESSION), stderr);
        }
        else
        {
            Result = TRUE;
        }
        curl_slist_free_all(Headers);
        ClearBytes(Response.Data, sizeof(Response.Data));
    }
    else
    {
        fputs(GetText(TEXT_USE_AN_HTTPS_REGISTRY_URL_OR_LOCAL_HTTP), stderr);
    }
    if (Client)
    {
        curl_easy_cleanup(Client);
    }
    if (URL)
    {
        curl_url_cleanup(URL);
    }
    CPStringFree(&Address);
    return Result;
}

STATIC BOOLEAN ValidPassword(CSTRING8 Password, BOOLEAN Register)
{
    USIZE Length = strlen(Password);
    if (!Length || Length > 256 || strpbrk(Password, "\r\n"))
    {
        return FALSE;
    }
    if (!Register)
    {
        return TRUE;
    }

    USIZE   Characters = 0;
    BOOLEAN NonSpace   = FALSE;
    for (USIZE Index = 0; Index < Length;)
    {
        UINT8 Byte = (UINT8) Password[Index];
        if (Byte < 128)
        {
            if (Byte < 32 || Byte == 127)
            {
                return FALSE;
            }
            NonSpace |= Byte != ' ';
            Index++;
        }
        else
        {
            USIZE Width = Byte >= 0xc2 && Byte <= 0xdf ? 2 : Byte >= 0xe0 && Byte <= 0xef ? 3 : Byte >= 0xf0 && Byte <= 0xf4 ? 4 : 0;
            if (!Width || Width > Length - Index)
            {
                return FALSE;
            }
            UINT8 Second = (UINT8) Password[Index + 1];
            if ((Byte == 0xe0 && Second < 0xa0) || (Byte == 0xed && Second >= 0xa0) || (Byte == 0xf0 && Second < 0x90) || (Byte == 0xf4 && Second >= 0x90))
            {
                return FALSE;
            }
            for (USIZE Offset = 1; Offset < Width; Offset++)
            {
                if (((UINT8) Password[Index + Offset] & 0xc0) != 0x80)
                {
                    return FALSE;
                }
            }
            NonSpace = TRUE;
            Index += Width;
        }
        Characters++;
    }
    return Characters >= 8 && NonSpace;
}

INT32 CPMAccount(BOOLEAN Register)
{
    CPM_STRING User = {0}, Password = {0}, Confirm = {0}, Body = {0};
    fputs(GetText(TEXT_USERNAME), stdout);
    BOOLEAN Result = CPReadLine(&User) && User.Length && User.Length <= 100;
    if (Result)
    {
        fputs(GetText(TEXT_PASSWORD), stdout);
        Result = CPReadSecret(&Password) && ValidPassword(Password.Data, Register);
        if (!Result)
        {
            fputs(GetText(TEXT_INVALID_PASSWORD_REGISTRATION_NEEDS_AT_LEAST_CHARACTERS_AT), stderr);
        }
    }
    if (Result && Register)
    {
        fputs(GetText(TEXT_CONFIRM_PASSWORD), stdout);
        Result = CPReadSecret(&Confirm) && strcmp(Password.Data, Confirm.Data) == 0;
        if (!Result)
        {
            fputs(GetText(TEXT_PASSWORDS_DO_NOT_MATCH), stderr);
        }
    }
    if (Result)
    {
        Result = CPStringAppend(&Body, User.Data) && CPStringAppend(&Body, "\n") && CPStringAppend(&Body, Password.Data) && SendAccount(Register, &Body);
    }

    ClearBytes(Password.Data, Password.Length);
    ClearBytes(Confirm.Data, Confirm.Length);
    ClearBytes(Body.Data, Body.Length);
    CPStringFree(&Body);
    CPStringFree(&Confirm);
    CPStringFree(&Password);
    CPStringFree(&User);
    if (Result)
    {
        printf(GetText(TEXT_SUCCESS), Register ? GetText(TEXT_ACCOUNT_REGISTERED_RUN_CPM_AUTH_LOGIN_TO_SIGN) : GetText(TEXT_LOGGED_IN_SESSION_SAVED));
    }
    return Result ? CPM_SUCCESS : CPM_ERROR;
}

STATIC INT32 UploadProgress(PVOID Context, curl_off_t DownloadTotal, curl_off_t Downloaded, curl_off_t UploadTotal, curl_off_t Uploaded)
{
    (VOID) DownloadTotal;
    (VOID) Downloaded;
    if (UploadTotal > 0 && Uploaded >= 0)
    {
        CPProgressUpdate(Context, (UINT64) Uploaded, (UINT64) UploadTotal);
    }
    return 0;
}

BOOLEAN CPMUploadArchive(CSTRING8 Route, CSTRING8 Path)
{
    FILE *File = fopen(Path, "rb");
    if (!File)
    {
        perror(Path);
        return FALSE;
    }

    LONG Length = fseek(File, 0, SEEK_END) == 0 ? ftell(File) : -1;
    if (Length <= 0 || Length > 95000000 || fseek(File, 0, SEEK_SET) != 0)
    {
        fclose(File);
        fputs(GetText(TEXT_ARCHIVE_MUST_BE_READABLE_NONEMPTY_AND_NO_LARGER), stderr);
        return FALSE;
    }

    UINT8 Digest[32];
    CHAR8 Hex[65];
    if (!CPMHashFile(File, Digest) || fseek(File, 0, SEEK_SET) != 0)
    {
        fclose(File);
        fputs(GetText(TEXT_CANNOT_HASH_PACKAGE_ARCHIVE), stderr);
        return FALSE;
    }
    CPMHashHex(Digest, Hex);

    CPM_STRING Token = {0};
    if (!CPMLoadSession(&Token))
    {
        fclose(File);
        fputs(GetText(TEXT_RUN_CPM_AUTH_LOGIN_FOR_THIS_REGISTRY_BEFORE), stderr);
        return FALSE;
    }

    CHAR8 Authorization[87];
    snprintf(Authorization, sizeof(Authorization), "Authorization: Bearer %s", Token.Data);
    ClearBytes(Token.Data, Token.Length);
    CPStringFree(&Token);
    struct curl_slist *Headers = curl_slist_append(NULLPTR, Authorization);
    ClearBytes(Authorization, sizeof(Authorization));
    struct curl_slist *RequestHeaders = Headers ? curl_slist_append(Headers, "Content-Type: application/gzip") : NULLPTR;
    CHAR8              HashHeader[80];
    snprintf(HashHeader, sizeof(HashHeader), "X-CPM-SHA256: %s", Hex);
    struct curl_slist *HashHeaders = RequestHeaders ? curl_slist_append(RequestHeaders, HashHeader) : NULLPTR;

    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }
    CPM_STRING Address = {0};
    CURLU     *URL     = curl_url();
    CURL      *Client  = curl_easy_init();
    BOOLEAN    Result  = FALSE;
    if (Client && URL && HashHeaders && BaseLength < 4000 && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, Route) && curl_url_set(URL, CURLUPART_URL, Address.Data, CURLU_DISALLOW_USER) == CURLUE_OK && SafeRegistryURL(URL))
    {
        CPM_AUTH_RESPONSE Response = {0};
        curl_easy_setopt(Client, CURLOPT_CURLU, URL);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 300L);
        curl_easy_setopt(Client, CURLOPT_HTTPHEADER, HashHeaders);
        curl_easy_setopt(Client, CURLOPT_POST, 1L);
        curl_easy_setopt(Client, CURLOPT_READDATA, File);
        curl_easy_setopt(Client, CURLOPT_POSTFIELDSIZE_LARGE, (curl_off_t) Length);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, ReceiveResponse);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Response);
        CPM_PROGRESS Progress;
        CPProgressStart(&Progress, GetText(TEXT_UPLOADING_PACKAGE));
        curl_easy_setopt(Client, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(Client, CURLOPT_XFERINFOFUNCTION, UploadProgress);
        curl_easy_setopt(Client, CURLOPT_XFERINFODATA, &Progress);
        CURLcode Code   = curl_easy_perform(Client);
        LONG     Status = 0;
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        Result = Code == CURLE_OK && Status == 201;
        CPProgressFinish(&Progress, Result);
        if (!Result)
        {
            if (Code == CURLE_OK && Status == 409)
            {
                fprintf(stderr, GetText(TEXT_PUBLISH_VERSION_CONFLICT), strncmp(Route, "/packages/", 10) == 0 ? Route + 10 : Route);
            }
            else
            {
                fprintf(stderr, GetText(TEXT_PUBLISH_FAILED_HTTP), Status, curl_easy_strerror(Code));
            }
        }
    }
    else
    {
        fputs(GetText(TEXT_CANNOT_INITIALIZE_UPLOAD_USE_HTTPS_OR_LOCAL_HTTP), stderr);
    }
    if (Client)
    {
        curl_easy_cleanup(Client);
    }
    if (URL)
    {
        curl_url_cleanup(URL);
    }
    if (Headers)
    {
        ClearBytes(Headers->data, strlen(Headers->data));
    }
    curl_slist_free_all(Headers);
    CPStringFree(&Address);
    fclose(File);
    return Result;
}

STATIC INT32 ManageSession(BOOLEAN Logout)
{
    CPM_STRING Token = {0};
    if (!CPMLoadSession(&Token))
    {
        fputs(GetText(TEXT_NO_LOGIN_SESSION_FOR_THIS_REGISTRY), stderr);
        return CPM_USAGE;
    }

    CHAR8 Authorization[87];
    snprintf(Authorization, sizeof(Authorization), "Authorization: Bearer %s", Token.Data);
    ClearBytes(Token.Data, Token.Length);
    CPStringFree(&Token);
    struct curl_slist *Headers = curl_slist_append(NULLPTR, Authorization);
    ClearBytes(Authorization, sizeof(Authorization));

    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }
    CPM_STRING Address = {0};
    CURLU     *URL     = curl_url();
    CURL      *Client  = curl_easy_init();
    BOOLEAN    Result  = FALSE;
    if (Client && URL && Headers && BaseLength < 4000 && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, Logout ? "/logout" : "/session") && curl_url_set(URL, CURLUPART_URL, Address.Data, CURLU_DISALLOW_USER) == CURLUE_OK && SafeRegistryURL(URL))
    {
        CPM_AUTH_RESPONSE Response = {0};
        curl_easy_setopt(Client, CURLOPT_CURLU, URL);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_HTTPHEADER, Headers);
        if (Logout)
        {
            curl_easy_setopt(Client, CURLOPT_POSTFIELDS, "");
        }
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, ReceiveResponse);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Response);
        CURLcode Code   = curl_easy_perform(Client);
        LONG     Status = 0;
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
        Result = Code == CURLE_OK && Status == 200;
        if (Result && !Logout)
        {
            CHAR8 *Expires    = strchr(Response.Data, '\n');
            USIZE  UserLength = Expires ? (USIZE) (Expires - Response.Data) : 0;
            if (Expires && UserLength && UserLength <= 100 && strspn(Response.Data, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.+-") == UserLength && strlen(Expires + 1) == 21 && Expires[21] == '\n' && strspn(Expires + 1, "0123456789-T:Z") == 20)
            {
                *Expires++  = '\0';
                Expires[20] = '\0';
                fputs(GetText(TEXT_SESSION_ACTIVE), stdout);
                printf(GetText(TEXT_USER), Response.Data);
                printf(GetText(TEXT_EXPIRES_UTC), Expires);
                printf(GetText(TEXT_REGISTRY), Base);
            }
            else
            {
                fputs(GetText(TEXT_INVALID_SESSION_RESPONSE), stderr);
                Result = FALSE;
            }
        }
        else if (!Result && !Logout && Status == 401)
        {
            fputs(GetText(TEXT_SESSION_EXPIRED_OR_REVOKED_RUN_CPM_AUTH_LOGIN), stderr);
        }
        else if (!Result)
        {
            fprintf(stderr, GetText(TEXT_FAILED_HTTP), Logout ? GetText(TEXT_LOGOUT) : GetText(TEXT_SESSION_CHECK), Status, curl_easy_strerror(Code));
        }
    }
    else
    {
        fputs(GetText(TEXT_CANNOT_INITIALIZE_SESSION_REQUEST_USE_HTTPS_OR_LOCAL), stderr);
    }

    if (Client)
    {
        curl_easy_cleanup(Client);
    }
    if (URL)
    {
        curl_url_cleanup(URL);
    }
    if (Headers)
    {
        ClearBytes(Headers->data, strlen(Headers->data));
    }
    curl_slist_free_all(Headers);
    CPStringFree(&Address);
    if (!Result)
    {
        return CPM_ERROR;
    }

    if (!Logout)
    {
        return CPM_SUCCESS;
    }

    CPM_STRING Path = {0};
    Result          = SessionPath(&Path) && (remove(Path.Data) == 0 || errno == ENOENT);
    CPStringFree(&Path);
    if (!Result)
    {
        fputs(GetText(TEXT_SESSION_REVOKED_BUT_THE_LOCAL_SESSION_FILE_COULD), stderr);
        return CPM_ERROR;
    }
    puts(GetText(TEXT_LOGGED_OUT));
    return CPM_SUCCESS;
}

INT32 CPMLogout(VOID)
{
    return ManageSession(TRUE);
}

INT32 CPMSession(VOID)
{
    return ManageSession(FALSE);
}
