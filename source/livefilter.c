// IPTV search and advertised-quality filters inspired by ProsperoTV's Live TV browser.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "livefilter.h"

#include <ctype.h>
#include <string.h>
#include <strings.h>

#include "util.h"

// The home rows already resolve saved names to current provider indexes.
int liveListRow(const IptvHome *home, LiveList list)
{
    if (list != LIVE_FAVORITES && list != LIVE_RECENT) return -1;
    IptvRowKind kind = list == LIVE_FAVORITES ? IPTVROW_FAVORITES : IPTVROW_RECENT;
    for (int i = 0; i < home->count; i++)
        if (home->rows[i].kind == kind) return i;
    return -1;
}

bool liveFilterActive(const LiveFilter *f)
{
    return f->list != LIVE_ALL || f->channel[0] || f->programme[0] || f->country[0] || f->language[0] || f->quality != LIVE_QUALITY_ANY;
}

// Simple case folding for common guide alphabets without depending on the
// console's locale. Other UTF-8 text remains searchable verbatim.
static unsigned fold(const char **s)
{
    unsigned c = utilNextCodePoint(s);
    if ((c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7) ||
        (c >= 0x391 && c <= 0x3ab && c != 0x3a2) || (c >= 0x410 && c <= 0x42f))
        return c + 32;
    return c == 0x401 ? 0x451 : c;
}

static bool contains(const char *text, const char *query)
{
    if (!*query) return true;
    unsigned first = fold(&query);
    while (*text) {
        if (fold(&text) != first) continue;
        const char *p = text, *q = query;
        while (*q && *p) {
            unsigned a = fold(&p), b = fold(&q);
            if (a != b) break;
            if (!*q) return true;
        }
        if (!*query) return true;
    }
    return false;
}

// Match a complete country/language value, including multi-word names.
// "US" must not match "RUS" and "English" may be one of several languages.
static bool valueMatches(const char *field, const char *wanted)
{
    if (!*wanted) return true;
    while (*field) {
        const char *end = field + strcspn(field, ",;|/");
        const char *s = field;
        field = *end ? end + 1 : end;
        while (s < end && isspace((unsigned char)*s)) s++;
        while (end > s && isspace((unsigned char)end[-1])) end--;
        const char *q = wanted;
        while (s < end && *q) {
            if (fold(&s) != fold(&q)) { q = NULL; break; }
        }
        if (q && !*q && s == end) return true;
    }
    return false;
}

static bool token(const char *s, size_t n, const char *word)
{
    return n == strlen(word) && !strncasecmp(s, word, n);
}

LiveQuality liveAdvertisedQuality(const char *label)
{
    LiveQuality best = LIVE_QUALITY_ANY;
    bool full = false, ultra = false;
    for (const char *p = label; p && *p;) {
        if (!isalnum((unsigned char)*p)) { ++p; continue; }
        const char *s = p;
        while (isalnum((unsigned char)*p)) ++p;
        size_t n = (size_t)(p - s);
        if (token(s,n,"4K") || token(s,n,"UHD") || token(s,n,"2160p") || token(s,n,"3840x2160") ||
            (ultra && token(s,n,"HD")))
            return LIVE_QUALITY_UHD;
        if (token(s,n,"FHD") || token(s,n,"1080p") || token(s,n,"1080i") || token(s,n,"1920x1080") ||
            (full && token(s,n,"HD")))
            best = LIVE_QUALITY_FHD;
        else if (best < LIVE_QUALITY_HD && (token(s,n,"HD") || token(s,n,"720p") || token(s,n,"1280x720")))
            best = LIVE_QUALITY_HD;
        else if (!best && (token(s,n,"SD") || token(s,n,"576p") || token(s,n,"480p") ||
                           token(s,n,"360p") || token(s,n,"240p")))
            best = LIVE_QUALITY_SD;
        full = token(s,n,"full");
        ultra = token(s,n,"ultra");
    }
    return best;
}

bool liveFilterChannel(const LiveFilter *f, const IptvChannel *c, const char *group)
{
    static const char *const tags[3][14] = {
        {"news","noticias","cnn","msnbc","cnbc","al jazeera","france 24","euronews","telediario"},
        {"sport","deporte","espn","nba","nfl","mlb","nhl","tennis","soccer","fútbol","football","dazn","futbol"},
        {"kids","junior","cartoon","nickelodeon","nick jr","disney channel","children","infantil","niños","baby tv"}
    };
    if (f->list >= LIVE_NEWS && f->list <= LIVE_KIDS) {
        const char *const *words = tags[f->list-LIVE_NEWS];
        bool found = false;
        for (int i = 0; words[i]; i++)
            if (contains(c->name, words[i]) || (group && contains(group, words[i]))) { found = true; break; }
        if (!found) return false;
    }
    if (f->list == LIVE_ADDED && c->added <= 0) return false;
    if (!contains(c->name, f->channel) && !contains(c->number, f->channel)) return false;
    if (!valueMatches(c->country, f->country) || !valueMatches(c->language, f->language)) return false;
    if (!f->quality) return true;
    LiveQuality q = liveAdvertisedQuality(c->name);
    if (!q) q=liveAdvertisedQuality(c->qualityLabel);
    return (q ? q : liveAdvertisedQuality(group)) == f->quality;
}

bool liveFilterProgramme(const LiveFilter *f, const LiveProgram *p, int64_t now_s)
{
    return p->end > now_s && contains(p->title, f->programme);
}

int64_t liveFilterFocus(const LiveChannel *c, int64_t now_s)
{
    for (int i = 0; i < c->program_count; ++i) {
        const LiveProgram *p = &c->programs[i];
        if ((p->marks & LIVE_TITLE_MATCH) && p->end > now_s)
            return p->start > now_s ? p->start : 0;
    }
    return 0;
}

// Skip common provider decorations such as "[US] CNN" and "UK | BBC".
int liveInitial(const char *name)
{
    const char *p = name + strspn(name, " \t|*.-");
    if (*p == '[') {
        const char *end = strchr(p, ']');
        if (end && end[1]) p = end + 1;
    }
    p += strspn(p, " \t|*.-");
    size_t n = strspn(p, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
    if (n == 2 || n == 3) {
        const char *after = p + n;
        after += strspn(after, " \t");
        if (*after == '|' || *after == ':') p = after + strspn(after, " \t|:");
    }
    int ch = toupper((unsigned char)*p);
    return ch >= 'A' && ch <= 'Z' ? 1 + ch - 'A' : 0;
}

int liveFilterJump(const LiveGuide *guide, int cursor, int direction)
{
    if (guide->count <= 0) return -1;
    if (cursor < 0 || cursor >= guide->count) cursor = 0;
    if (!direction) return cursor;
    int current = liveInitial(guide->channels[cursor].name), best = 27, result = cursor;
    for (int i = 0; i < guide->count; ++i) {
        int delta = liveInitial(guide->channels[i].name) - current;
        int distance = (27 + (direction > 0 ? delta : -delta)) % 27;
        if (distance && distance < best) {
            result = i;
            if ((best = distance) == 1) break;
        }
    }
    return result;
}

void liveIndexLetters(LiveGuide *guide)
{
    memset(guide->initials, 0, sizeof(guide->initials));
    for (int i=0; i<guide->count; i++) {
        int letter=liveInitial(guide->channels[i].name);
        if (!guide->initials[letter]) guide->initials[letter]=i+1;
    }
}
