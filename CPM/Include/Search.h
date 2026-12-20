// CPM/Include/Search.h
// CPM Project

#pragma once

#include <StdInc.h>

#define CPM_SEARCH_LIMIT          100
#define CPM_SEARCH_RESPONSE_LIMIT 65536
#define CPM_CATALOG_RESPONSE_LIMIT (16 * 1024 * 1024)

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

INT32 CPMSearch(CSTRING8 Keyword, BOOLEAN NoPager);

INT32 CPMListPackages(BOOLEAN NoPager);
