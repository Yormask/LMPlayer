/* Classic .wsz skins (zip of BMP sprite sheets), the skin's pixel font, and TrueType text. */
#include "rp.h"
#include "stb_image.h"
#include "stb_truetype.h"
#include "default_skin.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

Skin SK;
static Skin DEF;
static const char *SHEETS[13] = {"main", "titlebar", "cbuttons", "numbers", "text", "playpaus", "monoster", "volume", "balance", "posbar", "shufrep", "eqmain", "pledit"};
static SDL_Surface **slot(Skin *s, int i) {
    SDL_Surface **a[13] = {&s->main, &s->title, &s->cb, &s->num, &s->text, &s->pp, &s->ms, &s->vol, &s->bal, &s->pos, &s->sr, &s->eq, &s->pl};
    return a[i];
}

/* ---------- zip ---------- */
typedef struct { char name[64]; unsigned char *d; int n; } ZEnt;
static uint32_t le32(const unsigned char *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static uint16_t le16(const unsigned char *b) { return b[0] | b[1] << 8; }
static int unzip(const unsigned char *b, size_t n, ZEnt *out, int max) {
    long e = -1;
    for (long i = (long)n - 22; i >= 0 && i >= (long)n - 65557; i--) if (le32(b + i) == 0x06054b50) { e = i; break; }
    if (e < 0) return 0;
    int cnt = le16(b + e + 10), k = 0; size_t p = le32(b + e + 16);
    for (int i = 0; i < cnt && p + 46 <= n && k < max; i++) {
        if (le32(b + p) != 0x02014b50) break;
        int method = le16(b + p + 10); uint32_t cs = le32(b + p + 20), us = le32(b + p + 24); int nl = le16(b + p + 28), xl = le16(b + p + 30), cl = le16(b + p + 32); uint32_t off = le32(b + p + 42);
        char nm[512]; int l = nl < 511 ? nl : 511; memcpy(nm, b + p + 46, l); nm[l] = 0; p += 46 + nl + xl + cl;
        if (!l || nm[l - 1] == '/' || off + 30 > n) continue;
        const char *bn = strrchr(nm, '/'); if (!bn) bn = strrchr(nm, '\\'); bn = bn ? bn + 1 : nm;
        size_t ds = off + 30 + le16(b + off + 26) + le16(b + off + 28);
        if (ds + cs > n || us > (16u << 20)) continue;
        bool dup = false; for (int j = 0; j < k; j++) if (!strcasecmp(out[j].name, bn)) dup = true;
        if (dup) continue;
        unsigned char *d = malloc(us + 1); int got = -1;
        if (method == 0 && cs == us) { memcpy(d, b + ds, us); got = us; }
        else if (method == 8) got = stbi_zlib_decode_noheader_buffer((char *)d, us, (const char *)b + ds, cs);
        if (got < 0) { free(d); continue; }
        snprintf(out[k].name, sizeof out[k].name, "%s", bn); for (char *c = out[k].name; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
        d[got] = 0; out[k].d = d; out[k].n = got; k++;
    }
    return k;
}
static ZEnt *zfind(ZEnt *z, int n, const char *nm) { for (int i = 0; i < n; i++) if (!strcmp(z[i].name, nm)) return &z[i]; return NULL; }

static SDL_Surface *load_img(const unsigned char *d, int n) {
    SDL_Surface *s = SDL_LoadBMP_RW(SDL_RWFromConstMem(d, n), 1);
    if (!s) {
        int w, h, c; unsigned char *px = stbi_load_from_memory(d, n, &w, &h, &c, 4); if (!px) return NULL;
        s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
        for (int y = 0; y < h; y++) memcpy((char *)s->pixels + y * s->pitch, px + y * w * 4, w * 4);
        stbi_image_free(px);
    }
    SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0); SDL_FreeSurface(s);
    if (c) SDL_SetSurfaceBlendMode(c, SDL_BLENDMODE_NONE);
    return c;
}
static Uint32 px_at(SDL_Surface *s, int x, int y) { if (!s || x >= s->w || y >= s->h) return 0xFF000000; return ((Uint32 *)((char *)s->pixels + y * s->pitch))[x] | 0xFF000000; }
static bool hexcol(const char *v, Uint32 *out) {
    while (*v == ' ') v++; if (*v == '#') v++;
    unsigned r, g, b; if (sscanf(v, "%2x%2x%2x", &r, &g, &b) != 3) return false;
    *out = 0xFF000000 | r << 16 | g << 8 | b; return true;
}
static void skin_free(Skin *s) { for (int i = 0; i < 13; i++) if (s->owned[i] && *slot(s, i)) SDL_FreeSurface(*slot(s, i)); memset(s, 0, sizeof *s); }

static bool load_into(Skin *s, const unsigned char *buf, size_t n, const char *name, const Skin *fb) {
    ZEnt z[96]; int nz = unzip(buf, n, z, 96);
    memset(s, 0, sizeof *s); snprintf(s->name, sizeof s->name, "%s", name);
    char fn[64]; int got = 0;
    for (int i = 0; i < 13; i++) {
        SDL_Surface *img = NULL;
        snprintf(fn, sizeof fn, "%s.bmp", SHEETS[i]); ZEnt *e = zfind(z, nz, fn);
        if (!e) { snprintf(fn, sizeof fn, "%s.png", SHEETS[i]); e = zfind(z, nz, fn); }
        if (!e && i == 3) { e = zfind(z, nz, "nums_ex.bmp"); if (e) s->numex = true; }
        if (!e && i == 8) e = zfind(z, nz, "volume.bmp");
        if (e) img = load_img(e->d, e->n);
        if (img) { *slot(s, i) = img; s->owned[i] = true; got++; }
        else if (fb) { *slot(s, i) = *slot((Skin *)fb, i); if (i == 3) s->numex = fb->numex; }
    }
    if (fb) { memcpy(s->vis, fb->vis, sizeof s->vis); s->pl_normal = fb->pl_normal; s->pl_current = fb->pl_current; s->pl_bg = fb->pl_bg; s->pl_sel = fb->pl_sel; }
    else {
        static const char *dv[24] = {"000000", "182129", "ef3110", "ce2910", "d65a00", "d66600", "d67300", "c67b08", "dea518", "d6b521", "bdde29", "94de21", "29ce10", "32be10", "39b510", "319c08", "299400", "188408", "ffffff", "d6d6de", "b5bdbd", "a0aaaf", "949ca5", "969696"};
        for (int i = 0; i < 24; i++) hexcol(dv[i], &s->vis[i]);
        s->pl_normal = 0xFF00FF00; s->pl_current = 0xFFFFFFFF; s->pl_bg = 0xFF000000; s->pl_sel = 0xFF0000C6;
    }
    ZEnt *vc = zfind(z, nz, "viscolor.txt");
    if (vc) {
        int k = 0; const char *p = (const char *)vc->d;
        while (*p && k < 24) { int r, g, b; if (sscanf(p, " %d , %d , %d", &r, &g, &b) == 3) s->vis[k++] = 0xFF000000 | (r & 255) << 16 | (g & 255) << 8 | (b & 255); p = strchr(p, '\n'); if (!p) break; p++; }
    }
    ZEnt *pe = zfind(z, nz, "pledit.txt");
    if (pe) {
        const char *p = (const char *)pe->d;
        while (p && *p) {
            char key[32] = {0}, val[64] = {0};
            if (sscanf(p, " %31[^= \r\n] = %63[^\r\n]", key, val) == 2) {
                if (!strcasecmp(key, "normal")) hexcol(val, &s->pl_normal); else if (!strcasecmp(key, "current")) hexcol(val, &s->pl_current);
                else if (!strcasecmp(key, "normalbg")) hexcol(val, &s->pl_bg); else if (!strcasecmp(key, "selectedbg")) hexcol(val, &s->pl_sel);
            }
            p = strchr(p, '\n'); if (p) p++;
        }
    }
    for (int y = 0; y < 19; y++) s->eqline[y] = s->eq && s->eq->h > 312 ? px_at(s->eq, 115, 294 + y) : s->vis[2 + y * 15 / 18];
    for (int i = 0; i < nz; i++) free(z[i].d);
    return got > 0;
}
bool skin_load_default(void) {
    if (!DEF.main && !load_into(&DEF, DEFAULT_WSZ, sizeof DEFAULT_WSZ, "Retro Classic", NULL)) return false;
    skin_free(&SK); SK = DEF; memset(SK.owned, 0, sizeof SK.owned);
    return true;
}
bool skin_load_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > (64 << 20)) { fclose(f); return false; }
    unsigned char *b = malloc(n); size_t r = fread(b, 1, n, f); fclose(f);
    char nm[256]; snprintf(nm, sizeof nm, "%s", base_name(path)); char *e = strrchr(nm, '.'); if (e) *e = 0;
    Skin t; bool ok = r == (size_t)n && load_into(&t, b, n, nm, &DEF);
    free(b);
    if (!ok || !t.owned[0]) { skin_free(&t); return false; }
    skin_free(&SK); SK = t; return true;
}

/* ---------- drawing helpers ---------- */
void blit(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy) {
    if (!src || w <= 0 || h <= 0) return;
    SDL_Rect s = {sx, sy, w, h}, d = {dx, dy, w, h}; SDL_BlitSurface(src, &s, dst, &d);
}
void tile_h(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dw) { for (int x = 0; x < dw; x += w) blit(src, sx, sy, w < dw - x ? w : dw - x, h, dst, dx + x, dy); }
void tile_v(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dh) { for (int y = 0; y < dh; y += h) blit(src, sx, sy, w, h < dh - y ? h : dh - y, dst, dx, dy + y); }
void fill(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c) { SDL_Rect r = {x, y, w, h}; SDL_FillRect(dst, &r, c); }

/* ---------- the skin's 5x6 pixel font ---------- */
static const char *ROW0 = "abcdefghijklmnopqrstuvwxyz\"@";
static const char *ROW1 = "0123456789_.:()-'!_+\\/[]^&%,=$#";
static void glyph_pos(int c, int *gx, int *gy) {
    *gx = 30; *gy = 0;
    if (c >= 'A' && c <= 'Z') c += 32;
    const char *p;
    if (c == ' ') return;
    if ((p = strchr(ROW0, c)) && c) { *gx = p - ROW0; *gy = 0; return; }
    if (c >= '0' && c <= '9') { *gx = c - '0'; *gy = 1; return; }
    if ((p = strchr(ROW1 + 11, c)) && c) { *gx = 11 + (p - (ROW1 + 11)); *gy = 1; return; }
    if (c == '<' || c == '{') { *gx = 22; *gy = 1; return; }
    if (c == '>' || c == '}') { *gx = 23; *gy = 1; return; }
    if (c == '?') { *gx = 3; *gy = 2; return; }
    if (c == '*') { *gx = 4; *gy = 2; return; }
    *gx = 3; *gy = 2;
}
static const char *CYR[64] = {"a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p","r","s","t","u","f","h","ts","ch","sh","sht","a","y","y","e","yu","ya",
                              "a","b","v","g","d","e","zh","z","i","y","k","l","m","n","o","p","r","s","t","u","f","h","ts","ch","sh","sht","a","y","y","e","yu","ya"};
static void translit(const char *s, char *o, int n) {
    int k = 0;
    while (*s && k < n - 4) {
        int c = utf8_next(&s);
        if (c < 128) { o[k++] = c; continue; }
        const char *r = "?";
        if (c >= 0x410 && c <= 0x44F) r = CYR[c - 0x410];
        else if (c == 0x401 || c == 0x451) r = "yo";
        else if (c >= 0xC0 && c <= 0xFF) { static const char *L = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"; static char one[2]; one[0] = L[c - 0xC0]; one[1] = 0; r = one; }
        else if (c == 0x2013 || c == 0x2014) r = "-";
        else if (c == 0x2018 || c == 0x2019) r = "'";
        else if (c == 0x201C || c == 0x201D) r = "\"";
        else if (c == 0x2026) r = "...";
        while (*r && k < n - 1) o[k++] = *r++;
    }
    o[k] = 0;
}
int skin_text_w(const char *u) { char b[1024]; translit(u, b, sizeof b); return (int)strlen(b) * 5; }
void skin_text(SDL_Surface *dst, int x, int y, const char *u, int maxw) {
    char b[1024]; translit(u, b, sizeof b);
    for (int i = 0; b[i]; i++) {
        if (maxw > 0 && (i + 1) * 5 > maxw) break;
        int gx, gy; glyph_pos((unsigned char)b[i], &gx, &gy);
        blit(SK.text, gx * 5, gy * 6, 5, 6, dst, x + i * 5, y);
    }
}

/* ---------- TrueType text (system font, Unicode) ---------- */
static stbtt_fontinfo F;
static unsigned char *fontbuf;
static bool ttf_ok;
typedef struct { int cp, px, used, w, h, xo, yo, adv; unsigned char *bm; } Gl;
#define GC 4096
static Gl gc[GC];
static int gc_n;
static bool try_font(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(n); bool ok = fread(b, 1, n, f) == (size_t)n; fclose(f);
    int off = ok ? stbtt_GetFontOffsetForIndex(b, 0) : -1;
    if (off < 0 || !stbtt_InitFont(&F, b, off) || !stbtt_FindGlyphIndex(&F, 0x0416)) { free(b); return false; }
    fontbuf = b; return true;
}
bool ttf_init(void) {
    static const char *C[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf", "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/noto/NotoSans-Regular.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf", "/usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf",
        "/usr/share/fonts/TTF/LiberationSans-Regular.ttf", "/usr/share/fonts/truetype/freefont/FreeSans.ttf", "/usr/share/fonts/gnu-free/FreeSans.ttf", NULL};
    for (int i = 0; C[i]; i++) if (try_font(C[i])) return ttf_ok = true;
    FILE *p = popen("fc-match -f '%{file}' 'sans-serif:lang=bg' 2>/dev/null", "r");
    if (p) { char b[MAXP] = {0}; if (fgets(b, sizeof b, p)) { b[strcspn(b, "\r\n")] = 0; if (*b && try_font(b)) { pclose(p); return ttf_ok = true; } } pclose(p); }
    return false;
}
static Gl *glyph(int cp, int px) {
    unsigned h = (unsigned)(cp * 2654435761u + px * 40503u) & (GC - 1);
    for (int i = 0; i < 64; i++) {
        Gl *g = &gc[(h + i) & (GC - 1)];
        if (g->used && g->cp == cp && g->px == px) return g;
        if (!g->used) {
            if (gc_n > GC * 3 / 4) { for (int k = 0; k < GC; k++) if (gc[k].bm) stbtt_FreeBitmap(gc[k].bm, NULL); memset(gc, 0, sizeof gc); gc_n = 0; return glyph(cp, px); }
            float sc = stbtt_ScaleForPixelHeight(&F, px); int adv, lsb;
            int gi = stbtt_FindGlyphIndex(&F, cp); if (!gi && cp != ' ') gi = stbtt_FindGlyphIndex(&F, '?');
            stbtt_GetGlyphHMetrics(&F, gi, &adv, &lsb);
            g->cp = cp; g->px = px; g->used = 1; g->adv = (int)lroundf(adv * sc);
            g->bm = stbtt_GetGlyphBitmap(&F, 0, sc, gi, &g->w, &g->h, &g->xo, &g->yo); gc_n++;
            return g;
        }
    }
    return NULL;
}
int ttf_width(const char *s, int px) {
    if (!ttf_ok) return skin_text_w(s) * px / 6;
    int w = 0; while (*s) { Gl *g = glyph(utf8_next(&s), px); if (g) w += g->adv; } return w;
}
static void draw_glyph(SDL_Surface *d, Gl *g, int x, int y, Uint32 col) {
    int r = col >> 16 & 255, gg = col >> 8 & 255, b = col & 255;
    for (int j = 0; j < g->h; j++) {
        int yy = y + g->yo + j; if (yy < 0 || yy >= d->h) continue;
        if (d->clip_rect.h && (yy < d->clip_rect.y || yy >= d->clip_rect.y + d->clip_rect.h)) continue;
        Uint32 *row = (Uint32 *)((char *)d->pixels + yy * d->pitch);
        for (int i = 0; i < g->w; i++) {
            int xx = x + g->xo + i; if (xx < 0 || xx >= d->w) continue;
            if (xx < d->clip_rect.x || xx >= d->clip_rect.x + d->clip_rect.w) continue;
            int a = g->bm[j * g->w + i]; if (!a) continue;
            Uint32 p = row[xx]; int pr = p >> 16 & 255, pg = p >> 8 & 255, pb = p & 255;
            row[xx] = 0xFF000000 | ((r * a + pr * (255 - a)) / 255) << 16 | ((gg * a + pg * (255 - a)) / 255) << 8 | ((b * a + pb * (255 - a)) / 255);
        }
    }
}
int ttf_draw(SDL_Surface *d, int x, int y, const char *s, Uint32 col, int px, int maxw) {
    if (!ttf_ok) { /* fallback: the skin font, scaled */
        int k = px / 6 < 1 ? 1 : px / 6; char b[1024]; translit(s, b, sizeof b);
        SDL_Surface *t = SDL_CreateRGBSurfaceWithFormat(0, (int)strlen(b) * 5 + 1, 6, 32, SDL_PIXELFORMAT_ARGB8888);
        skin_text(t, 0, 0, s, maxw > 0 ? maxw / k : 0);
        SDL_Rect dr = {x, y + (px - 6 * k) / 2, t->w * k, 6 * k}; SDL_BlitScaled(t, NULL, d, &dr); SDL_FreeSurface(t);
        return (int)strlen(b) * 5 * k;
    }
    int asc, desc, gap; stbtt_GetFontVMetrics(&F, &asc, &desc, &gap);
    float sc = stbtt_ScaleForPixelHeight(&F, px); int base = y + (int)lroundf(asc * sc);
    int x0 = x, ell = maxw > 0 ? ttf_width("\xE2\x80\xA6", px) : 0;
    if (maxw > 0 && ttf_width(s, px) <= maxw) maxw = 0;
    while (*s) {
        Gl *g = glyph(utf8_next(&s), px); if (!g) continue;
        if (maxw > 0 && x + g->adv > x0 + maxw - ell) { Gl *e = glyph(0x2026, px); if (e && e->bm) draw_glyph(d, e, x, base, col); return x + ell - x0; }
        if (g->bm) draw_glyph(d, g, x, base, col);
        x += g->adv;
    }
    return x - x0;
}
