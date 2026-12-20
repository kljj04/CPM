// CPM/Include/Config.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <StdInc.h>

typedef struct
{
    CPM_STRING Section;
    CPM_STRING Key;
    CPM_STRING Value;
} CPM_INI_ENTRY;

typedef struct
{
    CPM_INI_ENTRY *Entries;
    USIZE          Count;
    USIZE          Capacity;
} CPM_INI;

typedef struct
{
    UINT32 Major;
    UINT32 Minor;
    UINT32 Patch;
} CPM_VERSION;

typedef struct
{
    CPM_STRING *Items;
    USIZE       Count;
} CPM_PATH_LIST;

typedef struct
{
    CPM_STRING    Name;
    CPM_STRING    Author;
    CPM_STRING    Version;
    CPM_STRING    Description;
    CPM_STRING    Type;
    CPM_STRING    BuildSystem;
    CPM_STRING    HeaderMode;
    CPM_STRING    BuildPath;
    CPM_STRING    BuildCommand;
    CPM_PATH_LIST Sources;
    CPM_PATH_LIST Includes;
    CPM_PATH_LIST Files;
    CPM_VERSION   ParsedVersion;
} CPM_CONFIG;

typedef enum : INT32
{
    CPM_INI_OK = 0,
    CPM_INI_INVALID_ARGUMENT,
    CPM_INI_OUT_OF_MEMORY,
    CPM_INI_SYNTAX_ERROR
} CPM_INI_RESULT;

CPM_INI_RESULT CPMIniParse(CPM_INI *Ini, CSTRING8 Text, USIZE Length, USIZE *ErrorLine);
CPM_INI_RESULT CPMIniLoad(CPM_INI *Ini, CSTRING8 Path, USIZE *ErrorLine);
CSTRING8       CPMIniGet(CONST CPM_INI *Ini, CSTRING8 Section, CSTRING8 Key);
VOID           CPMIniFree(CPM_INI *Ini);
BOOLEAN        CPMConfigLoad(CPM_CONFIG *Config, CSTRING8 Path);
VOID           CPMConfigFree(CPM_CONFIG *Config);
BOOLEAN        CPMVersionParse(CSTRING8 Text, CPM_VERSION *Version);

BOOLEAN CPMPathsParse(CPM_PATH_LIST *Paths, CSTRING8 Text);
VOID    CPMPathsFree(CPM_PATH_LIST *Paths);

BOOLEAN CPMRecordDependency(CSTRING8 Author, CSTRING8 Name, CSTRING8 Version);

BOOLEAN CPMRecordUpdatedDependencies(CONST CPM_INI *Project);
