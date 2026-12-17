// fake_twitch.c - see fake_twitch.h
#include <arpa/inet.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "fake_emote.h"
#include "fake_twitch.h"
volatile fake_twitch FT; char *(*ft_http)(const char *path, int *len); char ft_body[2000];
static int lfd = -1, chat = -1; static pthread_t th; static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;

static uint32_t crc(const uint8_t *p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static size_t chunk(uint8_t *o, const char *type, const uint8_t *d, uint32_t n) {
    uint32_t b = htonl(n); memcpy(o, &b, 4); memcpy(o + 4, type, 4); if (n) memcpy(o + 8, d, n); b = htonl(crc(o + 4, n + 4)); memcpy(o + 8 + n, &b, 4); return n + 12;
}
static size_t png(const uint8_t *px, int w, int h, uint8_t *o) {   // not compressed
    static uint8_t z[40000]; uint8_t hd[13] = {0, 0, 0, (uint8_t)w, 0, 0, 0, (uint8_t)h, 8, 6, 0, 0, 0}; uint32_t a = 1, b = 0; int len = h * (w * 4 + 1), k = 7;
    z[0] = 0x78; z[1] = 1; z[2] = 1; z[3] = (uint8_t)len; z[4] = (uint8_t)(len >> 8); z[5] = (uint8_t)~len; z[6] = (uint8_t)(~len >> 8);
    for (int y = 0; y < h; y++) { z[k++] = 0; memcpy(z + k, px + y * w * 4, (size_t)w * 4); k += w * 4; }
    for (int i = 7; i < k; i++) { a = (a + z[i]) % 65521; b = (b + a) % 65521; }
    z[k++] = (uint8_t)(b >> 8); z[k++] = (uint8_t)b; z[k++] = (uint8_t)(a >> 8); z[k++] = (uint8_t)a;
    memcpy(o, "\x89PNG\r\n\x1a\n", 8); size_t n = 8; n += chunk(o + n, "IHDR", hd, 13); n += chunk(o + n, "IDAT", z, (uint32_t)k); n += chunk(o + n, "IEND", NULL, 0); return n;
}
static void out(int fd, const void *p, size_t n) { while (n) { ssize_t k = send(fd, p, n, MSG_NOSIGNAL); if (k <= 0) return; p = (const char *)p + k; n -= (size_t)k; } }
static int line(int fd, char *l, size_t cap) {
    size_t n = 0; char c;
    while (recv(fd, &c, 1, 0) == 1) { if (c == '\n') { if (n && l[n - 1] == '\r') n--; l[n] = 0; return 1; } if (n + 1 < cap) l[n++] = c; }
    return 0;
}
static void *client(void *arg) {
    int fd = (int)(intptr_t)arg; char l[2048], path[1024]; int first = 1, http = 0, blen = 0;
    while (line(fd, l, sizeof l)) {
        if (first && (!strncmp(l, "GET ", 4) || !strncmp(l, "POST ", 5))) http = 1;
        first = 0;
        if (http) {
            if (sscanf(l, "GET %1000s", path) == 1 || sscanf(l, "POST %1000s", path) == 1) { blen = 0; continue; }
            sscanf(l, "Content-Length: %d", &blen);
            if (l[0]) continue;
            if (blen > 0 && blen < (int)sizeof ft_body) { recv(fd, ft_body, (size_t)blen, MSG_WAITALL); ft_body[blen] = 0; }
            if (ft_http) {
                int len = 0; char *b = ft_http(path, &len), hh[120];
                if (b) { out(fd, hh, (size_t)snprintf(hh, sizeof hh, "HTTP/1.1 200 OK\r\nContent-Length: %d\r\n\r\n", len)); out(fd, b, (size_t)len); free(b); continue; }
            }
            char id[80] = ""; static uint8_t px[84 * 28 * 4], o[50000]; int w, h; char hd[200]; pthread_mutex_lock(&mu); FT.emotes++;
            if (sscanf(path, "/emoticons/v2/%79[^/]/static/dark/1.0", id) == 1 && fake_emote(id, px, &w, &h)) {
                size_t n = png(px, w, h, o); out(fd, hd, (size_t)snprintf(hd, sizeof hd, "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: %zu\r\n\r\n", n)); out(fd, o, n);
            } else { const char *no = "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n"; out(fd, no, strlen(no)); }
            pthread_mutex_unlock(&mu);
            continue;
        }
        pthread_mutex_lock(&mu);
        if (!strncmp(l, "CAP REQ :", 9)) { chat = fd; FT.conns++; if (FT.mute < 2) { const char *a = ":tmi.twitch.tv CAP * ACK :twitch.tv/tags twitch.tv/commands\r\n"; out(fd, a, strlen(a)); } }
        else if (!strncmp(l, "NICK justinfan", 14)) { if (FT.mute < 2) { const char *a = ":tmi.twitch.tv 001 justinfan1 :Welcome, GLHF!\r\n"; out(fd, a, strlen(a)); } }
        else if (!strncmp(l, "JOIN #", 6)) { snprintf((char *)FT.channel, sizeof FT.channel, "%s", l + 6); if (!FT.mute) { char a[200]; out(fd, a, (size_t)snprintf(a, sizeof a, "@emote-only=0;room-id=1;slow=0 :tmi.twitch.tv ROOMSTATE #%s\r\n", l + 6)); } }
        else if (!strncmp(l, "PART #", 6)) { if (strcmp(l + 6, (char *)FT.channel)) FT.bad++; FT.channel[0] = 0; }
        else if (!strncmp(l, "PONG :", 6)) FT.pongs++;
        else if (!strncmp(l, "PING :", 6)) { FT.pings++; if (!FT.mute) { const char *a = ":tmi.twitch.tv PONG tmi.twitch.tv :x\r\n"; out(fd, a, strlen(a)); } }
        else FT.bad++;
        pthread_mutex_unlock(&mu);
    }
    pthread_mutex_lock(&mu); if (chat == fd) { chat = -1; FT.channel[0] = 0; } pthread_mutex_unlock(&mu);
    close(fd); return NULL;
}
static void *serve(void *a) {
    (void)a;
    for (;;) { int fd = accept(lfd, NULL, NULL); if (fd < 0) return NULL; if (FT.refuse) { close(fd); continue; } pthread_t t; pthread_create(&t, NULL, client, (void *)(intptr_t)fd); pthread_detach(t); }
}
int ft_start(void) {
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)}; socklen_t n = sizeof a;
    lfd = socket(AF_INET, SOCK_STREAM, 0); if (bind(lfd, (struct sockaddr *)&a, sizeof a) || listen(lfd, 8)) { perror("fake twitch"); exit(1); }
    getsockname(lfd, (struct sockaddr *)&a, &n); pthread_create(&th, NULL, serve, NULL); return ntohs(a.sin_port);
}
void ft_raw(const char *b, int n) { pthread_mutex_lock(&mu); if (chat >= 0) out(chat, b, (size_t)n); pthread_mutex_unlock(&mu); }
void ft_line(const char *f, ...) { char b[9000]; va_list v; va_start(v, f); int n = vsnprintf(b, sizeof b - 2, f, v); va_end(v); memcpy(b + n, "\r\n", 2); ft_raw(b, n + 2); }
void ft_say(const char *user, const char *tags, const char *text) {
    char low[80]; int i = 0; for (; user[i] && i < 79; i++) low[i] = (char)(user[i] | 32); low[i] = 0;
    unsigned id = 7; for (const char *s = user; *s; s++) id = id * 31 + (unsigned char)*s;
    ft_line("@%sdisplay-name=%s;user-id=%u :%s!%s@%s.tmi.twitch.tv PRIVMSG #%s :%s", tags, user, id % 100000, low, low, low, FT.channel, text);
}
void ft_drop(void) { pthread_mutex_lock(&mu); if (chat >= 0) shutdown(chat, SHUT_RDWR); pthread_mutex_unlock(&mu); }
void ft_stop(void) { shutdown(lfd, SHUT_RDWR); close(lfd); pthread_join(th, NULL); ft_drop(); usleep(50000); }
