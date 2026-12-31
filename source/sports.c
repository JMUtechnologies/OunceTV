#include "sports.h"
#include "xmltv.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>

static bool has(const char *s,const char *word)
{
    size_t n=strlen(word);
    for (const char *p=s;*p;p++)
        if ((p==s || !isalnum((unsigned char)p[-1])) && !strncasecmp(p,word,n) &&
            !isalnum((unsigned char)p[n])) return true;
    return false;
}

static int kind(const char *s)
{
    if (has(s,"ufc")) return UFC;
    if (has(s,"mma") || has(s,"bellator") || has(s,"pfl") || has(s,"one championship") ||
        has(s,"cage fury") || has(s,"mixed martial arts")) return MMA;
    if (has(s,"boxing") || has(s,"boxeo") || has(s,"boxe")) return BOXING;
    if (has(s,"nfl") || has(s,"nfl redzone") || has(s,"super bowl") || has(s,"monday night football") || has(s,"sunday night football") || has(s,"thursday night football")) return SPORT_NFL;
    if (has(s,"college football") || has(s,"ncaa football") || has(s,"ncaaf") || has(s,"cfb") || has(s,"college gameday football")) return SPORT_COLLEGE_FB;
    if (has(s,"mlb") || has(s,"major league baseball") || has(s,"world series baseball")) return SPORT_MLB;
    if (has(s,"nhl") || has(s,"stanley cup")) return SPORT_NHL;
    if (has(s,"wnba")) return SPORT_WNBA;
    if (has(s,"college basketball") || has(s,"ncaa basketball") || has(s,"ncaab") || has(s,"march madness") || has(s,"ncaa men’s basketball") || has(s,"ncaa men's basketball") || has(s,"ncaa women's basketball")) return SPORT_COLLEGE_HOOPS;
    if (has(s,"tennis") || has(s,"atp") || has(s,"wta") || has(s,"wimbledon") || has(s,"roland garros") || has(s,"ptt newport beach")) return SPORT_TENNIS;
    if (has(s,"formula 1") || has(s,"formula one") || has(s,"f1") || has(s,"formula1")) return SPORT_FORMULA_1;
    if (has(s,"nascar") || has(s,"motogp") || has(s,"indycar") || has(s,"motorsport") || has(s,"motorsports") || has(s,"supercross") || has(s,"formula e") || has(s,"motocross") || has(s,"world rally championship")) return SPORT_MOTORSPORTS;
    if (has(s,"wwe") || has(s,"aew") || has(s,"wrestling") || has(s,"wrestlemania") || has(s,"smackdown") || has(s,"njpw")) return SPORT_WRESTLING;
    if (has(s,"golf") || has(s,"pga") || has(s,"lpga") || has(s,"ryder cup")) return SPORT_GOLF;
    if (has(s,"cricket") || has(s,"big bash") || has(s,"test match") || has(s,"t20") || has(s,"ipl cricket") || has(s,"the ashes")) return SPORT_CRICKET;
    if (has(s,"rugby") || has(s,"six nations") || has(s,"nrl") || has(s,"rugby union")) return SPORT_RUGBY;
    if (has(s,"nba") && !has(s,"nba g league")) return BASKET;
    if (has(s,"baseball") || has(s,"béisbol") || has(s,"beisbol") || has(s,"milb") || has(s,"npb")) return SPORT_BASEBALL;
    if (has(s,"hockey") || has(s,"ahl") || has(s,"khl") || has(s,"cleveland monsters")) return SPORT_HOCKEY;
    if (has(s,"basketball") || has(s,"euroleague") || has(s,"baloncesto") || has(s,"westchester knicks") || has(s,"nba g league")) return SPORT_BASKETBALL;
    if (has(s,"volleyball") || has(s,"voleibol")) return SPORT_VOLLEYBALL;
    if (has(s,"cycling") || has(s,"tour de france") || has(s,"giro d’italia") || has(s,"vuelta a españa")) return SPORT_CYCLING;
    if (has(s,"darts") || has(s,"pdc world championship")) return SPORT_DARTS;
    const char *football[]={"soccer","futbol","fútbol","uefa","fifa","la liga","laliga","serie a",
        "champions league","premier league","liga mx","bundesliga","copa del rey","europa league",
        "mls","liga de campeones","epl","ligue 1","libertadores","concacaf","beIN sports soccer"};
    for (unsigned i=0;i<sizeof(football)/sizeof(*football);i++)
        if (has(s,football[i])) return SOCCER;
    return OTHER;
}

int sportType(const char *title,const char *channel,const char *group)
{
    const char *inputs[]={title,channel,group};
    for (int i=0;i<3;i++) {
        const char *s=inputs[i];
        if (!s || !*s) continue;
        int k=kind(s);
        if (k) return k;
    }
    return OTHER;
}

bool providerEvent(const char *s)
{
    return has(s,"vs") || has(s,"v") || has(s,"at") || strstr(s," @ ") || strstr(s,"start:") ||
           !strncasecmp(s,"live |",6) || has(s,"en vivo");
}

static int64_t clockTag(const char *s)
{
    int year,month,day,hour,minute,sec;
    if (!s || sscanf(s+5,"%4d-%2d-%2d %2d:%2d:%2d",&year,&month,&day,&hour,&minute,&sec)!=6) return 0;
    char stamp[64];
    snprintf(stamp,sizeof(stamp),"%04d%02d%02d%02d%02d%02d +0000",year,month,day,hour,minute,sec);
    return xmltvParseTime(stamp);
}

bool sportUnavailable(const char *s,int64_t now)
{
    if (!s || !*s || *s=='#' || has(s,"no event") || has(s,"ended") || has(s,"offline") ||
        has(s,"no live event") || !strncasecmp(s,"end |",5) || !strncasecmp(s,"next |",6) ||
        has(s,"replay") || has(s,"highlights") || has(s,"repetición") || has(s,"upcoming")) return true;
    size_t n=strlen(s);
    while (n && isspace((unsigned char)s[n-1])) n--;
    if (!n || s[n-1]==':' || s[n-1]=='-') return true;
    int64_t stop=clockTag(strstr(s,"stop:")),start=clockTag(strstr(s,"start:"));
    if ((stop && now>=stop) || (start && now<start)) return true;
    // Stale PPV labels can still start with LIVE. Accept dates around midnight only.
    if (providerEvent(s)) {
        const char *months[]={"Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"};
        time_t t=(time_t)now;
        struct tm utc;
        if (!gmtime_r(&t,&utc)) return true;
        for (const char *p=s;*p;p++) {
            if (!isalpha((unsigned char)*p) || (p>s && isalpha((unsigned char)p[-1]))) continue;
            for (int m=0;m<12;m++) {
                if (strncasecmp(p,months[m],3) || isalpha((unsigned char)p[3])) continue;
                int d=0;
                if (p-s>=3 && p[-1]==' ' && isdigit((unsigned char)p[-2]))
                    d=p[-2]-'0'+(isdigit((unsigned char)p[-3])?10*(p[-3]-'0'):0);
                else if (p[3]==' ') sscanf(p+4,"%2d",&d);
                if (d<1 || d>31) continue;
                for (int offset=-1;offset<=1;offset++) {
                    time_t day=t+offset*86400;
                    if (gmtime_r(&day,&utc) && utc.tm_mon==m && utc.tm_mday==d) return false;
                }
                return true;
            }
        }
    }
    return false;
}

bool providerLive(const char *s,int64_t now)
{
    if (sportUnavailable(s,now)) return false;
    int64_t start=clockTag(strstr(s,"start:")),stop=clockTag(strstr(s,"stop:"));
    return (start && start<=now && stop>now) || !strncasecmp(s,"live |",6) ||
           !strncasecmp(s,"live:",5) || has(s,"en vivo");
}
