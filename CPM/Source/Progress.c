// CPM/Source/Progress.c
// CPM Project

#include <StdInc.h>
#include <Progress.h>

STATIC VOID DrawProgress(CONST CPM_PROGRESS *Progress, CSTRING8 Color, INT32 Percent)
{
    printf("%s%s%s%s%s%d%%%s", Progress->Interactive ? "\r" : "", Progress->Color ? COLOR_INFO : "", Progress->Label, Progress->Color ? ANSI_RESET : "", Progress->Color ? Color : "", Percent, Progress->Color ? ANSI_RESET : "");
}

VOID CPProgressStart(CPM_PROGRESS *Progress, CSTRING8 Label)
{
    Progress->Label       = Label;
    Progress->Percent     = 0;
    Progress->Interactive = CPIsInteractive();
    Progress->Color       = IsColorEnabled(stdout);
    if (Progress->Interactive)
    {
        DrawProgress(Progress, COLOR_VER, 0);
    }
    fflush(stdout);
}

VOID CPProgressUpdate(CPM_PROGRESS *Progress, UINT64 Done, UINT64 Total)
{
    if (!Progress->Interactive || !Total)
    {
        return;
    }

    INT32 Percent = Done >= Total ? 99 : (INT32) ((UINT128) Done * 100 / Total);
    if (Percent > Progress->Percent)
    {
        Progress->Percent = Percent;
        DrawProgress(Progress, COLOR_VER, Percent);
        fflush(stdout);
    }
}

VOID CPProgressFinish(CPM_PROGRESS *Progress, BOOLEAN Success)
{
    if (Success)
    {
        DrawProgress(Progress, COLOR_SUCCESS, 100);
    }
    if (Success || Progress->Interactive)
    {
        putchar('\n');
    }
    fflush(stdout);
}
