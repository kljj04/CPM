// CPM/Include/Auth.h
// CPM Project

#pragma once

#include <StdInc.h>

INT32    CPMAccount(BOOLEAN Register);
CSTRING8 CPMRegistryURL(VOID);
BOOLEAN  CPMLoadSession(CPM_STRING *Token);
BOOLEAN  CPMUploadArchive(CSTRING8 Route, CSTRING8 Path);

INT32 CPMLogout(VOID);
INT32 CPMSession(VOID);
