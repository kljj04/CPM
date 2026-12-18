// CPM/Source/Texts.c
// CPM Project

#include <StdInc.h>

#include <Texts.h>

STATIC BOOLEAN MatchesLanguage(CSTRING8 Locale, CSTRING8 Language)
{
    if (!Locale || !Locale[0] || !Locale[1])
    {
        return FALSE;
    }
    return tolower((UINT8) Locale[0]) == Language[0] && tolower((UINT8) Locale[1]) == Language[1] && (!Locale[2] || strchr("_-.@:", Locale[2]));
}

STATIC CPM_TEXT_LANGUAGE TextLanguage(VOID)
{
    CSTRING8 Override = getenv("CPM_LANG");
    if (MatchesLanguage(Override, "ko"))
    {
        return TEXT_KOREAN;
    }
    if (MatchesLanguage(Override, "en"))
    {
        return TEXT_ENGLISH;
    }

    CONST CSTRING8 Settings[] = {"LC_ALL", "LC_MESSAGES", "LANGUAGE", "LANG"};
    for (USIZE Index = 0; Index < sizeof(Settings) / sizeof(*Settings); Index++)
    {
        CSTRING8 Locale = getenv(Settings[Index]);
        if (Locale && *Locale)
        {
            return MatchesLanguage(Locale, "ko") ? TEXT_KOREAN : TEXT_ENGLISH;
        }
    }
    return CPSystemKorean() ? TEXT_KOREAN : TEXT_ENGLISH;
}

CSTRING8 GetText(CPM_TEXT_ID Id)
{
    if ((USIZE) Id >= TEXT_COUNT)
    {
        return "";
    }
    return CPMTexts[Id][TextLanguage()];
}
