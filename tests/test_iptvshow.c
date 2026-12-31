// The IPTV list's Showcase: its rows (channels, films, series, categories),
// the cursor keeping its row when rows come or go, the blur's colors, the
// guide's descriptions, and an Xtream series' genres, year and pictures.
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "artcolors.h"
#include "check.h"
#include "home.h"
#include "sports.h"
#include "iptvhome.h"
#include "libview.h"
#include "xmltv.h"
#include "xtreamvod.h"

static const char M3U[] = "#EXTM3U\n"
                          "#EXTINF:-1 group-title=\"News\",Alpha\nhttps://s.example/a.m3u8\n"
                          "#EXTINF:-1 group-title=\"Sports\",Bravo\nhttps://s.example/b.m3u8\n"
                          "#EXTINF:-1 group-title=\"News\",Charlie\nhttps://s.example/c.m3u8\n";

static const char CATEGORIES[] = "[{\"category_id\":\"1\",\"category_name\":\"Action\"},"
                                 "{\"category_id\":\"2\",\"category_name\":\"Comedy\"},"
                                 "{\"category_id\":\"3\",\"category_name\":\"Empty\"}]";
static const char FILMS[] =
    "[{\"stream_id\":11,\"name\":\"Old Action (2001)\",\"added\":\"100\",\"category_id\":\"1\"},"
    "{\"stream_id\":12,\"name\":\"New Action\",\"year\":2026,\"added\":\"300\",\"category_id\":\"1\"},"
    "{\"stream_id\":13,\"name\":\"A Comedy\",\"added\":\"200\",\"category_id\":\"2\"}]";
static const char SHOWS[] =
    "[{\"series_id\":21,\"name\":\"Lighthouse\",\"plot\":\"Keepers.\",\"genre\":\"Drama, Mystery\","
    "\"releaseDate\":\"2024-03-01\",\"backdrop_path\":[\"ftp://no\",\"https://img.example/b.jpg\"],"
    "\"last_modified\":\"400\",\"category_id\":\"5\"}]";

static void makeCatalog(XtreamCatalog *c, Library *lib)
{
    memset(c, 0, sizeof(*c));
    CHECK(xtreamParseVodCategories(CATEGORIES, c, false));
    CHECK(xtreamParseFilms(FILMS, c));
    CHECK(xtreamParseShows(SHOWS, c));
    libraryInit(lib, "iptv:");
    xtreamFillLibrary(lib, c, "Reading", "Failed");
    libraryBuild(lib);
}

static int rowOf(const Home *h, HomeRowKind kind, const char *name)
{
    for (int r = 0; r < h->count; r++)
        if (h->rows[r].kind == kind && (!name || !strcmp(homeRowName(&h->rows[r]), name)))
            return r;
    return -1;
}

static void testRows(void)
{
    IptvList list;
    memset(&list, 0, sizeof(list));
    CHECK(iptvParseM3u(M3U, strlen(M3U), &list));
    IptvMarks *marks = malloc(sizeof(*marks));
    iptvMarksInit(marks);
    iptvMarksWatched(marks, "Charlie");
    IptvHome channels = {0};
    iptvHomeBuild(&channels, &list, marks);
    XtreamCatalog c;
    static Library lib;
    makeCatalog(&c, &lib);
    static Home home;
    static Discovery data;
    static LibraryItem many[2048];
    static LibraryShow shows[1024];
    static LibraryRef refsLarge[2048];
    static int episodeIds[1024];
    for (int i = 0; i < 1024; i++) {
        many[i].name.year = many[i+1024].name.year = 2026;
        many[i].group = i%7;
        episodeIds[i] = i+1024;
        shows[i].episodes = &episodeIds[i];
        shows[i].count = 1;
        refsLarge[i*2] = (LibraryRef){false,i};
        refsLarge[i*2+1] = (LibraryRef){true,i};
    }
    Library big = {.items=many,.count=2048,.shows=shows,.show_count=1024,.recent=refsLarge,.recent_count=2048};
    homeDiscover(&home,&data,&big,NULL);
    CHECK(home.rows[0].count == 2048 && home.rows[1].count == 1024 && home.rows[2].count == 1024);
    CHECK(homeCard(&home.rows[1],1023).index == 1023 && homeCard(&home.rows[2],1023).is_show);
    LibView longView;
    libviewInit(&longView);
    libviewSetHomeShowcase(&longView,true);
    longView.tab = TAB_HOME;
    libviewHomeMove(&longView,&home,1023,1);
    LibraryRef lastCard;
    CHECK(libviewSelected(&longView,&big,&home,&lastCard) && lastCard.index == 1023);
    home.rows[1].channels = true;
    CHECK(libviewSelectedChannel(&longView,&home) == 1023);
    homeDiscover(&home,&data,&lib,NULL);
    CHECK(home.count == 2 && !strcmp(home.rows[0].genre, "Recommended"));
    CHECK(home.rows[1].count == 1 && !home.rows[1].catalog[0].is_show);
    CHECK(lib.items[home.rows[1].catalog[0].index].name.year == 2026);
    int ep = lib.shows[0].episodes[0];
    lib.items[ep].name.year = 2026;
    Watched history;
    watchedInit(&history);
    watchedSet(&history,lib.items[lib.films[0]].path,true);
    homeDiscover(&home,&data,&lib,&history);
    CHECK(home.count == 4 && home.rows[2].count == 1 && home.rows[2].catalog[0].is_show);
    CHECK(home.rows[3].count == 1 && home.rows[3].catalog[0].index == lib.films[0]);
    CHECK(home.rows[0].count == 3);
    watchedFree(&history);
    lib.items[ep].name.year = 2024;
    CHECK(sportType(NULL,"ES: Fútbol HD",NULL)==SOCCER);
    CHECK(sportType(NULL,"US: NBA TV",NULL)==BASKET);
    CHECK(sportType(NULL,"RK: Bellator MMA",NULL)==MMA);
    CHECK(sportType(NULL,"UFC HD",NULL)==UFC);
    CHECK(sportType(NULL,"HBO Boxing",NULL)==BOXING);
    CHECK(sportType(NULL,"US: nfl HD",NULL)==SPORT_NFL);
    CHECK(sportType(NULL,"US: college football HD",NULL)==SPORT_COLLEGE_FB);
    CHECK(sportType(NULL,"US: mlb HD",NULL)==SPORT_MLB);
    CHECK(sportType(NULL,"US: nhl HD",NULL)==SPORT_NHL);
    CHECK(sportType(NULL,"US: wnba HD",NULL)==SPORT_WNBA);
    CHECK(sportType(NULL,"US: college basketball HD",NULL)==SPORT_COLLEGE_HOOPS);
    CHECK(sportType(NULL,"US: tennis HD",NULL)==SPORT_TENNIS);
    CHECK(sportType(NULL,"US: formula 1 HD",NULL)==SPORT_FORMULA_1);
    CHECK(sportType(NULL,"US: nascar HD",NULL)==SPORT_MOTORSPORTS);
    CHECK(sportType(NULL,"US: wwe HD",NULL)==SPORT_WRESTLING);
    CHECK(sportType(NULL,"US: golf HD",NULL)==SPORT_GOLF);
    CHECK(sportType(NULL,"US: cricket HD",NULL)==SPORT_CRICKET);
    CHECK(sportType(NULL,"US: rugby HD",NULL)==SPORT_RUGBY);
    CHECK(sportType(NULL,"US: baseball HD",NULL)==SPORT_BASEBALL);
    CHECK(sportType(NULL,"US: hockey HD",NULL)==SPORT_HOCKEY);
    CHECK(sportType(NULL,"US: basketball HD",NULL)==SPORT_BASKETBALL);
    CHECK(sportType(NULL,"US: volleyball HD",NULL)==SPORT_VOLLEYBALL);
    CHECK(sportType(NULL,"US: cycling HD",NULL)==SPORT_CYCLING);
    CHECK(sportType(NULL,"US: darts HD",NULL)==SPORT_DARTS);
    CHECK(sportType("Cricket Premier League","ESPN",NULL)==SPORT_CRICKET);
    CHECK(sportType("WNBA Basketball","NBA TV",NULL)==SPORT_WNBA);
    CHECK(sportType(NULL,"ESPN","NCAAF")==SPORT_COLLEGE_FB);
    CHECK(homeGameNow("Live Formula 1 qualifying","One",10,20,15));
    CHECK(!homeGameNow("NFL highlights","ESPN",10,20,15));
    CHECK(!sportType(NULL,"Commanders at Jaguars",NULL));
    CHECK(!sportUnavailable("LIVE | Hawks vs Bulls | Tue 29 Dec 18:00 EST",1798592400));
    CHECK(sportUnavailable("LIVE | A vs B | Sun 06 Dec 19:00 EST",1798592400));
    CHECK(!providerLive("UFC 01 start:2026-12-20 02:55:00 stop:2026-12-20 08:00:00",1798592400));
    CHECK(providerLive("LIVE | NBA | Knicks vs Suns",1798592400));
    CHECK(sportUnavailable("NO EVENT STREAMING NOW - | US: Soccer",1798592400));
    CHECK(homeGameNow("A vs B","ESPN",10,20,10));
    CHECK(homeGameNow("Fútbol en vivo","One",10,20,19));
    CHECK(!homeGameNow("A vs B","ESPN",10,20,20));
    CHECK(!homeGameNow("A vs B","ESPN",10,20,9));
    CHECK(!homeGameNow("Replay A vs B","ESPN",10,20,11));
    CHECK(!homeGameNow("News Live","Sports",10,20,11));
    CHECK(!homeGameNow("Live","Movies",10,20,11));
    homeComputeIptv(&home, &channels, &list, &lib, c.film_groups, c.film_group_count);

    // Recently watched, News, Sports; Films, Series; Action, Comedy (not Empty: no films in it).
    CHECK(home.count == 7);
    CHECK(home.rows[0].kind == HOME_CHANNELS_RECENT && home.rows[0].channels && home.rows[0].count == 1 &&
          home.rows[0].items[0].index == 2);
    int news = rowOf(&home, HOME_CHANNELS, "News");
    CHECK(news == 1 && home.rows[news].count == 2 && home.rows[news].channels);
    CHECK(rowOf(&home, HOME_CHANNELS, "Sports") == 2);
    int films = rowOf(&home, HOME_FILMS, NULL), series = rowOf(&home, HOME_SERIES, NULL);
    CHECK(films == 3 && !home.rows[films].channels && home.rows[films].count == 3);
    CHECK(!strcmp(lib.items[home.rows[films].items[0].index].name.title, "New Action"));  // The newest first.
    CHECK(series == 4 && home.rows[series].count == 1 && home.rows[series].items[0].is_show);
    int action = rowOf(&home, HOME_CATEGORY, "Action");
    CHECK(action == 5 && home.rows[action].count == 2 && rowOf(&home, HOME_CATEGORY, "Comedy") == 6);
    CHECK(rowOf(&home, HOME_CATEGORY, "Empty") < 0);

    // Channels' rows are wide whatever the tiles; the films' follow the setting.
    homeSetTiles(&home, HOME_TILES_POSTERS);
    CHECK(home.rows[news].wide && !home.rows[films].wide);
    homeSetTiles(&home, HOME_TILES_LANDSCAPE);
    CHECK(home.rows[films].wide);

    // A on a channel's row is a channel, not a library item.
    static LibView v;
    libviewInit(&v);
    libviewSetIptvTabs(&v, &lib);
    libviewSetHomeShowcase(&v, true);
    v.home_row = news;
    v.home_cols[news].cursor = 1;
    LibraryRef ref;
    CHECK(libviewSelectedChannel(&v, &home) == 2 && !libviewSelected(&v, &lib, &home, &ref));
    v.home_row = films;
    v.home_cols[films].cursor = 0;
    CHECK(libviewSelectedChannel(&v, &home) == -1 && libviewSelected(&v, &lib, &home, &ref) && !ref.is_show);

    // Favorite channels come above the groups: the cursor stays on Sports, where it was in it.
    v.home_row = 2;
    v.home_cols[2].cursor = 0;
    v.home_cols[films].cursor = 2;
    static Home before;
    before = home;
    iptvMarksToggleFavorite(marks, "Bravo");
    iptvHomeBuild(&channels, &list, marks);
    homeComputeIptv(&home, &channels, &list, &lib, c.film_groups, c.film_group_count);
    CHECK(home.count == 8 && home.rows[1].kind == HOME_CHANNELS_FAVORITES);
    libviewHomeRebuilt(&v, &before, &home);
    CHECK(v.home_row == 3 && !strcmp(homeRowName(&home.rows[3]), "Sports"));
    CHECK(v.home_cols[films + 1].cursor == 2);  // Films moved down one, its place with it.
    CHECK(homeFindRow(&home, &before.rows[0]) == 0 && homeFindRow(&before, &home.rows[1]) == -1);

    static ResumeList progress;
    progress.count = 1;
    snprintf(progress.items[0].path, sizeof(progress.items[0].path), "%s", lib.items[lib.films[0]].path);
    homeIptvHighlights(&home, &lib, &progress, NULL);
    CHECK(home.count == 9 && home.rows[0].kind == HOME_CONTINUE);
    CHECK(home.rows[0].items[0].index == lib.films[0]);
    CHECK(home.rows[1].kind == HOME_FILMS && home.rows[2].kind == HOME_SERIES);
    CHECK(home.rows[3].kind == HOME_CHANNELS_RECENT && home.rows[4].kind == HOME_CHANNELS_FAVORITES);
    CHECK(!strcmp(homeRowName(&home.rows[1]), "Recently added movies"));
    CHECK(!strcmp(homeRowName(&home.rows[2]), "Series picks"));

    // No list: only the films and series.
    IptvList none;
    memset(&none, 0, sizeof(none));
    IptvHome no_channels = {0};
    iptvHomeBuild(&no_channels, &none, marks);
    homeComputeIptv(&home, &no_channels, &none, &lib, NULL, 0);
    CHECK(home.count == 2 && home.rows[0].kind == HOME_FILMS);

    iptvHomeFree(&channels);
    iptvHomeFree(&no_channels);

    // The newest representative of each category precedes repeat categories.
    LibraryShow picks[] = {{.group=3}, {.group=3}, {.group=2}};
    LibraryRef recent[] = {{true,0}, {true,1}, {true,2}};
    LibraryItem episode = {.path="xtream:series/17.mp4", .show=0};
    Library sample = {.shows=picks, .show_count=3, .recent=recent, .recent_count=3, .items=&episode, .count=1};
    homeComputeIptv(&home, &no_channels, &none, &sample, NULL, 0);
    homeIptvHighlights(&home, &sample, NULL, NULL);
    CHECK(home.count == 1 && home.rows[0].count == 3);
    CHECK(home.rows[0].items[0].index == 0 && home.rows[0].items[1].index == 2 && home.rows[0].items[2].index == 1);
    progress.count = 0;
    resumeRemember(&progress, episode.path, 90000000000LL, 240000000000LL);
    homeComputeIptv(&home, &no_channels, &none, &sample, NULL, 0);
    homeIptvHighlights(&home, &sample, &progress, NULL);
    CHECK(home.count == 2 && home.rows[0].kind == HOME_CONTINUE);
    CHECK(home.rows[1].count == 2 && home.rows[1].items[0].index == 1 && home.rows[1].items[1].index == 2);
    iptvListFree(&list);
    libraryFree(&lib);
    xtreamCatalogFree(&c);
    free(marks);
}

static void testSeries(void)
{
    XtreamCatalog c;
    static Library lib;
    makeCatalog(&c, &lib);
    const XtreamShow *s = &c.shows[0];
    CHECK(s->year == 2024 && !strcmp(s->genre, "Drama, Mystery") && !strcmp(s->backdrop, "https://img.example/b.jpg"));
    CHECK(lib.show_count == 1);
    const LibraryItem *stand_in = &lib.items[lib.shows[0].episodes[0]];
    CHECK(!strcmp(homeShowGenres(&lib, 0), "Drama, Mystery") && !strcmp(homeShowOverview(&lib, 0), "Keepers."));
    CHECK(stand_in->name.year == 2024 && !strcmp(stand_in->backdrop, "poster:https://img.example/b.jpg"));
    XtreamFilmInfo info;
    CHECK(xtreamParseFilmInfo("{\"info\":{\"plot\":\"P\",\"backdrop_path\":\"https://img.example/w.jpg\"}}", &info));
    CHECK(info.backdrop && !strcmp(info.backdrop, "https://img.example/w.jpg"));
    xtreamFilmInfoFree(&info);
    CHECK(xtreamParseFilmInfo("{\"info\":{\"backdrop_path\":[]}}", &info) && !info.backdrop);
    xtreamFilmInfoFree(&info);
    libraryFree(&lib);
    xtreamCatalogFree(&c);
}

static void testColors(void)
{
    enum { W = 60, H = 40 };
    static uint32_t px[W * H];
    const uint32_t back = 0xFF211C1Cu, red = 0xFF2020E0u, blue = 0xFFE02020u;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)  // A logo: red on the left, blue on the right, on the cards' color.
            px[y * W + x] = y < 8 || y >= 32 ? back : x < W / 2 ? red : blue;
    ArtColors a;
    CHECK(artColorsFrom(px, W, H, back, &a));
    uint32_t left = a.cells[ART_GRID_H / 2][0], right = a.cells[ART_GRID_H / 2][ART_GRID_W - 1];
    CHECK((left & 0xFF) > ((left >> 16) & 0xFF) && ((right >> 16) & 0xFF) > (right & 0xFF));  // Red, blue.
    CHECK((left & 0xFF) <= 150);  // Darkened.
    uint32_t top = a.cells[0][0];  // Only the card's color there: leans on the logo's colors, not gray.
    CHECK(top != 0xFF211C1Cu && ((top & 0xFF) > 0x30 || ((top >> 16) & 0xFF) > 0x30));
    for (int i = 0; i < W * H; i++)
        px[i] = back;
    CHECK(!artColorsFrom(px, W, H, back, &a));  // Nothing but the card.
    CHECK(!artColorsFrom(NULL, 0, 0, ART_NO_IGNORE, &a));
    ArtColors two, mixed;
    artColorsOfTwo(red, blue, &two);
    artColorsMix(&a, &two, 255, &mixed);
    CHECK(mixed.cells[0][0] == two.cells[0][0]);
    artColorsMix(&a, &two, 0, &mixed);
    CHECK(mixed.cells[0][0] == a.cells[0][0]);
}

static void testDescriptions(void)
{
    static const char *const IDS[] = {"one", "two"};
    static const char GUIDE[] =
        "<tv><programme start=\"20261122090000 +0000\" stop=\"20261122100000 +0000\" channel=\"one\">"
        "<title>Morning</title><desc lang=\"es\">The news &amp; weather.</desc><desc>Second</desc></programme>"
        "<programme start=\"20261122100000 +0000\" stop=\"20261122110000 +0000\" channel=\"one\">"
        "<desc>Desc before title</desc><title>Cooking</title></programme>"
        "<programme start=\"20261122200000 +0000\" stop=\"20261122210000 +0000\" channel=\"one\">"
        "<title>Late</title><desc>Too far ahead</desc></programme></tv>";
    const int64_t nine = 1795338000;  // 2026-11-22 09:00 UTC.
    XmltvReader *r = xmltvBegin(IDS, 2, nine - 3600, nine + 24 * 3600);
    xmltvKeepDescriptions(r, nine + 6 * 3600);
    size_t length = strlen(GUIDE);
    for (size_t at = 0; at < length; at += 11)
        CHECK(xmltvFeed(r, GUIDE + at, length - at < 11 ? length - at : 11));
    int count;
    const LiveProgram *p = xmltvPrograms(r, 0, &count);
    CHECK(count == 3 && p[0].start == nine && !strcmp(p[1].title, "Cooking"));
    CHECK(!strcmp(xmltvDescription(r, 0, 0), "The news & weather."));
    CHECK(!strcmp(xmltvDescription(r, 0, 1), "Desc before title"));
    CHECK(xmltvDescription(r, 0, 2) == NULL);  // Past the window kept.
    CHECK(xmltvDescription(r, 1, 0) == NULL && xmltvDescription(r, 0, 9) == NULL);
    xmltvFree(r);
    r = xmltvBegin(IDS, 2, nine - 3600, nine + 24 * 3600);  // Not asked: none kept.
    xmltvFeed(r, GUIDE, length);
    CHECK(xmltvDescription(r, 0, 0) == NULL);
    xmltvFree(r);
}

static void testLargeCatalog(void)
{
    const int count = 41000, groups = 350;
    size_t size = (size_t)count * 100 + 16, used = 0;
    char *text = malloc(size);
    CHECK(text != NULL);
    if (!text) return;
    used += (size_t)snprintf(text + used, size - used, "#EXTM3U\n");
    for (int i = 0; i < count; ++i)
        used += (size_t)snprintf(text + used, size - used,
            "#EXTINF:-1 group-title=\"Group %03d\",Channel %d\nhttps://example.test/%d.ts\n",
            i % groups, i, i);
    IptvList list = {0};
    CHECK(iptvParseM3u(text, used, &list));
    CHECK(list.count == count && list.group_count == groups && !list.truncated);
    IptvMarks *marks = calloc(1, sizeof(*marks));
    IptvHome *channels = calloc(1, sizeof(*channels));
    static Home home;
    static Library library;
    CHECK(marks != NULL && channels != NULL);
    if (marks && channels) {
        iptvHomeBuild(channels, &list, marks);
        homeComputeIptv(&home, channels, &list, &library, NULL, 0);
        CHECK(channels->count == groups && home.count == groups);
        CHECK(rowOf(&home, HOME_CHANNELS, "Group 349") >= 0);
        iptvHomeFree(channels);
    }
    free(channels);
    free(marks);
    iptvListFree(&list);
    free(text);
}

void testIptvShowcase(void)
{
    // A large provider can have guide data for only a small fraction of its channels.
    enum { CHANNELS = 41000 };
    char (*names)[16] = calloc(CHANNELS, sizeof(*names));
    const char **ids = calloc(CHANNELS, sizeof(*ids));
    CHECK(names && ids);
    if (names && ids) {
        for (int i = 0; i < CHANNELS; i++) {
            snprintf(names[i], sizeof(names[i]), "channel%d", i);
            ids[i] = names[i];
        }
        XmltvReader *sparse = xmltvBegin(ids, CHANNELS, 1795330000, 1795350000);
        CHECK(sparse != NULL);
        if (sparse) {
            const char *xml = "<tv><programme channel=\"channel40999\" start=\"20261122090000 +0000\" "
                              "stop=\"20261122100000 +0000\"><title>Test</title></programme></tv>";
            CHECK(xmltvFeed(sparse, xml, strlen(xml)));
            int count = 0;
            const LiveProgram *p = xmltvPrograms(sparse, 40999, &count);
            CHECK(count == 1 && p && !strcmp(p[0].title, "Test"));
            CHECK(xmltvPrograms(sparse, 0, &count) == NULL && count == 0);
            xmltvFree(sparse);
        }
    }
    free(ids);
    free(names);
    testLargeCatalog();
    testRows();
    testSeries();
    testColors();
    testDescriptions();
}
