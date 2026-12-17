// emotes.c - the emotes' pictures, from Twitch's public picture server: a thread fetches what the page asks for and keeps
// it in memory, never on disk, for a day at most. See tw.h.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "net.h"
#include "tw.h"
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_ONLY_PNG
#define STBI_ONLY_GIF
#define STBI_NO_THREAD_LOCALS
#define STBI_ASSERT(x) ((void)0)
#define STBI_MAX_DIMENSIONS 512
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "../vendor/stb/stb_image.h"
#pragma GCC diagnostic pop

#define KEEP   256
#define A_DAY  (24 * 3600)
#define AGAIN  120                       // seconds before one that failed is asked for again
enum { FREE, WANTED, FETCHING, HERE, FAILED };
static struct { char id[72]; int st; time_t at; uint64_t used; uint8_t *rgba; int w, h; } E[KEEP];
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
static pthread_t th; static int running, stop; static uint64_t tick; static unsigned gen;
static char g_host[80]; static int g_port, g_tls; static void (*g_log)(const char *, ...);

static time_t sec(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec; }
void em_lock(void) { pthread_mutex_lock(&mu); }
void em_unlock(void) { pthread_mutex_unlock(&mu); }
unsigned em_generation(void) { pthread_mutex_lock(&mu); unsigned g = gen; pthread_mutex_unlock(&mu); return g; }

int em_get(const char *id, em_pic *out) {
    int at = -1; time_t now = sec();
    for (int i = 0; i < KEEP; i++) if (E[i].st && !strcmp(E[i].id, id)) {
        E[i].used = ++tick;
        if (E[i].st == HERE && now - E[i].at < A_DAY) { out->w = E[i].w; out->h = E[i].h; out->rgba = E[i].rgba; return 1; }
        if (E[i].st == HERE || (E[i].st == FAILED && now - E[i].at > AGAIN)) { free(E[i].rgba); E[i].rgba = NULL; E[i].st = WANTED; pthread_cond_signal(&cv); }
        return 0;
    }
    if (!running) return 0;
    for (int i = 0; i < KEEP; i++) {     // a free place, or the one not looked at for the longest
        if (E[i].st == FREE) { at = i; break; }
        if (E[i].st != FETCHING && (at < 0 || E[i].used < E[at].used)) at = i;
    }
    if (at < 0) return 0;
    free(E[at].rgba); memset(&E[at], 0, sizeof E[at]);
    snprintf(E[at].id, sizeof E[at].id, "%s", id); E[at].st = WANTED; E[at].used = ++tick; pthread_cond_signal(&cv);
    return 0;
}

static void doze(int s) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); t.tv_sec += s; pthread_cond_timedwait(&cv, &mu, &t); }   // (mu held)
static void *run(void *arg) {
    (void)arg;
    http_client *h = http_new(g_host, g_port, g_tls); int fails = 0;
    if (!h) return NULL;
    http_timeout(h, 10000);
    pthread_mutex_lock(&mu);
    while (!stop) {
        int i = -1;
        for (int k = 0; k < KEEP; k++) {
            if (E[k].st == HERE && sec() - E[k].at >= A_DAY) { free(E[k].rgba); memset(&E[k], 0, sizeof E[k]); }
            if (E[k].st == WANTED && (i < 0 || E[k].used > E[i].used)) i = k;   // (the newest first: it's on screen)
        }
        if (i < 0) { doze(600); continue; }
        E[i].st = FETCHING; char path[160]; snprintf(path, sizeof path, "/emoticons/v2/%s/static/dark/1.0", E[i].id);
        pthread_mutex_unlock(&mu);
        http_resp r; int w = 0, hh = 0, c = 0; uint8_t *px = NULL;
        int e = http_request(h, "GET", path, "Accept: image/png\r\n", NULL, 0, &r, 256 * 1024);
        if (e == NET_OK) {
            if (r.status == 200 && stbi_info_from_memory((uint8_t *)r.body, (int)r.len, &w, &hh, &c) && w > 0 && hh > 0 && w <= 256 && hh <= 128)
                px = stbi_load_from_memory((uint8_t *)r.body, (int)r.len, &w, &hh, &c, 4);   // (stb's memory is malloc's)
            http_resp_free(&r);
        }
        if (!px && fails++ < 5) g_log("emotes: one didn't load (%s)", e ? net_strerror(e) : "not a picture");
        pthread_mutex_lock(&mu);
        E[i].at = sec(); E[i].rgba = px; E[i].w = w; E[i].h = hh; E[i].st = px ? HERE : FAILED; if (px) gen++;
        if (e != NET_OK && !stop) doze(2);
    }
    pthread_mutex_unlock(&mu);
    http_free(h);
    return NULL;
}
int em_start(const char *host, int port, int tls, void (*log)(const char *, ...)) {
    snprintf(g_host, sizeof g_host, "%s", host); g_port = port; g_tls = tls; g_log = log; stop = 0;
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    running = !pthread_create(&th, &at, run, NULL); pthread_attr_destroy(&at);
    return running ? 0 : -1;
}
void em_stop(void) {
    if (!running) return;
    pthread_mutex_lock(&mu); stop = 1; pthread_cond_broadcast(&cv); pthread_mutex_unlock(&mu); pthread_join(th, NULL); running = 0;
    for (int i = 0; i < KEEP; i++) { free(E[i].rgba); memset(&E[i], 0, sizeof E[i]); }
}
