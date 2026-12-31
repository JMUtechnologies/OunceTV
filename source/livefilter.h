// Optional IPTV guide filters. Never mutate the source list or its channel indexes.
#pragma once

#include "iptv.h"
#include "iptvhome.h"
#include "livetv.h"

typedef enum {
    LIVE_QUALITY_ANY, LIVE_QUALITY_SD, LIVE_QUALITY_HD, LIVE_QUALITY_FHD, LIVE_QUALITY_UHD, LIVE_QUALITY_COUNT
} LiveQuality;

typedef enum { LIVE_ALL, LIVE_FAVORITES, LIVE_RECENT, LIVE_ADDED, LIVE_MOST, LIVE_NEWS, LIVE_SPORTS, LIVE_KIDS, LIVE_LIST_COUNT } LiveList;
int liveListRow(const IptvHome *home, LiveList list);
typedef struct {
    LiveList list;
    char channel[IPTV_NAME_MAX], programme[LIVE_NAME_MAX], country[24], language[32];
    LiveQuality quality;
    bool open, preview_off;
    int cursor;
} LiveFilter;

bool liveFilterActive(const LiveFilter *filter);
// Labels advertised by the provider, independent of playback or actual decoding.
LiveQuality liveAdvertisedQuality(const char *label);
bool liveFilterChannel(const LiveFilter *filter, const IptvChannel *channel, const char *group);
bool liveFilterProgramme(const LiveFilter *filter, const LiveProgram *programme, int64_t now_s);
// First marked programme in this row. Zero is the current programme.
int64_t liveFilterFocus(const LiveChannel *channel, int64_t now_s);
// Move to the first channel of the next/previous available initial, wrapping
// from Z to #. Provider order and original row identities are preserved.
int liveInitial(const char *name);
void liveIndexLetters(LiveGuide *guide);
int liveFilterJump(const LiveGuide *guide, int cursor, int direction);
