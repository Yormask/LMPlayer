/* Utilities, tag + duration reading, music library scanning/cache, .m3u8 playlists, settings. */
#define _GNU_SOURCE
#include "rp.h"
#include <dirent.h>
#include <errno.h>
#include <spawn.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

extern char **environ;

/* ---------- utils ---------- */
char *xstrdup(const char *s) { if (!s) return NULL; size_t n = strlen(s) + 1; char *p = malloc(n); memcpy(p, s, n); return p; }
void *xrealloc(void *p, size_t n) { void *q = realloc(p, n ? n : 1); if (!q) { fprintf(stderr, "out of memory\n"); exit(1); } return q; }
void mkdirs(const char *p) {
    char b[MAXP]; snprintf(b, sizeof b, "%s", p);
    for (char *s = b + 1; *s; s++) if (*s == '/') { *s = 0; mkdir(b, 0755); *s = '/'; }
    mkdir(b, 0755);
}
static char CFG[MAXP], DATA[MAXP], EXE[MAXP];
const char *cfg_dir(void) {
#ifdef __ANDROID__
    if (!CFG[0]) { snprintf(CFG, sizeof CFG, "%s/config", android_files_dir()); mkdirs(CFG); char p[MAXP]; snprintf(p, sizeof p, "%s/playlists", CFG); mkdirs(p); }
#endif
    if (!CFG[0]) {
        const char *x = getenv("XDG_CONFIG_HOME"), *h = getenv("HOME");
        char old[MAXP];
        if (x && *x) { snprintf(CFG, sizeof CFG, "%s/lmplayer", x); snprintf(old, sizeof old, "%s/retroplayer", x); }
        else { snprintf(CFG, sizeof CFG, "%s/.config/lmplayer", h ? h : "."); snprintf(old, sizeof old, "%s/.config/retroplayer", h ? h : "."); }
        if (!is_dir(CFG) && is_dir(old)) rename(old, CFG);
        mkdirs(CFG); char p[MAXP]; snprintf(p, sizeof p, "%s/playlists", CFG); mkdirs(p);
    }
    return CFG;
}
const char *data_dir(void) {
#ifdef __ANDROID__
    if (!DATA[0]) { snprintf(DATA, sizeof DATA, "%s", android_files_dir()); char p[MAXP]; snprintf(p, sizeof p, "%s/skins", DATA); mkdirs(p); }
#endif
    if (!DATA[0]) {
        const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
        char old[MAXP];
        if (x && *x) { snprintf(DATA, sizeof DATA, "%s/lmplayer", x); snprintf(old, sizeof old, "%s/retroplayer", x); }
        else { snprintf(DATA, sizeof DATA, "%s/.local/share/lmplayer", h ? h : "."); snprintf(old, sizeof old, "%s/.local/share/retroplayer", h ? h : "."); }
        if (!is_dir(DATA) && is_dir(old)) rename(old, DATA);
        char p[MAXP]; snprintf(p, sizeof p, "%s/skins", DATA); mkdirs(p);
    }
    return DATA;
}
const char *exe_dir(void) {
    if (!EXE[0]) {
        ssize_t n = readlink("/proc/self/exe", EXE, sizeof EXE - 1);
        if (n > 0) { EXE[n] = 0; char *s = strrchr(EXE, '/'); if (s) *s = 0; } else strcpy(EXE, ".");
    }
    return EXE;
}
bool is_dir(const char *p) { struct stat s; return stat(p, &s) == 0 && S_ISDIR(s.st_mode); }
bool file_exists(const char *p) { struct stat s; return stat(p, &s) == 0; }
const char *base_name(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
bool is_audio_file(const char *name) {
    const char *e = strrchr(name, '.'); if (!e) return false;
    return !strcasecmp(e, ".mp3") || !strcasecmp(e, ".flac") || !strcasecmp(e, ".ogg") || !strcasecmp(e, ".oga") || !strcasecmp(e, ".wav");
}
int utf8_next(const char **s) {
    const unsigned char *p = (const unsigned char *)*s; int c = *p;
    if (!c) return 0;
    if (c < 0x80) { *s += 1; return c; }
    if ((c & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) { *s += 2; return ((c & 31) << 6) | (p[1] & 63); }
    if ((c & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) { *s += 3; return ((c & 15) << 12) | ((p[1] & 63) << 6) | (p[2] & 63); }
    if ((c & 0xF8) == 0xF0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 && (p[3] & 0xC0) == 0x80) { *s += 4; return ((c & 7) << 18) | ((p[1] & 63) << 12) | ((p[2] & 63) << 6) | (p[3] & 63); }
    *s += 1; return 0xFFFD;
}
int utf8_put(char *o, int cp) {
    if (cp < 0x80) { o[0] = cp; return 1; }
    if (cp < 0x800) { o[0] = 0xC0 | (cp >> 6); o[1] = 0x80 | (cp & 63); return 2; }
    if (cp < 0x10000) { o[0] = 0xE0 | (cp >> 12); o[1] = 0x80 | ((cp >> 6) & 63); o[2] = 0x80 | (cp & 63); return 3; }
    o[0] = 0xF0 | (cp >> 18); o[1] = 0x80 | ((cp >> 12) & 63); o[2] = 0x80 | ((cp >> 6) & 63); o[3] = 0x80 | (cp & 63); return 4;
}
void run_detached(const char *prog, const char *arg) {
#ifdef __ANDROID__
    (void)prog; (void)arg; /* no desktop helpers to start on a phone */
#else
    pid_t pid; char *argv[] = {(char *)prog, (char *)arg, NULL};
    posix_spawnp(&pid, prog, NULL, NULL, argv, environ);
#endif
}

/* ---------- track lists ---------- */
void track_free(Track *t) { free(t->path); free(t->title); free(t->artist); free(t->album); memset(t, 0, sizeof *t); }
Track track_dup(const Track *t) { Track r = *t; r.sel = 0; r.path = xstrdup(t->path); r.title = xstrdup(t->title); r.artist = xstrdup(t->artist); r.album = xstrdup(t->album); return r; }
void tl_push(TrackList *l, Track t) { if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 64; l->v = xrealloc(l->v, l->cap * sizeof(Track)); } l->v[l->n++] = t; }
void tl_insert(TrackList *l, int at, Track t) { tl_push(l, t); if (at < 0) at = 0; if (at >= l->n - 1) return; memmove(l->v + at + 1, l->v + at, (l->n - 1 - at) * sizeof(Track)); l->v[at] = t; }
void tl_remove(TrackList *l, int i) { if (i < 0 || i >= l->n) return; track_free(&l->v[i]); memmove(l->v + i, l->v + i + 1, (l->n - i - 1) * sizeof(Track)); l->n--; }
void tl_clear(TrackList *l) { for (int i = 0; i < l->n; i++) track_free(&l->v[i]); free(l->v); memset(l, 0, sizeof *l); }
const char *track_label(const Track *t, char *buf, int n) {
    if (t->artist && *t->artist) snprintf(buf, n, "%s - %s", t->artist, t->title ? t->title : base_name(t->path));
    else snprintf(buf, n, "%s", t->title ? t->title : base_name(t->path));
    return buf;
}

/* ---------- text decoding ---------- */
static const unsigned short CP1251[64] = {
 0x0402,0x0403,0x201A,0x0453,0x201E,0x2026,0x2020,0x2021,0x20AC,0x2030,0x0409,0x2039,0x040A,0x040C,0x040B,0x040F,
 0x0452,0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x0098,0x2122,0x0459,0x203A,0x045A,0x045C,0x045B,0x045F,
 0x00A0,0x040E,0x045E,0x0408,0x00A4,0x0490,0x00A6,0x00A7,0x0401,0x00A9,0x0404,0x00AB,0x00AC,0x00AD,0x00AE,0x0407,
 0x00B0,0x00B1,0x0406,0x0456,0x0491,0x00B5,0x00B6,0x00B7,0x0451,0x2116,0x0454,0x00BB,0x0458,0x0405,0x0455,0x0457};
static char *dec_8bit(const unsigned char *b, int n) {
    int hi = 0, letters = 0;
    for (int i = 0; i < n; i++) { if (b[i] >= 0xC0) hi++; if (b[i] >= 0x41) letters++; }
    bool cyr = hi && hi * 10 > letters * 4;
    char *o = malloc(n * 3 + 1); int k = 0;
    for (int i = 0; i < n && b[i]; i++) {
        int c = b[i];
        if (cyr && c >= 0xC0) c = 0x410 + (c - 0xC0); else if (cyr && c >= 0x80) c = CP1251[c - 0x80];
        k += utf8_put(o + k, c);
    }
    o[k] = 0; return o;
}
static char *dec_utf16(const unsigned char *b, int n, bool le) {
    char *o = malloc(n * 2 + 4); int k = 0;
    if (n >= 2 && b[0] == 0xFF && b[1] == 0xFE) { le = true; b += 2; n -= 2; } else if (n >= 2 && b[0] == 0xFE && b[1] == 0xFF) { le = false; b += 2; n -= 2; }
    for (int i = 0; i + 1 < n; i += 2) {
        int c = le ? b[i] | b[i + 1] << 8 : b[i] << 8 | b[i + 1];
        if (!c) break;
        if (c >= 0xD800 && c < 0xDC00 && i + 3 < n) { int d = le ? b[i + 2] | b[i + 3] << 8 : b[i + 2] << 8 | b[i + 3]; c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); i += 2; }
        k += utf8_put(o + k, c);
    }
    o[k] = 0; return o;
}
static char *dec_text(const unsigned char *d, int n) {
    if (n < 1) return NULL;
    char *s;
    if (d[0] == 1 || d[0] == 2) s = dec_utf16(d + 1, n - 1, d[0] == 1);
    else if (d[0] == 3) { s = malloc(n); memcpy(s, d + 1, n - 1); s[n - 1] = 0; }
    else s = dec_8bit(d + 1, n - 1);
    int l = strlen(s); while (l && (s[l - 1] == ' ' || s[l - 1] == '\n' || s[l - 1] == '\r')) s[--l] = 0;
    if (!*s) { free(s); return NULL; }
    return s;
}
static void set_tag(char **dst, char *v) { if (v && *v && !*dst) *dst = v; else free(v); }
static void vorbis_comments(const unsigned char *d, int n, Track *t) {
    if (n < 8) return;
    uint32_t vl = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24; int o = 4 + (int)vl;
    if (o + 4 > n || o < 0) return;
    uint32_t cnt = d[o] | d[o + 1] << 8 | d[o + 2] << 16 | (uint32_t)d[o + 3] << 24; o += 4;
    for (uint32_t i = 0; i < cnt && o + 4 <= n; i++) {
        uint32_t l = d[o] | d[o + 1] << 8 | d[o + 2] << 16 | (uint32_t)d[o + 3] << 24; o += 4;
        if (l > (uint32_t)(n - o)) break;
        const char *c = (const char *)d + o; const char *eq = memchr(c, '=', l);
        if (eq) {
            int kl = eq - c; char *v = strndup(eq + 1, l - kl - 1);
            if (kl == 5 && !strncasecmp(c, "TITLE", 5)) set_tag(&t->title, v);
            else if (kl == 6 && !strncasecmp(c, "ARTIST", 6)) set_tag(&t->artist, v);
            else if (kl == 5 && !strncasecmp(c, "ALBUM", 5)) set_tag(&t->album, v);
            else if (kl == 11 && !strncasecmp(c, "TRACKNUMBER", 11)) { if (!t->track) t->track = atoi(v); free(v); }
            else free(v);
        }
        o += l;
    }
}
static uint32_t ss4(const unsigned char *b) { return (b[0] & 127) << 21 | (b[1] & 127) << 14 | (b[2] & 127) << 7 | (b[3] & 127); }
static uint32_t be4(const unsigned char *b) { return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }

static void read_mp3(FILE *f, Track *t, int64_t fsize) {
    unsigned char h[10]; long start = 0;
    if (fread(h, 1, 10, f) == 10 && !memcmp(h, "ID3", 3)) {
        int ver = h[3]; uint32_t size = ss4(h + 6); long end = 10 + size; start = end + ((h[5] & 0x10) ? 10 : 0);
        long p = 10; int hd = ver == 2 ? 6 : 10;
        if (h[5] & 0x40) { unsigned char x[4]; fseek(f, p, SEEK_SET); if (fread(x, 1, 4, f) == 4) p += ver == 4 ? (long)ss4(x) : (long)be4(x) + 4; }
        while (p + hd <= end) {
            unsigned char fh[10]; fseek(f, p, SEEK_SET);
            if (fread(fh, 1, hd, f) != (size_t)hd) break;
            char id[5] = {0}; memcpy(id, fh, ver == 2 ? 3 : 4);
            uint32_t sz = ver == 2 ? (uint32_t)(fh[3] << 16 | fh[4] << 8 | fh[5]) : ver == 4 ? ss4(fh + 4) : be4(fh + 4);
            if (!id[0] || sz == 0 || p + hd + (long)sz > end + 4) break;
            bool ok = true; for (int i = 0; id[i]; i++) if (!((id[i] >= 'A' && id[i] <= 'Z') || (id[i] >= '0' && id[i] <= '9'))) ok = false;
            if (!ok) break;
            char **dst = NULL; bool trk = false;
            if (!strcmp(id, "TIT2") || !strcmp(id, "TT2")) dst = &t->title;
            else if (!strcmp(id, "TPE1") || !strcmp(id, "TP1")) dst = &t->artist;
            else if (!strcmp(id, "TALB") || !strcmp(id, "TAL")) dst = &t->album;
            else if (!strcmp(id, "TRCK") || !strcmp(id, "TRK")) trk = true;
            if ((dst || trk) && sz < 4096) {
                unsigned char buf[4096];
                if (fread(buf, 1, sz, f) == sz) { char *v = dec_text(buf, sz); if (trk) { if (v) t->track = atoi(v); free(v); } else set_tag(dst, v); }
            }
            p += hd + sz;
        }
    }
    if (!t->title && fsize > 128) {
        unsigned char v1[128]; fseek(f, -128, SEEK_END);
        if (fread(v1, 1, 128, f) == 128 && !memcmp(v1, "TAG", 3)) {
            char *a = dec_8bit(v1 + 3, 30), *b = dec_8bit(v1 + 33, 30), *c = dec_8bit(v1 + 63, 30);
            set_tag(&t->title, a); set_tag(&t->artist, b); set_tag(&t->album, c);
        }
    }
    /* duration: Xing/Info/VBRI header or constant bitrate estimate */
    unsigned char b[65536]; fseek(f, start, SEEK_SET); size_t n = fread(b, 1, sizeof b, f);
    static const int br1[16] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    static const int br2[16] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    static const int brl2[16] = {0, 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 0};
    static const int sr[3] = {44100, 48000, 32000};
    for (size_t i = 0; i + 40 < n; i++) {
        if (b[i] != 0xFF || (b[i + 1] & 0xE0) != 0xE0) continue;
        int ver = (b[i + 1] >> 3) & 3, layer = (b[i + 1] >> 1) & 3, bri = b[i + 2] >> 4, sri = (b[i + 2] >> 2) & 3, mode = b[i + 3] >> 6;
        if (ver == 1 || layer == 0 || bri == 0 || bri == 15 || sri == 3) continue;
        int rate = sr[sri] / (ver == 3 ? 1 : ver == 2 ? 2 : 4);
        int kbps = ver == 3 ? (layer == 1 ? br1[bri] : brl2[bri]) : br2[bri];
        int spf = layer == 3 ? 384 : (layer == 2 || ver == 3) ? 1152 : 576;
        int xo = ver == 3 ? (mode == 3 ? 21 : 36) : (mode == 3 ? 13 : 21);
        if (i + xo + 12 < n && (!memcmp(b + i + xo, "Xing", 4) || !memcmp(b + i + xo, "Info", 4)) && (be4(b + i + xo + 4) & 1)) {
            t->dur_ms = (int)((double)be4(b + i + xo + 8) * spf / rate * 1000); return;
        }
        if (i + 36 + 18 < n && !memcmp(b + i + 36, "VBRI", 4)) { t->dur_ms = (int)((double)be4(b + i + 36 + 14) * spf / rate * 1000); return; }
        if (kbps) t->dur_ms = (int)((double)(fsize - start - (long)i) * 8 / kbps);
        return;
    }
}
static void read_flac(FILE *f, Track *t) {
    unsigned char h[4]; fseek(f, 4, SEEK_SET);
    for (int k = 0; k < 64 && fread(h, 1, 4, f) == 4; k++) {
        int type = h[0] & 127, last = h[0] & 128; uint32_t len = h[1] << 16 | h[2] << 8 | h[3];
        long next = ftell(f) + len;
        if (type == 0 && len >= 18) {
            unsigned char s[34]; if (fread(s, 1, 18, f) == 18) {
                uint32_t rate = s[10] << 12 | s[11] << 4 | s[12] >> 4; uint64_t total = ((uint64_t)(s[13] & 15) << 32) | be4(s + 14);
                if (rate) t->dur_ms = (int)(total * 1000 / rate);
            }
        } else if (type == 4 && len < (2u << 20)) {
            unsigned char *d = malloc(len); if (fread(d, 1, len, f) == len) vorbis_comments(d, len, t); free(d);
        }
        if (last) break;
        fseek(f, next, SEEK_SET);
    }
}
static void read_ogg(FILE *f, Track *t, int64_t fsize) {
    unsigned char *b = malloc(65536); size_t n = fread(b, 1, 65536, f); uint32_t rate = 0;
    for (size_t i = 0; i + 16 < n; i++) {
        if (!rate && b[i] == 1 && !memcmp(b + i + 1, "vorbis", 6)) rate = b[i + 12] | b[i + 13] << 8 | b[i + 14] << 16 | (uint32_t)b[i + 15] << 24;
        if (b[i] == 3 && !memcmp(b + i + 1, "vorbis", 6)) { vorbis_comments(b + i + 7, (int)(n - i - 7), t); break; }
    }
    if (rate) {
        long off = fsize > 65536 ? (long)(fsize - 65536) : 0; fseek(f, off, SEEK_SET); n = fread(b, 1, 65536, f);
        for (long i = (long)n - 14; i >= 0; i--) if (!memcmp(b + i, "OggS", 4)) {
            uint64_t g = 0; for (int k = 7; k >= 0; k--) g = g << 8 | b[i + 6 + k];
            if (g && g != (uint64_t)-1) t->dur_ms = (int)(g * 1000 / rate);
            break;
        }
    }
    free(b);
}
static void read_wav(FILE *f, Track *t) {
    unsigned char h[12]; if (fread(h, 1, 12, f) != 12 || memcmp(h, "RIFF", 4) || memcmp(h + 8, "WAVE", 4)) return;
    uint32_t byterate = 0; unsigned char c[8];
    while (fread(c, 1, 8, f) == 8) {
        uint32_t sz = c[4] | c[5] << 8 | c[6] << 16 | (uint32_t)c[7] << 24; long next = ftell(f) + sz + (sz & 1);
        if (!memcmp(c, "fmt ", 4)) { unsigned char fm[16]; if (fread(fm, 1, 16, f) == 16) byterate = fm[8] | fm[9] << 8 | fm[10] << 16 | (uint32_t)fm[11] << 24; }
        else if (!memcmp(c, "data", 4)) { if (byterate) t->dur_ms = (int)((double)sz / byterate * 1000); return; }
        fseek(f, next, SEEK_SET);
    }
}
void track_fallback_names(Track *t, const char *root) {
    if (!t->title) {
        char b[1024]; snprintf(b, sizeof b, "%s", base_name(t->path));
        char *e = strrchr(b, '.'); if (e) *e = 0;
        for (char *s = b; *s; s++) if (*s == '_') *s = ' ';
        char *p = b; while (*p >= '0' && *p <= '9' && p - b < 3) p++;
        if (p > b) { char *q = p; while (*q == ' ') q++; if (*q == '-' || *q == '.' || *q == ')') { q++; while (*q == ' ') q++; p = q; } else if (q > p) p = q; else p = b; }
        char *sep = strstr(p, " - ");
        if (sep) { if (!t->artist) t->artist = strndup(p, sep - p); t->title = xstrdup(sep + 3); } else t->title = xstrdup(p);
        if (!t->track) t->track = atoi(b);
    }
    if (root && (!t->album || !t->artist)) {
        size_t rl = strlen(root);
        if (!strncmp(t->path, root, rl) && t->path[rl] == '/') {
            char rel[MAXP]; snprintf(rel, sizeof rel, "%s", t->path + rl + 1);
            char *segs[64]; int ns = 0; char *tok = strtok(rel, "/");
            while (tok && ns < 64) { segs[ns++] = tok; tok = strtok(NULL, "/"); }
            ns--; /* drop file name */
            if (!t->album && ns >= 1) t->album = xstrdup(segs[ns - 1]);
            if (!t->artist && ns >= 2) t->artist = xstrdup(segs[ns - 2]);
        }
    }
}
void track_from_file(const char *path, Track *t, const char *root) {
    memset(t, 0, sizeof *t); t->path = xstrdup(path);
    struct stat st; if (stat(path, &st) == 0) { t->size = st.st_size; t->mtime = st.st_mtime; }
    FILE *f = fopen(path, "rb");
    if (f) {
        unsigned char m[4] = {0}; size_t n = fread(m, 1, 4, f); rewind(f);
        if (n == 4 && !memcmp(m, "fLaC", 4)) read_flac(f, t);
        else if (n == 4 && !memcmp(m, "OggS", 4)) read_ogg(f, t, t->size);
        else if (n == 4 && !memcmp(m, "RIFF", 4)) read_wav(f, t);
        else read_mp3(f, t, t->size);
        fclose(f);
    }
    track_fallback_names(t, root);
}

/* ---------- library ---------- */
TrackList LIB;
char lib_dir[MAXP];
volatile int lib_scanning, lib_scan_count;
static TrackList scan_out, scan_cache;
static volatile int scan_done;
static char scan_root[MAXP];
static SDL_mutex *lib_mx;
static int cmp_path(const void *a, const void *b) { return strcmp(((const Track *)a)->path, ((const Track *)b)->path); }
Track *lib_find(const char *path) { if (!path || !LIB.n) return NULL; Track k = {.path = (char *)path}; return bsearch(&k, LIB.v, LIB.n, sizeof(Track), cmp_path); }
static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
void collect_audio(const char *dir, TrackList *out, int depth) {
    if (depth > 24) return;
    DIR *d = opendir(dir); if (!d) return;
    char **names = NULL; int nn = 0, cap = 0; struct dirent *e;
    while ((e = readdir(d))) { if (e->d_name[0] == '.') continue; if (nn == cap) { cap = cap ? cap * 2 : 32; names = xrealloc(names, cap * sizeof(char *)); } names[nn++] = xstrdup(e->d_name); }
    closedir(d);
    qsort(names, nn, sizeof(char *), cmp_str);
    for (int i = 0; i < nn; i++) {
        char p[MAXP]; snprintf(p, sizeof p, "%s/%s", dir, names[i]);
        if (is_dir(p)) collect_audio(p, out, depth + 1);
        else if (is_audio_file(names[i])) { Track t = {0}; t.path = xstrdup(p); tl_push(out, t); }
        free(names[i]);
    }
    free(names);
}
static int scan_fn(void *u) {
    (void)u; TrackList found = {0}; collect_audio(scan_root, &found, 0);
    for (int i = 0; i < found.n; i++) {
        Track *ft = &found.v[i]; struct stat st; stat(ft->path, &st);
        Track k = {.path = ft->path}, *c = scan_cache.n ? bsearch(&k, scan_cache.v, scan_cache.n, sizeof(Track), cmp_path) : NULL;
        Track nt;
        if (c && c->size == st.st_size && c->mtime == st.st_mtime) nt = track_dup(c);
        else track_from_file(ft->path, &nt, scan_root);
        track_free(ft); *ft = nt; lib_scan_count = i + 1;
    }
    qsort(found.v, found.n, sizeof(Track), cmp_path);
    SDL_LockMutex(lib_mx); scan_out = found; scan_done = 1; SDL_UnlockMutex(lib_mx);
    tl_clear(&scan_cache);
    return 0;
}
static void cache_path(char *b, int n) { snprintf(b, n, "%s/library.tsv", cfg_dir()); }
static void clean(char *s) { for (; s && *s; s++) if (*s == '\t' || *s == '\n' || *s == '\r') *s = ' '; }
static void lib_save_cache(void) {
    char p[MAXP], tmp[MAXP]; cache_path(p, sizeof p); snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w"); if (!f) return;
    fprintf(f, "#RPLIB1\t%s\n", lib_dir);
    for (int i = 0; i < LIB.n; i++) {
        Track *t = &LIB.v[i]; clean(t->title); clean(t->artist); clean(t->album);
        fprintf(f, "%s\t%lld\t%lld\t%d\t%d\t%s\t%s\t%s\n", t->path, (long long)t->size, (long long)t->mtime, t->dur_ms, t->track, t->title ? t->title : "", t->artist ? t->artist : "", t->album ? t->album : "");
    }
    fclose(f); rename(tmp, p);
}
static char *field(char **s) { char *a = *s; if (!a) return NULL; char *t = strchr(a, '\t'); if (t) { *t = 0; *s = t + 1; } else *s = NULL; return a; }
void lib_init(void) {
    lib_mx = SDL_CreateMutex();
    char p[MAXP]; cache_path(p, sizeof p); FILE *f = fopen(p, "r"); if (!f) return;
    char *line = NULL; size_t cap = 0; ssize_t n; bool first = true;
    while ((n = getline(&line, &cap, f)) > 0) {
        if (line[n - 1] == '\n') line[--n] = 0;
        if (first) { first = false; if (!strncmp(line, "#RPLIB1\t", 8)) snprintf(lib_dir, sizeof lib_dir, "%s", line + 8); continue; }
        char *s = line; Track t = {0};
        char *pa = field(&s), *sz = field(&s), *mt = field(&s), *du = field(&s), *tr = field(&s), *ti = field(&s), *ar = field(&s), *al = field(&s);
        if (!pa || !al) continue;
        t.path = xstrdup(pa); t.size = atoll(sz); t.mtime = atoll(mt); t.dur_ms = atoi(du); t.track = atoi(tr);
        t.title = *ti ? xstrdup(ti) : NULL; t.artist = *ar ? xstrdup(ar) : NULL; t.album = *al ? xstrdup(al) : NULL;
        tl_push(&LIB, t);
    }
    free(line); fclose(f);
    qsort(LIB.v, LIB.n, sizeof(Track), cmp_path);
}
void lib_start_scan(const char *dir) {
    if (lib_scanning || !dir || !*dir || !is_dir(dir)) return;
    snprintf(scan_root, sizeof scan_root, "%s", dir);
    size_t l = strlen(scan_root); while (l > 1 && scan_root[l - 1] == '/') scan_root[--l] = 0;
    tl_clear(&scan_cache);
    for (int i = 0; i < LIB.n; i++) tl_push(&scan_cache, track_dup(&LIB.v[i]));
    lib_scanning = 1; lib_scan_count = 0; scan_done = 0;
    SDL_Thread *th = SDL_CreateThread(scan_fn, "scan", NULL); SDL_DetachThread(th);
}
bool lib_poll(void) {
    if (!scan_done) return false;
    SDL_LockMutex(lib_mx);
    tl_clear(&LIB); LIB = scan_out; memset(&scan_out, 0, sizeof scan_out); scan_done = 0;
    snprintf(lib_dir, sizeof lib_dir, "%s", scan_root);
    SDL_UnlockMutex(lib_mx);
    lib_scanning = 0; lib_save_cache();
    return true;
}

/* ---------- playlists ---------- */
Playlist *PLS; int NPLS;
bool m3u_load(const char *file, TrackList *out) {
    FILE *f = fopen(file, "r"); if (!f) return false;
    char dir[MAXP]; snprintf(dir, sizeof dir, "%s", file); char *sl = strrchr(dir, '/'); if (sl) *sl = 0;
    char *line = NULL; size_t cap = 0; ssize_t n; int dur = 0; char *lab = NULL;
    while ((n = getline(&line, &cap, f)) > 0) {
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        char *s = line; if ((unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB) s += 3;
        if (!*s) continue;
        if (!strncmp(s, "#EXTINF:", 8)) { dur = atoi(s + 8); char *c = strchr(s, ','); free(lab); lab = c ? xstrdup(c + 1) : NULL; continue; }
        if (*s == '#') continue;
        Track t = {0}; char p[MAXP];
        if (!strncmp(s, "file://", 7)) s += 7;
        if (*s == '/') snprintf(p, sizeof p, "%s", s); else snprintf(p, sizeof p, "%s/%s", dir, s);
        t.path = xstrdup(p); t.dur_ms = dur > 0 ? dur * 1000 : 0;
        if (lab) { char *sep = strstr(lab, " - "); if (sep) { t.artist = strndup(lab, sep - lab); t.title = xstrdup(sep + 3); } else t.title = xstrdup(lab); }
        track_fallback_names(&t, NULL);
        tl_push(out, t); dur = 0; free(lab); lab = NULL;
    }
    free(lab); free(line); fclose(f); return true;
}
bool m3u_save(const char *file, const TrackList *l) {
    char tmp[MAXP]; snprintf(tmp, sizeof tmp, "%s.tmp", file);
    FILE *f = fopen(tmp, "w"); if (!f) return false;
    fprintf(f, "#EXTM3U\n");
    for (int i = 0; i < l->n; i++) {
        Track *t = &l->v[i]; char lab[1024]; track_label(t, lab, sizeof lab); clean(lab);
        fprintf(f, "#EXTINF:%d,%s\n%s\n", t->dur_ms > 0 ? (t->dur_ms + 500) / 1000 : -1, lab, t->path);
    }
    bool ok = fclose(f) == 0; if (ok) ok = rename(tmp, file) == 0; return ok;
}
static int cmp_pl(const void *a, const void *b) { return strcasecmp(((const Playlist *)a)->name, ((const Playlist *)b)->name); }
void pls_load_all(void) {
    char d[MAXP]; snprintf(d, sizeof d, "%s/playlists", cfg_dir());
    DIR *dd = opendir(d); if (!dd) return; struct dirent *e;
    while ((e = readdir(dd))) {
        const char *x = strrchr(e->d_name, '.'); if (!x || (strcasecmp(x, ".m3u8") && strcasecmp(x, ".m3u"))) continue;
        PLS = xrealloc(PLS, (NPLS + 1) * sizeof(Playlist)); Playlist *p = &PLS[NPLS++]; memset(p, 0, sizeof *p);
        snprintf(p->file, sizeof p->file, "%s/%s", d, e->d_name); snprintf(p->name, sizeof p->name, "%.*s", (int)(x - e->d_name), e->d_name);
        m3u_load(p->file, &p->items);
    }
    closedir(dd);
    qsort(PLS, NPLS, sizeof(Playlist), cmp_pl);
}
static void pl_file_for(const char *name, char *out, int n) {
    char s[200]; int k = 0;
    for (const char *c = name; *c && k < 150; c++) s[k++] = (*c == '/' || *c == '\\') ? '-' : *c;
    s[k] = 0; if (s[0] == '.') s[0] = '_';
    snprintf(out, n, "%s/playlists/%s.m3u8", cfg_dir(), s);
}
bool pls_save(Playlist *p) { return m3u_save(p->file, &p->items); }
int pls_new(const char *name) {
    char nm[160]; snprintf(nm, sizeof nm, "%s", name); int k = 1;
    for (;;) { bool clash = false; for (int i = 0; i < NPLS; i++) if (!strcasecmp(PLS[i].name, nm)) clash = true; if (!clash) break; snprintf(nm, sizeof nm, "%s %d", name, ++k); }
    PLS = xrealloc(PLS, (NPLS + 1) * sizeof(Playlist)); Playlist *p = &PLS[NPLS++]; memset(p, 0, sizeof *p);
    snprintf(p->name, sizeof p->name, "%s", nm); pl_file_for(nm, p->file, sizeof p->file); pls_save(p);
    return NPLS - 1;
}
void pls_delete(int i) {
    if (i < 0 || i >= NPLS) return;
    unlink(PLS[i].file); tl_clear(&PLS[i].items);
    memmove(PLS + i, PLS + i + 1, (NPLS - i - 1) * sizeof(Playlist)); NPLS--;
}
bool pls_rename(int i, const char *name) {
    if (i < 0 || i >= NPLS || !*name) return false;
    char nf[MAXP]; pl_file_for(name, nf, sizeof nf);
    if (strcmp(nf, PLS[i].file) && file_exists(nf)) return false;
    if (rename(PLS[i].file, nf) != 0) { if (!m3u_save(nf, &PLS[i].items)) return false; unlink(PLS[i].file); }
    snprintf(PLS[i].file, sizeof PLS[i].file, "%s", nf); snprintf(PLS[i].name, sizeof PLS[i].name, "%s", name);
    return true;
}

/* ---------- settings ---------- */
Settings ST = {.scale = 0, .look = 1, .mediakeys = 1, .vol = 80, .eq_on = 1, .show_eq = 1, .show_pl = 1, .show_lib = 1, .x = -1, .y = -1};
void settings_load(void) {
    char p[MAXP]; snprintf(p, sizeof p, "%s/settings.ini", cfg_dir());
#ifdef __ANDROID__
    snprintf(ST.music, sizeof ST.music, "%s/Music", android_storage_root()); if (!is_dir(ST.music)) snprintf(ST.music, sizeof ST.music, "%s", android_storage_root());
#else
    const char *h = getenv("HOME"); if (h) { snprintf(ST.music, sizeof ST.music, "%s/Music", h); if (!is_dir(ST.music)) ST.music[0] = 0; }
#endif
    FILE *f = fopen(p, "r"); if (!f) return;
    char line[MAXP + 64];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0; char *eq = strchr(line, '='); if (!eq) continue; *eq = 0; const char *k = line, *v = eq + 1;
        if (!strcmp(k, "skin")) snprintf(ST.skin, sizeof ST.skin, "%s", v);
        else if (!strcmp(k, "music")) snprintf(ST.music, sizeof ST.music, "%s", v);
        else if (!strcmp(k, "scale")) ST.scale = atoi(v);
        else if (!strcmp(k, "volume")) ST.vol = atoi(v);
        else if (!strcmp(k, "balance")) ST.bal = atof(v);
        else if (!strcmp(k, "eq_on")) ST.eq_on = atoi(v);
        else if (!strcmp(k, "preamp")) ST.pre = atof(v);
        else if (!strcmp(k, "eq")) { const char *s = v; for (int i = 0; i < 10 && s; i++) { ST.eq[i] = atof(s); s = strchr(s, ','); if (s) s++; } }
        else if (!strcmp(k, "show_eq")) ST.show_eq = atoi(v);
        else if (!strcmp(k, "show_pl")) ST.show_pl = atoi(v);
        else if (!strcmp(k, "show_lib")) ST.show_lib = atoi(v);
        else if (!strcmp(k, "shuffle")) ST.shuffle = atoi(v);
        else if (!strcmp(k, "repeat")) ST.repeat = atoi(v);
        else if (!strcmp(k, "remain")) ST.remain = atoi(v);
        else if (!strcmp(k, "ontop")) ST.ontop = atoi(v);
        else if (!strcmp(k, "vismode")) ST.vismode = atoi(v);
        else if (!strcmp(k, "queue_pos")) ST.qpos = atoi(v);
        else if (!strcmp(k, "x")) ST.x = atoi(v);
        else if (!strcmp(k, "y")) ST.y = atoi(v);
        else if (!strcmp(k, "mini")) ST.mini = atoi(v);
        else if (!strcmp(k, "look")) ST.look = !strcmp(v, "pixel") ? 0 : 1;
        else if (!strcmp(k, "grab_media_keys")) ST.mediakeys = atoi(v);
    }
    fclose(f);
}
void settings_save(void) {
    char p[MAXP]; snprintf(p, sizeof p, "%s/settings.ini", cfg_dir()); FILE *f = fopen(p, "w"); if (!f) return;
    fprintf(f, "skin=%s\nmusic=%s\nscale=%d\nvolume=%d\nbalance=%.2f\neq_on=%d\npreamp=%.1f\neq=", ST.skin, ST.music, ST.scale, ST.vol, ST.bal, ST.eq_on, ST.pre);
    for (int i = 0; i < 10; i++) fprintf(f, "%s%.1f", i ? "," : "", ST.eq[i]);
    fprintf(f, "\nshow_eq=%d\nshow_pl=%d\nshow_lib=%d\nshuffle=%d\nrepeat=%d\nremain=%d\nontop=%d\nvismode=%d\nqueue_pos=%d\nx=%d\ny=%d\nmini=%d\nlook=%s\ngrab_media_keys=%d\n",
            ST.show_eq, ST.show_pl, ST.show_lib, ST.shuffle, ST.repeat, ST.remain, ST.ontop, ST.vismode, ST.qpos, ST.x, ST.y, ST.mini, ST.look ? "smooth" : "pixel", ST.mediakeys);
    fclose(f);
}
