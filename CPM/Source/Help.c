// CPM/Source/Help.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Texts.h>
#include <Help.h>

INT32 CPMPrintHelp(VOID)
{
    fputs(GetText(TEXT_CPM_C_PACKAGE_MANAGER), stdout);

    fputs(GetText(TEXT_USAGE_CPM_COMMAND_ARGUMENTS), stdout);

    fputs(GetText(TEXT_COMMANDS), stdout);
    fputs(GetText(TEXT_INIT_INITIALIZE_A_NEW_PROJECT), stdout);
    fputs(GetText(TEXT_BUILD_BUILD_THE_CURRENT_PROJECT), stdout);
    fputs(GetText(TEXT_AUTH_REGISTER_LOG_IN_LOG_OUT_OR_CHECK), stdout);
    fputs(GetText(TEXT_LIST_LIST_INSTALLED_HEADERS_OR_SOURCES), stdout);
    fputs(GetText(TEXT_INFO_DISPLAY_PACKAGE_DETAILS), stdout);
    fputs(GetText(TEXT_HELP_UPDATE), stdout);
    fputs(GetText(TEXT_PUBLISH_PACK_AND_UPLOAD_THE_CURRENT_PROJECT), stdout);
    fputs(GetText(TEXT_UNPUBLISH_REMOVE_A_PUBLISHED_PACKAGE), stdout);
    fputs(GetText(TEXT_INSTALL_INSTALL_A_MODULE_OR_RESTORE_DECLARED_DEPENDENCIES), stdout);
    fputs(GetText(TEXT_CLONE_DOWNLOAD_A_PACKAGE_AND_EXTRACT_ALL_FILES), stdout);
    fputs(GetText(TEXT_REMOVE_REMOVE_A_PACKAGE), stdout);
    fputs(GetText(TEXT_SEARCH_SEARCH_PACKAGES_BY_NAME_OR_AUTHOR), stdout);
    fputs(GetText(TEXT_HELP_DISPLAY_THIS_HELP_MESSAGE), stdout);

    fputs(GetText(TEXT_FLAGS), stdout);
    fputs(GetText(TEXT_H_HELP_SHOW_THIS_HELP_MESSAGE), stdout);
    fputs(GetText(TEXT_V_VERSION_SHOW_THE_VERSION_OF_CPM), stdout);

    fputs(GetText(TEXT_HELP_PACKAGE_FLAGS), stdout);

    return CPM_SUCCESS;
}
