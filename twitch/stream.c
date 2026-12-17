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
            else if (c == 'u') { unsigned u = 0; int used = 0; if (sscanf(s, "%4x%n", &u, &used) != 1 || used != 4 || !u || u > 126) return -1; s += 4; c = (int)u; }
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
int tw_find_stream(void *ctx, const char *channel, char *url, size_t n) {
    (void)ctx; char name[TW_CHANNEL], body[400]; if (tw_channel_name(channel, name)) return 1;   // (letters, digits and _ only from here)
    int len = snprintf(body, sizeof body, "{\"query\":\"{streamPlaybackAccessToken(channelName:\\\"%s\\\",params:{platform:\\\"web\\\",playerBackend:\\\"mediaplayer\\\",playerType:\\\"site\\\"}){value signature}}\"}", name);
    http_client *h = http_new(tw_stream_hosts.api, tw_stream_hosts.port, tw_stream_hosts.tls); if (!h) return -1;
    http_timeout(h, 8000); http_resp r; char *value = malloc(4096), sig[200]; int e = -1;
    if (value && http_request(h, "POST", "/gql", "Client-ID: " WEB_CLIENT "\r\nContent-Type: application/json\r\n", body, (size_t)len, &r, 64 * 1024) == NET_OK) {
        if (r.status == 200 && strstr(r.body, "\"streamPlaybackAccessToken\":null") && !strstr(r.body, "\"errors\"")) e = 1;
        else if (r.status == 200 && !tw_json_string(r.body, "value", value, 4096) && !tw_json_string(r.body, "signature", sig, sizeof sig)) {
            size_t at = 0;
            e = add(url, n, &at, tw_stream_hosts.usher, 0) || add(url, n, &at, "/api/channel/hls/", 0) || add(url, n, &at, name, 0)
                || add(url, n, &at, ".m3u8?allow_source=true&allow_audio_only=true&fast_bread=true&player_backend=mediaplayer&supported_codecs=h264&sig=", 0)
                || add(url, n, &at, sig, 1) || add(url, n, &at, "&token=", 0) || add(url, n, &at, value, 1) ? -1 : 0;
        }
        http_resp_free(&r);
    }
    free(value); http_free(h); return e;
}
