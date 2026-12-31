#include "check.h"
#include "ounce_slots.h"
#include <string.h>
#include "livefilter.h"

void testLiveFilter(void)
{
    char key[128];
    CHECK(ounceSlotsValid("3210") && !ounceSlotsValid("0100") && !ounceSlotsValid("1232"));
    ounceFileName(key,sizeof(key),"iptv.txt","1111"); CHECK(!strcmp(key,"iptv.txt"));
    ounceFileName(key,sizeof(key),"iptv.txt","3210"); CHECK(!strcmp(key,"s3-iptv.txt"));
    ounceFileName(key,sizeof(key),"resume.txt","3210"); CHECK(!strcmp(key,"32-resume.txt"));
    ounceFileName(key,sizeof(key),"iptv_marks.txt","3210"); CHECK(!strcmp(key,"321-iptv_marks.txt"));
    IptvChannel c = {.name="US | News Full HD", .number="125", .language="French, English", .country="US"};
    LiveFilter f = {.channel="news", .country="us", .language="English", .quality=LIVE_QUALITY_FHD};
    CHECK(liveFilterChannel(&(LiveFilter){.list=LIVE_NEWS}, &c, NULL));
    CHECK(!liveFilterChannel(&(LiveFilter){.list=LIVE_SPORTS}, &c, NULL));
    CHECK(liveFilterChannel(&(LiveFilter){.list=LIVE_SPORTS}, &c, "ES Deportes"));
    CHECK(liveFilterChannel(&(LiveFilter){.list=LIVE_KIDS}, &c, "Kids"));
    CHECK(!liveFilterChannel(&(LiveFilter){.list=LIVE_ADDED}, &c, NULL));
    c.added = 123;
    CHECK(liveFilterChannel(&(LiveFilter){.list=LIVE_ADDED}, &c, NULL));
    CHECK(liveFilterActive(&f));
    CHECK(liveFilterChannel(&f, &c, "4K"));
    f.quality = LIVE_QUALITY_HD;
    CHECK(!liveFilterChannel(&f, &c, NULL));
    CHECK(liveFilterChannel(&(LiveFilter){.channel="125"}, &c, NULL));
    CHECK(!liveFilterChannel(&(LiveFilter){.country="USA"}, &c, NULL));
    CHECK(liveAdvertisedQuality("Studio 2160p") == LIVE_QUALITY_UHD);
    CHECK(liveAdvertisedQuality("Newsroom") == LIVE_QUALITY_ANY);
    LiveProgram p = {.title="Daily Report", .start=100, .end=200, .marks=LIVE_TITLE_MATCH};
    f = (LiveFilter){.programme="report"};
    CHECK(liveFilterProgramme(&f, &p, 99));
    CHECK(!liveFilterProgramme(&f, &p, 200));
    LiveChannel rows[] = {{.name="UK | News", .programs=&p, .program_count=1}, {.name="[US] Arts"}, {.name="Zoo"}};
    CHECK(liveFilterFocus(rows, 99) == 100);
    CHECK(liveFilterFocus(rows, 101) == 0);
    LiveGuide guide = {.channels=rows, .count=3};
    liveIndexLetters(&guide);
    CHECK(guide.initials[1]==2 && guide.initials[14]==1 && guide.initials[26]==3 && !guide.initials[2]);
    CHECK(liveFilterJump(&guide, 0, 1) == 2);
    CHECK(liveFilterJump(&guide, 2, 1) == 1);
    CHECK(liveFilterJump(&guide, 1, -1) == 2);
    CHECK(liveFilterJump(&(LiveGuide){0}, 0, 1) == -1);

    static IptvHome home;
    IptvMarks marks = {0};
    IptvChannel channels[] = {{.name="News"}, {.name="Arts"}, {.name="Music"}};
    IptvList list = {.channels=channels, .count=3};
    iptvMarksToggleFavorite(&marks, "Music");
    iptvMarksWatched(&marks, "News");
    iptvMarksWatched(&marks, "Arts");
    iptvHomeBuild(&home, &list, &marks);
    CHECK(liveFilterActive(&(LiveFilter){.list=LIVE_RECENT}));
    CHECK(liveListRow(&home, LIVE_ALL) == -1);
    CHECK(iptvHomeChannel(&home, liveListRow(&home, LIVE_FAVORITES), 0) == 2);
    CHECK(iptvHomeChannel(&home, liveListRow(&home, LIVE_RECENT), 0) == 1);
    CHECK(iptvHomeChannel(&home, liveListRow(&home, LIVE_RECENT), 1) == 0);
    iptvMarksToggleFavorite(&marks, "Music");
    iptvMarksWatched(&marks, "News");
    iptvHomeBuild(&home, &list, &marks);
    CHECK(liveListRow(&home, LIVE_FAVORITES) == -1);
    CHECK(iptvHomeChannel(&home, liveListRow(&home, LIVE_RECENT), 0) == 0);
    iptvHomeFree(&home);
}
