#pragma once
#include <stdbool.h>
#include <stdint.h>
enum Sport { OTHER, SOCCER, BASKET, MMA, UFC, BOXING,
    SPORT_NFL, SPORT_COLLEGE_FB, SPORT_MLB, SPORT_NHL, SPORT_WNBA, SPORT_COLLEGE_HOOPS, SPORT_TENNIS, SPORT_FORMULA_1, SPORT_MOTORSPORTS, SPORT_WRESTLING, SPORT_GOLF, SPORT_CRICKET, SPORT_RUGBY, SPORT_BASEBALL, SPORT_HOCKEY, SPORT_BASKETBALL, SPORT_VOLLEYBALL, SPORT_CYCLING, SPORT_DARTS, SPORT_COUNT };
int sportType(const char *title,const char *channel,const char *group);
bool sportUnavailable(const char *name,int64_t now);
bool providerLive(const char *name,int64_t now);
bool providerEvent(const char *name);
