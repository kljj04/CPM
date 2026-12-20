// CPM.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Texts.h>
#include <Help.h>
#include <Init.h>
#include <Build.h>
#include <Publish.h>
#include <Package.h>
#include <Auth.h>
#include <List.h>
#include <Search.h>
#include <Unpublish.h>

INT32 Main(INT32 ArgC, CHAR8 **ArgV)
{
    CPMRegisterGlobalSelf();

    if (ArgC == 1)
    {
        return CPMPrintHelp();
    }

    if (strcmp(ArgV[1], "init") == 0)
    {
        return CPMInit();
    }

    if (strcmp(ArgV[1], "build") == 0 && ArgC == 2)
    {
        return CPMBuild();
    }

    if (strcmp(ArgV[1], "publish") == 0 && ArgC == 2)
    {
        return CPMPublish();
    }

    if (ArgC == 3 && strcmp(ArgV[1], "publish") == 0)
    {
        return CPMPublishArchive(ArgV[2]);
    }

    if (ArgC == 3 && strcmp(ArgV[1], "unpublish") == 0)
    {
        return CPMUnpublish(ArgV[2]);
    }
    if (strcmp(ArgV[1], "unpublish") == 0)
    {
        fputs(GetText(TEXT_USAGE_CPM_UNPUBLISH), stderr);
        return CPM_USAGE;
    }

    if (strcmp(ArgV[1], "update") == 0)
    {
        if (ArgC >= 3 && strcmp(ArgV[2], "-g") == 0 && ArgC <= 4)
        {
            return CPMUpdateGlobal(ArgC == 4 ? ArgV[3] : NULLPTR);
        }
        if (ArgC == 4 && strcmp(ArgV[3], "-g") == 0)
        {
            return CPMUpdateGlobal(ArgV[2]);
        }
        if (ArgC <= 3)
        {
            return CPMUpdate(ArgC == 3 ? ArgV[2] : NULLPTR);
        }
        fputs(GetText(TEXT_USAGE_CPM_UPDATE), stderr);
        return CPM_USAGE;
    }

    BOOLEAN Install = strcmp(ArgV[1], "install") == 0;
    BOOLEAN Remove = strcmp(ArgV[1], "remove") == 0;
    if ((Install || Remove) && ArgC >= 3 &&
        (strcmp(ArgV[2], "-g") == 0 || (ArgC >= 4 && strcmp(ArgV[3], "-g") == 0)))
    {
        if (ArgC == 4)
        {
            CSTRING8 Identity = strcmp(ArgV[2], "-g") == 0 ? ArgV[3] : ArgV[2];
            return Install ? CPMInstallGlobal(Identity) : CPMRemoveGlobal(Identity);
        }
        fputs(GetText(Install ? TEXT_USAGE_CPM_GLOBAL_INSTALL : TEXT_USAGE_CPM_GLOBAL_REMOVE), stderr);
        return CPM_USAGE;
    }

    if (strcmp(ArgV[1], "install") == 0)
    {
        if (ArgC == 3 && strcmp(ArgV[2], "--check-build") == 0)
        {
            return CPMPackage(NULLPTR, FALSE, TRUE);
        }
        if (ArgC == 4 && strcmp(ArgV[3], "--check-build") == 0)
        {
            return CPMPackage(ArgV[2], FALSE, TRUE);
        }
    }

    if (ArgC == 2 && strcmp(ArgV[1], "install") == 0)
    {
        return CPMPackage(NULLPTR, FALSE, FALSE);
    }
    if (strcmp(ArgV[1], "info") == 0)
    {
        return CPMInfo(ArgC == 3 ? ArgV[2] : NULLPTR);
    }
    if (ArgC >= 3 && strcmp(ArgV[1], "list") == 0 && strcmp(ArgV[2], "packages") == 0)
    {
        if (ArgC == 3 || (ArgC == 4 && strcmp(ArgV[3], "--no-pager") == 0))
        {
            return CPMListPackages(ArgC == 4);
        }
        fputs(GetText(TEXT_USAGE_CPM_LIST_HEADERS_SOURCES_MAKEFILE_CMAKE), stderr);
        return CPM_USAGE;
    }
    if (ArgC == 3 && strcmp(ArgV[1], "remove") == 0)
    {
        return CPMRemove(ArgV[2]);
    }

    if (ArgC == 3 && (strcmp(ArgV[1], "install") == 0 || strcmp(ArgV[1], "clone") == 0))
    {
        return CPMPackage(ArgV[2], strcmp(ArgV[1], "clone") == 0, FALSE);
    }

    if (ArgC >= 2 && strcmp(ArgV[1], "auth") == 0)
    {
        if (ArgC == 3 && (strcmp(ArgV[2], "register") == 0 || strcmp(ArgV[2], "login") == 0))
        {
            return CPMAccount(strcmp(ArgV[2], "register") == 0);
        }
        if (ArgC == 3 && strcmp(ArgV[2], "logout") == 0)
        {
            return CPMLogout();
        }
        if (ArgC == 3 && strcmp(ArgV[2], "session") == 0)
        {
            return CPMSession();
        }
        fputs(GetText(TEXT_USAGE_CPM_AUTH_REGISTER_LOGIN_LOGOUT_SESSION), stderr);
        return CPM_USAGE;
    }

    if ((ArgC == 3 || ArgC == 4) && (strcmp(ArgV[1], "paths") == 0 || strcmp(ArgV[1], "list") == 0))
    {
        return CPMList(ArgV[2], ArgC == 4 ? ArgV[3] : NULLPTR);
    }

    if (strcmp(ArgV[1], "search") == 0)
    {
        if (ArgC == 3 && strcmp(ArgV[2], "--no-pager") != 0)
        {
            return CPMSearch(ArgV[2], FALSE);
        }
        if (ArgC == 4 && (strcmp(ArgV[2], "--no-pager") == 0) != (strcmp(ArgV[3], "--no-pager") == 0))
        {
            return CPMSearch(strcmp(ArgV[2], "--no-pager") == 0 ? ArgV[3] : ArgV[2], TRUE);
        }
        fputs(GetText(TEXT_USAGE_CPM_SEARCH_KEYWORD_NO_PAGER), stderr);
        return CPM_USAGE;
    }

    if (strcmp(ArgV[1], "--version") == 0 || strcmp(ArgV[1], "-v") == 0)
    {
        printf("%s" COLOR_INFO "%s\n" ANSI_RESET "Copyright (C) 2026 CPM Developer kljj04\n", GetText(TEXT_CPM_VERSION), CPM_VERSION_STRING);

        return CPM_SUCCESS;
    }

    fprintf(stderr, GetText(TEXT_UNKNOWN_COMMAND), ArgV[1]);
    return CPM_USAGE;
}
