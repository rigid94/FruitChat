// stream.c - see stream.h
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "net.h"
#include "stream.h"
#include "tw.h"
tw_stream_at tw_stream_hosts = {"gql.twitch.tv", 443, 1, "https://usher.ttvnw.net"};
#define WEB_CLIENT "kimne78kx3ncx6brgo4mv6wki5h1ko"   // the web player's public client id, the same for every visitor

int tw_json_string(const char *j, const char *key, char *out, size_t n) {
    char k[64]; snprintf(k, sizeof k, "\"%s\":", key); const char *s = strstr(j, k); if (!s || !n) return -1;
    for (s += strlen(k); *s == ' '; s++) {}
    if (*s++ != '"') return -1;
    size_t o = 0;
    while (*s && *s != '"') {
        int c = (unsigned char)*s++;
        if (c == '\\') {
            c = *s; if (!c) return -1;
            s++;
            if (c == 'n') c = '\n'; else if (c == 't') c = '\t'; else if (c == 'r') c = '\r'; else if (c == 'b') c = '\b'; else if (c == 'f') c = '\f';
            else if (c == 'u') { unsigned u = 0; int used = 0; if (sscanf(s, "%4x%n", &u, &used) != 1 || used != 4 || !u) return -1;
                s += 4; if (u >= 0xD800 && u < 0xE000) u = '?';
                if (o + 4 >= n) return -1;
                if (u >= 0x800) { out[o++] = (char)(0xE0 | u >> 12); out[o++] = (char)(0x80 | (u >> 6 & 63)); c = 0x80 | (u & 63); }
                else if (u >= 0x80) { out[o++] = (char)(0xC0 | u >> 6); c = 0x80 | (u & 63); }
                else c = (int)u;
            }
        }
        if (o + 1 >= n) return -1;
        out[o++] = (char)c;
    }
    if (*s != '"') return -1;
    out[o] = 0; return 0;
}
static int add(char *o, size_t n, size_t *at, const char *s, int escape) {
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s; int plain = !escape || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr("-_.~", c);
        if (*at + 4 > n) return -1;
        if (plain) o[(*at)++] = (char)c; else *at += (size_t)sprintf(o + *at, "%%%02X", c);
    }
    o[*at] = 0; return 0;
}
static int ask(const char *body, size_t len, http_resp *r) {   // 0: a 200 answer in *r, to be freed
    http_client *h = http_new(tw_stream_hosts.api, tw_stream_hosts.port, tw_stream_hosts.tls); if (!h) return -1;
    http_timeout(h, 8000); int e = http_request(h, "POST", "/gql", "Client-ID: " WEB_CLIENT "\r\nContent-Type: application/json\r\n", body, len, r, 128 * 1024);
    http_free(h); if (e != NET_OK) return -1;
    if (r->status != 200) { http_resp_free(r); return -1; }
    return 0;
}
int tw_find_stream(void *ctx, const char *channel, char *url, size_t n) {
    (void)ctx; char name[TW_CHANNEL], body[400]; if (tw_channel_name(channel, name)) return 1;   // (letters, digits and _ only from here)
    int len = snprintf(body, sizeof body, "{\"query\":\"{streamPlaybackAccessToken(channelName:\\\"%s\\\",params:{platform:\\\"web\\\",playerBackend:\\\"mediaplayer\\\",playerType:\\\"site\\\"}){value signature}}\"}", name);
    http_resp r; if (ask(body, (size_t)len, &r)) return -1;
    char *value = malloc(4096), sig[200]; int e = -1;
    if (!value) ;
    else if (strstr(r.body, "\"streamPlaybackAccessToken\":null") && !strstr(r.body, "\"errors\"")) e = 1;
    else if (!tw_json_string(r.body, "value", value, 4096) && !tw_json_string(r.body, "signature", sig, sizeof sig)) {
        size_t at = 0;
        e = add(url, n, &at, tw_stream_hosts.usher, 0) || add(url, n, &at, "/api/channel/hls/", 0) || add(url, n, &at, name, 0)
            || add(url, n, &at, ".m3u8?allow_source=true&allow_audio_only=true&fast_bread=true&player_backend=mediaplayer&supported_codecs=h264&sig=", 0)
            || add(url, n, &at, sig, 1) || add(url, n, &at, "&token=", 0) || add(url, n, &at, value, 1) ? -1 : 0;
    }
    free(value); http_resp_free(&r); return e;
}

// ---- the most viewed
static int by_viewers(const void *a, const void *b) { int x = ((const tw_live *)a)->viewers, y = ((const tw_live *)b)->viewers; return (y > x) - (y < x); }
int tw_trending_parse(const char *j, tw_live *out, int max) {
    static const char NODE[] = "\"node\":{"; int n = 0; const char *s = strstr(j, "\"streams\":{"); if (!s) return -1;
    for (s = strstr(s, NODE); s && n < max; ) {
        s += sizeof NODE - 1; const char *e = strstr(s, NODE); size_t k = e ? (size_t)(e - s) : strlen(s); char b[2000], login[64]; tw_live v = {0};
        if (k < sizeof b) {
            memcpy(b, s, k); b[k] = 0; char *g = strstr(b, "\"game\":"), *c = strstr(b, "\"viewersCount\":"); v.viewers = c ? atoi(c + 15) : 0;
            if (g) { if (g[7] == '{') tw_json_string(g, "displayName", v.game, sizeof v.game); *g = 0; }   // (cut: the name before it is the streamer's)
            if (c && !tw_json_string(b, "login", login, sizeof login) && !tw_channel_name(login, v.login)) {
                int plain = !tw_json_string(b, "displayName", v.name, sizeof v.name) && v.name[0];
                for (const char *p = v.name; *p; p++) if ((unsigned char)*p < ' ' || (unsigned char)*p > 126) plain = 0;
                if (!plain) snprintf(v.name, sizeof v.name, "%s", v.login);
                out[n++] = v;
            }
        }
        s = e;
    }
    qsort(out, (size_t)n, sizeof *out, by_viewers); return n;
}
int tw_trending(tw_live *out, int max) {
    char body[300]; int len = snprintf(body, sizeof body, "{\"query\":\"{streams(first:%d){edges{node{viewersCount broadcaster{login displayName} game{displayName}}}}}\"}", max);
    http_resp r; if (ask(body, (size_t)len, &r)) return -1;
    int n = tw_trending_parse(r.body, out, max); http_resp_free(&r); return n;
}
