// vid.c - see vid.h. One thread opens a player for each run of the stream and closes the one before.
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>
#include "vid.h"
struct rd { hls *h; int run, which; };
struct vid { hls *h; pthread_t th; pthread_mutex_t mu; int quit; player *p; struct rd r[2]; void (*log)(const char *, ...); };   // (mu) p, quit

static int rd(void *ctx, int64_t off, uint8_t *buf, int len) { (void)off; struct rd *r = ctx; int n = hls_read(r->h, r->run, r->which, buf, len); return n; }
static void *run(void *arg) {
    vid *v = arg; int at = 0;
    for (;;) {
        usleep(20000);
        pthread_mutex_lock(&v->mu); int q = v->quit; player *p = v->p; pthread_mutex_unlock(&v->mu);
        if (q) break;
        if (p) {
            int s = player_state(p); if (s != PLAYER_ENDED && s != PLAYER_FAILED) continue;
            if (s == PLAYER_FAILED) v->log("video: %s", player_error(p));
            pthread_mutex_lock(&v->mu); v->p = NULL; pthread_mutex_unlock(&v->mu); player_close(p);
        }
        int r = hls_run(v->h, at); if (!r) continue;
        at = r; for (int i = 0; i < 2; i++) v->r[i] = (struct rd){v->h, r, i};
        struct player_src pic = {rd, &v->r[0], -1}, snd = {rd, &v->r[1], -1};
        p = player_open(&pic, &snd, 0);
        pthread_mutex_lock(&v->mu); v->p = p; pthread_mutex_unlock(&v->mu);
    }
    player_close(v->p); hls_close(v->h); pthread_mutex_destroy(&v->mu); free(v);
    return NULL;
}
vid *vid_open(const char *channel, const hls_opt *o) {
    vid *v = calloc(1, sizeof *v); if (!v) return NULL;
    v->log = o->log; pthread_mutex_init(&v->mu, NULL);
    if (!(v->h = hls_open(channel, o))) { free(v); return NULL; }
    if (pthread_create(&v->th, NULL, run, v)) { hls_close(v->h); free(v); return NULL; }
    pthread_detach(v->th);
    return v;
}
void vid_close(vid *v) { if (v) { pthread_mutex_lock(&v->mu); v->quit = 1; pthread_mutex_unlock(&v->mu); } }
int vid_audio(vid *v, int16_t *pcm, int n) { pthread_mutex_lock(&v->mu); int r = v->p ? player_audio(v->p, pcm, n) : 0; pthread_mutex_unlock(&v->mu); return r; }
int vid_frame(vid *v, uint8_t *b) { pthread_mutex_lock(&v->mu); int r = v->p ? player_frame(v->p, b) : 0; pthread_mutex_unlock(&v->mu); return r; }
int vid_state(vid *v) {
    int h = hls_state(v->h), s; pthread_mutex_lock(&v->mu); s = v->p ? player_state(v->p) : -1; int dry = v->p && player_buffering(v->p); pthread_mutex_unlock(&v->mu);
    if (s == PLAYER_PLAYING && !dry) return VID_PLAYING;
    return h == HLS_AD ? VID_AD : h == HLS_OFFLINE ? VID_OFFLINE : h == HLS_FAILED ? VID_FAILED : VID_LOADING;
}
int vid_skipped(vid *v) { return hls_skipped(v->h); }
