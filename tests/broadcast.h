// broadcast.h - a made-up live stream for the fake Twitch, from build/testmedia (tools/testmedia.sh): a new piece every
// BC_MS, ads where the stream has them marked as Twitch marks them. A master playlist at /master.m3u8
#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fake_twitch.h"
static char bc_asked[1000]; static int bc_api; static int bc_port, bc_ms = 500, bc_ad_from = 8, bc_ad_n = 4, bc_gone; static volatile int bc_ad_fetched, bc_live_fetched; static int64_t bc_t0;
static int64_t bc_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static char *bc_serve(const char *path, int *len) {
    if (bc_gone) return NULL;
    if (!strcmp(path, "/gql") && strstr(ft_body, "{streams(")) {   // the most viewed, not in order
        const char *a = bc_api ? "<html>" : "{\"data\":{\"streams\":{\"edges\":[{\"node\":{\"viewersCount\":950,\"broadcaster\":{\"login\":\"quiet_cove\",\"displayName\":\"\xE9\x9D\x99\"},\"game\":null}},"
            "{\"node\":{\"viewersCount\":184210,\"broadcaster\":{\"login\":\"somebody\",\"displayName\":\"SomeBody\"},\"game\":{\"displayName\":\"Pok\\u00e9mon \\\"Night\\\"\"}}},"
            "{\"node\":{\"viewersCount\":9,\"broadcaster\":null,\"game\":null}},{\"node\":{\"viewersCount\":42150,\"broadcaster\":{\"login\":\"salt_marsh\",\"displayName\":\"Salt_Marsh\"},\"game\":{\"displayName\":\"Just Talking\"}}}]}}}";
        *len = (int)strlen(a); return strdup(a);
    }
    if (!strcmp(path, "/gql")) {                                 // the look-up: a pass with quotes and a \\u in it, as JSON in JSON
        const char *a = !bc_api ? "{\"data\":{\"streamPlaybackAccessToken\":{\"value\":\"{\\\"channel\\\":\\\"somebody\\\",\\\"x\\\":\\\"a\\u0026b c\\\"}\",\"signature\":\"0f1e2d\",\"__typename\":\"T\"}}}"
            : bc_api == 1 ? "{\"data\":{\"streamPlaybackAccessToken\":null}}" : bc_api == 2 ? "{\"errors\":[{\"message\":\"failed integrity check\"}],\"data\":{\"streamPlaybackAccessToken\":null}}" : "<html>";
        *len = (int)strlen(a); return strdup(a);
    }
    if (!strncmp(path, "/api/channel/hls/somebody.m3u8?", 31)) { snprintf(bc_asked, sizeof bc_asked, "%s", path); path = "/master.m3u8"; }
    if (!strncmp(path, "/master.m3u8", 12)) {
        char *b = malloc(2000); *len = sprintf(b, "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=6000000,RESOLUTION=1920x1080,CODECS=\"avc1.640028,mp4a.40.2\",VIDEO=\"chunked\"\nhttp://127.0.0.1:%d/no.m3u8\n"
            "#EXT-X-STREAM-INF:BANDWIDTH=630000,RESOLUTION=640x360,CODECS=\"avc1.4D401F,mp4a.40.2\",VIDEO=\"360p30\"\nhttp://127.0.0.1:%d/360.m3u8\n"
            "#EXT-X-STREAM-INF:BANDWIDTH=230000,RESOLUTION=284x160,CODECS=\"avc1.4D401F,mp4a.40.2\",VIDEO=\"160p30\"\nhttp://127.0.0.1:%d/no.m3u8\n"
            "#EXT-X-STREAM-INF:BANDWIDTH=160000,CODECS=\"mp4a.40.2\",VIDEO=\"audio_only\"\nhttp://127.0.0.1:%d/no.m3u8\n", bc_port, bc_port, bc_port, bc_port); return b;
    }
    if (!strncmp(path, "/360.m3u8", 9)) {
        int top = 4 + (int)((bc_now() - bc_t0) / bc_ms), from = top - 6 < 0 ? 0 : top - 6; char *b = malloc(8000), d[64]; int n = sprintf(b, "#EXTM3U\n#EXT-X-VERSION:3\n#EXT-X-TARGETDURATION:1\n#EXT-X-MEDIA-SEQUENCE:%d\n", from);
        if (bc_ad_n && top > bc_ad_from && from < bc_ad_from + bc_ad_n) { time_t t = 1700000000 + bc_ad_from * 2; strftime(d, sizeof d, "%Y-%m-%dT%H:%M:%S", gmtime(&t)); n += sprintf(b + n, "#EXT-X-DATERANGE:ID=\"stitched-ad-1\",CLASS=\"twitch-stitched-ad\",START-DATE=\"%s.000Z\",DURATION=%d.0,X-TV-TWITCH-AD-POD-LENGTH=\"1\"\n", d, bc_ad_n * 2); }
        for (int i = from; i < top; i++) {
            int ad = i >= bc_ad_from && i < bc_ad_from + bc_ad_n; time_t t = 1700000000 + i * 2; strftime(d, sizeof d, "%Y-%m-%dT%H:%M:%S", gmtime(&t));
            if (i == bc_ad_from || i == bc_ad_from + bc_ad_n) n += sprintf(b + n, "#EXT-X-DISCONTINUITY\n");
            n += sprintf(b + n, "#EXT-X-PROGRAM-DATE-TIME:%s.000Z\n#EXTINF:2.000,%s\nhttp://127.0.0.1:%d/%s%d.ts\n", d, ad ? "Brand|1" : "live", bc_port, ad ? "ad" : "live", ad ? i - bc_ad_from : i % 20);
        }
        *len = n; return b;
    }
    char name[40]; int k;
    if (sscanf(path, "/%39[a-z]%d.ts", name, &k) == 2 && (!strcmp(name, "live") || !strcmp(name, "ad"))) {
        char f[120]; snprintf(f, sizeof f, "build/testmedia/%s%d.ts", name, k); FILE *i = fopen(f, "rb"); if (!i) return NULL;
        if (name[0] == 'a') bc_ad_fetched++; else bc_live_fetched++;
        fseek(i, 0, SEEK_END); *len = (int)ftell(i); rewind(i); char *b = malloc((size_t)*len); *len = (int)fread(b, 1, (size_t)*len, i); fclose(i); return b;
    }
    return NULL;
}
static void bc_start(int port) { bc_port = port; bc_t0 = bc_now(); ft_http = bc_serve; }
static int bc_find(void *ctx, const char *channel, char *url, size_t n) { (void)ctx; if (!strcmp(channel, "offline")) return 1; if (!strcmp(channel, "broken")) return -1; snprintf(url, n, "http://127.0.0.1:%d/master.m3u8?x=1", bc_port); return 0; }
