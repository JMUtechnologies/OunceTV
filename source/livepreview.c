// The wired Mac relay supplies fixed-size, silent RGBA frames. Nothing is written to SD.
#include "livepreview.h"
#include "net.h"
#include "ui_live.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define FRAME_PIXELS (320 * 180)
#define BASE "http://192.168.2.2:8791"
static uint32_t work[FRAME_PIXELS], ready[FRAME_PIXELS], display[FRAME_PIXELS];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t thread;
static atomic_bool done;
static volatile bool cancel;
static bool started, network, fresh, shown, tried;
static char endpoint[IPTV_URL_MAX + 32], selected[IPTV_URL_MAX];
static uint64_t since;
static size_t used;

static bool receiveFrame(const void *bytes, size_t size, void *user)
{
    (void)user;
    const unsigned char *src = bytes;
    while (size && !cancel) {
        size_t n = sizeof(work) - used;
        if (n > size) n = size;
        memcpy((unsigned char *)work + used, src, n);
        src += n;
        used += n;
        size -= n;
        if (used == sizeof(work)) {
            pthread_mutex_lock(&lock);
            memcpy(ready, work, sizeof(work));
            fresh = true;
            pthread_mutex_unlock(&lock);
            used = 0;
        }
    }
    return !cancel;
}

static void *streamFrames(void *unused)
{
    (void)unused;
    NetClient *client = netClientOpen();
    if (client) {
        char error[NET_ERROR_MAX];
        NetRequest request = {.url=endpoint, .no_redirect=true, .stall_s=4, .quiet_s=10, .cancel=&cancel};
        netFetch(client, &request, receiveFrame, NULL, NULL, error, sizeof(error));
        netClientClose(client);
    }
    atomic_store(&done, true);
    return NULL;
}

void livePreviewStop(void)
{
    cancel = true;
    selected[0] = 0;
    shown = tried = false;
    uiLivePreview(NULL, NULL);
    if (started && atomic_load(&done)) {
        pthread_join(thread, NULL);
        started = false;
    }
}

void livePreviewExit(void)
{
    livePreviewStop();
    if (started) pthread_join(thread, NULL);
    started = false;
    if (network) netExit();
    network = false;
}

void livePreviewTick(const char *url, uint64_t now)
{
    if (!url || strncmp(url, BASE "/live/", sizeof(BASE "/live/") - 1)) {
        livePreviewStop();
        return;
    }
    if (strcmp(selected, url)) {
        livePreviewStop();
        snprintf(selected, sizeof(selected), "%s", url);
        since = now;
    }
    if (started && atomic_load(&done)) {
        pthread_join(thread, NULL);
        started = false;
        shown = false;
    }
    if (!started && !tried && now - since >= 850000000ull) {
        tried = true;
        if (!network) network = netInit();
        if (network) {
            snprintf(endpoint, sizeof(endpoint), BASE "/__preview%s", selected + sizeof(BASE) - 1);
            fresh = cancel = false;
            used = 0;
            atomic_store(&done, false);
            started = pthread_create(&thread, NULL, streamFrames, NULL) == 0;
        }
    }
    if (started && !cancel) {
        pthread_mutex_lock(&lock);
        if (fresh) {
            memcpy(display, ready, sizeof(ready));
            shown = true;
            fresh = false;
        }
        pthread_mutex_unlock(&lock);
    }
    uiLivePreview(shown ? display : NULL, shown ? "LIVE" : !tried ? "Preview" :
                  started ? "Connecting..." : "Preview unavailable");
}
