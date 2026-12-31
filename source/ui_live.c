#include "service_icons.h"
#include "sports.h"
#include "ui_live.h"

#include <stdio.h>
#include <time.h>
#include <string.h>
#include <ctype.h>

#include "font.h"
#include "gfx.h"
#include "lang.h"
#include "ui_buttons.h"
#include "thumbs.h"
#include "ui_library.h"
#include "ui_library_shared.h"
#include "ui_style.h"

// The guide: times along the top, a row a channel, its programs across two
// hours, and what the cursor is on in a strip at the bottom.
#define TIMES_Y 84
#define ROWS_Y 116
#define LIVE_ROW_H LIBVIEW_LIVE_ROW_PX
#define CHANNEL_W 315          // The channel's number and name, on the left.
#define NUMBER_W 52
#define LOGO_W 88              // An IPTV channel's logo, 16:9.
#define GRID_X (MARGIN + CHANNEL_W + 12)
#define GRID_W (GFX_WIDTH - MARGIN - GRID_X)
#define CELL_GAP 3
#define CELL_RADIUS 8
#define CELL_TEXT_MIN_W 36     // Narrower programs show no title.
#define CELL_TIME_MIN_W 120    // Nor their times.
#define PROGRESS_H 3
#define NOW_LINE_ALPHA 110
#define STRIP_Y (ROWS_Y + LIBVIEW_LIVE_ROWS * LIVE_ROW_H + 44)
#define STRIP_H (UI_FOOTER_Y - 8 - STRIP_Y)

#define SECONDS_PER_DAY 86400
#define DOT_R 6                // A program the server will record: a red dot.

typedef struct {
    int64_t now_s, from, offset;  // from: where the view starts.
    bool h24;
    bool reading;                 // The view's hours aren't in the guide yet: they're being read.
} GuideTime;

static void drawCentered(const char *title, const char *line)
{
    int cy = (UI_TAB_BAR_H + UI_FOOTER_Y) / 2;
    fontDrawCentered(FONT_BOLD, 26, GFX_WIDTH / 2.0f, cy - 18.0f, title, COLOR_TEXT);
    fontDrawCentered(FONT_REGULAR, 19, GFX_WIDTH / 2.0f, cy + 20.0f, line, COLOR_DIM);
}

int uiLiveGridX(void)
{
    return GRID_X;
}

int uiLiveGridW(void)
{
    return GRID_W;
}

// The local day of a time, as a count of days.
static int64_t dayOf(int64_t utc_s, int64_t offset)
{
    int64_t local = utc_s + offset;
    return (local >= 0 ? local : local - (SECONDS_PER_DAY - 1)) / SECONDS_PER_DAY;
}

// "10:30", or "Tomorrow 0:00" for a time on another day than now's.
static void clockOf(const GuideTime *t, int64_t at, char *out, size_t size)
{
    char clock[16];
    liveClock(at, t->offset, t->h24, clock, sizeof(clock));
    if (dayOf(at, t->offset) != dayOf(t->now_s, t->offset))
        snprintf(out, size, "%s %s", T("Tomorrow"), clock);
    else
        snprintf(out, size, "%s", clock);
}

static void drawTimes(const GuideTime *t, int rows)
{
    int columns = LIVE_GRID_SPAN_S / LIVE_GRID_STEP_S;
    for (int i = 0; i < columns; i++) {
        char clock[48];
        int x = GRID_X + i * GRID_W / columns;
        int64_t at = t->from + (int64_t)i * LIVE_GRID_STEP_S;
        // The first column of another day says which.
        bool new_day = dayOf(at, t->offset) != dayOf(i ? at - LIVE_GRID_STEP_S : t->now_s, t->offset);
        if (new_day)
            clockOf(t, at, clock, sizeof(clock));
        else
            liveClock(at, t->offset, t->h24, clock, sizeof(clock));
        gfxFillRect(x, TIMES_Y + 4, 1, 18, COLOR_TRACK);
        fontDraw(new_day ? FONT_BOLD : FONT_REGULAR, 15, x + 8, TIMES_Y + 4, clock, new_day ? COLOR_DIM : COLOR_FAINT);
        gfxFillRect(x, ROWS_Y, 1, rows * LIVE_ROW_H, COLOR_TRACK);
    }
}

// The line at the time now, over the rows.
static void drawNowLine(const GuideTime *t, int rows)
{
    if (t->now_s < t->from || t->now_s >= t->from + LIVE_GRID_SPAN_S)
        return;
    int x = GRID_X + (int)((t->now_s - t->from) * GRID_W / LIVE_GRID_SPAN_S);
    gfxFillCircle(x, ROWS_Y - 4, 4, COLOR_ACCENT);
    gfxBlendRect(x - 1, ROWS_Y - 4, 2, rows * LIVE_ROW_H + 4, COLOR_ACCENT, NOW_LINE_ALPHA);  // Titles show through.
}

static void drawChannel(const LiveChannel *c, int index, int y, bool focused)
{
    // ProsperoTV's channel cards use a warm framed television treatment.
    // Keep the guide's existing row and hit geometry for controller/touch.
    int card_x = MARGIN - 12, card_y = y + CELL_GAP;
    int card_w = CHANNEL_W + 12, card_h = LIVE_ROW_H - 2 * CELL_GAP;
    gfxFillRoundRect(card_x, card_y, card_w, card_h, 12,
                     focused ? COLOR_ACCENT : COLOR_SURFACE_HI);
    gfxFillRoundRect(card_x + 2, card_y + 2, card_w - 4, card_h - 4, 10,
                     focused ? COLOR_SURFACE_HI : COLOR_SURFACE);
    if (focused) {
        gfxFillCircle(card_x + card_w - 10, card_y + 10, 3, COLOR_ACCENT);
    }
    float cy = y + LIVE_ROW_H / 2.0f;
    int name_x = MARGIN + NUMBER_W;
    const uint32_t *logo = channelCard(c->name);
    if (!logo && c->logo) logo = thumbGet(c->logo, 0);
    if (logo || c->logo) {  // An IPTV channel: its logo (a dark card while it comes) where the number was.
        int lw = LOGO_W, lh = LOGO_W * THUMB_H / THUMB_W, ly = (int)cy - lh / 2;
        gfxFillRoundRect(MARGIN - 7, ly - 3, lw + 6, lh + 6, 9, COLOR_TRACK);
        if (logo)
            uiLibDrawPicture(logo, MARGIN - 4, ly, lw, lh, 6);
        else
            gfxFillRoundRect(MARGIN - 4, ly, lw, lh, 6, COLOR_SURFACE_HI);
        name_x = MARGIN - 4 + lw + 10;
    } else {
        fontDrawMiddle(FONT_BOLD, 20, MARGIN, cy, c->number[0] ? c->number : "-", COLOR_FAINT);
    }
    fontDrawClipped(FONT_BOLD, 19, name_x, (int)cy - 12, MARGIN + CHANNEL_W - 8 - name_x, c->name,
                    focused ? COLOR_TEXT : COLOR_DIM);
    uiLibraryAddHit(0, y, GRID_X - CELL_GAP, LIVE_ROW_H, LIBHIT_LIVE_ROW, index, 0);
}

static void drawCell(const LiveProgram *p, int x, int y, int w, bool focused, const GuideTime *t)
{
    int cx = x + CELL_GAP, cy = y + CELL_GAP, cw = w - 2 * CELL_GAP, ch = LIVE_ROW_H - 2 * CELL_GAP;
    if (cw <= 0)
        return;
    if (focused) {
        gfxFillRoundRect(cx, cy, cw, ch, CELL_RADIUS, COLOR_ACCENT);
        gfxFillRoundRect(cx + 2, cy + 2, cw - 4, ch - 4, CELL_RADIUS - 2, COLOR_SURFACE_HI);
    } else {
        gfxFillRoundRect(cx, cy, cw, ch, CELL_RADIUS, COLOR_SURFACE);
    }
    bool on_now = p->start <= t->now_s && p->end > t->now_s;
    if ((p->marks & LIVE_TITLE_MATCH) && cw > 15)
        gfxFillRect(cx + 5, cy + 10, 3, ch - 20, COLOR_ACCENT);
    if (cw >= CELL_TEXT_MIN_W)
        fontDrawClipped(FONT_REGULAR, 17, cx + 12, cy + 8, cw - 24, p->title, focused ? COLOR_TEXT : COLOR_DIM);
    if (cw >= CELL_TIME_MIN_W) {
        char when[48];
        liveTimeRange(p, t->offset, t->h24, when, sizeof(when));
        fontDrawClipped(FONT_REGULAR, 14, cx + 12, cy + 34, cw - 24, when, COLOR_FAINT);
    }
    if ((p->marks & LIVE_TIMER) && cw > 2 * DOT_R + 8)  // The server will record it.
        gfxFillCircle(cx + cw - DOT_R - 6, cy + DOT_R + 6, DOT_R, COLOR_ERROR);
    if (on_now && cw > 24) {  // How far into it: the whole program, not only the part in view.
        int bar_w = cw - 24, done = (int)(bar_w * liveProgress(p, t->now_s));
        gfxFillRoundRect(cx + 12, cy + ch - 10, bar_w, PROGRESS_H, 1, COLOR_TRACK);
        gfxFillRoundRect(cx + 12, cy + ch - 10, done > 3 ? done : 3, PROGRESS_H, 1, COLOR_ACCENT);
    }
}

static void drawPrograms(const LiveChannel *c, int index, int y, int focus, const GuideTime *t)
{
    bool any = false;
    for (int j = 0; j < c->program_count; j++) {
        int x, w;
        if (!liveGridSpan(&c->programs[j], t->from, GRID_X, GRID_W, &x, &w))
            continue;
        drawCell(&c->programs[j], x, y, w, j == focus, t);
        uiLibraryAddHit(x, y, w, LIVE_ROW_H, LIBHIT_LIVE_PROGRAM, index, j);
        any = true;
    }
    if (!any) {
        bool event=providerEvent(c->name) && !sportUnavailable(c->name,t->now_s);
        if (event) {
            fontDrawClipped(FONT_BOLD,16,GRID_X+12,y+10,GRID_W-24,c->name,COLOR_TEXT);
            fontDraw(FONT_REGULAR,14,GRID_X+12,y+35,providerLive(c->name,t->now_s) ?
                     "Live • Provider listing" : "Provider listing • Schedule unavailable",COLOR_DIM);
        } else fontDraw(FONT_REGULAR, 16, GRID_X + 12, y + LIVE_ROW_H / 2 - 10,
                 t->reading ? T("Reading the guide...") : T("No guide for these hours"), COLOR_FAINT);
        uiLibraryAddHit(GRID_X, y, GRID_W, LIVE_ROW_H, LIBHIT_LIVE_ROW, index, 0);
    }
}

// What the cursor is on: on now or later, its times, and its channel.
#define PILL_H 30

// A pill with a button (R) and what it does, ending at right; lit: filled with the accent (or red). Returns its width.
static int drawKeyPill(int right, int y, const char *key, const char *label, bool lit, Color lit_color, LibHitKind hit)
{
    int w = uiButtonWidth(key) + fontTextWidth(FONT_BOLD, 16, label) + 32, x = right - w;
    gfxFillRoundRect(x, y, w, PILL_H, PILL_H / 2, lit ? lit_color : COLOR_SURFACE_HI);
    uiDrawButton(x + 10, y + PILL_H / 2.0f, key, COLOR_SURFACE, COLOR_TEXT);
    fontDrawMiddle(FONT_BOLD, 16, x + 20 + uiButtonWidth(key), y + PILL_H / 2.0f, label, lit ? COLOR_BG : COLOR_TEXT);
    uiLibraryAddHit(x, y - 4, w, PILL_H + 8, hit, 0, 0);
    return w;
}

// R: the IPTV channel in the favorites, or out of them, at the strip's bottom right. Returns its width.
static int drawFavoritePill(int right, int y, bool favorite)
{
    return drawKeyPill(right, y, "R", favorite ? T("In Favorites") : T("Add to Favorites"), favorite, COLOR_ACCENT,
                       LIBHIT_FAVORITE);
}

// R: record the program (or what's done about it: its choices), red when the server will record it.
static int drawRecordPill(int right, int y, const LiveProgram *p, const GuideTime *t)
{
    bool will = (p->marks & LIVE_TIMER) != 0;
    const char *label = !will ? T("Record") : p->start <= t->now_s ? T("Recording") : T("Will record");
    return drawKeyPill(right, y, "R", label, will, COLOR_ERROR, LIBHIT_DVR_RECORD);
}

static const uint32_t *previewPixels;
static const char *previewLabel;
void uiLivePreview(const uint32_t *frame, const char *label)
{
    previewPixels = frame;
    previewLabel = label;
}

static void drawStrip(const LiveChannel *c, int focus, const GuideTime *t, int favorite, bool dvr)
{
    int x = MARGIN - 12, w = GFX_WIDTH - 2 * x;
    gfxFillRoundRect(x, STRIP_Y, w, STRIP_H, 12, COLOR_SURFACE);
    int tx = x + 20, right = x + w - 20;
    if (favorite >= 0) {
        int px = x + 14, py = STRIP_Y + 15;
        gfxFillRoundRect(px - 2, py - 2, 356, 202, 13, COLOR_TRACK);
        gfxFillRoundRect(px, py, 352, 198, 11, COLOR_BG);
        if (previewPixels) {
            gfxImageChanged(previewPixels);
            uiLibDrawImage(previewPixels, 320, 180, px, py, 352, 198, 11);
        } else {
            const uint32_t *logo = channelCard(c->name);
            if (!logo && c->logo) logo = thumbGet(c->logo, 0);
            if (logo) uiLibDrawPicture(logo, px + 48, py + 15, 256, 144, 8);
            else fontDrawClipped(FONT_BOLD, 19, px + 20, py + 78, 310, c->name, COLOR_TEXT);
            fontDrawCentered(FONT_REGULAR, 15, px + 176, py + 177,
                             previewLabel ? previewLabel : "Channel logo", COLOR_DIM);
        }
        tx = px + 377;
        int room = right - tx;
        fontDrawClipped(FONT_BOLD, 25, tx, py + 1, room, c->name, COLOR_TEXT);
        gfxFillRect(tx, py + 39, room, 1, COLOR_TRACK);
        const LiveProgram *now = &c->now, *next = &c->next;
        bool later = focus >= 0 && c->programs[focus].start > t->now_s;
        if (later) next = &c->programs[focus];
        fontDraw(FONT_BOLD, 15, tx, py + 55, "ON NOW", COLOR_ACCENT);
        fontDrawClipped(FONT_BOLD, 20, tx + 100, py + 51, room - 100,
                        now->title[0] ? now->title : "Live broadcast", COLOR_TEXT);
        fontDraw(FONT_BOLD, 15, tx, py + 96, later ? "LATER" : "UP NEXT", COLOR_DIM);
        char line[180], when[48] = "";
        if (next->start) clockOf(t, next->start, when, sizeof(when));
        snprintf(line, sizeof(line), "%s  %s", when, next->title[0] ? next->title : "No schedule available");
        fontDrawClipped(FONT_REGULAR, 18, tx + 100, py + 93, room - 100, line, COLOR_DIM);
        if (now->end > now->start && t->now_s >= now->start && t->now_s < now->end) {
            int done = (int)(room * liveProgress(now, t->now_s));
            gfxFillRoundRect(tx, py + 134, room, 4, 2, COLOR_TRACK);
            if (done > 0) gfxFillRect(tx, py + 134, done, 4, COLOR_ACCENT);
        }
        int button_y = STRIP_Y + STRIP_H - PILL_H - 10;
        gfxFillRoundRect(tx, button_y, 130, PILL_H, PILL_H/2, COLOR_ACCENT);
        fontDrawCentered(FONT_BOLD, 17, tx + 65, button_y + PILL_H/2, "A    Watch", COLOR_BG);
        uiLibraryAddHit(tx, button_y - 3, 130, PILL_H + 6, LIBHIT_PREVIEW_PLAY, 0, 0);
        drawFavoritePill(right, STRIP_Y + STRIP_H - PILL_H - 10, favorite == 1);
        return;
    }
    // A focused-channel hero, using the same cached logos as the guide rows.
    // It stays visible when the provider has no programme data.
    if (c->logo && c->logo[0]) {
        const uint32_t *logo = thumbGet(c->logo, 0);
        int hero_y = STRIP_Y + (STRIP_H - 40) / 2;
        if (logo)
            uiLibDrawPicture(logo, tx, hero_y, 72, 40, 6);
        else
            gfxFillRoundRect(tx, hero_y, 72, 40, 6, COLOR_SURFACE_HI);
        tx += 88;
    }
    int title_right = right;
    if (favorite >= 0)
        title_right -= drawFavoritePill(right, STRIP_Y + STRIP_H - PILL_H - 10, favorite == 1) + 16;
    const LiveProgram *focused = focus >= 0 ? &c->programs[focus] : NULL;
    if (dvr && focused && focused->id[0] && focused->end > t->now_s)
        title_right -= drawRecordPill(right, STRIP_Y + STRIP_H - PILL_H - 10, focused, t) + 16;
    int channel_w = fontTextWidth(FONT_REGULAR, 16, c->name);
    fontDraw(FONT_REGULAR, 16, right - channel_w, STRIP_Y + 14, c->name, COLOR_FAINT);
    if (focus < 0) {
        fontDrawClipped(FONT_BOLD, 20, tx, STRIP_Y + 18, title_right - tx, c->name, COLOR_TEXT);
        fontDrawClipped(FONT_REGULAR, 15, tx, STRIP_Y + 46, title_right - tx,
                        t->reading ? T("Reading the guide...") : T("No guide for now"), COLOR_DIM);
        return;
    }
    const LiveProgram *p = &c->programs[focus];
    bool on_now = p->start <= t->now_s;
    const char *label = on_now ? T("ON NOW") : T("LATER");
    char when[96], from[48], to[16];
    clockOf(t, p->start, from, sizeof(from));
    liveClock(p->end, t->offset, t->h24, to, sizeof(to));
    if (p->marks & LIVE_SERIES_TIMER)  // Its series is recorded.
        snprintf(when, sizeof(when), "%s - %s  \xC2\xB7  %s", from, to, T("Series recorded"));
    else
        snprintf(when, sizeof(when), "%s - %s", from, to);
    fontDraw(FONT_BOLD, 14, tx, STRIP_Y + 14, label, COLOR_ACCENT);
    fontDraw(FONT_REGULAR, 15, tx + fontTextWidth(FONT_BOLD, 14, label) + 10, STRIP_Y + 14, when, COLOR_FAINT);
    fontDrawClipped(FONT_BOLD, 22, tx, STRIP_Y + 38, title_right - tx, p->title, COLOR_TEXT);
}

void uiDrawGroupPill(int x, int y, int w, const char *group)
{
    uiDrawButton(x, y + 13.0f, "Y", COLOR_SURFACE_HI, COLOR_DIM);
    int bx = x + uiButtonWidth("Y") + 8, pill_w = w - (bx - x);
    gfxFillRoundRect(bx, y, pill_w, 26, 13, COLOR_SURFACE_HI);
    fontDrawClipped(FONT_BOLD, 15, bx + 12, y + 4, pill_w - 34, group, COLOR_TEXT);
    float cx = bx + pill_w - 16.0f, cy = y + 13.0f;  // A chevron down: it opens a list.
    gfxLine(cx - 5, cy - 2, cx, cy + 3, 2.5f, COLOR_DIM);
    gfxLine(cx, cy + 3, cx + 5, cy - 2, 2.5f, COLOR_DIM);
    uiLibraryAddHit(x - 8, y - 8, w + 16, 42, LIBHIT_LIVE_GROUPS, 0, 0);
}

// The IPTV group shown, as a pill over the channels' names: Y or a tap lists the groups.
static void drawGroupPill(const char *group)
{
    uiDrawGroupPill(MARGIN - 4, TIMES_Y - 2, CHANNEL_W + 4, group);
}

// L: the server's recordings, as a pill over the channels' names.
static void drawRecordingsPill(void)
{
    int x = MARGIN - 4, y = TIMES_Y - 2, w = CHANNEL_W + 4;
    uiDrawButton(x, y + 13.0f, "L", COLOR_SURFACE_HI, COLOR_DIM);
    int bx = x + uiButtonWidth("L") + 8, pill_w = w - (bx - x);
    gfxFillRoundRect(bx, y, pill_w, 26, 13, COLOR_SURFACE_HI);
    gfxFillCircle(bx + 14, y + 13, 5, COLOR_ERROR);
    fontDrawClipped(FONT_BOLD, 15, bx + 26, y + 4, pill_w - 36, T("Recordings"), COLOR_TEXT);
    uiLibraryAddHit(x - 8, y - 8, w + 16, 42, LIBHIT_DVR_RECORDINGS, 0, 0);
}

static int activeList;
static const char *liveSummary;
void uiLiveList(int list,const char *summary) { activeList=list; liveSummary=summary; }

static void drawNavigator(const LibView *v,const LiveGuide *guide,int favorite)
{
    static const char *lists[]={"All channels","Favorites","Recent","New channels","Most watched","News","Sports","Kids"};
    int current=v->live.cursor;
    if (current<0 || current>=guide->count) return;
    const LiveChannel *c=&guide->channels[current];
    uiLibraryAddHit(380,78,598,36,LIBHIT_LIVE_MODE,0,0);
    fontDraw(FONT_BOLD,15,380,86,"Left   Lists      •      Right   Guide      •      Right stick   A–Z / Page",COLOR_DIM);
    gfxFillRoundRect(30,123,207,512,16,COLOR_SURFACE);
    fontDraw(FONT_BOLD,14,49,145,"QUICK LISTS",COLOR_ACCENT);
    for(int i=0;i<LIVE_LIST_COUNT;i++) {
        int y=180+i*54;
        if (i==activeList) gfxFillRoundRect(40,y,187,46,10,COLOR_SURFACE_HI);
        fontDrawClipped(FONT_BOLD,17,52,y+12,168,lists[i],i==activeList?COLOR_ACCENT:COLOR_DIM);
        uiLibraryAddHit(40,y,187,46,LIBHIT_LIVE_SHORTCUT,i,0);
    }
    int first=current>3?current-3:0;
    if (first+7>guide->count) first=guide->count>7?guide->count-7:0;
    for(int i=first;i<guide->count && i<first+7;i++) {
        int y=123+74*(i-first);
        const LiveChannel *row=&guide->channels[i];
        bool on=i==current;
        gfxFillRoundRect(249,y,457,68,11,on?COLOR_ACCENT:COLOR_SURFACE);
        if(on) gfxFillRoundRect(252,y+3,451,62,9,COLOR_SURFACE_HI);
        const uint32_t *logo=channelCard(row->name);
        if (!logo && row->logo) logo=thumbGet(row->logo,0);
        if (logo) uiLibDrawPicture(logo,259,y+7,96,54,6);
        else fontDrawCentered(FONT_BOLD,18,305,y+34,row->number,COLOR_DIM);
        fontDrawClipped(FONT_BOLD,17,366,y+10,327,row->name,on?COLOR_ACCENT:COLOR_TEXT);
        fontDrawClipped(FONT_REGULAR,15,366,y+37,327,*row->now.title?row->now.title:"Schedule unavailable",COLOR_DIM);
        uiLibraryAddHit(249,y,457,68,LIBHIT_LIVE_ROW,i,0);
    }
    gfxFillRoundRect(720,123,528,512,16,COLOR_SURFACE);
    gfxFillRoundRect(730,133,508,286,12,COLOR_BG);
    if(previewPixels) {
        gfxImageChanged(previewPixels);
        uiLibDrawImage(previewPixels,320,180,730,133,508,286,12);
    } else {
        const uint32_t *logo=channelCard(c->name);
        if(!logo && c->logo) logo=thumbGet(c->logo,0);
        if(logo) uiLibDrawPicture(logo,824,172,320,180,10);
        fontDrawCentered(FONT_REGULAR,16,984,385,previewLabel?previewLabel:"Channel preview",COLOR_DIM);
    }
    uiLibraryAddHit(730,133,508,286,LIBHIT_PREVIEW_PLAY,0,0);
    fontDrawClipped(FONT_BOLD,21,742,432,478,c->name,COLOR_TEXT);
    fontDraw(FONT_BOLD,14,742,473,"NOW",COLOR_ACCENT);
    fontDrawClipped(FONT_BOLD,17,810,470,410,*c->now.title?c->now.title:"Live broadcast",COLOR_TEXT);
    if(c->now.end>c->now.start) {
        double done=difftime(time(NULL),c->now.start)/(c->now.end-c->now.start);
        gfxFillRect(742,502,480,3,COLOR_TRACK);
        if(done>0) gfxFillRect(742,502,(int)(480*(done>1?1:done)),3,COLOR_ACCENT);
    }
    fontDraw(FONT_BOLD,14,742,523,"NEXT",COLOR_DIM);
    fontDrawClipped(FONT_REGULAR,16,810,521,410,*c->next.title?c->next.title:"Schedule unavailable",COLOR_DIM);
    if(liveSummary && *liveSummary) fontDrawClipped(FONT_REGULAR,14,742,548,480,liveSummary,COLOR_DIM);
    char position[64];
    snprintf(position,sizeof(position),"A   Watch     %d / %d",current+1,guide->count);
    fontDraw(FONT_BOLD,17,742,581,position,COLOR_ACCENT);
    drawFavoritePill(1226,574,favorite==1);
}

void uiDrawLiveTab(const LibView *v, const LiveGuide *guide, int64_t now_s, int64_t utc_offset_s, bool clock_24h,
                   bool loading, const char *group, bool iptv, int favorite, bool dvr)
{
    if (group)
        drawGroupPill(group);
    else if (dvr)
        drawRecordingsPill();
    if (guide->count == 0) {
        if (iptv && !loading) fontDraw(FONT_BOLD,16,410,420,"Left   Next list       •       B   Clear filters",COLOR_ACCENT);
        if (loading)
            drawCentered(T("Reading the guide..."), T("The channels come in a moment."));
        else if (iptv)
            drawCentered(T("No channels in this group"), T("Press Y to choose another group."));
        else
            drawCentered(T("No channels"), T("Live TV comes from your Jellyfin server, or an IPTV list (Settings > IPTV)."));
        return;
    }
    if (iptv && !v->timeline) { drawNavigator(v,guide,favorite); return; }
    const Scroll *s = &v->live;
    int64_t at = v->live_at > now_s ? v->live_at : now_s;
    GuideTime t = {now_s, liveGridStart(now_s, v->live_at, utc_offset_s), utc_offset_s, clock_24h, false};
    int64_t view_to = t.from + LIVE_GRID_SPAN_S, last = now_s + LIVE_GUIDE_DAY_S;
    t.reading = guide->to && (guide->from > (t.from > now_s ? t.from : now_s) || guide->to < (view_to < last ? view_to : last));
    int rows = guide->count - s->first < LIBVIEW_LIVE_ROWS ? guide->count - s->first : LIBVIEW_LIVE_ROWS;
    // Dusk backdrop behind the cards; the header, hitboxes and guide retain
    // their existing layout and timing semantics.
    gfxGradientV(MARGIN - 16, ROWS_Y, GFX_WIDTH - 2 * (MARGIN - 16),
                 LIBVIEW_LIVE_ROWS * LIVE_ROW_H, COLOR_SURFACE, COLOR_BG);
    drawTimes(&t, rows);
    // Between rows, a finger left it: a row more, cut to the guide's place.
    int top = ROWS_Y, bottom = ROWS_Y + LIBVIEW_LIVE_ROWS * LIVE_ROW_H;
    gfxSetClip(0, top, GFX_WIDTH, bottom - top);
    uiLibraryClipHits(top, bottom);
    for (int i = s->first; i < guide->count && i <= s->first + rows; i++) {
        const LiveChannel *c = &guide->channels[i];
        int y = ROWS_Y + (i - s->first) * LIVE_ROW_H - s->offset;
        bool focused = i == s->cursor;
        drawChannel(c, i, y, focused);
        drawPrograms(c, i, y, focused ? liveProgramAt(c, at) : -1, &t);
    }
    uiLibraryClipHits(0, GFX_HEIGHT);
    gfxResetClip();
    drawNowLine(&t, rows);
    if (iptv) uiLibraryAddHit(MARGIN,STRIP_Y-40,480,36,LIBHIT_LIVE_MODE,0,0);
    if (iptv) fontDraw(FONT_BOLD,15,MARGIN,STRIP_Y-31,"Left at Now   •   Return to channel preview",COLOR_DIM);
    if (s->cursor >= 0 && s->cursor < guide->count) {
        const LiveChannel *c = &guide->channels[s->cursor];
        drawStrip(c, liveProgramAt(c, at), &t, favorite, dvr);
    }
}

#define GROUP_ROW_H 52
#define GROUPS_Y (UI_TAB_BAR_H + 56)
#define GROUP_ROWS UI_GROUP_ROWS
_Static_assert(GROUPS_Y + UI_GROUP_ROWS * GROUP_ROW_H <= UI_FOOTER_Y - 8, "the groups' rows fit");

void uiDrawLiveGroups(const IptvList *list, int cursor, int chosen, int active)
{
    uiDrawGroupList(T("Groups"), T("All channels"), list->count, list->groups, list->group_count, cursor, chosen, false);
    const char *names[LIVE_LIST_COUNT] = {"All","Favorites","Recent","New channels","Most watched","News","Sports","Kids"};
    for (int i = 0; i < LIVE_LIST_COUNT; i++) {
        int x = 176+i*118, y = UI_TAB_BAR_H+18;
        gfxFillRoundRect(x,y,113,34,12,i == active ? COLOR_ACCENT : COLOR_SURFACE_HI);
        fontDrawCentered(FONT_BOLD,14,x+56,y+17,names[i],i == active ? COLOR_BG : COLOR_TEXT);
        uiLibraryAddHit(x,y,113,34,LIBHIT_LIVE_SHORTCUT,i,0);
    }
}

static void genreSymbol(const char *name,int x,int y,const char *mark)
{
    Color ink=COLOR_TEXT;
    if(!strcmp(name,"Action") || !strcmp(name,"Adventure")) {
        gfxLine(x+4,y-13,x-7,y+1,4,ink);
        gfxLine(x-7,y+1,x+6,y-1,4,ink);
        gfxLine(x+6,y-1,x-3,y+13,4,ink);
    } else if(!strcmp(name,"Comedy") || !strcmp(name,"Kids") || !strcmp(name,"Animation")) {
        gfxFillCircle(x-6,y-5,3,ink); gfxFillCircle(x+6,y-5,3,ink);
        gfxLine(x-10,y+3,x-4,y+9,3,ink); gfxLine(x-4,y+9,x+4,y+9,3,ink);
        gfxLine(x+4,y+9,x+10,y+3,3,ink);
    } else if(!strcmp(name,"Romance")) {
        gfxFillCircle(x-5,y-4,7,ink); gfxFillCircle(x+5,y-4,7,ink);
        for(int j=0;j<11;j++) gfxFillRect(x-10+j,y+j,21-j*2,1,ink);
    } else if(!strcmp(name,"Crime") || !strcmp(name,"Thriller")) {
        gfxFillCircle(x-3,y-3,9,ink); gfxFillCircle(x-3,y-3,6,COLOR_BG);
        gfxLine(x+3,y+3,x+12,y+12,4,ink);
    } else if(!strcmp(name,"Science Fiction")) {
        gfxFillCircle(x,y,9,ink); gfxLine(x-15,y+6,x+15,y-6,3,COLOR_ACCENT);
    } else if(!strcmp(name,"Drama") || !strcmp(name,"Horror") || !strcmp(name,"Documentaries")) {
        gfxFillRoundRect(x-12,y-9,24,18,4,ink);
        gfxFillCircle(x,y,6,COLOR_BG); gfxFillCircle(x,y,3,COLOR_ACCENT);
    } else fontDrawCentered(FONT_BOLD,16,x,y,mark,ink);
}

void uiDrawGroupList(const char *title, const char *all, int all_count, const IptvGroup *groups, int count,
                     int cursor, int chosen, bool tiles)
{
    int x = MARGIN - 12, w = GFX_WIDTH - 2 * x, top = UI_TAB_BAR_H + 8;
    gfxFillRoundRect(x, top, w, UI_FOOTER_Y - 8 - top, 14, COLOR_SURFACE);
    uiLibraryAddHit(x, top, w, UI_FOOTER_Y - 8 - top, LIBHIT_PANEL, 0, 0);
    // "< Groups": back to the guide.
    int bx = MARGIN + 4, by = top + 14;
    gfxLine(bx + 8, by + 4, bx, by + 13, 3, COLOR_TEXT);
    gfxLine(bx, by + 13, bx + 8, by + 22, 3, COLOR_TEXT);
    int tw = fontDraw(FONT_BOLD, 20, bx + 20, by + 2, title, COLOR_TEXT);
    uiLibraryAddHit(x, top, tw + 60, 50, LIBHIT_LIVE_GROUPS, 0, 0);
    char counter[64];
    snprintf(counter, sizeof(counter), "%d / %d", cursor+1, count+1);
    fontDrawCentered(FONT_BOLD, 16, x+w-80, by+13, counter, COLOR_ACCENT);
    if (tiles) {
        int first = cursor / UI_CATEGORY_PAGE * UI_CATEGORY_PAGE;
        int pitch = (w - 24) / UI_CATEGORY_COLS;
        fontDrawCentered(FONT_BOLD, 16, x+w/2, by+13, "L / R   Page     •     A   Select     •     B   Back", COLOR_DIM);
        for (int r = first; r <= count && r < first + UI_CATEGORY_PAGE; r++) {
            int left = x + 12 + (r-first)%UI_CATEGORY_COLS*pitch;
            int y = GROUPS_Y + (r-first)/UI_CATEGORY_COLS*65;
            bool focus = r == cursor;
            const char *name = r ? groups[r-1].name : all;
            const uint32_t *icon = r ? serviceIcon(name) : NULL;
            gfxFillRoundRect(left, y, pitch-8, 59, 12, focus ? COLOR_ACCENT : COLOR_SURFACE_HI);
            if (focus) gfxFillRoundRect(left+3, y+3, pitch-14, 53, 9, COLOR_BG);
            if (icon) uiLibDrawImage(icon, 256, 256, left+9, y+8, 42, 42, 9);
            else {
                gfxFillRoundRect(left+9, y+8, 42, 42, 9, COLOR_TRACK);
                char mark[4]="All";
                if(r && isalpha((unsigned char)name[0])) {
                    mark[0]=toupper((unsigned char)name[0]);
                    mark[1]=isalpha((unsigned char)name[1])?toupper((unsigned char)name[1]):0;
                    mark[2]=0;
                } else if(r) strcpy(mark,"TV");
                Color a,b;
                uiLibCardColors(name,&a,&b);
                gfxFillRoundRect(left+9,y+8,42,42,9,b);
                genreSymbol(name,left+30,y+29,mark);
            }
            fontDrawClipped(FONT_BOLD, 17, left+61, y+9, pitch-83, name, r == chosen ? COLOR_ACCENT : COLOR_TEXT);
            char info[48];
            snprintf(info, sizeof(info), "%d titles%s", r ? groups[r-1].count : all_count, r == chosen ? "   •   Selected" : "");
            fontDraw(FONT_REGULAR, 14, left+61, y+32, info, COLOR_DIM);
            uiLibraryAddHit(left, y, pitch-8, 59, LIBHIT_LIVE_GROUP_ROW, r, 0);
        }
        return;
    }
    int rows = count + 1;
    int first = cursor - GROUP_ROWS / 2;
    first = first > rows - GROUP_ROWS ? rows - GROUP_ROWS : first;
    first = first < 0 ? 0 : first;
    for (int r = first; r < rows && r < first + GROUP_ROWS; r++) {
        int y = GROUPS_Y + (r - first) * GROUP_ROW_H;
        if (r == cursor) {
            gfxFillRoundRect(x + 12, y + 2, w - 24, GROUP_ROW_H - 4, 10, COLOR_SURFACE_HI);
            gfxFillRect(x + 12, y + 12, 3, GROUP_ROW_H - 24, COLOR_ACCENT);
        }
        char number[32];
        snprintf(number, sizeof(number), "%d", r == 0 ? all_count : groups[r - 1].count);
        const char *name = r == 0 ? all : groups[r - 1].name;
        bool on = r == chosen;
        const uint32_t *brand = r ? serviceIcon(name) : NULL;
        if (brand) uiLibDrawImage(brand, 256, 256, MARGIN + 14, y + 5, 42, 42, 10);
        else {
            gfxFillRoundRect(MARGIN + 14, y + 5, 42, 42, 10, COLOR_TRACK);
            for (int k=0;k<4;k++)
                gfxFillRoundRect(MARGIN + 25 + k%2*12, y + 16 + k/2*12, 8, 8, 2, on ? COLOR_ACCENT : COLOR_DIM);
        }
        fontDrawClipped(on ? FONT_BOLD : FONT_REGULAR, 19, MARGIN + 74, y + 14, w - 220, name,
                        on ? COLOR_ACCENT : COLOR_TEXT);
        int cw = fontTextWidth(FONT_REGULAR, 16, number);
        fontDraw(FONT_REGULAR, 16, x + w - 40 - cw, y + 16, number, COLOR_FAINT);
        uiLibraryAddHit(x + 12, y, w - 24, GROUP_ROW_H, LIBHIT_LIVE_GROUP_ROW, r, 0);
    }
}

#define CHOICES_W 620
#define CHOICE_ROW_H 56
#define CHOICES_TOP_H 92

void uiDrawLiveChoices(const char *title, const char *line, const char *const *labels, int count, int cursor)
{
    uiLibraryAddHit(0, 0, GFX_WIDTH, GFX_HEIGHT, LIBHIT_CLOSE, 0, 0);  // Outside it: back to the guide.
    gfxBlendRect(0, UI_TAB_BAR_H, GFX_WIDTH, UI_FOOTER_Y - UI_TAB_BAR_H, COLOR_BG, 170);
    int h = CHOICES_TOP_H + count * CHOICE_ROW_H + 16, x = (GFX_WIDTH - CHOICES_W) / 2;
    int y = (UI_TAB_BAR_H + UI_FOOTER_Y - h) / 2;
    gfxFillRoundRect(x - 2, y - 2, CHOICES_W + 4, h + 4, 16, COLOR_SURFACE_HI);  // An edge against the guide.
    gfxFillRoundRect(x, y, CHOICES_W, h, 14, COLOR_SURFACE);
    uiLibraryAddHit(x, y, CHOICES_W, h, LIBHIT_PANEL, 0, 0);
    gfxFillCircle(x + 30, y + 32, 7, COLOR_ERROR);
    fontDrawClipped(FONT_BOLD, 22, x + 48, y + 18, CHOICES_W - 72, title, COLOR_TEXT);
    fontDrawClipped(FONT_REGULAR, 16, x + 24, y + 54, CHOICES_W - 48, line, COLOR_DIM);
    for (int i = 0; i < count; i++) {
        int ry = y + CHOICES_TOP_H + i * CHOICE_ROW_H;
        if (i == cursor) {
            gfxFillRoundRect(x + 12, ry + 2, CHOICES_W - 24, CHOICE_ROW_H - 4, 10, COLOR_SURFACE_HI);
            gfxFillRect(x + 12, ry + 14, 3, CHOICE_ROW_H - 28, COLOR_ACCENT);
        }
        fontDrawMiddle(i == cursor ? FONT_BOLD : FONT_REGULAR, 19, x + 32, ry + CHOICE_ROW_H / 2.0f, labels[i],
                       COLOR_TEXT);
        uiLibraryAddHit(x + 12, ry, CHOICES_W - 24, CHOICE_ROW_H, LIBHIT_LIVE_CHOICE, i, 0);
    }
}

void uiDrawRecordingsTop(const char *title, const char *summary)
{
    int bx = MARGIN + 4, by = UI_TAB_BAR_H + 14;
    gfxLine(bx + 8, by + 4, bx, by + 13, 3, COLOR_TEXT);
    gfxLine(bx, by + 13, bx + 8, by + 22, 3, COLOR_TEXT);
    int tw = fontDraw(FONT_BOLD, 20, bx + 20, by + 2, title, COLOR_TEXT);
    uiLibraryAddHit(MARGIN - 12, UI_TAB_BAR_H + 4, tw + 60, 44, LIBHIT_CLOSE, 0, 0);
    int right = GFX_WIDTH - MARGIN, sw = fontTextWidth(FONT_REGULAR, 16, summary);
    int room = right - (bx + 20 + tw + 40);
    if (sw > room)
        sw = room;
    if (sw > 0)
        fontDrawClipped(FONT_REGULAR, 16, right - sw, by + 4, sw, summary, COLOR_DIM);
}

void uiDrawLiveFilters(const LiveFilter *f, int count, bool active)
{
    static const char *const quality[] = {"Any", "SD", "HD", "Full HD", "4K / UHD"};
    static const char *const lists[] = {"All channels", "Favorites", "Recently watched", "Recently added", "Most watched", "News", "Sports", "Kids"};
    int x = GFX_WIDTH - MARGIN - 134;
    char summary[80];
    snprintf(summary, sizeof(summary), "%s  /  %d", (const char *[]) {active ? "Filtered" : "Filters","Fav","Recent","New","Most","News","Sports","Kids"}[f->list], count);
    gfxFillRoundRect(x, TIMES_Y - 2, 134, 28, 14, active ? COLOR_ACCENT : COLOR_SURFACE_HI);
    fontDrawCentered(FONT_BOLD, 14, x + 67, TIMES_Y + 12, summary, active ? COLOR_BG : COLOR_TEXT);
    uiLibraryAddHit(x, TIMES_Y - 6, 134, 36, LIBHIT_SEARCH_BOX, 0, 0);
    if (active && !count) {
        gfxFillRect(0, ROWS_Y, GFX_WIDTH, UI_FOOTER_Y - ROWS_Y, COLOR_BG);
        const char *tip = f->list == LIVE_ADDED ? "No provider timestamps here. Press B to clear filters." :
                          f->list == LIVE_MOST ? "Watch channels to build your rankings. Press B to clear filters." :
                          f->list == LIVE_FAVORITES ? "Press B to clear filters, then R on a channel to save it." :
                          f->list == LIVE_RECENT ? "Press B to clear filters, then watch a channel to add it." :
                          "Press L to edit your filters or B to clear them.";
        drawCentered("No matching channels in this group", tip);
    }
    if (!f->open) return;
    const char *labels[] = {"Channel or number", "Program in guide", "Country", "Language",
                            "Advertised quality", "Channel list", "Live preview", "Clear all filters", "Show results"};
    const char *values[] = {f->channel, f->programme, f->country, f->language, quality[f->quality], lists[f->list], f->preview_off ? "Off" : "On"};
    int w = 720, left = (GFX_WIDTH - w) / 2, top = 82;
    uiLibraryAddHit(0, 0, GFX_WIDTH, GFX_HEIGHT, LIBHIT_CLOSE, 0, 0);
    gfxBlendRect(0, UI_TAB_BAR_H, GFX_WIDTH, UI_FOOTER_Y - UI_TAB_BAR_H, COLOR_BG, 205);
    gfxFillRoundRect(left, top, w, 562, 22, COLOR_SURFACE);
    uiLibraryAddHit(left, top, w, 562, LIBHIT_PANEL, 0, 0);
    fontDraw(FONT_BOLD, 26, left + 30, top + 22, "Live TV filters", COLOR_TEXT);
    snprintf(summary, sizeof(summary), "%d channel%s", count, count == 1 ? "" : "s");
    fontDrawCentered(FONT_BOLD, 17, left + w - 110, top + 39, summary, COLOR_ACCENT);
    fontDraw(FONT_REGULAR, 16, left + 30, top + 61, "Country, language and quality depend on provider labels.", COLOR_DIM);
    for (int i = 0; i < LIVE_FIND_ROWS; i++) {
        int y = top + 91 + i * 51;
        bool selected = f->cursor == i;
        if (selected) {
            gfxFillRoundRect(left + 14, y, w - 28, 48, 11, COLOR_SURFACE_HI);
            gfxFillRect(left + 14, y + 11, 4, 30, COLOR_ACCENT);
        }
        fontDrawMiddle(FONT_BOLD, 19, left + 32, y + 26, labels[i], selected ? COLOR_ACCENT : COLOR_TEXT);
        if (i <= LIVE_FIND_PREVIEW) {
            const char *value = values[i][0] ? values[i] : "Any";
            fontDrawClipped(FONT_REGULAR, 18, left + 290, y + 14, w - 330, value, COLOR_DIM);
        }
        uiLibraryAddHit(left + 14, y, w - 28, 48, LIBHIT_LIVE_CHOICE, i, 0);
    }
}
