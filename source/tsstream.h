// A live MPEG-TS stream or a finite movie conversion over HTTP.
// A thread downloads it into a window that the player's picture and
// sound read from, each at its own pace; nothing can seek in it. One at a time.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <libavformat/avformat.h>

#include "streamheaders.h"

#define TS_LOCATION "kaivideo-stream:"  // What the player opens for it.
#define TS_WINDOW (8u << 20)            // Kept from the slowest reader on.

typedef enum {
    TS_STARTED,    // It sends MPEG-TS: open TS_LOCATION.
    TS_PLAYLIST,   // It sends an HLS list after all.
    TS_FAILED,     // See error.
} TsStart;

// Connects to url and waits for its first bytes (cancel cuts it short), sending the
// headers its list or addon asks for (stream may be NULL).
TsStart tsStreamStart(const char *url, bool any_certificate, const StreamHeaders *stream,
                      const volatile bool *cancel, char *error, size_t error_size);
TsStart tsStreamStartVod(const char *url, int64_t start_ns, int64_t duration_ns,
                         const volatile bool *cancel, char *error, size_t error_size);
bool tsStreamIsVod(void);
int64_t tsStreamVodStartNs(void);
int64_t tsStreamVodDurationNs(void);
bool tsStreamVodFailed(void);
void tsStreamVodReadersReady(void);
double tsStreamVodAheadMB(void);
bool tsStreamVodBuffered(void);
void tsStreamStop(void);
bool tsStreamIsLocation(const char *location);
// A reader of the stream for FFmpeg (fmt comes allocated). False if it isn't running.
bool tsStreamOpenInput(AVFormatContext **fmt, AVIOContext **io);
void tsStreamCloseInput(AVIOContext *io);
