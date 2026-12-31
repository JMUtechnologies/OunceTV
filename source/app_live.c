// Live TV: the guide, read by a thread now and then, its tab, and playing a channel.
#include <pthread.h>
#include <limits.h>
#include <strings.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <switch.h>

#include "app.h"
#include "livepreview.h"
#include "buttons.h"
#include "lang.h"
#include "keyboard_system.h"
#include "livefilter.h"
#include "ui_library.h"
#include "ui_live.h"

#define SHOWN_REFRESH_NS (60ull * 1000000000ull)    // While its tab shows: what's on changes.
#define IDLE_REFRESH_NS (600ull * 1000000000ull)    // Otherwise: just whether there are channels.

static int64_t g_read_from, g_read_to;  // The hours the thread reads.

static void *readGuide(void *arg)
{
    App *app = arg;
    app->live_read_count = jfSyncFetchLive(&app->live_incoming, (int64_t)time(NULL), g_read_from, g_read_to);
    __atomic_store_n(&app->live_reading, false, __ATOMIC_RELEASE);
    return NULL;
}

static bool liveShown(const App *app)
{
    return app->view.tab == TAB_LIVE && app->view.show < 0 && !app->player;
}

// Takes what the thread read. True when it finished.
static bool takeGuide(App *app)
{
    if (!app->live_read_at || __atomic_load_n(&app->live_reading, __ATOMIC_ACQUIRE))
        return false;
    pthread_join(app->live_thread, NULL);
    if (app->live_read_count >= 0) {  // The server answered: its channels, none included.
        liveGuideFree(&app->live_server);
        app->live_server = app->live_incoming;
        liveGuideInit(&app->live_incoming);
        appLibraryRefreshHome(app);  // The tab may come or go; the guide shown is made again.
        if (app->view.live_at <= (int64_t)time(NULL))
            app->view.live_at = 0;  // The program the cursor was on has started: it's on now.
    }
    return true;
}

bool appIsLiveLocation(const char *location)
{
    return liveIsLocation(location) || iptvIsLocation(location);
}

// What's on an IPTV channel now and next, and its programs not over yet (into
// programs, XMLTV_PER_CHANNEL of them at most): how many.
static int iptvPrograms(const App *app, int index, LiveChannel *c, LiveProgram *programs, int64_t now_s)
{
    const IptvGuide *g = &app->iptv_guide;
    int count = 0;
    int available = 0;
    const LiveProgram *entries = g->reader ? xmltvPrograms(g->reader, index, &available) : NULL;
    for (int j = 0; j < available && count < XMLTV_PER_CHANNEL; j++) {
        const LiveProgram *p = &entries[j];
        if (p->end <= now_s)
            continue;
        programs[count++] = *p;
        if (p->start <= now_s)
            c->now = *p;
        else if (!c->next.title[0] && !c->next.start)
            c->next = *p;
    }
    return count;
}

// Keep the source order and IDs. Search the original full names and guide
// before allocating displayed rows, even when the result contains no channels.
typedef struct { int index; int64_t rank; int guide; } GuideMatch;

// Only combine resolution variants with the same station ID, group and language.
static size_t stationLength(const char *name)
{
    size_t n=strlen(name);
    while(n) {
        while(n && isspace((unsigned char)name[n-1])) n--;
        size_t end=n;
        while(n && !isspace((unsigned char)name[n-1])) n--;
        if(!n || !liveAdvertisedQuality(name+n)) return end;
    }
    return n;
}

static int groupStations(const App *app,GuideMatch *rows,int count)
{
    if(count<2 || app->live_filter.quality || app->live_filter.list!=LIVE_ALL) return count;
    unsigned slots=2*(unsigned)count+1;
    int *table=calloc(slots,sizeof(*table));
    if(!table) return count;
    int used=0;
    for(int i=0;i<count;i++) {
        const IptvChannel *c=&app->iptv.channels[rows[i].index];
        if(!*c->epg_id || !strcasecmp(c->epg_id,"null") || !strcmp(c->epg_id,"0")) {
            rows[used++]=rows[i]; continue;
        }
        unsigned hash=0;
        for(const unsigned char *s=(const unsigned char *)c->epg_id; *s; s++) hash=hash*31+*s;
        size_t n=stationLength(c->name);
        for(size_t k=0;k<n;k++) hash=hash*31+tolower((unsigned char)c->name[k]);
        unsigned slot=hash%slots;
        while(table[slot]) {
            GuideMatch *prev=&rows[table[slot]-1];
            const IptvChannel *p=&app->iptv.channels[prev->index];
            if(!strcmp(p->epg_id,c->epg_id) && p->group==c->group && !strcmp(p->language,c->language) &&
               !strcmp(p->country,c->country) && n==stationLength(p->name) && !strncasecmp(c->name,p->name,n)) {
                int q=liveAdvertisedQuality(c->name), old=liveAdvertisedQuality(p->name);
                if(!q) q=liveAdvertisedQuality(c->qualityLabel);
                if(!old) old=liveAdvertisedQuality(p->qualityLabel);
                if(q && old && q!=old) {
                    if(q==LIVE_QUALITY_FHD || (old!=LIVE_QUALITY_FHD && q>old)) prev->index=rows[i].index;
                    if(prev->guide<0) prev->guide=rows[i].guide;
                    break;
                }
            }
            slot=(slot+1)%slots;
        }
        if(!table[slot]) { rows[used]=rows[i]; table[slot]=++used; }
    }
    free(table);
    return used;
}

static int byRank(const void *pa, const void *pb)
{
    const GuideMatch *a = pa, *b = pb;
    return a->rank == b->rank ? a->index - b->index : a->rank > b->rank ? -1 : 1;
}

static bool rebuildGuide(App *app)
{
    bool jellyfin = app->config.use_jellyfin && app->config.server_view == SERVER_JELLYFIN;
    int server = jellyfin ? app->live_server.count : 0, group = app->iptv_group;
    if (group >= app->iptv.group_count)
        group = app->iptv_group = -1;
    const LiveFilter *filter = &app->live_filter;
    int count = app->config.use_iptv ? app->iptv.count : 0;
    int saved = liveListRow(&app->iptv_home, filter->list);
    int candidates = (filter->list != LIVE_RECENT && filter->list != LIVE_FAVORITES) ? count : saved < 0 ? 0 : app->iptv_home.rows[saved].count;
    GuideMatch *matches = count ? malloc((size_t)count * sizeof(*matches)) : NULL;
    if (count && !matches) return false;
    int matched = 0, programs = server ? app->live_server.pool_count : 0;
    int64_t now_s = (int64_t)time(NULL);
    for (int pos = 0; pos < candidates && server + matched < LIVE_CHANNELS_MAX; ++pos) {
        int i = saved < 0 ? pos : iptvHomeChannel(&app->iptv_home, saved, pos);
        if (i < 0 || i >= count) continue;
        const IptvChannel *ic = &app->iptv.channels[i];
        size_t length=strlen(ic->name);
        if (length>=6 && (!strncmp(ic->name,"###",3) || !strncmp(ic->name,"===",3)) &&
            !strncmp(ic->name,ic->name+length-3,3)) continue;
        if (group >= 0 && ic->group != group) continue;
        const char *label = ic->group >= 0 && ic->group < app->iptv.group_count
                                ? app->iptv.groups[ic->group].name : NULL;
        if (!liveFilterChannel(filter, ic, label)) continue;
        int64_t rank = filter->list == LIVE_MOST ? iptvTuneCount(&app->iptv_marks,ic->name) : ic->added;
        if (filter->list == LIVE_MOST && !rank) continue;
        int size = 0, visible = 0;
        const LiveProgram *entries = app->iptv_guide.reader
                                         ? xmltvPrograms(app->iptv_guide.reader, i, &size) : NULL;
        bool keep = !filter->programme[0];
        for (int j = 0; j < size; j++) {
            if (entries[j].end <= now_s) continue;
            ++visible;
            if (!keep && liveFilterProgramme(filter, &entries[j], now_s)) keep = true;
        }
        if (!keep) continue;
        if (programs > INT_MAX - visible) { free(matches); return false; }
        matches[matched++] = (GuideMatch){i,rank,visible?i:-1};
        programs += visible;
    }
    LiveGuide g;
    liveGuideInit(&g);
    if (matched > 1 && (filter->list == LIVE_ADDED || filter->list == LIVE_MOST))
        qsort(matches,matched,sizeof(*matches),byRank);
    matched=groupStations(app,matches,matched);
    int total = server + matched;
    if (!liveGuideReserve(&g, total, programs)) {
        free(matches);
        return false; // Keep the previous guide if the replacement cannot be allocated.
    }
    for (int i = 0; i < server && g.count < total; i++) {
        const LiveChannel *c = &app->live_server.channels[i];
        liveGuideAdd(&g, c, c->programs, c->program_count);
    }
    if (server) {  // The hours the server's programs were read for.
        g.from = app->live_server.from;
        g.to = app->live_server.to;
    }
    LiveProgram kept[XMLTV_PER_CHANNEL];
    for (int row = 0; row < matched; ++row) {
        int i = matches[row].index;
        const IptvChannel *ic = &app->iptv.channels[i];
        LiveChannel c = {0};
        iptvLocation(c.id, sizeof(c.id), i);
        snprintf(c.name, sizeof(c.name), "%.90s", ic->name);  // The guide's rows hold less.
        snprintf(c.number, sizeof(c.number), "%s", ic->number);
        c.logo = ic->logo[0] ? ic->logo : NULL;
        int n = iptvPrograms(app, matches[row].guide>=0?matches[row].guide:i, &c, kept, now_s);
        if (filter->programme[0])
            for (int j = 0; j < n; ++j)
                if (liveFilterProgramme(filter, &kept[j], now_s))
                    kept[j].marks |= LIVE_TITLE_MATCH;
        liveGuideAdd(&g, &c, kept, n);
    }
    free(matches);
    liveIndexLetters(&g);
    if (app->dvr)  // Marks made since the guide was read stay.
        dvrMarkGuide(&g, app->dvr->timers, app->dvr->timer_count);
    appDvrMarkGuide(&g);
    liveGuideFree(&app->live);
    app->live = g;
    libviewLiveMove(&app->view, app->live.count, 0);
    return true;
}

void appLiveRebuild(App *app)
{
    if (!app->config.use_iptv)
        app->live_filter = (LiveFilter){0};
    rebuildGuide(app);
}

static void focusMatch(App *app)
{
    int row = app->view.live.cursor;
    if (app->live_filter.programme[0] && row >= 0 && row < app->live.count)
        app->view.live_at = liveFilterFocus(&app->live.channels[row], (int64_t)time(NULL));
}

static void resetRows(App *app)
{
    app->view.live = (Scroll){0};
    app->view.live_at = 0;
    focusMatch(app);
}

void appLiveIptvChanged(App *app)
{
    // A replacement list may reuse every old group and channel index.
    app->live_filter = (LiveFilter){0};
    app->iptv_group = -1;
    app->live_groups_open = false;
    app->live_group_cursor = 0;
    if (app->config.use_iptv) resetRows(app);
    appIptvHomeRebuild(app);
    appLibraryRefreshHome(app);
}

// --- The IPTV list's groups (Y on the Live tab) ---

static void chooseGroup(App *app, int row)
{
    if (row < 0 || row > app->iptv.group_count)
        return;
    LiveList old = app->live_filter.list;
    app->live_filter.list = LIVE_ALL;
    int previous = app->iptv_group;
    app->iptv_group = row - 1;  // Row 0: all its channels.
    if (!rebuildGuide(app)) {
        app->live_filter.list = old;
        app->iptv_group = previous;
        return;
    }
    app->live_groups_open = false;
    resetRows(app);
}

void appLiveGroupsInput(App *app, uint64_t pressed, TouchEvent touch, uint64_t now)
{
    LibHit tap = touch.type == TOUCH_TAP ? uiLibraryTap(touch.x,touch.y) : (LibHit){0};
    if (tap.kind == LIBHIT_LIVE_SHORTCUT || (pressed & (HidNpadButton_L | HidNpadButton_R))) {
        int group = app->iptv_group;
        LiveList old = app->live_filter.list;
        int delta = pressed & HidNpadButton_L ? -1 : 1;
        int target = tap.kind == LIBHIT_LIVE_SHORTCUT ? tap.a : ((int)old+LIVE_LIST_COUNT+delta)%LIVE_LIST_COUNT;
        if (target < 0 || target >= LIVE_LIST_COUNT) return;
        app->live_filter.list = target;
        app->iptv_group = -1;
        if (!rebuildGuide(app)) {
            app->iptv_group = group;
            app->live_filter.list = old;
            appNotify(app,NOTICE_ERROR,T("Not enough memory to filter the guide."),now);
        } else {
            app->live_groups_open = false;
            resetRows(app);
        }
        return;
    }
    pressed = buttonsRightStickAsDpad(pressed);
    int rows = app->iptv.group_count + 1;
    int *cursor = &app->live_group_cursor;
    if (pressed & BUTTONS_UP)
        *cursor = *cursor > 0 ? *cursor - 1 : 0;
    if (pressed & BUTTONS_DOWN)
        *cursor = *cursor + 1 < rows ? *cursor + 1 : rows - 1;
    if (pressed & BUTTONS_PAGE_UP)
        *cursor = *cursor > LIBVIEW_LIVE_ROWS ? *cursor - LIBVIEW_LIVE_ROWS : 0;
    if (pressed & BUTTONS_PAGE_DOWN)
        *cursor = *cursor + LIBVIEW_LIVE_ROWS < rows ? *cursor + LIBVIEW_LIVE_ROWS : rows - 1;
    if (pressed & HidNpadButton_A)
        chooseGroup(app, *cursor);
    if (pressed & (HidNpadButton_B | HidNpadButton_Y))
        app->live_groups_open = false;
    if (touch.type == TOUCH_TAP) {
        LibHit hit = uiLibraryTap(touch.x, touch.y);
        if (hit.kind == LIBHIT_LIVE_GROUP_ROW)
            chooseGroup(app, hit.a);
        else if (hit.kind == LIBHIT_CLOSE || hit.kind == LIBHIT_LIVE_GROUPS)
            app->live_groups_open = false;
    }
}

void appLiveOpenGroups(App *app)
{
    if (app->iptv.group_count == 0)
        return;
    app->live_groups_open = true;
    app->live_group_cursor = app->iptv_group + 1;
}

// The guide's view moved to hours it hasn't read: they're read next (once for each).
static void followView(App *app)
{
    int64_t now_s = (int64_t)time(NULL), from, to;
    int64_t view_from = liveGridStart(now_s, app->view.live_at, appUtcOffset());
    LiveGuide asked = {.from = app->live_window_from, .to = app->live_window_to};
    if (!liveWindowFor(&app->live_server, now_s, view_from, &from, &to) ||
        !liveWindowFor(&asked, now_s, view_from, &from, &to))
        return;  // Read, or being read (or asked for in vain: the next refresh asks again).
    app->live_window_from = from;
    app->live_window_to = to;
    app->live_read_soon = true;
}

void appLiveUpdate(App *app, uint64_t now)
{
    static bool joined = true;
    if (!joined)
        joined = takeGuide(app);
    appDvrUpdate(app, now);
    bool signed_in = app->config.use_jellyfin && jfSyncSignedIn(SERVER_JELLYFIN);  // Live TV is Jellyfin's.
    if (signed_in && liveShown(app))
        followView(app);
    uint64_t every = liveShown(app) ? SHOWN_REFRESH_NS : IDLE_REFRESH_NS;
    bool due = !app->live_read_at || now - app->live_read_at >= every || app->live_read_soon;
    if (!signed_in || !joined || app->player || !due)
        return;
    app->live_read_soon = false;
    app->live_read_at = now;
    int64_t now_s = (int64_t)time(NULL);
    if (app->live_window_to <= now_s) {  // Nothing asked yet, or hours gone by: from now.
        app->live_window_from = now_s;
        app->live_window_to = now_s + LIVE_WINDOW_S;
    }
    g_read_from = app->live_window_from;
    g_read_to = app->live_window_to;
    liveGuideInit(&app->live_incoming);
    app->live_reading = true;
    joined = pthread_create(&app->live_thread, NULL, readGuide, app) != 0;
    if (joined)
        app->live_reading = false;
}

void appLiveReadSoon(App *app)
{
    app->live_read_soon = true;
}

void appLiveExit(App *app)
{
    livePreviewExit();
    if (app->live_read_at && app->live_reading)
        pthread_join(app->live_thread, NULL);
    appDvrExit(app);
    liveGuideFree(&app->live);
    liveGuideFree(&app->live_server);
    liveGuideFree(&app->live_incoming);
}

// A channel's location, and its name in the player's bar: "One  ·  What's on".
static void describeChannel(const LiveChannel *c, char *location, size_t location_size, char *name, size_t name_size)
{
    if (iptvIsLocation(c->id))
        snprintf(location, location_size, "%s", c->id);  // An IPTV channel's id is its location.
    else
        liveLocation(location, location_size, c->id);
    snprintf(name, name_size, "%s%s%s", c->name, c->now.title[0] ? "  \xC2\xB7  " : "", c->now.title);
}

static void playLive(App *app, const LiveChannel *c, uint64_t now)
{
    char location[LIBRARY_PATH_MAX], name[APP_NAME_MAX];
    livePreviewStop();
    describeChannel(c, location, sizeof(location), name, sizeof(name));
    app->open_from_start = true;  // A channel has no place to resume.
    if (!appStartVideo(app, location, name, now))
        app->open_from_start = false;
}

static void playChannel(App *app, int index, uint64_t now)
{
    if (index >= 0 && index < app->live.count)
        playLive(app, &app->live.channels[index], now);
}

void appLivePlayIptv(App *app, int index, uint64_t now)
{
    if (index < 0 || index >= app->iptv.count)
        return;
    LiveChannel c = {0};
    LiveProgram kept[XMLTV_PER_CHANNEL];
    iptvLocation(c.id, sizeof(c.id), index);
    snprintf(c.name, sizeof(c.name), "%.90s", app->iptv.channels[index].name);
    iptvPrograms(app, index, &c, kept, (int64_t)time(NULL));  // What's on now names it.
    playLive(app, &c, now);
}

int appLiveIptvSelected(const App *app)
{
    int cursor = app->view.live.cursor;
    return cursor >= 0 && cursor < app->live.count ? iptvLocationIndex(app->live.channels[cursor].id) : -1;
}

// A tap on a program in the guide: the cursor goes to it, and a tap on the
// one it's on watches its channel.
static void tapProgram(App *app, LibHit hit, uint64_t now)
{
    LibView *v = &app->view;
    if (hit.a < 0 || hit.a >= app->live.count)
        return;
    const LiveChannel *c = &app->live.channels[hit.a];
    if (hit.b < 0 || hit.b >= c->program_count)
        return;
    int64_t now_s = (int64_t)time(NULL), at = v->live_at > now_s ? v->live_at : now_s;
    if (hit.a == v->live.cursor && liveProgramAt(c, at) == hit.b) {
        playChannel(app, hit.a, now);
        return;
    }
    v->live.cursor = hit.a;
    libviewLiveMove(v, app->live.count, 0);
    v->live_at = c->programs[hit.b].start > now_s ? c->programs[hit.b].start : 0;
}

#define DRAG_AXIS_PX 12  // A finger's first pixels say whether it goes along the hours or down the channels.

// A finger on the guide: down the channels as the other lists, or along the hours (from the grid).
static void dragGuide(App *app, TouchEvent touch, uint64_t now)
{
    int ax = touch.x - touch.start_x, ay = touch.y - touch.start_y;
    if (app->live_drag_axis == 0) {
        if (abs(ax) < DRAG_AXIS_PX && abs(ay) < DRAG_AXIS_PX)
            return;
        app->live_drag_axis = abs(ax) > abs(ay) && touch.start_x >= uiLiveGridX() ? 1 : 2;
        app->live_drag_rest = ax;  // What it moved before it was known counts too.
    } else {
        app->live_drag_rest += touch.dx;
    }
    if (app->live_drag_axis == 2) {
        int old = app->view.live.cursor;
        appLibraryDrag(app, touch, now);  // The guide follows the finger, as the other lists.
        if (old != app->view.live.cursor) focusMatch(app);
        return;
    }
    // Along the hours: to the left goes later, the width of the grid two hours.
    int64_t px_per_step = uiLiveGridW() / (LIVE_GRID_SPAN_S / LIVE_GRID_STEP_S) / 6;  // Five minutes.
    int64_t steps = -app->live_drag_rest / px_per_step;
    if (steps) {
        app->live_drag_rest += (int)(steps * px_per_step);
        app->view.live_at = liveShift(app->view.live_at, (int64_t)time(NULL), steps * (LIVE_GRID_STEP_S / 6));
    }
}

// --- IPTV search and filters ---
static void applyFilter(App *app, const LiveFilter *changed, uint64_t now)
{
    LiveFilter before = app->live_filter;
    app->live_filter = *changed;
    if (!rebuildGuide(app)) {
        app->live_filter = before;
        appNotify(app, NOTICE_ERROR, T("Not enough memory to filter the guide."), now);
        return;
    }
    resetRows(app);
}

static void changeList(App *app, int delta, uint64_t now)
{
    LiveFilter changed = app->live_filter;
    changed.list = (LiveList)((changed.list + LIVE_LIST_COUNT + delta) % LIVE_LIST_COUNT);
    applyFilter(app, &changed, now);
}

static void changeQuality(App *app, int delta, uint64_t now)
{
    LiveFilter changed = app->live_filter;
    changed.quality = (LiveQuality)((changed.quality + LIVE_QUALITY_COUNT + delta) % LIVE_QUALITY_COUNT);
    applyFilter(app, &changed, now);
}

static void editFilter(App *app, int row, uint64_t now)
{
    LiveFilter changed = app->live_filter;
    char *fields[] = {changed.channel, changed.programme, changed.country, changed.language};
    const size_t sizes[] = {sizeof(changed.channel), sizeof(changed.programme),
                            sizeof(changed.country), sizeof(changed.language)};
    const char *titles[] = {T("Channel name or number"), T("Programme title in guide"),
                            T("Country as listed, e.g. US"), T("Language as listed, e.g. English")};
    if (row == LIVE_FIND_DONE) {
        app->live_filter.open = false;
    } else if (row == LIVE_FIND_CLEAR) {
        applyFilter(app, &(LiveFilter){.preview_off = changed.preview_off}, now);
    } else if (row == LIVE_FIND_PREVIEW) {
        app->live_filter.preview_off = !changed.preview_off;
    } else if (row == LIVE_FIND_LIST) {
        changeList(app, 1, now);
    } else if (row == LIVE_FIND_QUALITY) {
        changeQuality(app, 1, now);
    } else if (row >= LIVE_FIND_CHANNEL && row <= LIVE_FIND_LANGUAGE) {
        if (row == LIVE_FIND_PROGRAMME && !app->iptv_guide.reader && !changed.programme[0]) {
            appNotify(app, NOTICE_INFO, T("Load an XMLTV guide to search programmes."), now);
            return;
        }
        char input[IPTV_NAME_MAX * 4] = "";
        SystemKeyboardResult result = systemKeyboardInput(titles[row], fields[row], input, sizeof(input), sizes[row] - 1);
        if (result == SYSTEM_KEYBOARD_UNAVAILABLE)
            appNotify(app, NOTICE_ERROR, T("The keyboard couldn't open."), now);
        if (result != SYSTEM_KEYBOARD_OK) return;
        char *text = input + strspn(input, " \t\r\n");
        size_t n = strlen(text);
        while (n && strchr(" \t\r\n", text[n - 1])) --n;
        if (n >= sizes[row]) {
            appNotify(app, NOTICE_INFO, T("Use a shorter search."), now);
            return;
        }
        memcpy(fields[row], text, n);
        fields[row][n] = 0;
        changed.open = false;
        applyFilter(app, &changed, now);
    }
}

static bool filterInput(App *app, uint64_t pressed, TouchEvent touch, uint64_t now)
{
    LiveFilter *f = &app->live_filter;
    LibHit hit = touch.type == TOUCH_TAP ? uiLibraryTap(touch.x, touch.y) : (LibHit){0};
    if (f->open) {
        pressed = buttonsRightStickAsDpad(pressed);
        if ((pressed & (HidNpadButton_B | HidNpadButton_L | HidNpadButton_StickL)) || hit.kind == LIBHIT_CLOSE)
            f->open = false;
        else if (hit.kind == LIBHIT_LIVE_CHOICE && hit.a >= 0 && hit.a < LIVE_FIND_ROWS)
            editFilter(app, f->cursor = hit.a, now);
        else if ((pressed & BUTTONS_UP) && f->cursor > 0) --f->cursor;
        else if ((pressed & BUTTONS_DOWN) && f->cursor + 1 < LIVE_FIND_ROWS) ++f->cursor;
        else if (pressed & HidNpadButton_A)
            editFilter(app, f->cursor, now);
        else if (pressed & (BUTTONS_LEFT | BUTTONS_RIGHT)) {
            int step = (pressed & BUTTONS_LEFT) ? -1 : 1;
            if (f->cursor == LIVE_FIND_PREVIEW)
                editFilter(app, LIVE_FIND_PREVIEW, now);
            else if (f->cursor == LIVE_FIND_LIST)
                changeList(app, step, now);
            else if (f->cursor == LIVE_FIND_QUALITY)
                changeQuality(app, step, now);
        }
    } else if (pressed & HidNpadButton_StickL) {
        changeList(app, 1, now);
    } else if ((pressed & HidNpadButton_L) || hit.kind == LIBHIT_SEARCH_BOX) {
        f->open = true;
        f->cursor = LIVE_FIND_CHANNEL;
    } else if (pressed & HidNpadButton_StickR) {
        editFilter(app, LIVE_FIND_CHANNEL, now);
    } else if ((pressed & HidNpadButton_B) && liveFilterActive(f)) {
        editFilter(app, LIVE_FIND_CLEAR, now);
    } else if (pressed & (HidNpadButton_StickRLeft | HidNpadButton_StickRRight)) {
        int step = (pressed & HidNpadButton_StickRLeft) ? -1 : 1;
        int row = liveFilterJump(&app->live, app->view.live.cursor, step);
        if (row >= 0) {
            app->view.live.cursor = row;
            libviewLiveMove(&app->view, app->live.count, 0);
            focusMatch(app);
        }
    } else if (pressed & (HidNpadButton_StickRUp | HidNpadButton_StickRDown)) {
        int step = (pressed & HidNpadButton_StickRUp) ? -1 : 1;
        libviewLiveMove(&app->view, app->live.count, step * LIBVIEW_LIVE_ROWS);
        focusMatch(app);
    } else return false;
    return true;
}

void appLiveInput(App *app, uint64_t pressed, TouchEvent touch, uint64_t now)
{
    if (app->config.use_iptv && filterInput(app, pressed, touch, now)) return;
    LibView *v = &app->view;
    int dy = (pressed & BUTTONS_UP) ? -1 : (pressed & BUTTONS_DOWN) ? 1 : 0;
    int dx = (pressed & BUTTONS_LEFT) ? -1 : (pressed & BUTTONS_RIGHT) ? 1 : 0;
    if (v->iptv) {
        LibHit tap=touch.type==TOUCH_TAP?uiLibraryTap(touch.x,touch.y):(LibHit){0};
        if(tap.kind==LIBHIT_LIVE_MODE) { v->timeline=!v->timeline; v->live_at=0; return; }
        if (tap.kind==LIBHIT_LIVE_SHORTCUT) {
            changeList(app,tap.a-app->live_filter.list,now);
            return;
        }
        if (dx>0 && !v->timeline) { v->timeline=true; v->live_at=0; return; }
        if (dx<0 && !v->timeline) { changeList(app,1,now); return; }
        if (v->timeline && ((dx<0 && v->live_at<=(int64_t)time(NULL)) || (pressed&HidNpadButton_B))) {
            v->timeline=false; v->live_at=0; return;
        }
    }
    if (dy) {
        static uint64_t lastMove;
        static int direction, repeats;
        repeats=direction==dy && now-lastMove<160000000ull ? repeats+1 : 0;
        direction=dy;
        lastMove=now;
        int speed=!v->iptv?1:repeats>22?7:repeats>9?3:1;
        libviewLiveMove(v, app->live.count, dy*speed);
        focusMatch(app);
    }
    if (dx && v->live.cursor >= 0 && v->live.cursor < app->live.count)
        v->live_at = liveStep(&app->live.channels[v->live.cursor], v->live_at, (int64_t)time(NULL), dx);
    if (pressed & HidNpadButton_A)
        playChannel(app, v->live.cursor, now);
    if (touch.type == TOUCH_TAP) {
        LibHit hit = uiLibraryTap(touch.x, touch.y);
        if (hit.kind == LIBHIT_LIVE_LETTER && hit.a >= 0 && hit.a < app->live.count) {
            v->live.cursor = hit.a;
            libviewLiveMove(v, app->live.count, 0);
            focusMatch(app);
        } else if (hit.kind == LIBHIT_PREVIEW_PLAY) {
            playChannel(app, v->live.cursor, now);
        } else if (hit.kind == LIBHIT_LIVE_ROW) {
            v->live.cursor = hit.a;
            playChannel(app, hit.a, now);
        } else if (hit.kind == LIBHIT_LIVE_PROGRAM) {
            tapProgram(app, hit, now);
        } else if (hit.kind == LIBHIT_LIVE_GROUPS) {
            appLiveOpenGroups(app);
        } else if (hit.kind == LIBHIT_FAVORITE && appLiveIptvSelected(app) >= 0) {
            appIptvToggleFavorite(app, appLiveIptvSelected(app), now);
        }
    } else if (touch.type == TOUCH_DRAG) {
        dragGuide(app, touch, now);
    } else if (touch.type == TOUCH_DRAG_END || touch.type == TOUCH_PRESS) {
        app->live_drag_axis = 0;
        app->live_drag_rest = 0;
    }
}

// How far the console's clock is from UTC, in seconds.
int64_t appUtcOffset(void)
{
    time_t now = time(NULL);
    struct tm local;
    char text[32];
    if (!localtime_r(&now, &local))
        return 0;
    strftime(text, sizeof(text), "%Y-%m-%dT%H:%M:%SZ", &local);
    int64_t as_utc = jfParseDate(text);
    return as_utc ? as_utc - (int64_t)now : 0;
}

void appLiveDraw(const App *app)
{
    IptvLoadStatus s;
    iptvLoadStatus(&s);
    bool loading = (app->live_read_at && app->live.count == 0 && app->live_reading) ||
                   (app->live.count == 0 && (s.state == IPTV_LOAD_LIST || s.state == IPTV_LOAD_GUIDE));
    const char *group = NULL;
    if (app->config.use_iptv && app->iptv.group_count > 0)
        group = app->iptv_group >= 0 ? app->iptv.groups[app->iptv_group].name : T("All channels");
    int selected = app->config.use_iptv ? appLiveIptvSelected(app) : -1;
    int favorite = selected >= 0 ? appIptvIsFavorite(app, selected) : -1;
    if (appDvrDrawPanel(app))
        return;
    const char *summary=NULL;
    if(selected>=0 && selected<app->iptv_guide.count && app->iptv_guide.reader) {
        int n=0;
        const LiveProgram *schedule=xmltvPrograms(app->iptv_guide.reader,selected,&n);
        int64_t at=time(NULL);
        for(int j=0;j<n;j++)
            if(schedule[j].start<=at && schedule[j].end>at) {
                summary=xmltvDescription(app->iptv_guide.reader,selected,j);
                break;
            }
    }
    uiLiveList(app->live_filter.list,summary);
    uiDrawLiveTab(&app->view, &app->live, (int64_t)time(NULL), appUtcOffset(), app->config.clock_24h, loading, group,
                  app->config.use_iptv, favorite, appDvrAvailable(app));
    if (app->config.use_iptv)
        uiDrawLiveFilters(&app->live_filter, app->live.count, liveFilterActive(&app->live_filter));
    appDvrDrawChoices(app);
    if (app->live_groups_open)
        uiDrawLiveGroups(&app->iptv, app->live_group_cursor, app->iptv_group + 1, app->live_filter.list);
}

bool appLiveNeighbor(App *app, int delta, char *location, size_t location_size, char *name, size_t name_size)
{
    int at = -1;
    for (int i = 0; i < app->live.count && at < 0; i++) {
        char here[LIBRARY_PATH_MAX], name_here[APP_NAME_MAX];
        describeChannel(&app->live.channels[i], here, sizeof(here), name_here, sizeof(name_here));
        if (!strcmp(here, app->playing_path))
            at = i;
    }
    if (at < 0 || app->live.count < 2)
        return false;
    int next = ((at + delta) % app->live.count + app->live.count) % app->live.count;
    describeChannel(&app->live.channels[next], location, location_size, name, name_size);
    app->view.live.cursor = next;  // Back in the list, it's on the channel watched last.
    libviewLiveMove(&app->view, app->live.count, 0);
    return true;
}

bool appPlayingLive(const App *app)
{
    return app->player && (appIsLiveLocation(app->playing_path) || app->playing_live_stream);
}
