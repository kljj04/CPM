// CPM/Include/Pack.h
// CPM Project

#pragma once

#include <StdInc.h>
#include <Config.h>
#include <Progress.h>

#define CPM_COMPRESSED_LIMIT 95000000ULL
#define CPM_CONTENT_LIMIT    (512ULL * 1024 * 1024)

typedef struct
{
    FILE             *File;
    struct archive   *Ignore;
    USIZE             Compressed;
    UINT64            Uncompressed;
    USIZE             Count;
    CONST CPM_CONFIG *Config;
    BOOLEAN           Module;
    CSTRING8          WindowsBinary;
    CSTRING8          LinuxBinary;
    BOOLEAN           TooLarge;
    CPM_PROGRESS     *Progress;
    UINT64            Total;
    UINT64            Processed;
} CPM_PACK;

BOOLEAN CPMPackPath(CPM_STRING *Path);
BOOLEAN CPMPackBinaryPath(CPM_STRING *Path);
BOOLEAN CPMCreateArchive(CSTRING8 Destination, CONST CPM_CONFIG *Config);
