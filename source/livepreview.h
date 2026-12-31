#pragma once
#include <stdint.h>
void livePreviewTick(const char *url, uint64_t now);
void livePreviewStop(void);
void livePreviewExit(void);
