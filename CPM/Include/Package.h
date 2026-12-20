// CPM/Include/Package.h
// CPM Project

#pragma once

#include <StdInc.h>

#define CPM_ARCHIVE_LIMIT  (512ULL * 1024 * 1024)
#define CPM_DOWNLOAD_LIMIT 100000000ULL
#define CPM_LOCK_PATH ".cpm/cpm.lock"
#define CPM_LOCK_TEMP ".cpm/cpm.lock.tmp"

#define CPM_MAX_PACKAGES 64
#define CPM_MAX_VERSIONS 128

typedef struct
{
    CHAR8 Author[101];
    CHAR8 Name[101];
    CHAR8 Version[101];
} CPM_PACKAGE_ID;

typedef struct
{
    FILE   *File;
    USIZE   Length;
    CHAR8   Expected[65];
    CHAR8   Receipt[33];
    BOOLEAN HasExpected;
    BOOLEAN InvalidHash;
} CPM_DOWNLOAD;

typedef struct
{
    CPM_PACKAGE_ID Id;
    CHAR8          Exact[101];
    CHAR8          Minimum[101];
    CHAR8          Preferred[101];
    CHAR8          Destination[384];
    CHAR8          Stage[384];
    CHAR8          Backup[384];
    CHAR8          Previous[384];
    CHAR8          Receipt[33];
    FILE          *File;
    BOOLEAN        Active;
    BOOLEAN        ConflictingExact;
    BOOLEAN        Override;
    BOOLEAN        Skip;
    BOOLEAN        Staged;
    BOOLEAN        BackedUp;
    BOOLEAN        Installed;
    UINT64         Dependencies;
} CPM_PACKAGE_NODE;

typedef struct
{
    CPM_PACKAGE_NODE Nodes[CPM_MAX_PACKAGES];
    USIZE            Count;
    INTN             LastConflict;
} CPM_PACKAGE_PLAN;

INT32 CPMPackage(CSTRING8 Identity, BOOLEAN Clone, BOOLEAN CheckBuild);

INT32 CPMRemove(CSTRING8 Identity);
INT32 CPMRemoveGlobal(CSTRING8 Identity);

INT32 CPMResolveIdentity(CSTRING8 Identity, BOOLEAN NameOnly, CPM_PACKAGE_ID *Id);
INT32 CPMInfo(CSTRING8 Identity);

INT32 CPMUpdate(CSTRING8 Identity);
VOID CPMRegisterGlobalSelf(VOID);
INT32 CPMInstallGlobal(CSTRING8 Identity);
INT32 CPMUpdateGlobal(CSTRING8 Identity);

BOOLEAN CPMValidInstallBinary(CSTRING8 Path, BOOLEAN Windows);
