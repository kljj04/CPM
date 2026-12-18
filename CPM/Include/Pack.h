// CPM/Include/Pack.h
// CPM Project

#pragma once

#include <StdInc.h>
#include <Config.h>

BOOLEAN CPMPackPath(CPM_STRING *Path);
BOOLEAN CPMCreateArchive(CSTRING8 Destination, CONST CPM_CONFIG *Config);
