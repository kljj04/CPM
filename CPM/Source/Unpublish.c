// CPM/Source/Unpublish.c
// CPM Project

#include <curl/curl.h>
#include <StdInc.h>
#include <Texts.h>
#include <Auth.h>
#include <Config.h>
#include <Unpublish.h>

typedef struct
{
    CHAR8 Data[340];
    USIZE Length;
} CPM_UNPUBLISH_RESPONSE;

STATIC BOOLEAN ValidPart(CSTRING8 Start, USIZE Length)
{
    if (!Length || Length > 100 || Start[0] == '.')
    {
        return FALSE;
    }
    for (USIZE Index = 0; Index < Length; Index++)
    {
        CHAR8 Byte = Start[Index];
        if (!((Byte >= 'a' && Byte <= 'z') || (Byte >= 'A' && Byte <= 'Z') || (Byte >= '0' && Byte <= '9') || Byte == '_' || Byte == '-' || Byte == '.' || Byte == '+'))
        {
            return FALSE;
        }
    }
    return TRUE;
}

STATIC USIZE ReadResponse(CHAR8 *Data, USIZE Size, USIZE Count, PVOID Context)
{
    CPM_UNPUBLISH_RESPONSE *Response = Context;
    if (!Size || Count > (sizeof(Response->Data) - Response->Length - 1) / Size)
    {
        return 0;
    }
    USIZE Length = Size * Count;
    memcpy(Response->Data + Response->Length, Data, Length);
    Response->Length += Length;
    Response->Data[Response->Length] = '\0';
    return Length;
}

INT32 CPMUnpublish(CSTRING8 Identity)
{
    CSTRING8    Name    = Identity ? strchr(Identity, '/') : NULLPTR;
    CSTRING8    Version = Name ? strchr(Name + 1, '/') : NULLPTR;
    CPM_VERSION Parsed;
    if (!Version || !ValidPart(Identity, (USIZE) (Name - Identity)) || !ValidPart(Name + 1, (USIZE) (Version - Name - 1)) || !ValidPart(Version + 1, strlen(Version + 1)) || !CPMVersionParse(Version + 1, &Parsed))
    {
        fputs(GetText(TEXT_USAGE_CPM_UNPUBLISH), stderr);
        return CPM_USAGE;
    }

    CPM_STRING Token = {0};
    if (!CPMLoadSession(&Token))
    {
        fputs(GetText(TEXT_NO_LOGIN_SESSION_FOR_THIS_REGISTRY), stderr);
        return CPM_ERROR;
    }

    CSTRING8 Base       = CPMRegistryURL();
    USIZE    BaseLength = strlen(Base);
    while (BaseLength && Base[BaseLength - 1] == '/')
    {
        BaseLength--;
    }
    CHAR8 Authorization[87];
    snprintf(Authorization, sizeof(Authorization), "Authorization: Bearer %s", Token.Data);
    memset(Token.Data, 0, Token.Length);
    CPStringFree(&Token);

    CPM_STRING         Address = {0};
    CURL              *Client  = curl_easy_init();
    CURLU             *URL     = curl_url();
    struct curl_slist *Headers = curl_slist_append(NULLPTR, Authorization);
    memset(Authorization, 0, sizeof(Authorization));
    INT32                  Result   = CPM_ERROR;
    CPM_UNPUBLISH_RESPONSE Response = {0};
    CURLcode               Code     = CURLE_URL_MALFORMAT;
    LONG                   Status   = 0;
    CHAR8                 *Scheme = NULLPTR, *Host = NULLPTR;
    if (Client && URL && Headers && BaseLength && BaseLength < 4000 && !strpbrk(Base, "\r\n?#") && CPStringInsert(&Address, 0, Base, BaseLength) && CPStringAppend(&Address, "/packages/") && CPStringAppend(&Address, Identity) && curl_url_set(URL, CURLUPART_URL, Address.Data, CURLU_DISALLOW_USER) == CURLUE_OK && curl_url_get(URL, CURLUPART_SCHEME, &Scheme, 0) == CURLUE_OK && curl_url_get(URL, CURLUPART_HOST, &Host, 0) == CURLUE_OK && (strcmp(Scheme, "https") == 0 || (strcmp(Scheme, "http") == 0 && strcmp(Host, "127.0.0.1") == 0)))
    {
        curl_easy_setopt(Client, CURLOPT_CURLU, URL);
        curl_easy_setopt(Client, CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(Client, CURLOPT_NOPROXY, "127.0.0.1");
        curl_easy_setopt(Client, CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(Client, CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(Client, CURLOPT_CUSTOMREQUEST, "DELETE");
        curl_easy_setopt(Client, CURLOPT_HTTPHEADER, Headers);
        curl_easy_setopt(Client, CURLOPT_WRITEFUNCTION, ReadResponse);
        curl_easy_setopt(Client, CURLOPT_WRITEDATA, &Response);
        Code = curl_easy_perform(Client);
        curl_easy_getinfo(Client, CURLINFO_RESPONSE_CODE, &Status);
    }

    if (Code == CURLE_OK && Status == 204)
    {
        printf(GetText(TEXT_UNPUBLISHED_PACKAGE), Identity);
        Result = CPM_SUCCESS;
    }
    else if (Code == CURLE_OK && Status == 409 && Response.Length && !strpbrk(Response.Data, "\r\n\t"))
    {
        fprintf(stderr, GetText(TEXT_UNPUBLISH_DEPENDENT), Identity, Response.Data);
    }
    else if (Code == CURLE_OK && Status == 404)
    {
        fprintf(stderr, GetText(TEXT_UNPUBLISH_NOT_FOUND), Identity);
    }
    else
    {
        fprintf(stderr, GetText(TEXT_UNPUBLISH_FAILED), Status, curl_easy_strerror(Code));
    }
    curl_free(Host);
    curl_free(Scheme);
    curl_slist_free_all(Headers);
    curl_url_cleanup(URL);
    curl_easy_cleanup(Client);
    CPStringFree(&Address);
    return Result;
}
