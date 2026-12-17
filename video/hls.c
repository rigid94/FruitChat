// hls.c - see hls.h
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include "hls.h"
#include "net.h"
#include "player.h"                                  // PLAYER_READ_END

// ---- playlists. A line is a tag or an address
static const char *eol(const char *s) { const char *e = strchr(s, '\n'); return e ? e : s + strlen(s); }
static int attr(const char *s, const char *e, const char *name, char *out, size_t n) {   // NAME=value or NAME="value"
    size_t l = strlen(name); out[0] = 0;
    for (int q = 0; s < e; s++) {
        if (*s == '"') q = !q;
        if (q || (size_t)(e - s) <= l || strncmp(s, name, l) || s[l] != '=' || (s[-1] != ',' && s[-1] != ':')) continue;
        s += l + 1; char end = ','; if (*s == '"') { end = '"'; s++; }
        size_t k = 0; while (s < e && *s != end && *s != '\r' && k + 1 < n) out[k++] = *s++;
        out[k] = 0; return 1;
    }
    return 0;
}
static double when(const char *s) {                  // 2026-12-17T02:03:04.567Z -> seconds. -1: not a date
    struct tm t = {0}; int used = 0;
    if (sscanf(s, "%d-%d-%dT%d:%d:%d%n", &t.tm_year, &t.tm_mon, &t.tm_mday, &t.tm_hour, &t.tm_min, &t.tm_sec, &used) != 6) return -1;
    t.tm_year -= 1900; t.tm_mon--; double f = s[used] == '.' ? atof(s + used) : 0;
    return (double)timegm(&t) + f;
}
int hls_pick(const char *m, int max_h, hls_variant *o) {
    int best = -1; o->url[0] = 0;
    for (const char *s = m; *s; ) {
        const char *e = eol(s);
        if (!strncmp(s, "#EXT-X-STREAM-INF:", 18)) {
            char v[200]; int h = 0, kb = 0;
            if (attr(s, e, "RESOLUTION", v, sizeof v)) { const char *x = strchr(v, 'x'); h = x ? atoi(x + 1) : 0; }
            if (attr(s, e, "BANDWIDTH", v, sizeof v)) kb = atoi(v) / 1000;
            int h264 = !attr(s, e, "CODECS", v, sizeof v) || strstr(v, "avc1");
            const char *u = *e ? e + 1 : e, *ue = eol(u); size_t n = (size_t)(ue - u); if (n && u[n - 1] == '\r') n--;
            // the tallest one within max_h; when all are taller, the lowest
            int better = best < 0 || (h <= max_h ? best > max_h || h > best : h < best);
            if (h > 0 && h264 && n && *u != '#' && n < sizeof o->url && better) { best = h; memcpy(o->url, u, n); o->url[n] = 0; o->height = h; o->kbit = kb; }
        }
        s = *e ? e + 1 : e;
    }
    return best < 0 ? -1 : 0;
}
void hls_parse(const char *t, hls_list *l) {
    struct { double from, to; } ad[16]; int nad = 0; l->n = l->ended = l->ads = 0; l->target = 2;
    for (const char *s = t; *s; ) {                  // the ads first: their mark may come after their pieces
        const char *e = eol(s);
        if (!strncmp(s, "#EXT-X-DATERANGE:", 17)) {
            char id[128], cls[64], a[64], d[32]; attr(s, e, "ID", id, sizeof id); attr(s, e, "CLASS", cls, sizeof cls);
            if (!strcmp(cls, "twitch-stitched-ad") || !strncmp(id, "stitched-ad-", 12)) {
                l->ads = 1; attr(s, e, "START-DATE", a, sizeof a); double from = when(a), dur = attr(s, e, "DURATION", d, sizeof d) ? atof(d) : 0;
                if (from >= 0 && dur > 0 && nad < 16) { ad[nad].from = from; ad[nad++].to = from + dur; }
            }
        }
        s = *e ? e + 1 : e;
    }
    long seq = 0; double at = -1, dur = 0; char title[48] = ""; int gap = 0, have = 0;
    for (const char *s = t; *s; ) {
        const char *e = eol(s); size_t n = (size_t)(e - s); if (n && s[n - 1] == '\r') n--;
        if (!strncmp(s, "#EXT-X-MEDIA-SEQUENCE:", 22)) seq = atol(s + 22);
        else if (!strncmp(s, "#EXT-X-TARGETDURATION:", 22)) l->target = atof(s + 22);
        else if (!strncmp(s, "#EXT-X-PROGRAM-DATE-TIME:", 25)) at = when(s + 25);
        else if (!strncmp(s, "#EXT-X-DISCONTINUITY", 20) && strncmp(s, "#EXT-X-DISCONTINUITY-S", 22)) gap = 1;
        else if (!strncmp(s, "#EXT-X-ENDLIST", 14)) l->ended = 1;
        else if (!strncmp(s, "#EXTINF:", 8)) {
            dur = atof(s + 8); have = 1; const char *c = memchr(s, ',', n); size_t k = c ? n - (size_t)(c + 1 - s) : 0;
            if (k >= sizeof title) k = sizeof title - 1;
            if (k) memcpy(title, c + 1, k);
            title[k] = 0;
        } else if (n && *s != '#' && have) {
            if (l->n == 64) { memmove(l->p, l->p + 1, 63 * sizeof *l->p); l->n--; }
            hls_piece *p = &l->p[l->n++]; *p = (hls_piece){.seq = seq++, .at = at, .dur = dur, .gap = gap, .url = s, .url_n = (int)n};
            // an ad: inside a marked time, or, in a playlist with such marks, not titled "live" as the broadcast's are
            for (int i = 0; i < nad; i++) if (at >= 0 && at + dur / 2 >= ad[i].from && at + dur / 2 < ad[i].to) p->ad = 1;
            if (l->ads && title[0] && strncmp(title, "live", 4)) p->ad = 1;
            if (at >= 0) at += dur;
            have = gap = 0;
        }
        s = *e ? e + 1 : e;
    }
}

// ---- the stream
#define PIECES 8                                     // fetched ahead (about 16 s at two seconds each)
typedef struct { uint8_t *b; int n, run, last; } piece;   // last: nothing follows in its run
struct hls {
    hls_opt o; char channel[32]; pthread_t th; pthread_mutex_t mu; int quit, state, skipped;
    piece q[PIECES]; int head, count;                // (mu)
    struct { int run; long done; int off; } r[2];    // done: pieces it has finished, counted from the stream's start
    long base;                                       // the number of q[head]
    int run, cut;                                    // run: of the last piece queued. cut: the next one begins another
    char host[2][200]; int port[2]; http_client *http[2];   // 0: the playlists' server, 1: the pieces'
};
static int64_t now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int quit(hls *h) { pthread_mutex_lock(&h->mu); int q = h->quit; pthread_mutex_unlock(&h->mu); return q; }
static void nap(hls *h, int ms) { for (int64_t end = now_ms() + ms; now_ms() < end && !quit(h); ) usleep(20000); }
static void state(hls *h, int s) { pthread_mutex_lock(&h->mu); h->state = s; pthread_mutex_unlock(&h->mu); }

static int get(hls *h, int which, const char *url, size_t url_n, http_resp *r, size_t max) {   // NET_OK: r is to be freed
    int tls = url_n > 8 && !strncmp(url, "https://", 8), skip = tls ? 8 : 7;
    if (!tls && !(h->o.plain && url_n > 7 && !strncmp(url, "http://", 7))) return NET_EPROTO;
    const char *s = url + skip, *end = url + url_n, *slash = memchr(s, '/', (size_t)(end - s)); if (!slash) return NET_EPROTO;
    char host[200]; size_t hl = (size_t)(slash - s); if (!hl || hl >= sizeof host) return NET_EPROTO;
    memcpy(host, s, hl); host[hl] = 0; int port = tls ? 443 : 80; char *c = strchr(host, ':'); if (c) { *c = 0; port = atoi(c + 1); }
    if (!h->http[which] || strcmp(host, h->host[which]) || port != h->port[which]) {
        http_free(h->http[which]); snprintf(h->host[which], sizeof h->host[which], "%s", host); h->port[which] = port;
        if (!(h->http[which] = http_new(host, port, tls))) return NET_ENOMEM;
        http_timeout(h->http[which], 6000);
    }
    char *path = malloc((size_t)(end - slash) + 1); if (!path) return NET_ENOMEM;
    memcpy(path, slash, (size_t)(end - slash)); path[end - slash] = 0;
    for (char *p = path; *p; p++) if ((unsigned char)*p <= ' ') { free(path); return NET_EPROTO; }
    int e = http_request(h->http[which], "GET", path, NULL, NULL, 0, r, max); free(path);
    return e;
}

static void gap(hls *h) {                            // the run ends here
    pthread_mutex_lock(&h->mu);
    h->cut = 1; if (h->count) h->q[(h->head + h->count - 1) % PIECES].last = 1;
    pthread_mutex_unlock(&h->mu);
}
static int put(hls *h, uint8_t *b, int n) {          // waits for room. -1: closing
    for (;;) {
        pthread_mutex_lock(&h->mu);
        if (h->quit) { pthread_mutex_unlock(&h->mu); return -1; }
        if (h->count < PIECES) break;
        pthread_mutex_unlock(&h->mu); usleep(20000);
    }
    if (h->cut || !h->run) { h->run++; h->cut = 0; }
    h->q[(h->head + h->count++) % PIECES] = (piece){b, n, h->run, 0}; h->state = HLS_PLAYING;
    pthread_mutex_unlock(&h->mu); return 0;
}

// One look-up and what it leads to, until the stream ends (1), it fails (-1), or it is closed (0)
static int follow(hls *h) {
    static const int BEHIND = 3;                     // pieces from the end to start at
    char *url = malloc(8192); if (!url) return -1;
    int e = h->o.find(h->o.ctx, h->channel, url, 8192); http_resp r; hls_variant v;
    if (e) { free(url); h->o.log("video: %s", e > 0 ? "no such channel" : "no answer to the look-up"); return e > 0 ? 1 : -1; }
    e = get(h, 0, url, strlen(url), &r, 256 * 1024); free(url);
    if (e != NET_OK) { h->o.log("video: no playlist (%s)", net_strerror(e)); return -1; }
    int st = r.status; e = st == 200 ? hls_pick(r.body, h->o.max_h, &v) : -1; http_resp_free(&r);
    if (st == 404) { h->o.log("video: off air"); return 1; }
    if (e) { h->o.log("video: nothing playable (%d)", st); return -1; }
    h->o.log("video: %dp, %d kbit/s", v.height, v.kbit);
    hls_list *l = malloc(sizeof *l); if (!l) return -1;
    long next = -1; int bad = 0, how = -1, in_ad = 0; int64_t moved = now_ms();
    while (!quit(h)) {
        int64_t t0 = now_ms();
        e = get(h, 0, v.url, strlen(v.url), &r, 1024 * 1024);
        if (e != NET_OK || r.status != 200) {
            int s = e == NET_OK ? r.status : 0; if (e == NET_OK) http_resp_free(&r);
            if (++bad >= 4 || s == 403 || s == 404 || s == 410) { how = s == 404 ? 1 : -1; h->o.log("video: the playlist stopped (%d)", s); break; }
            nap(h, 1000); continue;
        }
        bad = 0; hls_parse(r.body, l);
        if (next < 0 && l->n) {                      // near the live end, but past an ad rather than before one
            int i = l->n > BEHIND ? l->n - BEHIND : 0; next = l->p[i].seq;
        }
        if (l->n && next < l->p[0].seq) { h->o.log("video: %ld pieces missed", l->p[0].seq - next); next = l->p[0].seq; gap(h); }
        if (l->n && next > l->p[l->n - 1].seq + 60) next = l->p[0].seq;   // (the count began again)
        for (int i = 0; i < l->n && !quit(h); i++) {
            hls_piece *p = &l->p[i]; if (p->seq < next) continue;
            next = p->seq + 1; moved = now_ms();
            if (p->ad && !h->o.keep_ads) {
                if (!in_ad) { in_ad = 1; gap(h); h->o.log("video: an ad, left out"); }
                pthread_mutex_lock(&h->mu); h->skipped++; h->state = HLS_AD; pthread_mutex_unlock(&h->mu); continue;
            }
            if (in_ad) h->o.log("video: the stream again, after %d ad pieces in all", h->skipped);
            in_ad = 0; if (p->gap) gap(h);
            http_resp s; e = NET_EIO;
            for (int k = 0; k < 2 && !quit(h); k++) { e = get(h, 1, p->url, (size_t)p->url_n, &s, 8 * 1024 * 1024); if (e == NET_OK) break; nap(h, 200); }
            if (e != NET_OK) { gap(h); continue; }
            if (s.status != 200 || s.len < 188) { http_resp_free(&s); gap(h); continue; }
            uint8_t *b = (uint8_t *)s.body; int n = (int)s.len; free(s.headers);
            if (put(h, b, n)) { free(b); break; }
        }
        int ended = l->ended; http_resp_free(&r);
        if (ended) { how = 1; break; }
        if (now_ms() - moved > 30000) { h->o.log("video: the playlist stands still"); break; }
        int wait = (int)(l->target * 500) - (int)(now_ms() - t0); nap(h, wait < 250 ? 250 : wait > 3000 ? 3000 : wait);
    }
    free(l); if (quit(h)) how = 0;
    return how;
}
static void *run(void *arg) {
    hls *h = arg; int wait = 2000;
    while (!quit(h)) {
        int64_t t0 = now_ms(); int e = follow(h); gap(h);
        if (!e) break;
        state(h, e > 0 ? HLS_OFFLINE : HLS_FAILED);
        if (now_ms() - t0 > 30000) wait = 2000;
        nap(h, e > 0 ? 30000 : wait); if (wait < 60000) wait *= 2;   // again: a channel may come on, a server may come back
    }
    return NULL;
}

hls *hls_open(const char *channel, const hls_opt *o) {
    hls *h = calloc(1, sizeof *h); if (!h) return NULL;
    h->o = *o; snprintf(h->channel, sizeof h->channel, "%s", channel); pthread_mutex_init(&h->mu, NULL);
    pthread_attr_t at; pthread_attr_init(&at); pthread_attr_setstacksize(&at, 1024 * 1024);
    int e = pthread_create(&h->th, &at, run, h); pthread_attr_destroy(&at);
    if (e) { pthread_mutex_destroy(&h->mu); free(h); return NULL; }
    return h;
}
void hls_close(hls *h) {
    if (!h) return;
    pthread_mutex_lock(&h->mu); h->quit = 1; pthread_mutex_unlock(&h->mu); pthread_join(h->th, NULL);
    for (int i = 0; i < h->count; i++) free(h->q[(h->head + i) % PIECES].b);
    http_free(h->http[0]); http_free(h->http[1]); pthread_mutex_destroy(&h->mu); free(h);
}
int hls_state(hls *h) { pthread_mutex_lock(&h->mu); int s = h->state; pthread_mutex_unlock(&h->mu); return s; }
int hls_skipped(hls *h) { pthread_mutex_lock(&h->mu); int s = h->skipped; pthread_mutex_unlock(&h->mu); return s; }
int hls_run(hls *h, int after) {
    int r = 0; pthread_mutex_lock(&h->mu);
    // what's left of runs up to `after` goes: its player has closed
    while (h->count && h->q[h->head].run <= after) { free(h->q[h->head].b); h->head = (h->head + 1) % PIECES; h->count--; h->base++; }
    if (h->count) { r = h->q[h->head].run; for (int i = 0; i < 2; i++) { h->r[i].run = r; h->r[i].done = h->base; h->r[i].off = 0; } }
    pthread_mutex_unlock(&h->mu); return r;
}
int hls_read(hls *h, int run, int w, uint8_t *buf, int len) {
    int got = 0; pthread_mutex_lock(&h->mu);
    if (h->quit || h->r[w].run != run) got = PLAYER_READ_END;
    else {
        long i = h->r[w].done - h->base;
        if (i >= h->count) got = h->cut && h->run == run ? PLAYER_READ_END : 0;
        else {
            piece *p = &h->q[(h->head + i) % PIECES];
            if (p->run != run) got = PLAYER_READ_END;
            else {
                got = p->n - h->r[w].off; if (got > len) got = len;
                memcpy(buf, p->b + h->r[w].off, (size_t)got); h->r[w].off += got;
                if (h->r[w].off == p->n) { h->r[w].off = 0; h->r[w].done++; }
                // a piece both have read is done with
                while (h->count && h->r[0].done > h->base && h->r[1].done > h->base) { free(h->q[h->head].b); h->head = (h->head + 1) % PIECES; h->count--; h->base++; }
            }
        }
    }
    pthread_mutex_unlock(&h->mu); return got;
}
