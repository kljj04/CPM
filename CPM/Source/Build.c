// CPM/Source/Build.c
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#include <Build.h>
#include <Config.h>

#ifndef _WIN32
#include <sys/wait.h>
#endif

INT32 CPMBuild(VOID)
{
    CPM_CONFIG Config = {0};
    if (!CPMConfigLoad(&Config, "CPM.cfg"))
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " Cannot load CPM.cfg in the current directory.\n");
        return CPM_ERROR;
    }

    if (!Config.BuildCommand.Length || strcmp(Config.BuildSystem.Data, "Manual") == 0)
    {
        fprintf(stderr, COLOR_ERROR "Error:" ANSI_RESET " No build command is configured in CPM.cfg.\n");
        CPMConfigFree(&Config);
        return CPM_ERROR;
    }

    INT32 Status = system(Config.BuildCommand.Data);
    CPMConfigFree(&Config);
    if (Status == -1)
    {
        perror("Cannot start build command");
        return CPM_ERROR;
    }

#ifdef _WIN32
    return Status;
#else
    if (WIFEXITED(Status))
    {
        return WEXITSTATUS(Status);
    }
    if (WIFSIGNALED(Status))
    {
        return 128 + WTERMSIG(Status);
    }
    return CPM_ERROR;
#endif
}
