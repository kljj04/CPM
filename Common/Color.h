// Common/Color.h
// CPM Project
// Copyright (C) 2026 CPM Developer kljj04

#pragma once

#include <StdInc.h>

#define ANSI_RESET "\033[0m"
#define ANSI_BOLD  "\033[1m"
#define ANSI_DIM   "\033[2m"

#define CM_ROSEWATER "\033[38;2;245;224;220m"
#define CM_FLAMINGO  "\033[38;2;242;205;205m"
#define CM_PINK      "\033[38;2;245;194;231m"
#define CM_MAUVE     "\033[38;2;203;166;247m"
#define CM_RED       "\033[38;2;243;139;168m"
#define CM_MAROON    "\033[38;2;235;160;172m"
#define CM_PEACH     "\033[38;2;250;179;135m"
#define CM_YELLOW    "\033[38;2;249;226;175m"
#define CM_GREEN     "\033[38;2;166;227;161m"
#define CM_TEAL      "\033[38;2;148;226;213m"
#define CM_SKY       "\033[38;2;137;220;235m"
#define CM_SAPPHIRE  "\033[38;2;116;199;236m"
#define CM_BLUE      "\033[38;2;137;180;250m"
#define CM_LAVENDER  "\033[38;2;180;190;254m"

#define CM_TEXT    "\033[38;2;205;214;244m"
#define CM_SUBTEXT "\033[38;2;166;173;200m"
#define CM_OVERLAY "\033[38;2;108;112;134m"

#define COLOR_BRAND   ANSI_BOLD CM_MAUVE
#define COLOR_INFO    CM_BLUE
#define COLOR_SUCCESS CM_GREEN
#define COLOR_WARN    CM_YELLOW
#define COLOR_ERROR   ANSI_BOLD CM_RED
#define COLOR_PKG     CM_TEAL
#define COLOR_VER     CM_PEACH
#define COLOR_DIM     CM_OVERLAY
#define COLOR_SECTION ANSI_BOLD CM_MAUVE
#define COLOR_PROMPT  CM_BLUE
#define COLOR_OPTION  ANSI_BOLD CM_TEAL

#ifdef _WIN32
#include <io.h>
#else
#include <unistd.h>
#endif

STATIC INLINE BOOLEAN IsColorEnabled(FILE *Stream)
{
    if (Stream == NULLPTR)
    {
        return FALSE;
    }

    CSTRING8 NoColor = getenv("NO_COLOR");

    if (NoColor != NULLPTR && NoColor[0] != '\0')
    {
        return FALSE;
    }

#ifdef _WIN32
    return _isatty(_fileno(Stream)) ? TRUE : FALSE;
#else
    return isatty(fileno(Stream)) ? TRUE : FALSE;
#endif
}