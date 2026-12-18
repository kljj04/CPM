// CPM/Source/Build.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <StdInc.h>
#include <Texts.h>
#include <Build.h>
#include <Config.h>

INT32 CPMBuild(VOID)
{
    CPM_CONFIG Config = {0};
    if (!CPMConfigLoad(&Config, "CPM.cfg"))
    {
        fputs(GetText(TEXT_CANNOT_LOAD_CPM_CFG_IN_THE_CURRENT_DIRECTORY), stderr);
        return CPM_ERROR;
    }

    if (!Config.BuildCommand.Length || strcmp(Config.Type.Data, "Module") == 0 || strcmp(Config.BuildSystem.Data, "Manual") == 0)
    {
        fputs(GetText(TEXT_NO_BUILD_COMMAND_IS_CONFIGURED_IN_CPM_CFG), stderr);
        CPMConfigFree(&Config);
        return CPM_ERROR;
    }

    INT32 Status = system(Config.BuildCommand.Data);
    CPMConfigFree(&Config);
    if (Status == -1)
    {
        perror(GetText(TEXT_CANNOT_START_BUILD_COMMAND));
        return CPM_ERROR;
    }

    return CPBuildExitStatus(Status);
}
