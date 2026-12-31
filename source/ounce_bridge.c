#include <switch.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "net.h"
#include "app.h"

// Only pre-defined controls and a relay-local stream can come from the companion.
static atomic_bool closing;
static atomic_int pending;
static pthread_t thread;
static bool running;
static const char *actions[] = {"", "up","down","left","right","select","back","pause","play"};
static void *pollBridge(void *arg)
{
    (void)arg;
    NetClient *c = netClientOpen();
    while (c && !atomic_load(&closing)) {
        NetRequest q = {.url="http://192.168.2.2:8791/__ounce/poll", .timeout_s=3,.stall_s=2};
        NetResponse r = {0};
        if (!atomic_load(&pending) && netFetchText(c,&q,32,&r)) {
            for (int i=1;i<9;i++)
                if (!strcmp(r.data,actions[i])) atomic_store(&pending,i);
        }
        netResponseFree(&r);
        usleep(150000);
    }
    if (c) netClientClose(c);
    return NULL;
}
void ounceBridgeStart(void)
{
    if (!netInit()) return;
    running = pthread_create(&thread,NULL,pollBridge,NULL)==0;
    if (!running) netExit();
}
void ounceBridgeStop(void)
{
    if (!running) return;
    atomic_store(&closing,true);
    pthread_join(thread,NULL);
    netExit();
}
uint64_t ounceBridgeInput(App *app, uint64_t now, bool local)
{
    int k = atomic_exchange(&pending,0);
    if (!k || app->menu.open || app->opening || app->queued || local || !app->config.use_iptv || app->settings_open || app->app_menu != APP_MENU_NONE ||
        app->profiles != PROFILES_NONE || app->view.details >= 0) return 0;
    if (app->player) return k==7 ? HidNpadButton_A : k==6 ? HidNpadButton_B : 0;
    if (app->view.tab != TAB_LIVE || app->live_groups_open || app->live_filter.open) return 0;
    if (k==8) {
        app->open_from_start=true;
        if (!appStartVideo(app,"ounce:bridge","OunceTV • Mac",now)) app->open_from_start=false;
    }
    const uint64_t keys[] = {0,HidNpadButton_Up,HidNpadButton_Down,HidNpadButton_Left,
                            HidNpadButton_Right,HidNpadButton_A,HidNpadButton_B};
    return k<=6 ? keys[k] : 0;
}
