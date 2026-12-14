/* Classic .wsz skins (zip of BMP sprite sheets), the skin's pixel font, and TrueType text. */
#include "rp.h"
#include "stb_image.h"
#include "stb_truetype.h"
#include <malloc.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

Skin SK;
int ZM = 1;        /* drawing zoom: 1 in the pixel look, the window scale in the smooth look */
bool SMOOTH;
static const char *SHEETS[13] = {"main", "titlebar", "cbuttons", "numbers", "text", "playpaus", "monoster", "volume", "balance", "posbar", "shufrep", "eqmain", "pledit"};
static SDL_Surface **slot(Skin *s, int i) {
    SDL_Surface **a[13] = {&s->main, &s->title, &s->cb, &s->num, &s->text, &s->pp, &s->ms, &s->vol, &s->bal, &s->pos, &s->sr, &s->eq, &s->pl};
    return a[i];
}

/* ---------- the built-in skins: linked into the binary on Linux, an asset of the APK on Android ---------- */
#ifdef __ANDROID__
static const unsigned char *pack_p, *pack_e;
#else
#ifndef SKINPACK
#define SKINPACK "build/skins.pack"
#endif
__asm__(".section .rodata\n.balign 16\n.global lm_skinpack\nlm_skinpack:\n.incbin \"" SKINPACK "\"\n.global lm_skinpack_end\nlm_skinpack_end:\n.byte 0\n.previous\n");
extern const unsigned char lm_skinpack[], lm_skinpack_end[];
static const unsigned char *pack_p = lm_skinpack, *pack_e = lm_skinpack_end;
#endif
typedef struct { char name[64], group[32]; const unsigned char *d; size_t n; } Builtin;
static Builtin BI[96];
static int NBI = -1;
static uint32_t le32(const unsigned char *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }
static uint16_t le16(const unsigned char *b) { return b[0] | b[1] << 8; }
static void pack_init(void) {
    if (NBI >= 0) return;
    NBI = 0; const unsigned char *p = pack_p, *e = pack_e;
    if (!p || !e) return;
    if (e - p < 8 || (memcmp(p, "LMSP", 4) && memcmp(p, "LMS2", 4))) return;
    bool v2 = !memcmp(p, "LMS2", 4); int n = (int)le32(p + 4); p += 8;
    for (int i = 0; i < n && NBI < 96 && p + 6 <= e; i++) {
        int nl = le16(p); if (p + 2 + nl + 4 > e) break;
        snprintf(BI[NBI].name, sizeof BI[NBI].name, "%.*s", nl < 63 ? nl : 63, (const char *)p + 2); p += 2 + nl;
        BI[NBI].group[0] = 0;
        if (v2) { int gl = le16(p); if (p + 2 + gl + 4 > e) break; snprintf(BI[NBI].group, sizeof BI[NBI].group, "%.*s", gl < 31 ? gl : 31, (const char *)p + 2); p += 2 + gl; }
        size_t dl = le32(p); p += 4; if (p + dl > e) break;
        BI[NBI].d = p; BI[NBI].n = dl; p += dl; NBI++;
    }
}
int skin_builtin_count(void) { pack_init(); return NBI; }
void skin_set_pack(const unsigned char *p, size_t n) { pack_p = p; pack_e = p ? p + n : NULL; NBI = -1; }
const char *skin_builtin_name(int i) { pack_init(); return i >= 0 && i < NBI ? BI[i].name : ""; }
const char *skin_builtin_group(int i) { pack_init(); return i >= 0 && i < NBI ? BI[i].group : ""; }
static const Builtin *builtin(const char *name) { pack_init(); for (int i = 0; i < NBI; i++) if (!strcasecmp(BI[i].name, name)) return &BI[i]; return NULL; }

/* ---------- zip ---------- */
typedef struct { char name[64]; unsigned char *d; int n; } ZEnt;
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
    bool bmp = n > 2 && d[0] == 'B' && d[1] == 'M';
    SDL_Surface *s = bmp ? SDL_LoadBMP_RW(SDL_RWFromConstMem(d, n), 1) : NULL;
    if (!s) {
        int w, h, c; unsigned char *px = stbi_load_from_memory(d, n, &w, &h, &c, 4); if (!px) return NULL;
        s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
        for (int y = 0; y < h; y++) memcpy((char *)s->pixels + y * s->pitch, px + y * w * 4, w * 4);
        stbi_image_free(px);
    }
    SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0); SDL_FreeSurface(s);
    if (c) {
        SDL_SetSurfaceBlendMode(c, SDL_BLENDMODE_NONE);
        if (bmp) for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) ((Uint32 *)((char *)c->pixels + y * c->pitch))[x] |= 0xFF000000; /* BMP alpha is unreliable */
    }
    return c;
}
/* sheets with see-through pixels (PNG with alpha) are drawn blended, everything else is copied */
static void set_blend(SDL_Surface *s) {
    if (!s) return;
    for (int y = 0; y < s->h; y++) for (int x = 0; x < s->w; x++)
        if ((((Uint32 *)((char *)s->pixels + y * s->pitch))[x] >> 24) != 255) { SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_BLEND); return; }
    SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE);
}
/* ---------- scaling: area filter for HD sheets, Scale2x/3x for classic pixel art ---------- */
static SDL_Surface *new_surf(int w, int h) { SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888); if (s) SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE); return s; }
#define PX(s, x, y) (((Uint32 *)((char *)(s)->pixels + (y) * (s)->pitch))[x])
static SDL_Surface *resample(SDL_Surface *s, int W, int H) {
    int sw = s->w, sh = s->h; float *t = malloc((size_t)W * sh * 4 * sizeof(float)); SDL_Surface *o = new_surf(W, H);
    if (!t || !o) { free(t); if (o) SDL_FreeSurface(o); return NULL; }
    double fx = (double)sw / W, fy = (double)sh / H;
    for (int y = 0; y < sh; y++) for (int x = 0; x < W; x++) {
        double a = x * fx, b = a + fx, acc[4] = {0}; int i1 = (int)ceil(b - 1e-9); if (i1 > sw) i1 = sw;
        for (int i = (int)a; i < i1; i++) { double w = (b < i + 1 ? b : i + 1) - (a > i ? a : i); Uint32 p = PX(s, i, y); double al = (p >> 24) / 255.0; for (int c = 0; c < 3; c++) acc[c] += w * al * (p >> (c * 8) & 255); acc[3] += w * (p >> 24); }
        for (int c = 0; c < 4; c++) t[((size_t)y * W + x) * 4 + c] = (float)(acc[c] / fx);
    }
    for (int y = 0; y < H; y++) {
        double a = y * fy, b = a + fy; int j1 = (int)ceil(b - 1e-9); if (j1 > sh) j1 = sh;
        for (int x = 0; x < W; x++) {
            double acc[4] = {0};
            for (int j = (int)a; j < j1; j++) { double w = (b < j + 1 ? b : j + 1) - (a > j ? a : j); for (int c = 0; c < 4; c++) acc[c] += w * t[((size_t)j * W + x) * 4 + c]; }
            double al = acc[3] / fy; Uint32 p = 0;
            for (int c = 0; c < 3; c++) { int v = al > 0.01 ? (int)lround(acc[c] / fy / (al / 255.0)) : 0; p |= (Uint32)(v < 0 ? 0 : v > 255 ? 255 : v) << (c * 8); }
            int av = (int)lround(al); PX(o, x, y) = p | (Uint32)(av < 0 ? 0 : av > 255 ? 255 : av) << 24;
        }
    }
    free(t); return o;
}
static SDL_Surface *scale2x(SDL_Surface *s) {
    int w = s->w, h = s->h; SDL_Surface *o = new_surf(w * 2, h * 2); if (!o) return NULL;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        Uint32 P = PX(s, x, y), A = PX(s, x, y > 0 ? y - 1 : y), B = PX(s, x < w - 1 ? x + 1 : x, y), C = PX(s, x > 0 ? x - 1 : x, y), D = PX(s, x, y < h - 1 ? y + 1 : y);
        PX(o, 2 * x, 2 * y) = C == A && C != D && A != B ? A : P;
        PX(o, 2 * x + 1, 2 * y) = A == B && A != C && B != D ? B : P;
        PX(o, 2 * x, 2 * y + 1) = D == C && D != B && C != A ? C : P;
        PX(o, 2 * x + 1, 2 * y + 1) = B == D && B != A && D != C ? D : P;
    }
    return o;
}
static SDL_Surface *scale3x(SDL_Surface *s) {
    int w = s->w, h = s->h; SDL_Surface *o = new_surf(w * 3, h * 3); if (!o) return NULL;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int xl = x > 0 ? x - 1 : x, xr = x < w - 1 ? x + 1 : x, yu = y > 0 ? y - 1 : y, yd = y < h - 1 ? y + 1 : y;
        Uint32 A = PX(s, xl, yu), B = PX(s, x, yu), C = PX(s, xr, yu), D = PX(s, xl, y), E = PX(s, x, y), F = PX(s, xr, y), G = PX(s, xl, yd), H = PX(s, x, yd), I = PX(s, xr, yd), r[9];
        if (B != H && D != F) {
            r[0] = D == B ? D : E; r[1] = (D == B && E != C) || (B == F && E != A) ? B : E; r[2] = B == F ? F : E;
            r[3] = (D == B && E != G) || (D == H && E != A) ? D : E; r[4] = E; r[5] = (B == F && E != I) || (H == F && E != C) ? F : E;
            r[6] = D == H ? D : E; r[7] = (D == H && E != I) || (H == F && E != G) ? H : E; r[8] = H == F ? F : E;
        } else for (int k = 0; k < 9; k++) r[k] = E;
        for (int k = 0; k < 9; k++) PX(o, 3 * x + k % 3, 3 * y + k / 3) = r[k];
    }
    return o;
}
/* turns a 1x sheet into the sheet drawn at zoom ZM; takes ownership of base */
static SDL_Surface *zoom_sheet(SDL_Surface *base, const unsigned char *hd, int hdn) {
    if (!SMOOTH) return base;
    if (hd) {
        SDL_Surface *h = load_img(hd, hdn); int f = h && base->w ? h->w / base->w : 0;
        if (h && f >= 2 && h->w == base->w * f && h->h == base->h * f) {
            SDL_Surface *o = f == ZM ? h : resample(h, base->w * ZM, base->h * ZM);
            if (o) { if (o != h) SDL_FreeSurface(h); SDL_FreeSurface(base); return o; }
        }
        if (h) SDL_FreeSurface(h);
    }
    if (ZM <= 1) return base;
    /* Scale2x/3x up to 2, 3, 4 or 6 times; anything else (5 on a 1440-wide phone) is resampled from the nearest one below */
    SDL_Surface *o = ZM % 3 == 0 ? scale3x(base) : scale2x(base);
    if (o && (ZM == 6 || ZM >= 4 && ZM % 3)) { SDL_Surface *o2 = scale2x(o); SDL_FreeSurface(o); o = o2; }
    if (o && o->w != base->w * ZM) { SDL_Surface *o2 = resample(o, base->w * ZM, base->h * ZM); SDL_FreeSurface(o); o = o2; }
    if (!o) return base;
    SDL_FreeSurface(base); return o;
}

static Uint32 px_at(SDL_Surface *s, int x, int y) { if (!s || x >= s->w || y >= s->h) return 0xFF000000; return ((Uint32 *)((char *)s->pixels + y * s->pitch))[x] | 0xFF000000; }
static bool hexcol(const char *v, Uint32 *out) {
    while (*v == ' ') v++; if (*v == '#') v++;
    unsigned r, g, b; if (sscanf(v, "%2x%2x%2x", &r, &g, &b) != 3) return false;
    *out = 0xFF000000 | r << 16 | g << 8 | b; return true;
}
static void skin_free(Skin *s) { for (int i = 0; i < 13; i++) if (*slot(s, i)) SDL_FreeSurface(*slot(s, i)); if (s->anim) SDL_FreeSurface(s->anim); memset(s, 0, sizeof *s); }
static void parse_texts(Skin *s, ZEnt *z, int nz) {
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
}
static ZEnt *find_sheet(ZEnt *z, int nz, int i, bool *numex, ZEnt **hd) {
    char fn[64]; ZEnt *e;
    snprintf(fn, sizeof fn, "%s.png", SHEETS[i]); e = zfind(z, nz, fn);
    if (!e) { snprintf(fn, sizeof fn, "%s.bmp", SHEETS[i]); e = zfind(z, nz, fn); }
    if (!e && i == 3) { e = zfind(z, nz, "nums_ex.bmp"); if (e) *numex = true; }
    if (!e && i == 8) e = zfind(z, nz, "volume.bmp");
    snprintf(fn, sizeof fn, "%s@4x.png", SHEETS[i]); *hd = e && !*numex ? zfind(z, nz, fn) : NULL;
    return e;
}
/* returns a bitmask of the sheets the skin itself has; missing ones come from Retro Classic */
static int load_into(Skin *s, const unsigned char *buf, size_t n, const char *name) {
    ZEnt z[96], fz[96]; int nz = unzip(buf, n, z, 96), nf = 0;
    const Builtin *fb = builtin("Retro Classic");
    memset(s, 0, sizeof *s); snprintf(s->name, sizeof s->name, "%s", name);
    static const char *dv[24] = {"000000", "182129", "ef3110", "ce2910", "d65a00", "d66600", "d67300", "c67b08", "dea518", "d6b521", "bdde29", "94de21", "29ce10", "32be10", "39b510", "319c08", "299400", "188408", "ffffff", "d6d6de", "b5bdbd", "a0aaaf", "949ca5", "969696"};
    for (int i = 0; i < 24; i++) hexcol(dv[i], &s->vis[i]);
    s->pl_normal = 0xFF00FF00; s->pl_current = 0xFFFFFFFF; s->pl_bg = 0xFF000000; s->pl_sel = 0xFF0000C6;
    int have = 0;
    for (int i = 0; i < 13; i++) { bool nx = false; ZEnt *h; if (find_sheet(z, nz, i, &nx, &h)) have |= 1 << i; }
    if ((have & 0x1FFF) != 0x1FFF && fb && fb->d != buf) { nf = unzip(fb->d, fb->n, fz, 96); if (!zfind(z, nz, "viscolor.txt") || !zfind(z, nz, "pledit.txt")) parse_texts(s, fz, nf); }
    parse_texts(s, z, nz);
    for (int i = 0; i < 13; i++) {
        bool nx = false; ZEnt *hd = NULL, *e = find_sheet(z, nz, i, &nx, &hd); SDL_Surface *img = e ? load_img(e->d, e->n) : NULL;
        if (!img && nf) { nx = false; e = find_sheet(fz, nf, i, &nx, &hd); img = e ? load_img(e->d, e->n) : NULL; }
        if (!img) continue;
        if (i == 3) s->numex = nx;
        if (i == 11) for (int y = 0; y < 19; y++) s->eqline[y] = img->h > 312 ? px_at(img, 115, 294 + y) : s->vis[2 + y * 15 / 18];
        *slot(s, i) = zoom_sheet(img, hd ? hd->d : NULL, hd ? hd->n : 0); set_blend(*slot(s, i));
    }
    if (!s->eq) for (int y = 0; y < 19; y++) s->eqline[y] = s->vis[2 + y * 15 / 18];
    /* a display animation, played where the visualizer is: anim.bmp (frames of 76x16 in a grid), anim@4x.png, anim.txt */
    ZEnt *ae = zfind(z, nz, "anim.bmp"); if (!ae) ae = zfind(z, nz, "anim.png");
    SDL_Surface *ai = ae ? load_img(ae->d, ae->n) : NULL;
    if (ai && ai->w >= 76 && ai->h >= 16) {
        int cols = ai->w / 76, n = cols * (ai->h / 16), fps = 10; ZEnt *at = zfind(z, nz, "anim.txt");
        if (at) {
            const char *p = (const char *)at->d;
            while (p && *p) { int v; if (sscanf(p, " frames = %d", &v) == 1) n = v; else if (sscanf(p, " fps = %d", &v) == 1) fps = v; p = strchr(p, '\n'); if (p) p++; }
        }
        ZEnt *ah = zfind(z, nz, "anim@4x.png");
        int maxn = cols * (ai->h / 16); s->anim_cols = cols; s->anim_n = n < 1 ? 1 : n > maxn ? maxn : n; s->anim_fps = fps < 1 ? 1 : fps > 30 ? 30 : fps;
        s->anim = zoom_sheet(ai, ah ? ah->d : NULL, ah ? ah->n : 0);
    } else if (ai) SDL_FreeSurface(ai);
    for (int i = 0; i < nz; i++) free(z[i].d);
    for (int i = 0; i < nf; i++) free(fz[i].d);
#ifdef __GLIBC__
    malloc_trim(0);
#endif
    return have;
}
bool skin_load_builtin(const char *name) {
    const Builtin *b = builtin(name); if (!b) return false;
    Skin t; int have = load_into(&t, b->d, b->n, b->name);
    if (!(have & 1)) { skin_free(&t); return false; }
    skin_free(&SK); SK = t; return true;
}
bool skin_load_default(void) { return skin_load_builtin("Retro Classic") || (NBI > 0 && skin_load_builtin(BI[0].name)); }
bool skin_file_is_skin(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); bool ok = false;
    if (n > 22 && n < (32 << 20)) {
        long tail = n < 65557 ? n : 65557; unsigned char *b = malloc(tail); fseek(f, n - tail, SEEK_SET);
        if (b && fread(b, 1, tail, f) == (size_t)tail) {
            long e = -1; for (long i = tail - 22; i >= 0; i--) if (le32(b + i) == 0x06054b50) { e = i; break; }
            if (e >= 0) {
                long cdsz = le32(b + e + 12), cdoff = le32(b + e + 16); int cnt = le16(b + e + 10);
                unsigned char *cd = cdsz > 0 && cdsz < (4 << 20) && cdoff + cdsz <= n ? malloc(cdsz) : NULL;
                if (cd) { fseek(f, cdoff, SEEK_SET); if (fread(cd, 1, cdsz, f) != (size_t)cdsz) cdsz = 0; }
                for (long p = 0, i = 0; cd && i < cnt && p + 46 <= cdsz && le32(cd + p) == 0x02014b50; i++) {
                    int nl = le16(cd + p + 28), xl = le16(cd + p + 30), cl = le16(cd + p + 32); if (p + 46 + nl > cdsz) break;
                    char nm[256]; int l = nl < 255 ? nl : 255; memcpy(nm, cd + p + 46, l); nm[l] = 0;
                    const char *bn = strrchr(nm, '/'); bn = bn ? bn + 1 : nm;
                    if (!strcasecmp(bn, "main.bmp") || !strcasecmp(bn, "main.png")) { ok = true; break; }
                    p += 46 + nl + xl + cl;
                }
                free(cd);
            }
        }
        free(b);
    }
    fclose(f); return ok;
}
bool skin_load_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 0 || n > (64 << 20)) { fclose(f); return false; }
    unsigned char *b = malloc(n); size_t r = fread(b, 1, n, f); fclose(f);
    char nm[256]; snprintf(nm, sizeof nm, "%s", base_name(path)); char *e = strrchr(nm, '.'); if (e) *e = 0;
    Skin t; int have = r == (size_t)n ? load_into(&t, b, n, nm) : 0;
    free(b);
    if (!(have & 1)) { skin_free(&t); return false; }
    skin_free(&SK); SK = t; return true;
}

/* ---------- drawing helpers: coordinates are skin pixels, multiplied by ZM ---------- */
void blit(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy) {
    if (!src || w <= 0 || h <= 0) return;
    SDL_Rect s = {sx * ZM, sy * ZM, w * ZM, h * ZM}, d = {dx * ZM, dy * ZM, w * ZM, h * ZM}; SDL_BlitSurface(src, &s, dst, &d);
}
void tile_h(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dw) { for (int x = 0; x < dw; x += w) blit(src, sx, sy, w < dw - x ? w : dw - x, h, dst, dx + x, dy); }
void tile_v(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dh) { for (int y = 0; y < dh; y += h) blit(src, sx, sy, w, h < dh - y ? h : dh - y, dst, dx, dy + y); }
void fill(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c) { SDL_Rect r = {x * ZM, y * ZM, w * ZM, h * ZM}; SDL_FillRect(dst, &r, c); }
void fill_px(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c) { SDL_Rect r = {x, y, w, h}; SDL_FillRect(dst, &r, c); }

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
static bool use_font(unsigned char *b, bool ok) { /* takes b; needs Cyrillic */
    int off = ok ? stbtt_GetFontOffsetForIndex(b, 0) : -1;
    if (off < 0 || !stbtt_InitFont(&F, b, off) || !stbtt_FindGlyphIndex(&F, 0x0416)) { free(b); return false; }
    fontbuf = b; return true;
}
static bool try_font(const char *p) {
    FILE *f = fopen(p, "rb"); if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char *b = malloc(n > 0 ? n : 1); bool ok = n > 0 && fread(b, 1, n, f) == (size_t)n; fclose(f);
    return use_font(b, ok);
}
bool ttf_init(void) {
#ifdef __ANDROID__
    /* the APK carries DejaVu Sans, so text and the ▸ ▾ ✓ ♪ marks look the same as on the desktop; Roboto if it is missing */
    { unsigned char *b; size_t n; if (android_asset("DejaVuSans.ttf", &b, &n) && use_font(b, n > 0)) return ttf_ok = true; }
    static const char *A[] = {"/system/fonts/Roboto-Regular.ttf", "/system/fonts/RobotoStatic-Regular.ttf", "/system/fonts/NotoSans-Regular.ttf", "/system/fonts/DroidSans.ttf", NULL};
    for (int i = 0; A[i]; i++) if (try_font(A[i])) return ttf_ok = true;
    return false;
#endif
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
        SDL_Surface *t = SDL_CreateRGBSurfaceWithFormat(0, ((int)strlen(b) * 5 + 1) * ZM, 6 * ZM, 32, SDL_PIXELFORMAT_ARGB8888);
        skin_text(t, 0, 0, s, maxw > 0 ? maxw / k : 0);
        SDL_Rect dr = {x, y + (px - 6 * k) / 2, t->w / ZM * k, 6 * k}; SDL_BlitScaled(t, NULL, d, &dr); SDL_FreeSurface(t);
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
