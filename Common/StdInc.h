// Common/StdInc.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <inttypes.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <time.h>
#include <assert.h>

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#include <termios.h>
#endif

#include <Types.h>
#include <Color.h>
#include <Platform.h>
