#pragma once
void diagnosticsEvent(const char *event, int a, int b, int c, int d);
// Startup and clean exit bound each session in the log. An unmatched startup
// only indicates that a clean exit was not recorded, not why it was absent.
void diagnosticsSessionStart(int major, int minor, int patch);
void diagnosticsSessionEnd(void);
