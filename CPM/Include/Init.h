// CPM/Include/Init.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <StdInc.h>

typedef enum : INT32
{
    BUILD_MAKEFILE_EXPLICIT = 1,
    BUILD_MAKEFILE_CPM      = 2,
    BUILD_CMAKE_EXPLICIT    = 3,
    BUILD_CMAKE_CPM         = 4,
    BUILD_MANUAL            = 5
} CPM_BUILD_MODE;

typedef struct
{
    CPM_STRING     Name;
    CPM_STRING     Author;
    CPM_STRING     Version;
    CPM_STRING     Description;
    CPM_STRING     BuildPath;
    CPM_STRING     BuildCommand;
    CPM_STRING     GeneratePath;
    CSTRING8       Type;
    CPM_BUILD_MODE Mode;
    BOOLEAN        CreateBuildFile;
    BOOLEAN        Cancelled;
} CPM_INIT_CONFIG;

INT32 CPMInit(VOID);