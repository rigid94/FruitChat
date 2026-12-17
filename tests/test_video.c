// test_video.c - the playlists, the ad filter, and a made-up broadcast played four times as fast as it's watched
#include <stdarg.h>
#include "bc7.h"
#include "check.h"
#include "broadcast.h"
#include "stream.h"
#include "vid.h"
static char logged[4000];
static void lg(const char *f, ...) { va_list a; va_start(a, f); size_t n = strlen(logged); if (n < 3800) vsnprintf(logged + n, sizeof logged - n, f, a); va_end(a); }
static uint8_t frame[BC7_BYTES], rgb[BC7_SIDE * BC7_SIDE * 3];
static int red(void) { fs_bc7_unpack(frame, BC7_SIDE, rgb); long r = 0, o = 0; for (int i = 0; i < BC7_SIDE * BC7_SIDE; i++) { r += rgb[i * 3]; o += rgb[i * 3 + 1] + rgb[i * 3 + 2]; } return r > 180L * BC7_SIDE * BC7_SIDE && o < 60L * BC7_SIDE * BC7_SIDE; }
static int pics, reds, sound, seen_ad, plays_after; static double loud;
static void watch(vid *v, int ms) {             // take sound four times as fast as it plays
    static int16_t pcm[1024]; int64_t t0 = bc_now(), took = 0;
    while (bc_now() - t0 < ms) {
        while (took < (bc_now() - t0) * 48 * 4) { int n = vid_audio(v, pcm, 512); if (!n) { took = (bc_now() - t0) * 48 * 4; break; } sound += n; took += n; for (int i = 0; i < n * 2; i++) loud += abs(pcm[i]); }
        if (vid_frame(v, frame)) { pics++; if (pics % 8 == 0 && red()) reds++; }
        int s = vid_state(v); if (s == VID_AD) seen_ad = 1; if (s == VID_PLAYING && seen_ad) plays_after = 1;
        usleep(4000);
    }
}
static void zero(void) { pics = reds = sound = seen_ad = plays_after = 0; loud = 0; bc_ad_fetched = bc_live_fetched = 0; }
int main(void) {
    static hls_list l; hls_variant v;
    // ---- playlists
    CHECK(!hls_pick("#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=1,RESOLUTION=1280x720,CODECS=\"avc1.4D,mp4a\"\nhttps://a/720\n#EXT-X-STREAM-INF:RESOLUTION=640x360,CODECS=\"avc1.4D,mp4a\"\r\nhttps://a/360\r\n#EXT-X-STREAM-INF:RESOLUTION=852x480,CODECS=\"hvc1.1\"\nhttps://a/480\n", 480, &v) && !strcmp(v.url, "https://a/360") && v.height == 360);
    CHECK(!hls_pick("#EXT-X-STREAM-INF:RESOLUTION=1920x1080\nhttps://a/1080\n#EXT-X-STREAM-INF:RESOLUTION=1280x720\nhttps://a/720\n", 360, &v) && v.height == 720);
    CHECK(hls_pick("#EXTM3U\n#EXT-X-STREAM-INF:CODECS=\"mp4a.40.2\"\nhttps://a/audio\n", 360, &v) && hls_pick("", 360, &v) && hls_pick("#EXT-X-STREAM-INF:RESOLUTION=1x1", 360, &v));
#define R "#EXT-X-DATERANGE:ID=\"stitched-ad-9\",CLASS=\"twitch-stitched-ad\",START-DATE=\"2026-12-17T10:00:02.500Z\",DURATION=4\n"
#define T(s) "#EXT-X-PROGRAM-DATE-TIME:2026-12-17T10:00:" s "Z\n"
    hls_parse("#EXTM3U\n#EXT-X-TARGETDURATION:6\n#EXT-X-MEDIA-SEQUENCE:100\n" T("00.500") "#EXTINF:2.0,live\nhttps://s/1\n#EXT-X-DISCONTINUITY\n" T("02.500") "#EXTINF:2.0,\nhttps://s/2\n#EXTINF:2.0,\nhttps://s/3\n#EXT-X-DISCONTINUITY\n" T("06.500") "#EXTINF:2.0,live\nhttps://s/4\n#EXT-X-TWITCH-PREFETCH:https://s/5\n" R, &l);
    CHECK(l.n == 4 && l.target == 6 && l.p[0].seq == 100 && l.p[3].seq == 103 && l.ads && !l.ended); CHECK(!l.p[0].ad && l.p[1].ad && l.p[2].ad && !l.p[3].ad); CHECK(!l.p[0].gap && l.p[1].gap && !l.p[2].gap && l.p[3].gap); CHECK(l.p[3].url_n == 11 && !strncmp(l.p[3].url, "https://s/4", 11));
    hls_parse("#EXT-X-DATERANGE:ID=\"stitched-ad-1\"\n#EXTINF:2,Some Brand|7\nx\n#EXTINF:2,live\ny\n", &l); CHECK(l.p[0].ad && !l.p[1].ad);                      // (no times: the titles say)
    hls_parse("#EXT-X-DATERANGE:ID=\"source-1\",CLASS=\"twitch-stream-source\",START-DATE=\"2026-12-17T10:00:00Z\",DURATION=99\n" T("00") "#EXTINF:2,My own title\nx\n#EXT-X-ENDLIST\n", &l); CHECK(l.n == 1 && !l.p[0].ad && l.ended);   // (not an ad)
    { static char b[20000]; b[0] = 0; for (int i = 0; i < 200; i++) sprintf(b + strlen(b), "#EXTINF:2,live\nu%d\n", i); hls_parse(b, &l); CHECK(l.n == 64 && l.p[63].seq == 199 && l.p[0].seq == 136); }
    { static char b[600]; srand(5); const char S[] = "#EXTINF:,\n\"=DATERANGE-X0123Z.T:live\rh"; for (int k = 0; k < 20000; k++) { int n = rand() % 500; for (int i = 0; i < n; i++) b[i] = S[rand() % (int)(sizeof S - 1)]; b[n] = 0; hls_parse(b, &l); hls_pick(b, 360, &v); } }
    // ---- the broadcast, with an ad in it
    bc_start(ft_start()); hls_opt o = {.find = bc_find, .plain = 1, .max_h = 360, .log = lg};
    vid *x = vid_open("somebody", &o); CHECK(x != NULL); watch(x, 9000);
    printf("%d pictures, %.1f s of sound, %d pieces, %d ad pieces left out\n", pics, sound / 48000., bc_live_fetched, vid_skipped(x));
    CHECK(pics > 400 && sound > 48000 * 15 && loud / sound > 500); CHECK(seen_ad && plays_after); CHECK(reds == 0 && bc_ad_fetched == 0 && vid_skipped(x) == 4);
    vid_close(x);
    // the filter off: the ad plays
    usleep(200000); zero(); bc_t0 = bc_now(); o.keep_ads = 1; x = vid_open("somebody", &o); watch(x, 8000); CHECK(reds > 3 && bc_ad_fetched == 4 && vid_skipped(x) == 0 && !seen_ad); vid_close(x); o.keep_ads = 0;
    // an ad first (what a new viewer gets): wait for the stream, then play
    usleep(200000); zero(); bc_ad_from = 0; bc_ad_n = 8; bc_t0 = bc_now(); x = vid_open("somebody", &o); watch(x, 7000); CHECK(seen_ad && plays_after && reds == 0 && bc_ad_fetched == 0 && pics > 100);
    vid_close(x);
    // ---- the look-up
    { static char u[8192], us[60], s[8]; tw_stream_hosts = (tw_stream_at){"127.0.0.1", bc_port, 0, us}; snprintf(us, sizeof us, "http://127.0.0.1:%d", bc_port);
      CHECK(!tw_find_stream(NULL, "SomeBody", u, sizeof u) && strstr(u, "/api/channel/hls/somebody.m3u8?") && strstr(u, "&sig=0f1e2d&token=%7B%22channel%22%3A%22somebody%22%2C%22x%22%3A%22a%26b%20c%22%7D"));
      CHECK(strstr(ft_body, "channelName:\\\"somebody\\\"")); CHECK(tw_find_stream(NULL, "somebody", u, 100) == -1 && tw_find_stream(NULL, "a\"){x", u, sizeof u) == 1);
      bc_api = 1; CHECK(tw_find_stream(NULL, "somebody", u, sizeof u) == 1); bc_api = 2; CHECK(tw_find_stream(NULL, "somebody", u, sizeof u) == -1); bc_api = 3; CHECK(tw_find_stream(NULL, "somebody", u, sizeof u) == -1); bc_api = 0;
      CHECK(tw_json_string("{\"a\":\"12345678\"}", "a", s, 8) == -1 && tw_json_string("{\"a\":\"12\\", "a", s, 8) == -1 && tw_json_string("{\"a\":\"1\\u00", "a", s, 8) == -1 && tw_json_string("{\"a\":3}", "a", s, 8) == -1 && !tw_json_string("{\"a\": \"1\\/2\"}", "a", s, 8) && !strcmp(s, "1/2"));
      { tw_live t[20]; CHECK(tw_trending(t, 20) == 3 && !strcmp(t[0].login, "somebody") && !strcmp(t[0].name, "SomeBody") && t[0].viewers == 184210 && !strcmp(t[0].game, "Pok\xC3\xA9mon \"Night\"") && !strcmp(t[1].login, "salt_marsh") && !strcmp(t[2].name, "quiet_cove") && !t[2].game[0]);
        CHECK(strstr(ft_body, "first:20")); CHECK(tw_trending(t, 1) == 1); bc_api = 3; CHECK(tw_trending(t, 20) == -1); bc_api = 0; CHECK(tw_trending_parse("{\"data\":{\"streams\":null}}", t, 20) == -1 && tw_trending_parse("{\"streams\":{\"edges\":[]}}", t, 20) == 0);
        static char b[700]; static const char *const P[] = {"\"node\":{", "\"game\":", "\"login\":\"", "\"displayName\":\"", "\"viewersCount\":", "\\u", "\\", "\"", "{", "9", "ab", "null"}; srand(7);
        for (int k = 0; k < 20000; k++) { strcpy(b, "\"streams\":{"); for (int i = rand() % 40; i > 0; i--) strcat(b, P[rand() % 12]); tw_trending_parse(b, t, 20); } }
      o.find = tw_find_stream; zero(); bc_ad_n = 0; bc_t0 = bc_now(); x = vid_open("somebody", &o); watch(x, 4000); CHECK(pics > 100 && sound > 48000 && strstr(bc_asked, "token=")); }
    // the server goes away, and comes back
    bc_gone = 1; watch(x, 6000); CHECK(vid_state(x) == VID_FAILED || vid_state(x) == VID_LOADING || vid_state(x) == VID_OFFLINE); vid_close(x); bc_gone = 0;
    o.find = bc_find; x = vid_open("offline", &o); usleep(200000); CHECK(vid_state(x) == VID_OFFLINE); vid_close(x); x = vid_open("broken", &o); usleep(200000); CHECK(vid_state(x) == VID_FAILED); vid_close(x);
    for (int i = 0; i < 10; i++) { x = vid_open("somebody", &o); usleep((unsigned)(i * 40000)); vid_close(x); }   // on and off, fast
    usleep(1500000); CHECK(!strstr(logged, "http") && !strstr(logged, "somebody") && !strstr(logged, "0f1e2d")); ft_stop();
    return done();
}
