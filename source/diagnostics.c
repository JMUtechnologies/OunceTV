// A separate, deliberately minimal diagnostic log. Never record source names,
// URLs, credentials, channel names, free-form errors, or response contents.
#include "diagnostics.h"
#include "app.h"
#include <stdio.h>
#include <time.h>

void diagnosticsEvent(const char *event, int a, int b, int c, int d)
{
    char path[512];
    appConfigPath(path, sizeof(path), "diagnostics.csv");
    FILE *f = fopen(path, "a");
    if (!f) return;
    if (ftell(f) > 1024 * 1024) {
        fclose(f);
        f = fopen(path, "w");
        if (!f) return;
    }
    fprintf(f, "%lld,%s,%d,%d,%d,%d\n", (long long)time(NULL), event, a, b, c, d);
    fclose(f);
}

void diagnosticsSessionStart(int major, int minor, int patch)
{
    diagnosticsEvent("startup", major, minor, patch, 0);
}

void diagnosticsSessionEnd(void)
{
    diagnosticsEvent("clean_exit", 0, 0, 0, 0);
}
