// The IPTV list's Showcase rows: its channels' (Recently watched, Favorite
// channels, one a group), then an Xtream account's Films, Series and one row
// a film category, the newest first.
#include "home.h"
#include "sports.h"

#include <stdio.h>
#include <string.h>

static HomeRow *startRow(Home *home, HomeRowKind kind)
{
    if (home->count >= HOME_ROWS_MAX)
        return NULL;
    HomeRow *row = &home->rows[home->count];
    memset(row, 0, sizeof(*row));
    row->kind = kind;
    return row;
}

static void endRow(Home *home, const HomeRow *row)
{
    if (row && row->count > 0)
        home->count++;
}

static void addChannels(Home *home, const IptvHome *channels, const IptvList *list)
{
    for (int r = 0; r < channels->count; r++) {
        const IptvHomeRow *from = &channels->rows[r];
        HomeRowKind kind = from->kind == IPTVROW_RECENT      ? HOME_CHANNELS_RECENT
                           : from->kind == IPTVROW_FAVORITES ? HOME_CHANNELS_FAVORITES
                                                              : HOME_CHANNELS;
        HomeRow *row = startRow(home, kind);
        if (!row)
            return;
        row->channels = true;
        if (kind == HOME_CHANNELS && from->group >= 0 && from->group < list->group_count)
            snprintf(row->genre, sizeof(row->genre), "%s", list->groups[from->group].name);
        for (int c = 0; c < from->count && row->count < HOME_ROW_ITEMS; c++) {
            int channel = iptvHomeChannel(channels, r, c);
            if (channel >= 0 && channel < list->count)
                row->items[row->count++] = (LibraryRef){false, channel};
        }
        endRow(home, row);
    }
}

// The newest films (shows false) or series, of one category (group, -1 for any).
static void addRecent(Home *home, const Library *lib, HomeRowKind kind, bool shows, int group)
{
    HomeRow *row = startRow(home, kind);
    if (!row)
        return;
    for (size_t i = 0; i < lib->recent_count && row->count < HOME_ROW_MAX; i++) {
        LibraryRef ref = lib->recent[i];
        if (ref.is_show != shows)
            continue;
        int of = shows ? lib->shows[ref.index].group : lib->items[ref.index].group;
        if (group < 0 || of == group)
            row->items[row->count++] = ref;
    }
    endRow(home, row);
}

void homeComputeIptv(Home *home, const IptvHome *channels, const IptvList *list, const Library *lib,
                     const IptvGroup *film_groups, int film_group_count)
{
    memset(home, 0, sizeof(*home));
    addChannels(home, channels, list);
    addRecent(home, lib, HOME_FILMS, false, -1);
    addRecent(home, lib, HOME_SERIES, true, -1);
    for (int g = 0; g < film_group_count; g++) {
        size_t before = (size_t)home->count;
        addRecent(home, lib, HOME_CATEGORY, false, g);
        if ((size_t)home->count > before)
            snprintf(home->rows[before].genre, sizeof(home->rows[before].genre), "%s", film_groups[g].name);
    }
}

int homeFindRow(const Home *home, const HomeRow *row)
{
    for (int r = 0; r < home->count; r++)
        if (home->rows[r].kind == row->kind && home->rows[r].channels == row->channels &&
            !strcmp(home->rows[r].genre, row->genre))
            return r;
    return -1;
}

// Prefer recent shows from distinct provider categories, then fill remaining
// places in recency order. Avoid repeating a series already in Continue watching.
static void seriesPicks(HomeRow *row, const Library *lib, const HomeRow *ongoing)
{
    row->count = 0;
    for (int pass = 0; pass < 2 && row->count < HOME_ROW_MAX; pass++) {
        for (size_t i = 0; i < lib->recent_count && row->count < HOME_ROW_MAX; i++) {
            LibraryRef ref = lib->recent[i];
            if (!ref.is_show) continue;
            bool skip = false;
            for (int j = 0; j < ongoing->count; j++)
                if (lib->items[ongoing->items[j].index].show == ref.index) skip = true;
            for (int j = 0; j < row->count; j++) {
                int other = row->items[j].index;
                if (other == ref.index || (!pass && lib->shows[other].group == lib->shows[ref.index].group))
                    skip = true;
            }
            if (!skip) row->items[row->count++] = ref;
        }
    }
}

void homeIptvHighlights(Home *home, const Library *lib, const ResumeList *resume, const Watched *watched)
{
    if (!lib->count) return;
    HomeRow ongoing;
    homeContinueRow(&ongoing, lib, resume, watched && watched->count ? watched : NULL);
    int first = 0;
    if (ongoing.count && home->count < HOME_ROWS_MAX) {
        memmove(home->rows + 1, home->rows, home->count * sizeof(HomeRow));
        home->rows[0] = ongoing;
        home->count++;
        first++;
    }
    for (int r = first; r < home->count; r++) {
        HomeRow row = home->rows[r];
        if (row.kind != HOME_FILMS && row.kind != HOME_SERIES) continue;
        if (row.kind == HOME_SERIES) {
            seriesPicks(&row, lib, &ongoing);
            if (!row.count) {
                memmove(home->rows + r, home->rows + r + 1, (home->count - r - 1) * sizeof(HomeRow));
                home->count--;
                r--;
                continue;
            }
        }
        snprintf(row.genre, sizeof(row.genre), "%s", row.kind == HOME_FILMS ? "Recently added movies" : "Series picks");
        memmove(home->rows + first + 1, home->rows + first, (r - first) * sizeof(HomeRow));
        home->rows[first++] = row;
    }
}

#include <ctype.h>
#include <stdlib.h>
#include <strings.h>

static bool containsText(const char *text, const char *part)
{
    size_t n = strlen(part);
    for (; *text; text++)
        if (!strncasecmp(text, part, n)) return true;
    return false;
}

bool homeGameNow(const char *title, const char *channel, int64_t start, int64_t end, int64_t now)
{
    if (start > now || now >= end || !title || !*title) return false;
    const char *skip[] = {"replay","highlights","classic","preview","pregame","postgame","pre-game",
                          "post-game","recap","repetición","resumen","encore","documentary","news"};
    for (size_t i = 0; i < sizeof(skip)/sizeof(*skip); i++)
        if (containsText(title, skip[i])) return false;
    const char *sports[] = {"sport","espn","nba","mlb","nfl","nhl","football","soccer","fútbol",
                            "baseball","basketball","tennis","hockey","uefa","liga ","premier league",
                            "world cup","ufc","cricket","rugby","formula 1","nascar","mundial","fifa"};
    bool event = containsText(title," vs ") || containsText(title," vs.") ||
                 containsText(title," at ") || containsText(title," v ") || containsText(title," @ ") ||
                 containsText(title," - ") || containsText(title,"live") || containsText(title,"en vivo");
    if (sportType(title,channel,NULL) && (event || providerEvent(title) ||
        containsText(title,"fight night") || containsText(title,"main card") ||
        containsText(title,"prelims") || containsText(title,"championship bout"))) return true;
    if (!event) return false;
    for (size_t i = 0; i < sizeof(sports)/sizeof(*sports); i++)
        if (containsText(title,sports[i]) || containsText(channel,sports[i])) return true;
    return false;
}

static int comparePaths(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

void homeDiscover(Home *home, Discovery *data, const Library *lib, const Watched *watched)
{
    memset(home, 0, sizeof(*home));
    HomeRow *picks = home->rows, *movies = picks+1, *series = picks+2, *top = picks+3;
    picks->catalog = data->recommended;
    movies->catalog = data->movies;
    series->catalog = data->series;
    top->catalog = data->watched;
    const char *labels[] = {"Recommended", "New Movies • 2026", "New Series • 2026", "Top Watches"};
    for (int i = 0; i < 4; i++) {
        home->rows[i].kind = HOME_CATEGORY;
        snprintf(home->rows[i].genre, sizeof(home->rows[i].genre), "%s", labels[i]);
    }
    // Match local watched paths once per library rebuild, including individual episodes.
    size_t n = watched ? watched->count : 0;
    const char **paths = n ? malloc(n*sizeof(*paths)) : NULL;
    if (paths) {
        for (size_t i = 0; i < n; i++) paths[i] = watched->paths[i];
        qsort(paths,n,sizeof(*paths),comparePaths);
    }
    int scores[WATCHED_MAX] = {0};
    bool used[2][IPTV_GROUPS_MAX+1] = {{false}};
    int featured[2*(IPTV_GROUPS_MAX+1)], featuredCount = 0;
    for (size_t i = 0; i < lib->recent_count; i++) {
        LibraryRef ref = lib->recent[i];
        const LibraryShow *show = ref.is_show ? &lib->shows[ref.index] : NULL;
        if (show && !show->count) continue;
        const LibraryItem *item = &lib->items[show ? show->episodes[0] : ref.index];
        if(item->mature) continue;
        if (item->name.year == 2026) {
            HomeRow *row = show ? series : movies;
            if (row->count < (show ? XTREAM_SHOWS_MAX : XTREAM_FILMS_MAX))
                row->catalog[row->count++] = ref;
        }
        int score = 0;
        for (size_t j = 0; paths && j < (show ? (size_t)show->count : 1); j++) {
            const char *path = show ? lib->items[show->episodes[j]].path : item->path;
            if (bsearch(&path,paths,n,sizeof(*paths),comparePaths)) score++;
        }
        if (score) {
            int at = top->count;
            if (at == WATCHED_MAX) continue;
            while (at && scores[at-1] < score) {
                scores[at] = scores[at-1];
                top->catalog[at] = top->catalog[at-1];
                at--;
            }
            scores[at] = score;
            top->catalog[at] = ref;
            top->count++;
        } else if (picks->count < XTREAM_FILMS_MAX + XTREAM_SHOWS_MAX) {
            int group = show ? show->group : item->group;
            if (group < 0 || group >= IPTV_GROUPS_MAX) group = IPTV_GROUPS_MAX;
            if (!used[ref.is_show][group]) {
                used[ref.is_show][group] = true;
                featured[featuredCount++] = picks->count;
            }
            picks->catalog[picks->count++] = ref;
        }
    }
    // Stable partition: one pick per category first, then the remaining titles.
    LibraryRef first[2*(IPTV_GROUPS_MAX+1)];
    for (int j = 0; j < featuredCount; j++) first[j] = picks->catalog[featured[j]];
    int left = featuredCount, to = picks->count;
    for (int j = picks->count-1; j >= 0; j--) {
        if (left && featured[left-1] == j) left--;
        else picks->catalog[--to] = picks->catalog[j];
    }
    memcpy(picks->catalog, first, featuredCount*sizeof(*first));
    free(paths);
    for (int i = 0; i < 4; i++)
        if (home->rows[i].count) {
            if (home->count != i) home->rows[home->count] = home->rows[i];
            home->count++;
        }
}
