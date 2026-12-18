/* LMPlayer — UI: main, equalizer, playlist and library windows drawn from a classic skin. */
#define _GNU_SOURCE
#include "rp.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <dirent.h>
#include <stdarg.h>
#include <malloc.h>

#define MW 275
#define MH 116
#define EH 116
#define PH 232
#define LW 480
#define CLAMP(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
static int RH = 13; /* list row height (taller on a phone, for fingers) */

static const char *PRESETN[] = {"Flat", "Classical", "Club", "Dance", "Full Bass", "Full Bass & Treble", "Full Treble", "Headphones", "Large Hall", "Live", "Party", "Pop", "Reggae", "Rock", "Ska", "Soft", "Soft Rock", "Techno"};
static const float PRESETV[][10] = {{0}, {0, 0, 0, 0, 0, 0, -7, -7, -7, -9.5}, {0, 0, 8, 5.5, 5.5, 5.5, 3, 0, 0, 0}, {9.5, 7, 2.5, 0, 0, -5.5, -7, -7, 0, 0}, {-8, 9.5, 9.5, 5.5, 1.5, -4, -8, -10.5, -11, -11}, {7, 5.5, 0, -7, -5, 1.5, 8, 11, 12, 12},
    {-9.5, -9.5, -9.5, -4, 2.5, 11, 12, 12, 12, 12}, {5, 11, 5.5, -3, -2.5, 1.5, 5, 9.5, 12, 12}, {10.5, 10.5, 5.5, 5.5, 0, -5, -5, -5, 0, 0}, {-5, 0, 4, 5.5, 5.5, 5.5, 4, 2.5, 2.5, 2.5}, {7, 7, 0, 0, 0, 0, 0, 0, 7, 7}, {-1.5, 5, 7, 8, 5.5, 0, -2.5, -2.5, -1.5, -1.5},
    {0, 0, 0, -5.5, 0, 6.5, 6.5, 0, 0, 0}, {8, 5, -5.5, -8, -3, 4, 9, 11, 11, 11}, {-2.5, -5, -4, 0, 4, 5.5, 9, 9.5, 11, 9.5}, {5, 1.5, 0, -2.5, 0, 4, 8, 9.5, 11, 12}, {4, 4, 2.5, 0, -4, -5.5, -3, 0, 2.5, 9}, {8, 5.5, 0, -5.5, -5, 0, 8, 9.5, 9.5, 9}};
#define NPRESET ((int)(sizeof PRESETN / sizeof *PRESETN))

static SDL_Window *win;
static SDL_Surface *cv, *cv_own; /* cv: what the skin is drawn on (the window itself when no scaling is needed) */
static int S = 2, W1, H1, eq_y = -1, pl_y = -1, libh;
static bool showlib, quit, dirty = true;
static Uint32 DLG_EVENT;
/* phone: one portrait screen (main, equalizer, then the playlist or the library filling the rest), touch controls.
   Everything is drawn into fb, which the GPU scales to the screen. Always on Android; --phone WxH tries it on a desktop. */
static int PHONE, phone_w = 1080, phone_h = 2340;
static SDL_Renderer *ren;
static SDL_Texture *tex;
static SDL_Surface *fb;
static bool in_bg; /* Android: the app is in the background (no drawing, the music goes on) */
static bool rescan_pending;
static int ph = PH;                         /* playlist height */
static int lx0 = MW, ly0, lw = LW;          /* library position and width */
static bool compact;                        /* the phone's library page: no sidebar, views in a menu */
static int ltx = 118, ltw = LW - 22 - 118;  /* library table left edge and width */
static int tbh = 12, hdy = 39, lr0 = 53;    /* library toolbar height, header row, first song row */

/* ---------- play queue ---------- */
static TrackList Q;
static int qcur = -1, qanchor = -1, qscroll;

/* ---------- library view ---------- */
enum { V_ALL, V_FOLDER, V_PL };
typedef struct { Track *t; Track *lt; int pi; bool ok, sel; } Row;
static Row *VR; static int VN, VCAP;
static int view = V_ALL, view_pl = -1, vanchor = -1, vscroll, sort_key, sort_dir = 1;
static char view_folder[512], search[256];
static bool search_focus;
static char **FOLD; static int *FOLDN, NFOLD;

/* ---------- ui state ---------- */
enum { W_NONE, B_OPT, B_MIN, B_SHADE, B_CLOSE, B_CLO, B_CLA, B_CLI, B_CLD, B_CLV, B_PREV, B_PLAY, B_PAUSE, B_STOP, B_NEXT, B_EJECT, B_SHUF, B_REP, B_EQ, B_PL, W_VOL, W_BAL, W_POS, W_TIME, W_VIS,
       B_EQON, B_AUTO, B_PRESETS, B_EQX, W_EQB, B_PLX, W_QLIST, W_QSCROLL, B_PADD, B_PREM, B_PSEL, B_PMISC, B_PLIST, B_PMINI,
       B_LX, B_LFOLD, W_SEARCH, W_SIDE, W_LHEAD, W_LROWS, W_LSCROLL, B_LADD, B_LREM, B_LSEL, B_LMISC, B_LLIST, W_VIEWSEL };
static int pressed, press_arg, drag, drag_arg, mx, my, dragpos;
static bool auto_on;
static float bars[19], peaks[19];
static int vismode;
static char marq[1024]; static int marq_off, marq_w; static Uint32 marq_t;
static char toast_msg[512]; static Uint32 toast_until;
typedef struct { bool on, fresh; int purpose, pl; char buf[256]; } Edit;
static Edit ED;
static void text_on(void); /* shows the on-screen keyboard on a phone */
static char ime_comp[64];  /* text the keyboard is still composing */
enum { E_RENAME = 1, E_NEWPL, E_PATH, E_SAVEQ };
/* row drag */
static int rdrag_src; /* 1 queue, 2 library */
static bool rdrag_on; static int rdrag_x0, rdrag_y0;

static void toast(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void toast(const char *fmt, ...) { va_list a; va_start(a, fmt); vsnprintf(toast_msg, sizeof toast_msg, fmt, a); va_end(a); toast_until = SDL_GetTicks() + 3200; dirty = true; }

/* ---------- skins list ---------- */
static char **SKN; static int NSK;
static int cmp_cstr(const void *a, const void *b) { return strcasecmp(base_name(*(char *const *)a), base_name(*(char *const *)b)); }
static int NBUILTIN;
#define BPRE "builtin:"
static bool is_builtin(const char *p) { return !strncmp(p, BPRE, 8); }
static char **DLS; static int NDL; /* .wsz files sitting in the Downloads folder, not installed yet */
/* a user folder by its XDG name, so translated folders such as "Изтегляния" work */
static void xdg_dir(const char *key, const char *fallback, char *o, int n) {
    const char *h = getenv("HOME"); if (!h) h = "";
    const char *xc = getenv("XDG_CONFIG_HOME"); char p[MAXP]; size_t kl = strlen(key);
    if (xc && *xc) snprintf(p, sizeof p, "%s/user-dirs.dirs", xc); else snprintf(p, sizeof p, "%s/.config/user-dirs.dirs", h);
    snprintf(o, n, "%s/%s", h, fallback);
    FILE *f = fopen(p, "r"); if (!f) return; char l[MAXP + 64];
    while (fgets(l, sizeof l, f)) {
        if (strncmp(l, key, kl) || l[kl] != '=') continue;
        char *v = l + kl + 1; v[strcspn(v, "\r\n")] = 0; if (*v == '"') { v++; char *e = strrchr(v, '"'); if (e) *e = 0; }
        if (!strncmp(v, "$HOME", 5)) snprintf(o, n, "%s%s", h, v + 5); else if (*v == '/') snprintf(o, n, "%s", v);
        break;
    }
    fclose(f);
}
static void downloads_dir(char *o, int n) {
#ifdef __ANDROID__
    snprintf(o, n, "%s/Download", android_storage_root());
#else
    xdg_dir("XDG_DOWNLOAD_DIR", "Downloads", o, n);
#endif
}
static bool is_skin_name(const char *name) { const char *x = strrchr(name, '.'); return x && (!strcasecmp(x, ".wsz") || !strcasecmp(x, ".zip")); }
/* downloaded skins: .wsz files, and .zip files that turn out to be skins, in Downloads (and its subfolders) and on the Desktop */
static void find_downloaded(const char *dir, int depth) {
    DIR *dd = opendir(dir); if (!dd) return; struct dirent *e;
    while ((e = readdir(dd)) && NDL < 60) {
        if (e->d_name[0] == '.') continue;
        char p[MAXP]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (depth > 0 && is_dir(p)) { find_downloaded(p, depth - 1); continue; }
        if (!is_skin_name(e->d_name)) continue;
        bool seen = false;
        for (int i = NBUILTIN; i < NSK; i++) if (!strcasecmp(base_name(SKN[i]), e->d_name)) seen = true;
        for (int i = 0; i < NDL; i++) if (!strcasecmp(base_name(DLS[i]), e->d_name)) seen = true;
        if (seen || !skin_file_is_skin(p)) continue;
        DLS = xrealloc(DLS, (NDL + 1) * sizeof(char *)); DLS[NDL++] = xstrdup(p);
    }
    closedir(dd);
}
static void skins_scan(void) {
    for (int i = 0; i < NSK; i++) free(SKN[i]); free(SKN); SKN = NULL; NSK = 0;
    for (int i = 0; i < NDL; i++) free(DLS[i]); free(DLS); DLS = NULL; NDL = 0;
    NBUILTIN = skin_builtin_count();
    for (int i = 0; i < NBUILTIN; i++) { char b[128]; snprintf(b, sizeof b, BPRE "%s", skin_builtin_name(i)); SKN = xrealloc(SKN, (NSK + 1) * sizeof(char *)); SKN[NSK++] = xstrdup(b); }
    char dirs[3][MAXP]; snprintf(dirs[0], MAXP, "%s/skins", exe_dir()); snprintf(dirs[1], MAXP, "%s/../share/lmplayer/skins", exe_dir()); snprintf(dirs[2], MAXP, "%s/skins", data_dir());
    for (int d = 0; d < 3; d++) {
        TrackList t = {0}; DIR *dd = opendir(dirs[d]); if (!dd) continue; struct dirent *e;
        while ((e = readdir(dd))) {
            const char *x = strrchr(e->d_name, '.'); if (!x || (strcasecmp(x, ".wsz") && strcasecmp(x, ".zip"))) continue;
            char stem[256]; snprintf(stem, sizeof stem, "%s", e->d_name); stem[x - e->d_name] = 0;
            bool dup = false; for (int i = 0; i < NSK; i++) if (!strcasecmp(base_name(SKN[i]), e->d_name) || (is_builtin(SKN[i]) && !strcasecmp(SKN[i] + 8, stem))) dup = true;
            if (dup) continue;
            char p[MAXP]; snprintf(p, sizeof p, "%s/%s", dirs[d], e->d_name);
            SKN = xrealloc(SKN, (NSK + 1) * sizeof(char *)); SKN[NSK++] = xstrdup(p);
        }
        closedir(dd); (void)t;
    }
    if (NSK > NBUILTIN) qsort(SKN + NBUILTIN, NSK - NBUILTIN, sizeof(char *), cmp_cstr);
    char dl[MAXP], dt[MAXP]; downloads_dir(dl, sizeof dl);
#ifdef __ANDROID__
    snprintf(dt, sizeof dt, "%s", dl);
#else
    xdg_dir("XDG_DESKTOP_DIR", "Desktop", dt, sizeof dt);
#endif
    find_downloaded(dl, 2); if (strcmp(dt, dl)) find_downloaded(dt, 0);
    if (NDL > 1) qsort(DLS, NDL, sizeof(char *), cmp_cstr);
}
static void skin_name(const char *p, char *o, int n) { if (is_builtin(p)) { snprintf(o, n, "%s", p + 8); return; } snprintf(o, n, "%s", base_name(p)); char *e = strrchr(o, '.'); if (e) *e = 0; }
static bool apply_skin(const char *path_in) {
    char path[MAXP]; snprintf(path, sizeof path, "%s", path_in && *path_in ? path_in : BPRE "Retro Classic");
    if (!is_builtin(path)) { /* 1.0 installed the built-in skins as files: use the embedded copy */
        char n[256]; skin_name(path, n, sizeof n);
        for (int i = 0; i < NBUILTIN; i++) if (!strcasecmp(n, skin_builtin_name(i))) { snprintf(path, sizeof path, BPRE "%s", skin_builtin_name(i)); break; }
    }
    bool ok = is_builtin(path) ? skin_load_builtin(path + 8) : skin_load_file(path);
    if (!ok) { skin_load_default(); snprintf(ST.skin, sizeof ST.skin, BPRE "Retro Classic"); toast("Couldn't read that skin, using Retro Classic"); }
    else snprintf(ST.skin, sizeof ST.skin, "%s", path);
    if (SK.anim) vismode = 3; else if (vismode == 3) vismode = 0;
    ST.vismode = vismode;
    marq_w = -1; dirty = true;
    return ok;
}
/* copies a .wsz into the skins folder and switches to it */
static void install_skin(const char *src) {
    char dst[MAXP]; snprintf(dst, sizeof dst, "%s/skins/%s", data_dir(), base_name(src));
    if (strcmp(src, dst)) {
        FILE *a = fopen(src, "rb"), *b = a ? fopen(dst, "wb") : NULL; bool ok = a && b;
        if (ok) { char buf[65536]; size_t r; while ((r = fread(buf, 1, sizeof buf, a)) > 0) if (fwrite(buf, 1, r, b) != r) ok = false; }
        if (a) fclose(a); if (b && fclose(b)) ok = false;
        if (!ok) { toast("Couldn't copy %s into the skins folder", base_name(src)); return; }
    }
    if (!apply_skin(dst)) { if (strcmp(src, dst)) remove(dst); skins_scan(); toast("%s isn't a skin LMPlayer can read", base_name(src)); return; }
    skins_scan(); settings_save();
    char nm[256]; skin_name(ST.skin, nm, sizeof nm); toast("Skin installed: %s (it's under Your skins in the skin menu)", nm);
}
static void cycle_skin(int d) {
    if (!NSK) return; int i = 0;
    for (int k = 0; k < NSK; k++) if (!strcmp(SKN[k], ST.skin)) i = k + d;
    i = (i % NSK + NSK) % NSK; apply_skin(SKN[i]); char n[256]; skin_name(SKN[i], n, sizeof n); toast("Skin: %s", n); settings_save();
}

/* ---------- layout ---------- */
/* phone: the scale that makes the 275-wide player fill the screen width, and the height in skin units */
static void phone_metrics(void) {
    int sw = phone_w, sh = phone_h, w, h;
    if (ren && SDL_GetRendererOutputSize(ren, &w, &h) == 0 && w > 0 && h > 0) { sw = w; sh = h; }
    S = CLAMP((int)lround(sw / (double)MW), 1, 6);
    W1 = MW; H1 = (int)((long)sh * MW / sw); if (H1 < MH + 140) H1 = MH + 140;
}
static void layout(void) {
    int y = MH; eq_y = pl_y = -1;
    if (PHONE) {
        if (ST.show_eq && H1 - MH - EH >= 170) { eq_y = y; y += EH; }
        showlib = ST.show_lib; ph = libh = H1 - y;
        if (showlib) { lx0 = 0; ly0 = y; lw = MW; compact = true; } else pl_y = y;
    } else {
        if (!ST.mini && ST.show_eq) { eq_y = y; y += EH; }
        if (!ST.mini && ST.show_pl) { pl_y = y; y += PH; }
        showlib = !ST.mini && ST.show_lib; ph = PH;
        W1 = MW + (showlib ? LW : 0); H1 = showlib ? (y > 348 ? y : 348) : y; libh = H1;
        lx0 = MW; ly0 = 0; lw = LW; compact = false;
    }
    ltx = compact ? 14 : 118; ltw = lw - 22 - ltx; tbh = compact ? 18 : 12; hdy = compact ? 44 : 39; lr0 = compact ? 61 : 53;
    if (ZM == S) { if (cv_own) SDL_FreeSurface(cv_own); cv_own = NULL; }
    else if (!cv_own || cv_own->w != W1 * ZM || cv_own->h != H1 * ZM) { if (cv_own) SDL_FreeSurface(cv_own); cv_own = SDL_CreateRGBSurfaceWithFormat(0, W1 * ZM, H1 * ZM, 32, SDL_PIXELFORMAT_ARGB8888); if (cv_own) SDL_SetSurfaceBlendMode(cv_own, SDL_BLENDMODE_NONE); }
    if (PHONE) {
        if (!fb || fb->w != W1 * S || fb->h != H1 * S) {
            if (fb) SDL_FreeSurface(fb);
            fb = SDL_CreateRGBSurfaceWithFormat(0, W1 * S, H1 * S, 32, SDL_PIXELFORMAT_ARGB8888); if (fb) SDL_SetSurfaceBlendMode(fb, SDL_BLENDMODE_NONE);
        }
        if (ren) {
            int tw = 0, th = 0; if (tex) SDL_QueryTexture(tex, NULL, NULL, &tw, &th);
            if (!tex || tw != W1 * S || th != H1 * S) { if (tex) SDL_DestroyTexture(tex); tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, W1 * S, H1 * S); }
            SDL_RenderSetLogicalSize(ren, W1 * S, H1 * S); /* also turns touches into fb coordinates */
        }
    } else if (win) { int w, h; SDL_GetWindowSize(win, &w, &h); if (w != W1 * S || h != H1 * S) SDL_SetWindowSize(win, W1 * S, H1 * S); }
    dirty = true;
}
/* pixel look: skin drawn 1:1, then blown up; smooth look: everything drawn at window resolution */
static void set_look(void) {
    if (PHONE) phone_metrics();
    int z = ST.look ? S : 1; bool sm = ST.look != 0;
    if (z != ZM || sm != SMOOTH || !SK.main) {
        ZM = z; SMOOTH = sm; apply_skin(ST.skin);
#ifdef __GLIBC__
        malloc_trim(0);
#endif
    }
    layout();
}
static void set_scale(int s) { if (PHONE) return; S = CLAMP(s, 1, 4); ST.scale = S; set_look(); settings_save(); }
static int q_rows(void) { return (ph - 58) / RH; }
static int lib_rows(void) { return (libh - 40 - lr0) / RH; }

/* ---------- play queue ---------- */
static void meta_from_lib(Track *t) {
    Track *l = lib_find(t->path);
    if (l) { free(t->title); free(t->artist); free(t->album); t->title = xstrdup(l->title); t->artist = xstrdup(l->artist); t->album = xstrdup(l->album); t->dur_ms = l->dur_ms; t->track = l->track; }
}
static void set_marquee(void) {
    char lab[900];
    if (qcur >= 0 && qcur < Q.n) { Track *t = &Q.v[qcur]; int d = audio_loaded() ? (int)audio_len() : t->dur_ms / 1000; snprintf(marq, sizeof marq, "%d. %s (%d:%02d)", qcur + 1, track_label(t, lab, sizeof lab), d / 60, d % 60); }
    else snprintf(marq, sizeof marq, "LMPlayer %s", RP_VERSION);
    marq_off = 0; marq_w = skin_text_w(marq); dirty = true;
}
static bool q_open(int i) {
    for (int tries = 0; tries < Q.n && i >= 0 && i < Q.n; tries++) {
        if (audio_open(Q.v[i].path)) { qcur = i; ST.qpos = i; if (!Q.v[i].dur_ms) Q.v[i].dur_ms = (int)(audio_len() * 1000); set_marquee(); return true; }
        toast("Can't play %s", base_name(Q.v[i].path)); i = (i + 1) % Q.n;
    }
    return false;
}
static void q_play(int i) { if (q_open(i)) audio_play(); dirty = true; }
static void do_play(void) {
    if (!Q.n) { toast("Add music: press L, or drop files or a folder here"); return; }
    if (!audio_loaded() || qcur < 0) { q_play(qcur >= 0 ? qcur : 0); return; }
    if (audio_playing()) audio_seek(0);
    audio_play(); dirty = true;
}
static void do_pause(void) { if (audio_playing()) audio_pause(); else if (audio_loaded()) audio_play(); dirty = true; }
static void do_stop(void) { audio_pause(); audio_seek(0); dirty = true; }
static void do_next(bool manual) {
    if (!Q.n) return;
    if (ST.shuffle && Q.n > 1) { int j; do j = rand() % Q.n; while (j == qcur); q_play(j); return; }
    if (qcur + 1 < Q.n) q_play(qcur + 1);
    else if (ST.repeat == 1 || manual) q_play(0);
    else { do_stop(); }
}
static void do_prev(void) { if (audio_pos() > 3) { audio_seek(0); return; } if (Q.n) q_play(qcur > 0 ? qcur - 1 : Q.n - 1); }
static void q_save(void) { char p[MAXP]; snprintf(p, sizeof p, "%s/queue.m3u8", cfg_dir()); m3u_save(p, &Q); }
static void q_add_path(const char *path, int at) {
    Track t; Track *l = lib_find(path);
    if (l) t = track_dup(l); else track_from_file(path, &t, ST.music[0] ? ST.music : NULL);
    if (at < 0) tl_push(&Q, t); else tl_insert(&Q, at, t);
}
static void load_saved_queue(void) {
    char p[MAXP]; snprintf(p, sizeof p, "%s/queue.m3u8", cfg_dir()); TrackList t = {0}; m3u_load(p, &t);
    for (int i = 0; i < t.n; i++) if (file_exists(t.v[i].path)) { meta_from_lib(&t.v[i]); tl_push(&Q, track_dup(&t.v[i])); }
    tl_clear(&t);
}
static void q_clear(void) { audio_pause(); audio_close(); tl_clear(&Q); qcur = -1; qscroll = 0; set_marquee(); }
static void q_remove_sel(void) {
    int n = 0; for (int i = Q.n - 1; i >= 0; i--) if (Q.v[i].sel) { if (i == qcur) { audio_pause(); audio_close(); qcur = -1; } else if (i < qcur) qcur--; tl_remove(&Q, i); n++; }
    if (!n) toast("Select songs in the playlist first"); set_marquee(); dirty = true;
}
static int cmp_lab(const void *a, const void *b) { char x[600], y[600]; return strcasecmp(track_label(a, x, sizeof x), track_label(b, y, sizeof y)); }
static void q_sort(void) {
    char *cp = qcur >= 0 ? xstrdup(Q.v[qcur].path) : NULL; qsort(Q.v, Q.n, sizeof(Track), cmp_lab);
    qcur = -1; if (cp) { for (int i = 0; i < Q.n; i++) if (!strcmp(Q.v[i].path, cp)) qcur = i; free(cp); }
}

/* ---------- library view ---------- */
static void lower_utf8(const char *s, char *o, int n) {
    int k = 0;
    while (*s && k < n - 5) { int c = utf8_next(&s); if (c >= 'A' && c <= 'Z') c += 32; else if (c >= 0x410 && c <= 0x42F) c += 32; else if (c >= 0x400 && c <= 0x40F) c += 80; else if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 32; k += utf8_put(o + k, c); }
    o[k] = 0;
}
static void rebuild_folders(void) {
    for (int i = 0; i < NFOLD; i++) free(FOLD[i]); free(FOLD); free(FOLDN); FOLD = NULL; FOLDN = NULL; NFOLD = 0;
    size_t rl = strlen(lib_dir);
    for (int i = 0; i < LIB.n; i++) {
        const char *p = LIB.v[i].path; if (strncmp(p, lib_dir, rl) || p[rl] != '/') continue;
        const char *a = p + rl + 1, *sl = strchr(a, '/'); if (!sl) continue;
        int l = sl - a; if (NFOLD && (int)strlen(FOLD[NFOLD - 1]) == l && !strncmp(FOLD[NFOLD - 1], a, l)) { FOLDN[NFOLD - 1]++; continue; }
        bool f = false; for (int k = 0; k < NFOLD; k++) if ((int)strlen(FOLD[k]) == l && !strncmp(FOLD[k], a, l)) { FOLDN[k]++; f = true; break; }
        if (f) continue;
        FOLD = xrealloc(FOLD, (NFOLD + 1) * sizeof(char *)); FOLDN = xrealloc(FOLDN, (NFOLD + 1) * sizeof(int)); FOLD[NFOLD] = strndup(a, l); FOLDN[NFOLD++] = 1;
    }
}
static const char *str0(const char *s) { return s ? s : ""; }
static int row_cmp(const void *pa, const void *pb) {
    const Row *a = pa, *b = pb; const Track *x = a->lt ? a->lt : a->t, *y = b->lt ? b->lt : b->t; int r = 0;
    switch (sort_key) {
    case 1: r = strcasecmp(str0(x->title), str0(y->title)); break;
    case 2: r = strcasecmp(str0(x->artist), str0(y->artist)); break;
    case 3: r = strcasecmp(str0(x->album), str0(y->album)); break;
    case 4: r = x->dur_ms - y->dur_ms; break;
    case 5: r = view == V_PL ? a->pi - b->pi : strcmp(x->path, y->path); break;
    default:
        if (view == V_PL) return a->pi - b->pi;
        r = strcasecmp(x->artist ? x->artist : "\x7f", y->artist ? y->artist : "\x7f"); if (!r) r = strcasecmp(str0(x->album), str0(y->album));
        if (!r) r = x->track - y->track; if (!r) r = strcasecmp(str0(x->title), str0(y->title)); return r;
    }
    if (!r) r = strcasecmp(str0(x->title), str0(y->title));
    return r * sort_dir;
}
static void build_view(void) {
    VN = 0; vanchor = -1;
    char q[256]; lower_utf8(search, q, sizeof q);
    char *words[16]; int nw = 0; char qq[256]; snprintf(qq, sizeof qq, "%s", q);
    for (char *t = strtok(qq, " "); t && nw < 16; t = strtok(NULL, " ")) words[nw++] = t;
    int n = view == V_PL && view_pl >= 0 && view_pl < NPLS ? PLS[view_pl].items.n : LIB.n;
    size_t fl = strlen(lib_dir), vfl = strlen(view_folder);
    for (int i = 0; i < n; i++) {
        Row r = {0};
        if (view == V_PL) { if (view_pl < 0 || view_pl >= NPLS) break; r.t = &PLS[view_pl].items.v[i]; r.lt = lib_find(r.t->path); r.pi = i; r.ok = r.lt || file_exists(r.t->path); }
        else {
            r.t = &LIB.v[i]; r.pi = -1; r.ok = true;
            if (view == V_FOLDER) { const char *p = r.t->path; if (strncmp(p, lib_dir, fl) || p[fl] != '/' || strncmp(p + fl + 1, view_folder, vfl) || p[fl + 1 + vfl] != '/') continue; }
        }
        if (nw) {
            const Track *t = r.lt ? r.lt : r.t; char hay[2048], low[2048];
            snprintf(hay, sizeof hay, "%s %s %s %s", str0(t->title), str0(t->artist), str0(t->album), base_name(t->path)); lower_utf8(hay, low, sizeof low);
            bool ok = true; for (int w = 0; w < nw; w++) if (!strstr(low, words[w])) ok = false;
            if (!ok) continue;
        }
        if (VN == VCAP) { VCAP = VCAP ? VCAP * 2 : 256; VR = xrealloc(VR, VCAP * sizeof(Row)); }
        VR[VN++] = r;
    }
    if (VN > 1) qsort(VR, VN, sizeof(Row), row_cmp);
    if (vscroll > VN - lib_rows()) vscroll = VN - lib_rows(); if (vscroll < 0) vscroll = 0;
    dirty = true;
}
static void set_view(int v, int pl, const char *folder) {
    view = v; view_pl = pl; snprintf(view_folder, sizeof view_folder, "%s", folder ? folder : ""); vscroll = 0; sort_key = 0; sort_dir = 1; search[0] = 0; search_focus = false; build_view();
}
static int sel_count(void) { int n = 0; for (int i = 0; i < VN; i++) n += VR[i].sel; return n; }
static void play_rows(int start, bool shuffle) {
    int n = 0, at = 0, miss = 0;
    audio_pause(); audio_close(); tl_clear(&Q); qcur = -1;
    for (int i = 0; i < VN; i++) {
        if (!VR[i].ok) { miss++; continue; }
        if (i == start) at = n;
        Track t = track_dup(VR[i].lt ? VR[i].lt : VR[i].t); tl_push(&Q, t); n++;
    }
    if (shuffle) for (int i = Q.n - 1; i > 0; i--) { int j = rand() % (i + 1); Track t = Q.v[i]; Q.v[i] = Q.v[j]; Q.v[j] = t; at = 0; }
    if (!Q.n) { toast("Nothing playable here"); set_marquee(); return; }
    qscroll = 0; q_play(at);
    if (miss) toast("%d song%s skipped: file not found", miss, miss > 1 ? "s" : "");
}
static void rows_to_queue(bool only_sel) {
    int n = 0;
    for (int i = 0; i < VN; i++) if ((!only_sel || VR[i].sel) && VR[i].ok) { tl_push(&Q, track_dup(VR[i].lt ? VR[i].lt : VR[i].t)); n++; }
    if (n) { toast("Added %d song%s to the playlist", n, n > 1 ? "s" : ""); if (qcur < 0) q_open(Q.n - n); } else toast("Select songs first");
}
static void rows_to_playlist(int p) {
    if (p < 0 || p >= NPLS) return; int n = 0;
    for (int i = 0; i < VN; i++) if (VR[i].sel) { Track t = track_dup(VR[i].lt ? VR[i].lt : VR[i].t); tl_push(&PLS[p].items, t); n++; }
    if (!n) { toast("Select songs first"); return; }
    pls_save(&PLS[p]); toast("Added %d song%s to “%s”", n, n > 1 ? "s" : "", PLS[p].name);
    if (view == V_PL && view_pl == p) build_view();
}
static void queue_sel_to_playlist(int p) {
    int n = 0; for (int i = 0; i < Q.n; i++) if (Q.v[i].sel) { tl_push(&PLS[p].items, track_dup(&Q.v[i])); n++; }
    if (!n) { toast("Select songs in the playlist first"); return; }
    pls_save(&PLS[p]); toast("Added %d song%s to “%s”", n, n > 1 ? "s" : "", PLS[p].name); if (view == V_PL && view_pl == p) build_view();
}
static int find_pl_index_after_sort(const char *name) { for (int i = 0; i < NPLS; i++) if (!strcmp(PLS[i].name, name)) return i; return -1; }
static int pl_cmp(const void *a, const void *b) { return strcasecmp(((const Playlist *)a)->name, ((const Playlist *)b)->name); }
static int new_playlist_with(const char *name, bool from_sel, bool from_queue) {
    int p = pls_new(name);
    if (from_sel) for (int i = 0; i < VN; i++) if (VR[i].sel) tl_push(&PLS[p].items, track_dup(VR[i].lt ? VR[i].lt : VR[i].t));
    if (from_queue) for (int i = 0; i < Q.n; i++) tl_push(&PLS[p].items, track_dup(&Q.v[i]));
    pls_save(&PLS[p]);
    char nm[160]; snprintf(nm, sizeof nm, "%s", PLS[p].name);
    qsort(PLS, NPLS, sizeof(Playlist), pl_cmp); p = find_pl_index_after_sort(nm);
    ST.show_lib = 1; layout(); set_view(V_PL, p, NULL);
    ED.on = true; ED.fresh = true; ED.purpose = E_RENAME; ED.pl = p; snprintf(ED.buf, sizeof ED.buf, "%s", nm); text_on();
    return p;
}
static void remove_from_playlist(void) {
    if (view != V_PL || view_pl < 0) return; Playlist *pl = &PLS[view_pl]; int n = 0;
    bool *del = calloc(pl->items.n + 1, 1); for (int i = 0; i < VN; i++) if (VR[i].sel) { del[VR[i].pi] = true; n++; }
    for (int i = pl->items.n - 1; i >= 0; i--) if (del[i]) tl_remove(&pl->items, i);
    free(del);
    if (!n) { toast("Select songs to remove first"); return; }
    pls_save(pl); build_view(); toast("Removed %d from “%s” (files untouched)", n, pl->name);
}
static void move_in_playlist(int target_pi) {
    if (view != V_PL || view_pl < 0 || sort_key || search[0]) return;
    Playlist *pl = &PLS[view_pl]; int n = pl->items.n; bool *mv = calloc(n + 1, 1); int k = 0;
    for (int i = 0; i < VN; i++) if (VR[i].sel) { mv[VR[i].pi] = true; k++; }
    if (!k) { free(mv); return; }
    Track *moving = malloc(k * sizeof(Track)), *rest = malloc(n * sizeof(Track)); int nm = 0, nr = 0, at = -1;
    for (int i = 0; i < n; i++) { if (i == target_pi) at = nr; if (mv[i]) moving[nm++] = pl->items.v[i]; else rest[nr++] = pl->items.v[i]; }
    if (at < 0) at = nr;
    memcpy(pl->items.v, rest, at * sizeof(Track)); memcpy(pl->items.v + at, moving, nm * sizeof(Track)); memcpy(pl->items.v + at + nm, rest + at, (nr - at) * sizeof(Track));
    free(moving); free(rest); free(mv); pls_save(pl); build_view();
    for (int i = 0; i < VN; i++) VR[i].sel = VR[i].pi >= at && VR[i].pi < at + nm;
}

/* ---------- dialogs (zenity / kdialog, in a thread so the window stays alive) ---------- */
static int dlg_fn(void *arg) {
    int kind = (int)(intptr_t)arg; const char *home = getenv("HOME"); char cmd[1200]; char *out = NULL; size_t cap = 0, len = 0;
    bool zen = system("command -v zenity >/dev/null 2>&1") == 0, kd = !zen && system("command -v kdialog >/dev/null 2>&1") == 0;
    char dl[MAXP], q[MAXP * 2]; int k = 0; downloads_dir(dl, sizeof dl);
    for (const char *c = dl; *c && k < (int)sizeof q - 6; c++) { if (*c == '\'') { memcpy(q + k, "'\\''", 4); k += 4; } else q[k++] = *c; } q[k] = 0;
    if (kind == 3) {
        if (zen) snprintf(cmd, sizeof cmd, "zenity --file-selection --multiple --separator='\n' --title='Add a skin' --filename='%s/' --file-filter='Skins (.wsz) | *.wsz *.WSZ *.zip *.ZIP' 2>/dev/null", q);
        else if (kd) snprintf(cmd, sizeof cmd, "kdialog --title 'Add a skin' --multiple --separate-output --getopenfilename '%s' 'Skins (*.wsz *.WSZ *.zip)' 2>/dev/null", q);
    } else if (kind == 1) {
        if (zen) snprintf(cmd, sizeof cmd, "zenity --file-selection --directory --title='Choose your music folder' --filename='%s/' 2>/dev/null", home ? home : "/");
        else if (kd) snprintf(cmd, sizeof cmd, "kdialog --title 'Choose your music folder' --getexistingdirectory '%s' 2>/dev/null", home ? home : "/");
    } else {
        if (zen) snprintf(cmd, sizeof cmd, "zenity --file-selection --multiple --separator='\n' --title='Add music' --file-filter='Audio files | *.mp3 *.MP3 *.flac *.FLAC *.ogg *.OGG *.oga *.wav *.WAV' 2>/dev/null");
        else if (kd) snprintf(cmd, sizeof cmd, "kdialog --title 'Add music' --multiple --separate-output --getopenfilename '%s' 'Audio files (*.mp3 *.flac *.ogg *.oga *.wav)' 2>/dev/null", home ? home : "/");
    }
    if (zen || kd) {
        FILE *p = popen(cmd, "r");
        if (p) { char b[4096]; size_t r; while ((r = fread(b, 1, sizeof b, p)) > 0) { if (len + r + 1 > cap) { cap = (len + r + 1) * 2; out = xrealloc(out, cap); } memcpy(out + len, b, r); len += r; } pclose(p); }
        if (out) out[len] = 0; else out = xstrdup("");
    }
    SDL_Event e = {0}; e.type = DLG_EVENT; e.user.code = kind; e.user.data1 = out; e.user.data2 = (void *)(intptr_t)(zen || kd); SDL_PushEvent(&e);
    return 0;
}
static bool dlg_busy;
static void browse_open(const char *dir, int purpose, int top);
/* kind 1: music folder, 2: add music, 3: add a skin file */
static void open_dialog(int kind) {
    if (PHONE && (kind == 1 || kind == 2)) { browse_open(NULL, kind, 0); return; } /* the phone browses folders inside the player */
#ifdef __ANDROID__
    if (kind == 3) { android_pick_skin(); return; }
#endif
    if (dlg_busy) return; dlg_busy = true; SDL_DetachThread(SDL_CreateThread(dlg_fn, "dlg", (void *)(intptr_t)kind));
}
static void choose_folder(void) { open_dialog(1); }
static void set_music_folder(const char *p) {
    char b[MAXP]; snprintf(b, sizeof b, "%s", p); size_t l = strlen(b); while (l > 1 && b[l - 1] == '/') b[--l] = 0;
    if (!is_dir(b)) { toast("That folder doesn't exist"); return; }
    snprintf(ST.music, sizeof ST.music, "%s", b); settings_save(); ST.show_lib = 1; layout(); lib_start_scan(b); set_view(V_ALL, -1, NULL);
    toast("Scanning %s… your files stay where they are", base_name(b));
}

/* ---------- menus ---------- */
enum { M_SKINS = 1, M_PRESETS, M_LMISC, M_ADDTO, M_VIEWS, M_QADD, M_QMISC, M_QLIST, M_CONFIRM, M_QROW, M_QADDTO, M_BROWSE };
typedef struct { bool on; int kind, x, y, w, ih, n, hover, top; char lab[128][160]; int id[128]; } Menu;
static Menu MN;
static void menu_add(const char *l, int id) { if (MN.n < 128) { snprintf(MN.lab[MN.n], 160, "%s", l); MN.id[MN.n++] = id; } }
static int fpx(void) { return (int)(9.5 * S + .5); }
static void menu_show(int x, int y) {
    MN.on = true; MN.hover = -1; MN.top = 0; MN.ih = PHONE ? fpx() * 2 + 4 : fpx() + 8; int w = 0; /* finger-sized rows on a phone */
    for (int i = 0; i < MN.n; i++) { int tw = ttf_width(MN.lab[i], fpx()); if (tw > w) w = tw; }
    int WW = W1 * S, HH = H1 * S; MN.w = w + 36;
    if (PHONE) { if (MN.w < WW * 3 / 5) MN.w = WW * 3 / 5; if (MN.w > WW - 8) MN.w = WW - 8; }
    int h = MN.n * MN.ih + 8;
    if (h > HH - 8) h = HH - 8;
    MN.x = CLAMP(x, 4, WW - MN.w - 4); MN.y = y + h > HH - 4 ? HH - 4 - h : y; if (MN.y < 4) MN.y = 4; dirty = true;
}
static void menu_new(int kind) { memset(&MN, 0, sizeof MN); MN.kind = kind; }
static int menu_vis_items(void) { return (H1 * S - 4 - MN.y - 8) / MN.ih; } /* the menu may reach 4 px from the bottom; 4 px padding above and below the items */
static void menu_lmisc(void) {
    int n = sel_count();
    menu_new(M_LMISC);
    menu_add("Play", 1); menu_add("Shuffle play", 2); menu_add(n ? "Add selected to the play list" : "Add all to the play list", 3);
    menu_add("Add selected to playlist…", 4); menu_add("New playlist from selection", 5);
    if (view == V_PL) { menu_add("Remove selected from this playlist", 6); menu_add("Rename this playlist", 7); menu_add("Delete this playlist", 8); }
    menu_add("Choose music folder…", 9); if (ST.music[0]) { menu_add("Rescan music folder", 10); if (!PHONE) menu_add("Open music folder", 11); }
}
/* what the library shows; on a phone this menu also holds the playlists (no sidebar there) */
static void menu_views(void) {
    menu_new(M_VIEWS); char b[300];
    snprintf(b, sizeof b, "All songs (%d)", LIB.n); menu_add(b, 1);
    if (compact && NFOLD) menu_add("FOLDERS", -1);
    for (int i = 0; i < NFOLD && i < (compact ? 50 : 60); i++) { snprintf(b, sizeof b, "▸ %s (%d)", FOLD[i], FOLDN[i]); menu_add(b, 100 + i); }
    if (compact) {
        menu_add("PLAYLISTS", -1);
        for (int i = 0; i < NPLS && MN.n < 126; i++) { snprintf(b, sizeof b, "♪ %s (%d)", PLS[i].name, PLS[i].items.n); menu_add(b, 200 + i); }
        menu_add("+ New playlist", 2);
    }
}
static void menu_addto(int kind) {
    menu_new(kind);
    for (int i = 0; i < NPLS; i++) menu_add(PLS[i].name, 100 + i);
    menu_add("+ New playlist", 1);
}

/* ---------- folder browser (phone): choose the music folder or add songs without leaving the player ---------- */
static char brw_dir[MAXP];
static int brw_purpose; /* 1: music folder, 2: add songs to the play list */
static char **BRW; static bool *BRWD; static int NBRW;
static const char *storage_root(void) {
#ifdef __ANDROID__
    return android_storage_root();
#else
    const char *h = getenv("HOME"); return h && *h ? h : "/";
#endif
}
static int cmp_ci(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }
static void browse_open(const char *dir, int purpose, int top) {
    char d[MAXP];
    if (dir) snprintf(d, sizeof d, "%s", dir);
    else if (ST.music[0] && is_dir(ST.music)) snprintf(d, sizeof d, "%s", ST.music);
    else snprintf(d, sizeof d, "%s", storage_root());
    size_t l = strlen(d); while (l > 1 && d[l - 1] == '/') d[--l] = 0;
    if (!strcmp(d, "/storage/emulated")) snprintf(d, sizeof d, "%s", storage_root()); /* Android only lets apps into its own user's part */
    snprintf(brw_dir, sizeof brw_dir, "%s", d); brw_purpose = purpose;
    for (int i = 0; i < NBRW; i++) free(BRW[i]);
    free(BRW); free(BRWD); BRW = NULL; BRWD = NULL; NBRW = 0;
    char **dirs = NULL, **files = NULL; int nd = 0, nf = 0;
    DIR *dd = opendir(d); struct dirent *e; bool opened = dd != NULL;
    while (dd && (e = readdir(dd))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "self")) continue;
        char p[MAXP]; snprintf(p, sizeof p, "%s/%s", d, e->d_name);
        if (is_dir(p)) { dirs = xrealloc(dirs, (nd + 1) * sizeof(char *)); dirs[nd++] = xstrdup(e->d_name); }
        else if (purpose == 2 && is_audio_file(e->d_name)) { files = xrealloc(files, (nf + 1) * sizeof(char *)); files[nf++] = xstrdup(e->d_name); }
    }
    if (dd) closedir(dd);
    if (nd > 1) qsort(dirs, nd, sizeof(char *), cmp_ci);
    if (nf > 1) qsort(files, nf, sizeof(char *), cmp_ci);
    menu_new(M_BROWSE); char b[MAXP + 32];
    const char *shown = d; if (strlen(d) > 44) { shown = d + strlen(d) - 40; const char *s = strchr(shown, '/'); if (s) shown = s; }
    snprintf(b, sizeof b, "%s%s", shown == d ? "" : "…", shown); menu_add(b, -1);
    menu_add(purpose == 1 ? "✓ Use this folder for the library" : "+ Add all songs in this folder", 1);
    if (strcmp(d, "/")) menu_add("◂ Up one folder", 3);
    if (!opened) menu_add("(this folder can't be opened)", -1);
    BRW = xrealloc(BRW, (nd + nf + 1) * sizeof(char *)); BRWD = xrealloc(BRWD, (nd + nf + 1) * sizeof(bool));
    for (int i = 0; i < nd; i++) { BRW[NBRW] = dirs[i]; BRWD[NBRW] = true; if (MN.n < 126) { snprintf(b, sizeof b, "▸ %s", dirs[i]); menu_add(b, 100 + NBRW); } NBRW++; }
    for (int i = 0; i < nf; i++) { BRW[NBRW] = files[i]; BRWD[NBRW] = false; if (MN.n < 126) { snprintf(b, sizeof b, "♪ %s", files[i]); menu_add(b, 100 + NBRW); } NBRW++; }
    if (MN.n >= 126 && NBRW + 3 > MN.n) menu_add("(more here than fits the list)", -1);
    free(dirs); free(files);
    menu_show(2 * S, 16 * S);
    int vis = (H1 * S - 8 - MN.y - 8) / MN.ih; MN.top = CLAMP(top, 0, MN.n > vis ? MN.n - vis : 0);
}
static void browse_pick(int id) {
    char p[MAXP];
    if (id == 1) {
        if (brw_purpose == 1) { set_music_folder(brw_dir); return; }
        int first = Q.n; TrackList t = {0}; collect_audio(brw_dir, &t, 0); for (int k = 0; k < t.n; k++) q_add_path(t.v[k].path, -1); tl_clear(&t);
        if (Q.n > first) { toast("Added %d song%s", Q.n - first, Q.n - first > 1 ? "s" : ""); if (!audio_playing()) q_play(first); if (PHONE && ST.show_lib) { ST.show_lib = 0; layout(); } }
        else toast("No songs in this folder");
    } else if (id == 3) {
        snprintf(p, sizeof p, "%s", brw_dir); char *s = strrchr(p, '/'); if (s && s != p) *s = 0; else snprintf(p, sizeof p, "/");
        if (!strcmp(p, "/storage/emulated")) snprintf(p, sizeof p, "/storage");
        browse_open(p, brw_purpose, 0);
    } else if (id >= 100 && id - 100 < NBRW) {
        snprintf(p, sizeof p, "%s/%s", brw_dir, BRW[id - 100]);
        if (BRWD[id - 100]) browse_open(p, brw_purpose, 0);
        else { int top = MN.top; q_add_path(p, -1); if (qcur < 0) q_open(Q.n - 1); toast("Added %s", base_name(p)); browse_open(brw_dir, brw_purpose, top); }
    }
}
static void menu_activate(int idx) {
    if (idx < 0 || idx >= MN.n) return; int id = MN.id[idx], kind = MN.kind; MN.on = false; dirty = true;
    if (id < 0) return;
    switch (kind) {
    case M_SKINS:
        if (id == 9000) { char p[MAXP]; snprintf(p, sizeof p, "%s/skins", data_dir()); run_detached("xdg-open", p); toast("Put .wsz skins in this folder, or drop them on the player"); }
        else if (id == 9004) open_dialog(3);
        else if (id >= 5000 && id < 5000 + NDL) { char src[MAXP]; snprintf(src, sizeof src, "%s", DLS[id - 5000]); install_skin(src); }
        else if (id == 9002 || id == 9003) { ST.look = id == 9002; set_look(); settings_save(); toast(ST.look ? "Smooth look" : "Pixel look"); }
        else if (id >= 0 && id < NSK) { apply_skin(SKN[id]); settings_save(); }
        break;
    case M_PRESETS:
        if (id == 999) { memset(ST.eq, 0, sizeof ST.eq); ST.pre = 0; }
        else { memcpy(ST.eq, PRESETV[id], sizeof ST.eq); ST.pre = 0; }
        audio_set_eq(ST.eq_on, ST.pre, ST.eq); settings_save(); break;
    case M_LMISC: {
        int first = -1; for (int i = 0; i < VN; i++) if (VR[i].sel) { first = i; break; }
        if (id == 1) play_rows(sel_count() == 1 ? first : 0, false);
        else if (id == 2) play_rows(0, true);
        else if (id == 3) rows_to_queue(sel_count() > 0);
        else if (id == 4) { if (!sel_count()) toast("Select songs first"); else { menu_addto(M_ADDTO); menu_show(mx, my); } }
        else if (id == 5) { if (!sel_count()) toast("Select songs first"); else new_playlist_with("New playlist", true, false); }
        else if (id == 6) remove_from_playlist();
        else if (id == 7 && view_pl >= 0) { ED.on = true; ED.fresh = true; ED.purpose = E_RENAME; ED.pl = view_pl; snprintf(ED.buf, sizeof ED.buf, "%s", PLS[view_pl].name); text_on(); }
        else if (id == 8 && view_pl >= 0) { menu_new(M_CONFIRM); char b[300]; snprintf(b, sizeof b, "Delete “%s” (songs stay on disk)", PLS[view_pl].name); menu_add(b, 1); menu_add("Cancel", -1); menu_show(mx, my); }
        else if (id == 9) choose_folder();
        else if (id == 10) { lib_start_scan(ST.music); toast("Rescanning…"); }
        else if (id == 11) run_detached("xdg-open", ST.music);
        break; }
    case M_CONFIRM: if (id == 1 && view_pl >= 0) { char nm[160]; snprintf(nm, sizeof nm, "%s", PLS[view_pl].name); pls_delete(view_pl); set_view(V_ALL, -1, NULL); toast("Deleted “%s”", nm); } break;
    case M_ADDTO: if (id == 1) new_playlist_with("New playlist", true, false); else rows_to_playlist(id - 100); break;
    case M_QADDTO: if (id == 1) { int p = pls_new("New playlist"); queue_sel_to_playlist(p); char nm[160]; snprintf(nm, sizeof nm, "%s", PLS[p].name); qsort(PLS, NPLS, sizeof(Playlist), pl_cmp); p = find_pl_index_after_sort(nm); set_view(V_PL, p, NULL); ED.on = true; ED.fresh = true; ED.purpose = E_RENAME; ED.pl = p; snprintf(ED.buf, sizeof ED.buf, "%s", nm); text_on(); } else queue_sel_to_playlist(id - 100); break;
    case M_VIEWS:
        if (id == 1) set_view(V_ALL, -1, NULL);
        else if (id == 2) new_playlist_with("New playlist", false, false);
        else if (id >= 200 && id - 200 < NPLS) set_view(V_PL, id - 200, NULL);
        else if (id >= 100 && id - 100 < NFOLD) set_view(V_FOLDER, -1, FOLD[id - 100]);
        break;
    case M_BROWSE: browse_pick(id); break;
    case M_QADD: if (id == 1) open_dialog(2); else if (id == 2) choose_folder(); break;
    case M_QMISC: if (id == 1) q_sort(); else if (id == 2) { for (int i = Q.n - 1; i > 0; i--) { int j = rand() % (i + 1); Track t = Q.v[i]; Q.v[i] = Q.v[j]; Q.v[j] = t; if (qcur == i) qcur = j; else if (qcur == j) qcur = i; } } else if (id == 3) { for (int i = 0; i < Q.n; i++) Q.v[i].sel = 1; } break;
    case M_QLIST: if (id == 1) { if (!Q.n) toast("The play list is empty"); else new_playlist_with("Saved playlist", false, true); } else if (id == 2) q_clear(); break;
    case M_QROW: if (id == 1) { for (int i = 0; i < Q.n; i++) if (Q.v[i].sel) { q_play(i); break; } } else if (id == 2) q_remove_sel(); else if (id == 3) { menu_addto(M_QADDTO); menu_show(mx, my); } break;
    }
    /* phone: the selection only lives until something is done with it */
    if (PHONE && !MN.on && (kind == M_QROW || kind == M_LMISC || kind == M_ADDTO || kind == M_QADDTO || kind == M_CONFIRM)) {
        for (int i = 0; i < Q.n; i++) Q.v[i].sel = 0;
        for (int i = 0; i < VN; i++) VR[i].sel = 0;
    }
    set_marquee();
}

/* ---------- visualizer ---------- */
static void fft(float *re, float *im, int n) {
    for (int i = 1, j = 0; i < n; i++) { int bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; } }
    for (int len = 2; len <= n; len <<= 1) {
        double a = -2 * M_PI / len; float wr = cos(a), wi = sin(a);
        for (int i = 0; i < n; i += len) { float cr = 1, ci = 0; for (int j = 0; j < len / 2; j++) {
            float ur = re[i + j], ui = im[i + j], vr = re[i + j + len / 2] * cr - im[i + j + len / 2] * ci, vi = re[i + j + len / 2] * ci + im[i + j + len / 2] * cr;
            re[i + j] = ur + vr; im[i + j] = ui + vi; re[i + j + len / 2] = ur - vr; im[i + j + len / 2] = ui - vi;
            float t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } }
    }
}
static float scope[76];
static void update_vis(void) {
    static float re[1024], im[1024], smp[1024];
    audio_samples(smp, 1024);
    for (int i = 0; i < 76; i++) scope[i] = smp[1024 - 76 * 4 + i * 4];
    for (int i = 0; i < 1024; i++) { re[i] = smp[i] * (.5f - .5f * cosf(2 * M_PI * i / 1023)); im[i] = 0; }
    fft(re, im, 1024);
    double rate = audio_rate();
    for (int b = 0; b < 19; b++) {
        double f0 = 50 * pow(16000.0 / 50, b / 19.0), f1 = 50 * pow(16000.0 / 50, (b + 1) / 19.0);
        int k0 = (int)(f0 * 1024 / rate), k1 = (int)(f1 * 1024 / rate); if (k1 <= k0) k1 = k0 + 1; if (k1 > 511) k1 = 511;
        float m = 0; for (int k = k0; k < k1; k++) { float v = sqrtf(re[k] * re[k] + im[k] * im[k]); if (v > m) m = v; }
        float db = 20 * log10f(m / 128 + 1e-9f), v = CLAMP((db + 54) / 54, 0, 1);
        bars[b] = v > bars[b] ? v : bars[b] - .045f; if (bars[b] < 0) bars[b] = 0;
        peaks[b] = bars[b] > peaks[b] ? bars[b] : peaks[b] - .012f; if (peaks[b] < 0) peaks[b] = 0;
    }
}

/* ---------- drawing ---------- */
static bool P(int id) { return pressed == id; }
/* menus and messages must stay readable whatever colours a downloaded skin picked */
static double lum(Uint32 c) {
    double v[3] = {(c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0};
    for (int i = 0; i < 3; i++) v[i] = v[i] <= .03928 ? v[i] / 12.92 : pow((v[i] + .055) / 1.055, 2.4);
    return .2126 * v[0] + .7152 * v[1] + .0722 * v[2];
}
static Uint32 readable(Uint32 fg, Uint32 bg) {
    double a = lum(fg), b = lum(bg), r = (a > b ? a + .05 : b + .05) / (a > b ? b + .05 : a + .05);
    if (r >= 4.5) return fg;
    return lum(bg) > .18 ? 0xFF000000 : 0xFFFFFFFF;
}
static Uint32 dim(Uint32 c, Uint32 bg) { return 0xFF000000 | (((c >> 16 & 255) + (bg >> 16 & 255)) / 2) << 16 | (((c >> 8 & 255) + (bg >> 8 & 255)) / 2) << 8 | ((c & 255) + (bg & 255)) / 2; }
static Uint32 lerpc(Uint32 a, Uint32 b, float t) {
    int r = (int)((a >> 16 & 255) + ((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * t), g = (int)((a >> 8 & 255) + ((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * t), bb = (int)((a & 255) + ((int)(b & 255) - (int)(a & 255)) * t);
    return 0xFF000000 | r << 16 | g << 8 | bb;
}
static Uint32 vis_col(float f) { /* f: 0 top .. 1 bottom of the analyzer, smooth across the 16 skin colours */
    float k = CLAMP(f, 0, 1) * 15; int i = (int)k; if (i > 14) i = 14; return lerpc(SK.vis[2 + i], SK.vis[3 + i], k - i);
}
static void draw_vis_smooth(void) {
    int z = ZM, X0 = 24 * z, Y0 = 43 * z, W = 76 * z, H = 16 * z, dot = z >= 3 ? 2 : 1;
    for (int y = 1; y < 16; y += 2) for (int x = 1; x < 76; x += 2) fill_px(cv, X0 + x * z + (z - dot) / 2, Y0 + y * z + (z - dot) / 2, dot, dot, SK.vis[1]);
    if (vismode == 0) for (int i = 0; i < 19; i++) {
        int x = X0 + i * 4 * z, w = 3 * z, h = (int)lroundf(bars[i] * H);
        for (int y = H - h; y < H; y++) fill_px(cv, x, Y0 + y, w, 1, vis_col((float)y / (H - 1)));
        int ph = (int)ceilf(peaks[i] * H), t = z > 2 ? z / 2 : 1; if (ph >= t) fill_px(cv, x, Y0 + H - ph, w, t, SK.vis[23]);
    }
    else if (vismode == 1) {
        int ly = -1, th = z > 2 ? z / 2 : 1;
        for (int x = 0; x < W; x++) {
            float fx = (float)x / z, fr = fx - (int)fx; int i0 = CLAMP((int)fx, 0, 75), i1 = CLAMP(i0 + 1, 0, 75);
            float sv = (scope[i0] * (1 - fr) + scope[i1] * fr) * 1.6f; int y = CLAMP((int)lroundf(H / 2.f + sv * H / 2.f), 0, H - th);
            int a = ly < 0 ? y : ly, c = CLAMP((int)(fabsf(sv) * 5), 0, 4);
            fill_px(cv, X0 + x, Y0 + (a < y ? a : y), 1, abs(y - a) + th, SK.vis[18 + c]); ly = y;
        }
    }
}
static void draw_main(void) {
    blit(SK.main, 0, 0, MW, MH, cv, 0, 0);
    blit(SK.title, 27, 0, MW, 14, cv, 0, 0);
    blit(SK.title, 0, P(B_OPT) ? 9 : 0, 9, 9, cv, 6, 3); blit(SK.title, 9, P(B_MIN) ? 9 : 0, 9, 9, cv, 244, 3);
    blit(SK.title, P(B_SHADE) ? 9 : 0, 18, 9, 9, cv, 254, 3); blit(SK.title, 18, P(B_CLOSE) ? 9 : 0, 9, 9, cv, 264, 3);
    blit(SK.title, 304, 0, 8, 43, cv, 10, 22);
    bool pl = audio_playing(), ld = audio_loaded();
    int st = pl ? 0 : (ld && audio_pos() > 0) ? 1 : 2;
    blit(SK.pp, st * 9, 0, 9, 9, cv, 26, 28); blit(SK.pp, pl ? 39 : 36, 0, 3, 9, cv, 24, 28);
    double d = audio_len(), t = drag == W_POS ? dragpos / 219.0 * d : audio_pos(); bool neg = ST.remain && d > 0; double v = neg ? d - t : t; if (!ld) v = 0;
    int m = ((int)v / 60) % 100, s = (int)v % 60, dg[4] = {m / 10, m % 10, s / 10, s % 10}, xs[4] = {48, 60, 78, 90};
    if (neg) { if (SK.numex) blit(SK.num, 99, 0, 9, 13, cv, 36, 26); else blit(SK.num, 20, 6, 5, 1, cv, 38, 32); }
    for (int i = 0; i < 4; i++) blit(SK.num, dg[i] * 9, 0, 9, 13, cv, xs[i], 26);
    /* visualizer, or the skin's display animation (it moves while music plays) */
    fill(cv, 24, 43, 76, 16, SK.vis[0]);
    if (vismode == 3 && SK.anim) { int f = ld ? (int)(audio_pos() * SK.anim_fps) % SK.anim_n : 0; blit(SK.anim, (f % SK.anim_cols) * 76, (f / SK.anim_cols) * 16, 76, 16, cv, 24, 43); }
    else if (ZM > 1) draw_vis_smooth();
    else {
    for (int y = 1; y < 16; y += 2) for (int x = 1; x < 76; x += 2) fill(cv, 24 + x, 43 + y, 1, 1, SK.vis[1]);
    if (vismode == 0) for (int i = 0; i < 19; i++) {
        int h = (int)lroundf(bars[i] * 16); for (int y = 16 - h; y < 16; y++) fill(cv, 24 + i * 4, 43 + y, 3, 1, SK.vis[2 + y]);
        int ph = (int)ceilf(peaks[i] * 16); if (ph >= 1) fill(cv, 24 + i * 4, 43 + 16 - ph, 3, 1, SK.vis[23]);
    }
    else if (vismode == 1) { int ly = -1; for (int x = 0; x < 76; x++) { float sv = scope[x] * 1.6f; int y = CLAMP((int)lroundf(8 + sv * 8), 0, 15); int a = ly < 0 ? y : ly; int c = CLAMP((int)(fabsf(sv) * 5), 0, 4); fill(cv, 24 + x, 43 + (a < y ? a : y), 1, abs(y - a) + 1, SK.vis[18 + c]); ly = y; } }
    }
    /* marquee */
    SDL_Rect clip = {111 * ZM, 27 * ZM, 154 * ZM, 6 * ZM}; SDL_SetClipRect(cv, &clip);
    skin_text(cv, 111, 27, "                                ", 0);
    if (marq_w < 0) marq_w = skin_text_w(marq);
    if (marq_w <= 154) skin_text(cv, 111, 27, marq, 0);
    else { char b[1100]; snprintf(b, sizeof b, "%s  ***  ", marq); int w = skin_text_w(b); skin_text(cv, 111 - marq_off, 27, b, 0); skin_text(cv, 111 - marq_off + w, 27, b, 0); }
    SDL_SetClipRect(cv, NULL);
    skin_text(cv, 111, 43, "   ", 0); skin_text(cv, 156, 43, "  ", 0);
    if (ld && qcur >= 0 && qcur < Q.n) {
        char b[16]; Track *tr = &Q.v[qcur]; int kb = tr->size && d > 0 ? (int)(tr->size * 8 / d / 1000) : 0;
        if (kb > 999) kb = 999; snprintf(b, sizeof b, "%3d", kb); if (kb) skin_text(cv, 111, 43, b, 0);
        snprintf(b, sizeof b, "%2d", audio_rate() / 1000 % 100); skin_text(cv, 156, 43, b, 0);
    }
    blit(SK.ms, 29, 12, 27, 12, cv, 212, 41); blit(SK.ms, 0, pl ? 0 : 12, 29, 12, cv, 239, 41);
    int vf = CLAMP((int)lroundf(ST.vol / 100.f * 28) - 1, 0, 27); blit(SK.vol, 0, vf * 15, 68, 13, cv, 107, 57);
    blit(SK.vol, drag == W_VOL ? 0 : 15, 422, 14, 11, cv, 107 + (int)lroundf(ST.vol / 100.f * 54), 58);
    int bf = (int)(fabsf(ST.bal) * 27); blit(SK.bal, 9, bf * 15, 38, 13, cv, 177, 57);
    blit(SK.bal, drag == W_BAL ? 0 : 15, 422, 14, 11, cv, 177 + (int)lroundf((ST.bal + 1) / 2 * 24), 58);
    blit(SK.sr, P(B_EQ) ? 46 : 0, eq_y >= 0 ? 73 : 61, 23, 12, cv, 219, 58);
    blit(SK.sr, 23 + (P(B_PL) ? 46 : 0), pl_y >= 0 ? 73 : 61, 23, 12, cv, 242, 58);
    blit(SK.pos, 0, 0, 248, 10, cv, 16, 72);
    if (ld) { int px = drag == W_POS ? dragpos : (d > 0 ? (int)(t / d * 219) : 0); blit(SK.pos, drag == W_POS ? 278 : 248, 0, 29, 10, cv, 16 + CLAMP(px, 0, 219), 72); }
    int ids[5] = {B_PREV, B_PLAY, B_PAUSE, B_STOP, B_NEXT};
    for (int i = 0; i < 5; i++) blit(SK.cb, i * 23, P(ids[i]) ? 18 : 0, i == 4 ? 22 : 23, 18, cv, 16 + i * 23, 88);
    blit(SK.cb, 114, P(B_EJECT) ? 16 : 0, 22, 16, cv, 136, 89);
    blit(SK.sr, 28, ((ST.shuffle ? 2 : 0) + P(B_SHUF)) * 15, 47, 15, cv, 164, 89);
    blit(SK.sr, 0, ((ST.repeat ? 2 : 0) + P(B_REP)) * 15, 28, 15, cv, 210, 89);
}
static void draw_eq(int y0) {
    blit(SK.eq, 0, 0, MW, EH, cv, 0, y0); blit(SK.eq, 0, 134, MW, 14, cv, 0, y0);
    blit(SK.eq, 0, P(B_EQX) ? 125 : 116, 9, 9, cv, 264, y0 + 3);
    blit(SK.eq, ST.eq_on ? (P(B_EQON) ? 187 : 69) : (P(B_EQON) ? 128 : 10), 119, 26, 12, cv, 14, y0 + 18);
    blit(SK.eq, auto_on ? (P(B_AUTO) ? 213 : 95) : (P(B_AUTO) ? 154 : 36), 119, 32, 12, cv, 40, y0 + 18);
    blit(SK.eq, 224, P(B_PRESETS) ? 176 : 164, 44, 12, cv, 217, y0 + 18);
    blit(SK.eq, 0, 294, 113, 19, cv, 86, y0 + 17);
    blit(SK.eq, 0, 314, 113, 1, cv, 86, y0 + 17 + CLAMP((int)lroundf(9 - ST.pre / 12 * 9), 0, 18));
    int ly = -1, z = ZM, th = z <= 1 ? 1 : (z * 3 + 2) / 4;
    for (int x = 0; x < 109 * z; x++) {
        float f = x / (108.f * z) * 9; int i = (int)f; if (i > 8) i = 8; float tt = f - i;
        float p0 = ST.eq[i > 0 ? i - 1 : 0], p1 = ST.eq[i], p2 = ST.eq[i < 9 ? i + 1 : 9], p3 = ST.eq[i < 8 ? i + 2 : 9];
        float v = .5f * ((2 * p1) + (-p0 + p2) * tt + (2 * p0 - 5 * p1 + 4 * p2 - p3) * tt * tt + (-p0 + 3 * p1 - 3 * p2 + p3) * tt * tt * tt);
        int y = CLAMP((int)floorf((9 - v / 12 * 9) * z + (z - th) / 2.f + .5f), 0, 19 * z - th), a = ly < 0 ? y : ly;
        for (int k = (a < y ? a : y); k <= (a > y ? a : y) + th - 1; k++) fill_px(cv, 88 * z + x, (y0 + 17) * z + k, 1, 1, SK.eqline[CLAMP(k / z, 0, 18)]);
        ly = y;
    }
    for (int k = 0; k < 11; k++) {
        int x = k == 0 ? 21 : 78 + 18 * (k - 1); float v = k == 0 ? ST.pre : ST.eq[k - 1], f = (v + 12) / 24; int fr = (int)lroundf(f * 27);
        blit(SK.eq, 13 + (fr % 14) * 15, 164 + (fr / 14) * 65, 14, 63, cv, x, y0 + 38);
        blit(SK.eq, 0, drag == W_EQB && drag_arg == k ? 176 : 164, 11, 11, cv, x + 1, y0 + 38 + (int)lroundf((1 - f) * 51));
    }
}
static void draw_frame(int x0, int y0, int w, int h, const char *label) {
    fill(cv, x0, y0, w, h, SK.pl_bg);
    blit(SK.pl, 0, 0, 25, 20, cv, x0, y0); tile_h(SK.pl, 127, 0, 25, 20, cv, x0 + 25, y0, w - 50); blit(SK.pl, 153, 0, 25, 20, cv, x0 + w - 25, y0);
    if (!label) blit(SK.pl, 26, 0, 100, 20, cv, x0 + (w - 100) / 2, y0);
    else { int tw = skin_text_w(label); fill(cv, x0 + (w - tw) / 2 - 4, y0 + 5, tw + 8, 10, SK.pl_bg); skin_text(cv, x0 + (w - tw) / 2, y0 + 7, label, 0); }
    tile_v(SK.pl, 0, 42, 12, 29, cv, x0, y0 + 20, h - 58); tile_v(SK.pl, 31, 42, 20, 29, cv, x0 + w - 20, y0 + 20, h - 58);
    tile_h(SK.pl, 179, 0, 25, 38, cv, x0 + 125, y0 + h - 38, w - 275);
    blit(SK.pl, 0, 72, 125, 38, cv, x0, y0 + h - 38); blit(SK.pl, 126, 72, 150, 38, cv, x0 + w - 150, y0 + h - 38);
}
static void draw_thumb(int x, int top, int track_h, int first, int visible, int total, bool act) {
    int span = track_h - 18; int y = top + (total > visible ? (int)((double)first / (total - visible) * span) : 0);
    blit(SK.pl, act ? 61 : 52, 53, 8, 18, cv, x, y);
}
/* the little display next to the mini transport buttons (bottom right of the playlist and library): song time */
static void mini_time(int px, int py) {
    bool ld = audio_loaded(); double d = audio_len(), t = drag == W_POS ? dragpos / 219.0 * d : audio_pos(); bool neg = ld && ST.remain && d > 0;
    int v = ld ? (int)(neg ? d - t : t) : 0; char b[16]; snprintf(b, sizeof b, "%s%d:%02d", neg ? "-" : "", v / 60, v % 60);
    int w = skin_text_w(b); if (w > 26) w = 26;
    skin_text(cv, px + 65 + (28 - w) / 2, py + 23, b, 26);
}
static void draw_pl(int y0) {
    draw_frame(0, y0, MW, ph, NULL);
    blit(SK.pl, P(B_PLX) ? 52 : 167, P(B_PLX) ? 42 : 3, 9, 9, cv, MW - 11, y0 + 3);
    int nr = q_rows();
    for (int i = 0; i < nr && qscroll + i < Q.n; i++) if (Q.v[qscroll + i].sel) fill(cv, 12, y0 + 20 + i * RH, 243, RH, SK.pl_sel);
    draw_thumb(MW - 15, y0 + 20, ph - 58, qscroll, nr, Q.n, drag == W_QSCROLL);
    int tot = 0; for (int i = 0; i < Q.n; i++) tot += Q.v[i].dur_ms / 1000;
    int cd = qcur >= 0 && qcur < Q.n ? Q.v[qcur].dur_ms / 1000 : 0; char b[64];
    if (tot >= 3600) snprintf(b, sizeof b, "%d:%02d/%d:%02d:%02d", cd / 60, cd % 60, tot / 3600, tot / 60 % 60, tot % 60); else snprintf(b, sizeof b, "%d:%02d/%d:%02d", cd / 60, cd % 60, tot / 60, tot % 60);
    skin_text(cv, MW - 150 + 7, y0 + ph - 38 + 10, b, 90);
    mini_time(MW - 150, y0 + ph - 38);
}
/* library geometry: toolbar, sidebar (desktop) and table, relative to the library's top left corner (lx0, ly0) */
#define LSX 14
#define LSW 98
#define VSX 62  /* phone: the view button, between Folder… and the search box */
#define VSW 92
static int search_w(void) { return compact ? 95 : 130; }
static int side_rows(void) { return (libh - 40 - 40) / RH; }
static int side_n(void) { return 3 + NPLS + 1; }
static void draw_lib(void) {
    int x0 = lx0, y0 = ly0; draw_frame(x0, y0, lw, libh, "MUSIC LIBRARY");
    blit(SK.pl, P(B_LX) ? 52 : 167, P(B_LX) ? 42 : 3, 9, 9, cv, x0 + lw - 11, y0 + 3);
    /* toolbar */
    fill(cv, x0 + LSX, y0 + 23, 44, tbh, SK.pl_normal); fill(cv, x0 + LSX + 1, y0 + 24, 42, tbh - 2, P(B_LFOLD) ? SK.pl_sel : SK.pl_bg);
    if (compact) { fill(cv, x0 + VSX, y0 + 23, VSW, tbh, SK.pl_normal); fill(cv, x0 + VSX + 1, y0 + 24, VSW - 2, tbh - 2, P(W_VIEWSEL) ? SK.pl_sel : SK.pl_bg); }
    int sw = search_w(), sx = x0 + lw - 22 - sw; fill(cv, sx, y0 + 23, sw, tbh, search_focus ? SK.pl_current : dim(SK.pl_normal, SK.pl_bg)); fill(cv, sx + 1, y0 + 24, sw - 2, tbh - 2, SK.pl_bg);
    if (!compact) { /* sidebar */
        int sv = 0;
        for (int i = 0; i < side_n() && sv < side_rows(); i++, sv++) {
            bool on = (i == 0 && view == V_ALL) || (i == 1 && view == V_FOLDER) || (i >= 3 && i < 3 + NPLS && view == V_PL && view_pl == i - 3);
            bool drop = rdrag_on && i >= 3 && i < 3 + NPLS && mx / S >= x0 + LSX && mx / S < x0 + LSX + LSW && (my / S - y0 - 40) / RH == i;
            if (on) fill(cv, x0 + LSX, y0 + 40 + sv * RH, LSW, RH, SK.pl_sel);
            if (drop) { fill(cv, x0 + LSX, y0 + 40 + sv * RH, LSW, 1, SK.pl_current); fill(cv, x0 + LSX, y0 + 40 + sv * RH + RH - 1, LSW, 1, SK.pl_current); }
        }
        fill(cv, x0 + ltx - 3, y0 + 40, 1, libh - 80, dim(SK.pl_normal, SK.pl_bg));
    }
    /* table */
    fill(cv, x0 + ltx, y0 + lr0 - 2, ltw, 1, dim(SK.pl_normal, SK.pl_bg));
    int nr = lib_rows();
    for (int i = 0; i < nr && vscroll + i < VN; i++) if (VR[vscroll + i].sel) fill(cv, x0 + ltx, y0 + lr0 + i * RH, ltw, RH, SK.pl_sel);
    draw_thumb(x0 + lw - 15, y0 + 20, libh - 58, vscroll, nr, VN, drag == W_LSCROLL);
    char b[64];
    if (lib_scanning) snprintf(b, sizeof b, "scanning %d", lib_scan_count); else snprintf(b, sizeof b, "%d songs", VN);
    skin_text(cv, x0 + lw - 150 + 7, y0 + libh - 38 + 10, b, 90);
    mini_time(x0 + lw - 150, y0 + libh - 38);
}
static void T(SDL_Surface *ws, int x, int y, int h, const char *s, Uint32 c, int maxw) {
    int px = fpx(); ttf_draw(ws, x * S, y * S + (h * S - px) / 2 - S / 2, s, c, px, maxw > 0 ? maxw * S : 0);
}
static void TR(SDL_Surface *ws, int xr, int y, int h, const char *s, Uint32 c) { int px = fpx(); int w = ttf_width(s, px); ttf_draw(ws, xr * S - w, y * S + (h * S - px) / 2 - S / 2, s, c, px, 0); }
static void overlay(SDL_Surface *ws) {
    char b[1024], lab[900];
    if (pl_y >= 0) {
        int nr = q_rows();
        if (!Q.n) T(ws, 16, pl_y + 24, RH, PHONE ? "Press ADD (bottom left) to add music" : "Drop music here, or press ADD", dim(SK.pl_normal, SK.pl_bg), 236);
        for (int i = 0; i < nr && qscroll + i < Q.n; i++) {
            int k = qscroll + i; Track *t = &Q.v[k]; Uint32 c = k == qcur ? SK.pl_current : SK.pl_normal; int y = pl_y + 20 + i * RH;
            char d[16] = ""; if (t->dur_ms) snprintf(d, sizeof d, "%d:%02d", t->dur_ms / 60000, t->dur_ms / 1000 % 60);
            int dw = d[0] ? ttf_width(d, fpx()) / S + 4 : 0;
            snprintf(b, sizeof b, "%d. %s", k + 1, track_label(t, lab, sizeof lab)); T(ws, 15, y, RH, b, c, 238 - dw);
            if (d[0]) TR(ws, 253, y, RH, d, c);
        }
    }
    if (showlib) {
        int x0 = lx0, y0 = ly0; Uint32 N = SK.pl_normal, C = SK.pl_current, Dm = dim(SK.pl_normal, SK.pl_bg);
        T(ws, x0 + LSX + 4, y0 + 23, tbh, "Folder…", N, 38);
        int sw = search_w(), sx = x0 + lw - 22 - sw;
        if (ED.on) { /* on a phone the field takes the view button and the search box while you type */
            const char *what = ED.purpose == E_PATH ? "Folder path: " : "Name: ";
            snprintf(b, sizeof b, "%s%s%s%s", what, ED.buf, ime_comp, (SDL_GetTicks() / 500) % 2 ? "|" : " ");
            int ex = x0 + LSX + 48, ew = (compact ? x0 + lw - 22 : sx) - ex - 4;
            fill_px(ws, ex * S, (y0 + 23) * S, ew * S, tbh * S, SK.pl_sel); T(ws, ex + 2, y0 + 23, tbh, b, C, ew - 4);
        } else if (compact) {
            if (view == V_FOLDER) snprintf(b, sizeof b, "▸ %s", view_folder);
            else if (view == V_PL && view_pl >= 0 && view_pl < NPLS) snprintf(b, sizeof b, "♪ %s", PLS[view_pl].name);
            else snprintf(b, sizeof b, "All songs");
            int aw = ttf_width(" ▾", fpx()) / S + 2;
            T(ws, x0 + VSX + 4, y0 + 23, tbh, b, N, VSW - 8 - aw); TR(ws, x0 + VSX + VSW - 3, y0 + 23, tbh, "▾", N);
        } else {
            if (ST.music[0]) T(ws, x0 + LSX + 50, y0 + 23, tbh, ST.music, Dm, sx - x0 - LSX - 56); else T(ws, x0 + LSX + 50, y0 + 23, tbh, "No music folder yet", Dm, sx - x0 - LSX - 56);
        }
        if (!(compact && ED.on)) {
            if (search[0] || search_focus) { snprintf(b, sizeof b, "%s%s%s", search, search_focus ? ime_comp : "", search_focus && (SDL_GetTicks() / 500) % 2 ? "|" : ""); T(ws, sx + 3, y0 + 23, tbh, b, C, sw - 6); }
            else T(ws, sx + 3, y0 + 23, tbh, "Search…", Dm, sw - 6);
        }
        if (!compact) {
            int sv = 0;
            for (int i = 0; i < side_n() && sv < side_rows(); i++, sv++) {
                int y = y0 + 40 + sv * RH; bool on = (i == 0 && view == V_ALL) || (i == 1 && view == V_FOLDER) || (i >= 3 && i < 3 + NPLS && view == V_PL && view_pl == i - 3);
                Uint32 c = on ? C : N;
                if (i == 0) { T(ws, x0 + LSX + 3, y, RH, "All songs", c, 70); snprintf(b, sizeof b, "%d", LIB.n); TR(ws, x0 + LSX + LSW - 2, y, RH, b, Dm); }
                else if (i == 1) { if (view == V_FOLDER) snprintf(b, sizeof b, "▸ %s", view_folder); else snprintf(b, sizeof b, "Folders ▾"); T(ws, x0 + LSX + 3, y, RH, b, NFOLD ? c : Dm, LSW - 6); }
                else if (i == 2) T(ws, x0 + LSX + 3, y, RH, "PLAYLISTS", Dm, LSW);
                else if (i < 3 + NPLS) { Playlist *p = &PLS[i - 3]; snprintf(b, sizeof b, "%d", p->items.n); int w = ttf_width(b, fpx()) / S + 4; T(ws, x0 + LSX + 3, y, RH, p->name, c, LSW - 6 - w); TR(ws, x0 + LSX + LSW - 2, y, RH, b, Dm); }
                else T(ws, x0 + LSX + 3, y, RH, "+ New playlist", N, LSW);
            }
        }
        /* header */
        const char *hn[4] = {"Title", "Artist", "Album", "Time"}; int cx[4] = {x0 + ltx + 26, x0 + ltx + 172, x0 + ltx + 256, x0 + ltx + ltw - 2};
        int hh = compact ? lr0 - 2 - hdy : 11;
        T(ws, x0 + ltx + 2, y0 + hdy, hh, "#", sort_key == 5 ? C : Dm, 20);
        if (compact) { /* one column for title and artist: tapping it goes title, title reversed, artist, artist reversed, back */
            int k = sort_key == 2 ? 1 : 0; snprintf(b, sizeof b, "%s%s", hn[k], sort_key == k + 1 ? (sort_dir > 0 ? " ▴" : " ▾") : sort_key == 0 ? " · Artist" : "");
            T(ws, x0 + ltx + 24, y0 + hdy, hh, b, sort_key == 1 || sort_key == 2 ? C : Dm, ltw - 70);
            snprintf(b, sizeof b, "Time%s", sort_key == 4 ? (sort_dir > 0 ? " ▴" : " ▾") : ""); TR(ws, x0 + ltx + ltw - 2, y0 + hdy, hh, b, sort_key == 4 ? C : Dm);
        } else for (int k = 0; k < 4; k++) {
            snprintf(b, sizeof b, "%s%s", hn[k], sort_key == k + 1 ? (sort_dir > 0 ? " ▴" : " ▾") : "");
            if (k == 3) TR(ws, cx[k], y0 + hdy, hh, b, sort_key == 4 ? C : Dm); else T(ws, cx[k], y0 + hdy, hh, b, sort_key == k + 1 ? C : Dm, k == 0 ? 140 : 80);
        }
        int nr = lib_rows();
        if (!VN) {
            const char *msg = search[0] ? "No songs match your search." :
                view == V_PL ? (PHONE ? "This playlist is empty. In All songs, long-press a song, tap more songs to select them, then choose Add selected to playlist." : "This playlist is empty. Select songs in All songs, then use MISC → Add selected to playlist, or drag them onto the playlist name.") :
                lib_scanning ? "Reading your music folder…" :
                PHONE ? "Choose the folder where your music lives: press ADD below. Songs stay where they are; playlists only point at them." :
                "Choose the folder where your music lives: press ADD below or drop the folder here. Songs stay where they are; playlists only point at them.";
            int y = y0 + lr0 + 4; const char *p = msg; char line[300];
            while (*p && y < y0 + libh - 50 - RH) {
                int n = (int)strlen(p), cut = n;
                while (cut > 0) { snprintf(line, sizeof line, "%.*s", cut, p); if (ttf_width(line, fpx()) <= (ltw - 8) * S) break; int c2 = cut - 1; while (c2 > 0 && p[c2] != ' ') c2--; cut = c2 > 0 ? c2 : cut - 1; }
                snprintf(line, sizeof line, "%.*s", cut, p); T(ws, x0 + ltx + 4, y, RH, line, Dm, ltw - 6); p += cut; while (*p == ' ') p++; y += RH;
            }
        }
        for (int i = 0; i < nr && vscroll + i < VN; i++) {
            Row *r = &VR[vscroll + i]; const Track *t = r->lt ? r->lt : r->t; int y = y0 + lr0 + i * RH;
            bool cur = qcur >= 0 && qcur < Q.n && !strcmp(Q.v[qcur].path, t->path);
            Uint32 c = !r->ok ? Dm : cur ? C : N;
            snprintf(b, sizeof b, "%d", r->pi >= 0 ? r->pi + 1 : vscroll + i + 1); T(ws, x0 + ltx + 2, y, RH, b, Dm, 22);
            const char *title = t->title ? t->title : base_name(t->path);
            if (compact) {
                int tw = 0; char d[16] = ""; if (t->dur_ms) { snprintf(d, sizeof d, "%d:%02d", t->dur_ms / 60000, t->dur_ms / 1000 % 60); tw = ttf_width(d, fpx()) / S + 6; TR(ws, x0 + ltx + ltw - 2, y, RH, d, c); }
                int room = ltw - 26 - tw, w1 = ttf_width(title, fpx()) / S;
                T(ws, x0 + ltx + 24, y, RH, title, c, room);
                if (t->artist && *t->artist && w1 + 14 < room) T(ws, x0 + ltx + 24 + w1 + 6, y, RH, t->artist, Dm, room - w1 - 6);
            } else {
                T(ws, cx[0], y, RH, title, c, 142);
                T(ws, cx[1], y, RH, str0(t->artist), c, 80); T(ws, cx[2], y, RH, str0(t->album), c, ltw - 34 - 256);
                if (t->dur_ms) { snprintf(b, sizeof b, "%d:%02d", t->dur_ms / 60000, t->dur_ms / 1000 % 60); TR(ws, cx[3], y, RH, b, c); }
            }
        }
    }
    if (rdrag_on) {
        int n = 0; if (rdrag_src == 1) { for (int i = 0; i < Q.n; i++) n += Q.v[i].sel; } else n = sel_count();
        snprintf(b, sizeof b, "%d song%s", n, n == 1 ? "" : "s"); int w = ttf_width(b, fpx()) + 12;
        fill_px(ws, mx + 12, my + 10, w, fpx() + 8, SK.pl_sel); ttf_draw(ws, mx + 18, my + 13, b, SK.pl_current, fpx(), 0);
    }
    if (MN.on) {
        int vis = menu_vis_items(), n = MN.n - MN.top < vis ? MN.n - MN.top : vis, h = n * MN.ih + 8;
        fill_px(ws, MN.x - 1, MN.y - 1, MN.w + 2, h + 2, SK.pl_normal); fill_px(ws, MN.x, MN.y, MN.w, h, SK.pl_bg);
        for (int i = 0; i < n; i++) {
            int k = MN.top + i, y = MN.y + 4 + i * MN.ih;
            if (k == MN.hover && MN.id[k] >= 0) fill_px(ws, MN.x + 2, y, MN.w - 4, MN.ih, SK.pl_sel);
            Uint32 N = readable(SK.pl_normal, SK.pl_bg), c = MN.id[k] < 0 ? dim(N, SK.pl_bg) : k == MN.hover ? readable(SK.pl_current, SK.pl_sel) : N;
            ttf_draw(ws, MN.x + 12, y + 4, MN.lab[k], c, fpx(), MN.w - 28);
        }
        if (MN.n > vis) { /* scrollbar: there is more above or below */
            int tx = MN.x + MN.w - 7, th = h - 8, bh = th * vis / MN.n; if (bh < 12) bh = 12;
            int by = MN.y + 4 + (th - bh) * MN.top / (MN.n - vis);
            fill_px(ws, tx, MN.y + 4, 4, th, dim(SK.pl_normal, SK.pl_bg)); fill_px(ws, tx, by, 4, bh, SK.pl_current);
        }
    }
    if (SDL_GetTicks() < toast_until) {
        int px = fpx(), w = ttf_width(toast_msg, px) + 24; if (w > W1 * S - 16) w = W1 * S - 16;
        int x = (W1 * S - w) / 2, y = H1 * S - px - 28;
        fill_px(ws, x - 1, y - 1, w + 2, px + 18, SK.pl_normal); fill_px(ws, x, y, w, px + 16, SK.pl_bg); ttf_draw(ws, x + 12, y + 8, toast_msg, readable(SK.pl_current, SK.pl_bg), px, w - 24);
    }
}
static void render(void) {
    if (in_bg) return; /* Android: no surface to draw on while in the background */
    SDL_Surface *ws = PHONE ? fb : SDL_GetWindowSurface(win); if (!ws) return;
    cv = cv_own ? cv_own : ws;
    fill(cv, 0, 0, W1, H1, 0xFF000000);
    draw_main();
    if (eq_y >= 0) draw_eq(eq_y);
    if (pl_y >= 0) draw_pl(pl_y);
    if (showlib) draw_lib();
    SDL_Rect dr = {0, 0, W1 * S, H1 * S};
    if (cv != ws) SDL_BlitScaled(cv, NULL, ws, &dr);
    overlay(ws);
    if (PHONE) {
        if (!ren || !tex) return;
        SDL_UpdateTexture(tex, NULL, fb->pixels, fb->pitch);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, NULL); SDL_RenderPresent(ren);
    } else SDL_UpdateWindowSurface(win);
}

/* ---------- input ---------- */
typedef struct { int id, x, y, w, h, arg; } Hot;
static int hot_at(int x, int y, int *arg) {
    *arg = 0;
#define H(i, X, Y, W, HH) if (x >= (X) && y >= (Y) && x < (X) + (W) && y < (Y) + (HH)) return i;
    if (x < MW && y < MH) {
        if (PHONE) { /* finger-sized targets around the tiny title bar and clutter bar buttons */
            if (y < 17) { if (x < 24) return B_OPT; if (x >= 236 && x < 250) return B_MIN; if (x >= 250 && x < 261) return B_SHADE; if (x >= 261) return B_CLOSE; }
            if (x >= 2 && x < 22 && y >= 20 && y < 66) { int k = (y - 22) / 8; return B_CLO + CLAMP(k, 0, 4); }
        }
        H(B_OPT, 6, 3, 9, 9) H(B_MIN, 244, 3, 9, 9) H(B_SHADE, 254, 3, 9, 9) H(B_CLOSE, 264, 3, 9, 9)
        if (x >= 10 && x < 18 && y >= 22 && y < 65) { int k = (y - 22) / 8; return B_CLO + CLAMP(k, 0, 4); }
        H(W_TIME, 36, 26, 63, 13) H(W_VIS, 24, 43, 76, 16) H(W_VOL, 107, 57, 68, 13) H(W_BAL, 177, 57, 38, 13) H(B_EQ, 219, 58, 23, 12) H(B_PL, 242, 58, 23, 12)
        H(W_POS, 16, 72, 248, 10) H(B_PREV, 16, 88, 23, 18) H(B_PLAY, 39, 88, 23, 18) H(B_PAUSE, 62, 88, 23, 18) H(B_STOP, 85, 88, 23, 18) H(B_NEXT, 108, 88, 22, 18)
        H(B_EJECT, 136, 89, 22, 16) H(B_SHUF, 164, 89, 47, 15) H(B_REP, 210, 89, 28, 15)
        return W_NONE;
    }
    if (eq_y >= 0 && x < MW && y >= eq_y && y < eq_y + EH) {
        int yy = y - eq_y;
        if (x >= 264 && x < 273 && yy >= 3 && yy < 12) return B_EQX;
        if (PHONE && x >= 256 && yy < 16) return B_EQX;
        if (yy >= 18 && yy < 30) { if (x >= 14 && x < 40) return B_EQON; if (x >= 40 && x < 72) return B_AUTO; if (x >= 217 && x < 261) return B_PRESETS; }
        if (yy >= 38 && yy < 101) { if (x >= 21 && x < 35) { *arg = 0; return W_EQB; } for (int k = 0; k < 10; k++) if (x >= 78 + 18 * k && x < 92 + 18 * k) { *arg = k + 1; return W_EQB; } }
        return W_NONE;
    }
    if (pl_y >= 0 && x < MW && y >= pl_y && y < pl_y + ph) {
        int yy = y - pl_y;
        if (x >= MW - 11 && x < MW - 2 && yy >= 3 && yy < 12) return B_PLX;
        if (PHONE && x >= MW - 18 && yy < 18) return B_PLX;
        if (x >= 12 && x < 255 && yy >= 20 && yy < ph - 38) { *arg = (yy - 20) / RH + qscroll; return W_QLIST; }
        if (x >= 255 && yy >= 20 && yy < ph - 38) return W_QSCROLL;
        int by = yy - (ph - 38);
        if (by >= 8 && by < 26) { if (x >= 14 && x < 36) return B_PADD; if (x >= 43 && x < 65) return B_PREM; if (x >= 72 && x < 94) return B_PSEL; if (x >= 101 && x < 123) return B_PMISC; if (x >= 231 && x < 253) return B_PLIST; }
        if (by >= 22 && by < 32 && x >= 127 && x < 180) { *arg = (x - 127) / 9; return B_PMINI; }
        if (by >= 21 && by < 31 && x >= MW - 150 + 65 && x < MW - 150 + 93) return W_TIME;
        return W_NONE;
    }
    if (showlib && x >= lx0 && x < lx0 + lw && y >= ly0 && y < ly0 + libh) {
        int lx = x - lx0, ly = y - ly0;
        if (lx >= lw - 11 && lx < lw - 2 && ly >= 3 && ly < 12) return B_LX;
        if (PHONE && lx >= lw - 18 && ly < 18) return B_LX;
        if (ly >= 22 && ly < 24 + tbh) {
            if (lx >= LSX && lx < LSX + 44) return B_LFOLD;
            if (compact && lx >= VSX && lx < VSX + VSW) return W_VIEWSEL;
            if (lx >= lw - 22 - search_w() && lx < lw - 22) return W_SEARCH;
        }
        if (!compact && ly >= 40 && ly < libh - 40 && lx >= LSX && lx < LSX + LSW) { *arg = (ly - 40) / RH; return W_SIDE; }
        if (ly >= hdy - 1 && ly < lr0 - 2 && lx >= ltx && lx < ltx + ltw) {
            if (compact) *arg = lx < ltx + 22 ? 5 : lx < ltx + ltw - 40 ? 1 : 4;
            else *arg = lx < ltx + 24 ? 5 : lx < ltx + 170 ? 1 : lx < ltx + 254 ? 2 : lx < ltx + ltw - 40 ? 3 : 4;
            return W_LHEAD;
        }
        if (ly >= lr0 && ly < lr0 + lib_rows() * RH && lx >= ltx && lx < ltx + ltw) { *arg = (ly - lr0) / RH + vscroll; return W_LROWS; }
        if (lx >= lw - 20 && ly >= 20 && ly < libh - 38) return W_LSCROLL;
        int by = ly - (libh - 38);
        if (by >= 21 && by < 31 && lx >= lw - 150 + 65 && lx < lw - 150 + 93) return W_TIME;
        if (by >= 8 && by < 26) { if (lx >= 14 && lx < 36) return B_LADD; if (lx >= 43 && lx < 65) return B_LREM; if (lx >= 72 && lx < 94) return B_LSEL; if (lx >= 101 && lx < 123) return B_LMISC; if (lx >= lw - 44 && lx < lw - 22) return B_LLIST; }
    }
    return W_NONE;
#undef H
}
static void set_vol(int v) { ST.vol = CLAMP(v, 0, 100); audio_set_volume(ST.vol); dirty = true; }
static void drag_update(int x, int y) {
    if (drag == W_VOL) set_vol((int)lroundf((x - 107 - 7) / 54.f * 100));
    else if (drag == W_BAL) { float b = CLAMP((x - 177 - 7) / 24.f, 0, 1) * 2 - 1; if (fabsf(b) < .08f) b = 0; ST.bal = b; audio_set_balance(b); }
    else if (drag == W_POS) dragpos = CLAMP(x - 16 - 14, 0, 219);
    else if (drag == W_EQB) { float f = 1 - CLAMP((y - eq_y - 38 - 5) / 51.f, 0, 1), v = roundf((f * 24 - 12) * 2) / 2; if (drag_arg == 0) ST.pre = v; else ST.eq[drag_arg - 1] = v; audio_set_eq(ST.eq_on, ST.pre, ST.eq); }
    else if (drag == W_QSCROLL) { int nr = q_rows(); if (Q.n > nr) qscroll = CLAMP((int)lroundf((double)(y - pl_y - 20 - 9) / (ph - 58 - 18) * (Q.n - nr)), 0, Q.n - nr); }
    else if (drag == W_LSCROLL) { int nr = lib_rows(); if (VN > nr) vscroll = CLAMP((int)lroundf((double)(y - ly0 - 20 - 9) / (libh - 58 - 18) * (VN - nr)), 0, VN - nr); }
    dirty = true;
}
static void sel_click_q(int i, SDL_Keymod m) {
    if (i < 0 || i >= Q.n) { for (int k = 0; k < Q.n; k++) Q.v[k].sel = 0; return; }
    if ((m & KMOD_SHIFT) && qanchor >= 0) { int a = qanchor < i ? qanchor : i, b = qanchor < i ? i : qanchor; if (!(m & KMOD_CTRL)) for (int k = 0; k < Q.n; k++) Q.v[k].sel = 0; for (int k = a; k <= b; k++) Q.v[k].sel = 1; }
    else if (m & KMOD_CTRL) { Q.v[i].sel ^= 1; qanchor = i; }
    else { if (!Q.v[i].sel) { for (int k = 0; k < Q.n; k++) Q.v[k].sel = 0; Q.v[i].sel = 1; } qanchor = i; }
}
static void sel_click_l(int i, SDL_Keymod m) {
    if (i < 0 || i >= VN) { for (int k = 0; k < VN; k++) VR[k].sel = 0; return; }
    if ((m & KMOD_SHIFT) && vanchor >= 0) { int a = vanchor < i ? vanchor : i, b = vanchor < i ? i : vanchor; if (!(m & KMOD_CTRL)) for (int k = 0; k < VN; k++) VR[k].sel = 0; for (int k = a; k <= b; k++) VR[k].sel = 1; }
    else if (m & KMOD_CTRL) { VR[i].sel ^= 1; vanchor = i; }
    else { if (!VR[i].sel) { for (int k = 0; k < VN; k++) VR[k].sel = 0; VR[i].sel = 1; } vanchor = i; }
}
static int focus_list; /* 1 queue, 2 library */
static void open_skin_menu(void) {
    skins_scan(); /* pick up skins copied in while the player is running */
    menu_new(M_SKINS); char n[256], b[300]; int checked = -1;
    menu_add("LMPlayer " RP_VERSION " skins", -1);
    menu_add(ST.look ? "✓ Smooth look" : "   Smooth look", 9002); menu_add(ST.look ? "   Pixel look" : "✓ Pixel look", 9003);
    menu_add("+ Add a skin file…", 9004);
    #define SKIN_ITEM(i) do { skin_name(SKN[i], n, sizeof n); bool on = !strcmp(SKN[i], ST.skin); if (on) checked = MN.n; snprintf(b, sizeof b, "%s%s", on ? "✓ " : "   ", n); menu_add(b, i); } while (0)
    if (NSK > NBUILTIN) { menu_add("Your skins", -1); for (int i = NBUILTIN; i < NSK && MN.n < 100; i++) SKIN_ITEM(i); }
    if (NDL) { menu_add(PHONE ? "Downloaded, tap to use" : "Downloaded, click to use", -1); for (int i = 0; i < NDL && MN.n < 100; i++) { skin_name(DLS[i], n, sizeof n); snprintf(b, sizeof b, "   %s", n); menu_add(b, 5000 + i); } }
    for (int i = 0; i < NBUILTIN && MN.n < 124; i++) {
        if (i == 0 || strcmp(skin_builtin_group(i), skin_builtin_group(i - 1))) { const char *g = skin_builtin_group(i); menu_add(*g ? g : "Built-in skins", -1); }
        SKIN_ITEM(i);
    }
    #undef SKIN_ITEM
    if (!PHONE) menu_add("Open my skins folder", 9000);
    menu_show(PHONE ? 2 * S : mx, PHONE ? 16 * S : my);
    int vis = menu_vis_items(); if (checked >= vis) MN.top = CLAMP(checked - vis / 2, 0, MN.n - vis);
}
static void toggle(int *v) { *v = !*v; layout(); settings_save(); }
static void show_page(bool lib) { ST.show_lib = lib; layout(); settings_save(); } /* phone: the bottom of the screen is the playlist or the library */
static void button_action(int id, int arg) {
    if (PHONE) switch (id) {
    case B_SHADE: toggle(&ST.show_eq); dirty = true; return;
    case B_CLA: toast("LMPlayer %s · tap a song to play it, long-press for more", RP_VERSION); return;
    case B_CLD: ST.look = !ST.look; set_look(); settings_save(); toast(ST.look ? "Smooth look" : "Pixel look"); return;
    case B_PL: show_page(!showlib); return;
    case B_PLX: show_page(true); return;
    case B_LX: show_page(false); return;
    }
    switch (id) {
    case B_OPT: case B_CLO: open_skin_menu(); break;
    case B_MIN: SDL_MinimizeWindow(win); break;
    case B_SHADE: toggle(&ST.mini); break;
    case B_CLOSE: quit = true; break;
    case B_CLA: ST.ontop = !ST.ontop; SDL_SetWindowAlwaysOnTop(win, ST.ontop); toast(ST.ontop ? "Always on top" : "Normal window"); break;
    case B_CLI: toggle(&ST.show_lib); break;
    case B_CLD: set_scale(S >= 2 ? 1 : 2); break;
    case B_CLV: vismode = (vismode + 1) % (SK.anim ? 4 : 3); ST.vismode = vismode; toast(vismode == 3 ? "Display: animation" : vismode == 2 ? "Display: off" : vismode == 1 ? "Display: oscilloscope" : "Display: spectrum"); break;
    case B_PREV: do_prev(); break;
    case B_PLAY: do_play(); break;
    case B_PAUSE: do_pause(); break;
    case B_STOP: do_stop(); break;
    case B_NEXT: do_next(true); break;
    case B_EJECT: open_dialog(2); break;
    case B_SHUF: ST.shuffle = !ST.shuffle; toast(ST.shuffle ? "Shuffle on" : "Shuffle off"); settings_save(); break;
    case B_REP: ST.repeat = (ST.repeat + 1) % 3; toast(ST.repeat == 0 ? "Repeat off" : ST.repeat == 1 ? "Repeat all" : "Repeat one"); settings_save(); break;
    case B_EQ: case B_EQX: toggle(&ST.show_eq); break;
    case B_PL: case B_PLX: toggle(&ST.show_pl); break;
    case B_LX: toggle(&ST.show_lib); break;
    case B_EQON: ST.eq_on = !ST.eq_on; audio_set_eq(ST.eq_on, ST.pre, ST.eq); settings_save(); break;
    case B_AUTO: auto_on = !auto_on; break;
    case B_PRESETS: menu_new(M_PRESETS); for (int i = 0; i < NPRESET; i++) menu_add(PRESETN[i], i); menu_add("Reset to flat", 999); menu_show(mx, my); break;
    case B_PADD: menu_new(M_QADD); menu_add("Add files…", 1); menu_add("Choose music folder…", 2); menu_show(mx, my); break;
    case B_PREM: q_remove_sel(); break;
    case B_PSEL: for (int i = 0; i < Q.n; i++) Q.v[i].sel = 1; break;
    case B_PMISC: menu_new(M_QMISC); menu_add("Sort by name", 1); menu_add("Shuffle the order", 2); menu_add("Select all", 3); menu_show(mx, my); break;
    case B_PLIST: menu_new(M_QLIST); menu_add("Save as playlist…", 1); menu_add("Clear the list", 2); menu_show(mx, my); break;
    case B_PMINI: { void (*f[6])(void) = {do_prev, do_play, do_pause, do_stop, NULL, NULL}; if (arg == 4) do_next(true); else if (arg == 5) open_dialog(2); else if (arg >= 0 && arg < 4) f[arg](); break; }
    case B_LFOLD: case B_LADD: choose_folder(); break;
    case B_LREM: if (view == V_PL) remove_from_playlist(); else toast("Open a playlist to remove songs from it"); break;
    case B_LSEL: for (int i = 0; i < VN; i++) VR[i].sel = 1; break;
    case B_LMISC: menu_lmisc(); menu_show(mx, my); break;
    case B_LLIST: menu_views(); menu_show(mx, my); break;
    }
    dirty = true;
}
static void side_click(int row) {
    int i = row; /* no sidebar scrolling needed for typical counts */
    if (i == 0) set_view(V_ALL, -1, NULL);
    else if (i == 1) { if (NFOLD) { menu_views(); menu_show(mx, my); } }
    else if (i >= 3 && i < 3 + NPLS) set_view(V_PL, i - 3, NULL);
    else if (i == 3 + NPLS) new_playlist_with("New playlist", false, false);
}
static void finish_edit(bool ok) {
    if (!ED.on) return; ED.on = false; SDL_StopTextInput();
    if (!ok) { dirty = true; return; }
    if (ED.purpose == E_RENAME && ED.pl >= 0 && ED.pl < NPLS && ED.buf[0]) {
        char nm[160]; snprintf(nm, sizeof nm, "%s", ED.buf);
        if (strcmp(nm, PLS[ED.pl].name) && !pls_rename(ED.pl, nm)) toast("Couldn't rename: that name is taken");
        qsort(PLS, NPLS, sizeof(Playlist), pl_cmp); view_pl = find_pl_index_after_sort(PLS[ED.pl].name[0] ? nm : nm); if (view_pl < 0) view_pl = 0; view = V_PL; build_view();
    } else if (ED.purpose == E_PATH && ED.buf[0]) {
        char p[MAXP]; const char *h = getenv("HOME"); if (ED.buf[0] == '~') snprintf(p, sizeof p, "%s%s", h ? h : "", ED.buf + 1); else snprintf(p, sizeof p, "%s", ED.buf); set_music_folder(p);
    }
    dirty = true;
}
static void add_drops(char **paths, int n) {
    int first = Q.n; bool lib_area = showlib && mx / S >= lx0 && my / S >= ly0;
    for (int i = 0; i < n; i++) {
        const char *p = paths[i]; const char *x = strrchr(p, '.');
        if (x && (!strcasecmp(x, ".wsz") || !strcasecmp(x, ".zip"))) { install_skin(p); continue; }
        if (is_dir(p)) {
            if (lib_area) { set_music_folder(p); continue; }
            TrackList t = {0}; collect_audio(p, &t, 0); for (int k = 0; k < t.n; k++) q_add_path(t.v[k].path, -1); tl_clear(&t);
        } else if (is_audio_file(p)) q_add_path(p, -1);
        else if (x && (!strcasecmp(x, ".m3u") || !strcasecmp(x, ".m3u8"))) { TrackList t = {0}; m3u_load(p, &t); for (int k = 0; k < t.n; k++) { meta_from_lib(&t.v[k]); tl_push(&Q, track_dup(&t.v[k])); } tl_clear(&t); }
    }
    if (Q.n > first) { toast("Added %d song%s", Q.n - first, Q.n - first > 1 ? "s" : ""); if (!audio_playing()) q_play(first); }
    dirty = true;
}
static SDL_HitTestResult hit(SDL_Window *w, const SDL_Point *p, void *d) {
    (void)w; (void)d; int x = p->x / S, y = p->y / S;
    if (MN.on || rdrag_on || drag) return SDL_HITTEST_NORMAL;
    if (x < MW && y < 14) return (x < 16 || x >= 240) ? SDL_HITTEST_NORMAL : SDL_HITTEST_DRAGGABLE;
    if (eq_y >= 0 && x < MW && y >= eq_y && y < eq_y + 14) return x >= 262 ? SDL_HITTEST_NORMAL : SDL_HITTEST_DRAGGABLE;
    if (pl_y >= 0 && x < MW && y >= pl_y && y < pl_y + 20) return x >= MW - 14 ? SDL_HITTEST_NORMAL : SDL_HITTEST_DRAGGABLE;
    if (showlib && x >= MW && y < 20) return x >= W1 - 14 ? SDL_HITTEST_NORMAL : SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}
/* ---------- phone gestures: tap a song to play it, drag to scroll (it keeps going after a flick), long-press for the menu ---------- */
static struct { bool on, moved, longp; int list, x0, y0, scroll0, row, lasty; Uint32 t0, lastt; float vel; } PAN;
static struct { bool on, moved; int y0, top0; } MPAN;
static float fling_v, fling_acc; static int fling_list; static Uint32 fling_t;
static bool sel_hint_shown;
static int *pan_scroll(int list) { return list == W_QLIST ? &qscroll : &vscroll; }
static int pan_max(int list) { return list == W_QLIST ? (Q.n > q_rows() ? Q.n - q_rows() : 0) : (VN > lib_rows() ? VN - lib_rows() : 0); }
static bool q_any_sel(void) { for (int i = 0; i < Q.n; i++) if (Q.v[i].sel) return true; return false; }
static void clear_sel(void) { for (int i = 0; i < Q.n; i++) Q.v[i].sel = 0; for (int i = 0; i < VN; i++) VR[i].sel = 0; dirty = true; }
static void phone_long_press(void) {
    PAN.longp = true; int r = PAN.row;
    if (PAN.list == W_QLIST) { if (r >= Q.n) return; Q.v[r].sel = 1; focus_list = 1; menu_new(M_QROW); menu_add("Play", 1); menu_add("Remove from the list", 2); menu_add("Add to playlist…", 3); menu_add("Done selecting", 4); }
    else { if (r >= VN) return; VR[r].sel = 1; focus_list = 2; menu_lmisc(); menu_add("Done selecting", 12); }
    menu_show(PAN.x0, PAN.y0);
    if (!sel_hint_shown) { sel_hint_shown = true; toast("Tip: close this menu and tap more songs to select them too"); }
    dirty = true;
}
static void phone_tap(void) {
    int r = PAN.row;
    if (PAN.list == W_QLIST) {
        if (r >= Q.n) return;
        if (q_any_sel()) { Q.v[r].sel ^= 1; return; } /* while songs are selected, taps select */
        q_play(r);
    } else {
        if (r >= VN) return;
        if (sel_count()) { VR[r].sel = !VR[r].sel; return; }
        play_rows(r, false); /* plays this view from the tapped song */
    }
}
static void phone_tick(Uint32 now) {
    if (PAN.on && !PAN.moved && !PAN.longp && now - PAN.t0 >= 450) phone_long_press();
    if (fling_v != 0) {
        float dt = (now - fling_t) / 1000.f; fling_t = now; fling_acc += fling_v * dt;
        int d = (int)fling_acc;
        if (d) { int *sc = pan_scroll(fling_list), nv = CLAMP(*sc + d, 0, pan_max(fling_list)); if (nv == *sc) fling_v = 0; *sc = nv; fling_acc -= d; }
        fling_v *= powf(.08f, dt); if (fabsf(fling_v) < 2) fling_v = 0;
        dirty = true;
    }
}
/* text fields all sit in the library toolbar: tell the on-screen keyboard where, so it doesn't cover them */
static void text_on(void) {
    if (PHONE && win) {
        int ww, wh; SDL_GetWindowSize(win, &ww, &wh); float k = (float)ww / (W1 * S);
        SDL_Rect r = {(int)((lx0 + LSX) * S * k), (int)((ly0 + 20) * S * k), (int)((lw - 30) * S * k), (int)((tbh + 6) * S * k)}; SDL_SetTextInputRect(&r);
    }
    SDL_StartTextInput();
}
static void on_mouse_down(SDL_MouseButtonEvent *e) {
    mx = e->x; my = e->y; int x = e->x / S, y = e->y / S, arg; SDL_Keymod km = SDL_GetModState();
    if (PHONE) fling_v = 0;
    if (PHONE && MN.on) { /* menus act when the finger lifts, so a drag can scroll them */
        if (e->x >= MN.x && e->x < MN.x + MN.w && e->y >= MN.y) {
            MPAN.on = true; MPAN.moved = false; MPAN.y0 = e->y; MPAN.top0 = MN.top;
            int k = (e->y - MN.y - 4) / MN.ih + MN.top; MN.hover = k >= 0 && k < MN.n && MN.id[k] >= 0 ? k : -1; dirty = true; return;
        }
        MN.on = false; dirty = true; return;
    }
    if (MN.on) {
        if (e->x >= MN.x && e->x < MN.x + MN.w && e->y >= MN.y) { int k = (e->y - MN.y - 4) / MN.ih + MN.top; if (k >= MN.top && k < MN.n) { menu_activate(k); return; } }
        MN.on = false; dirty = true; return;
    }
    if (ED.on) finish_edit(true);
    int id = hot_at(x, y, &arg); dirty = true;
    if (id != W_SEARCH && search_focus) search_focus = false;
    if (e->button == SDL_BUTTON_RIGHT) {
        if (id == W_LROWS) { if (arg < VN && !VR[arg].sel) sel_click_l(arg, 0); focus_list = 2; menu_lmisc(); menu_show(e->x, e->y); }
        else if (id == W_QLIST) { if (arg < Q.n && !Q.v[arg].sel) sel_click_q(arg, 0); focus_list = 1; menu_new(M_QROW); menu_add("Play", 1); menu_add("Remove from the list", 2); menu_add("Add to playlist…", 3); menu_show(e->x, e->y); }
        else if (y < 14 && x < MW) open_skin_menu();
        return;
    }
    if (e->button != SDL_BUTTON_LEFT) return;
    if (PHONE && (id == W_QLIST || id == W_LROWS)) {
        Uint32 now = SDL_GetTicks(); memset(&PAN, 0, sizeof PAN);
        PAN.on = true; PAN.list = id; PAN.x0 = e->x; PAN.y0 = PAN.lasty = e->y; PAN.scroll0 = *pan_scroll(id); PAN.row = arg; PAN.t0 = PAN.lastt = now;
        focus_list = id == W_QLIST ? 1 : 2; return;
    }
    switch (id) {
    case W_VOL: case W_BAL: case W_POS: drag = id; drag_update(x, y); return;
    case W_EQB: drag = id; drag_arg = arg; drag_update(x, y); return;
    case W_QSCROLL: case W_LSCROLL: drag = id; drag_update(x, y); return;
    case W_TIME: ST.remain = !ST.remain; return;
    case W_VIS: vismode = (vismode + 1) % (SK.anim ? 4 : 3); ST.vismode = vismode; toast(vismode == 3 ? "Display: animation" : vismode == 2 ? "Display: off" : vismode == 1 ? "Display: oscilloscope" : "Display: spectrum"); return;
    case W_QLIST:
        focus_list = 1;
        if (e->clicks >= 2 && arg < Q.n) { q_play(arg); return; }
        sel_click_q(arg, km); if (arg < Q.n && Q.v[arg].sel) { rdrag_src = 1; rdrag_x0 = e->x; rdrag_y0 = e->y; }
        return;
    case W_LROWS:
        focus_list = 2;
        if (e->clicks >= 2 && arg < VN) { play_rows(arg, false); return; }
        sel_click_l(arg, km); if (arg < VN && VR[arg].sel) { rdrag_src = 2; rdrag_x0 = e->x; rdrag_y0 = e->y; }
        return;
    case W_LHEAD:
        if (compact && arg == 1) { /* title, title reversed, artist, artist reversed, back to the normal order */
            if (sort_key == 1 && sort_dir > 0) sort_dir = -1; else if (sort_key == 1) { sort_key = 2; sort_dir = 1; }
            else if (sort_key == 2 && sort_dir > 0) sort_dir = -1; else if (sort_key == 2) { sort_key = 0; sort_dir = 1; } else { sort_key = 1; sort_dir = 1; }
        } else if (sort_key == arg) { if (sort_dir > 0) sort_dir = -1; else { sort_key = 0; sort_dir = 1; } } else { sort_key = arg; sort_dir = 1; }
        build_view(); return;
    case W_SIDE: side_click(arg); return;
    case W_SEARCH: search_focus = true; text_on(); return;
    case W_VIEWSEL: menu_views(); menu_show((lx0 + VSX) * S, (ly0 + 24 + tbh) * S); return;
    case W_NONE: return;
    default: pressed = id; press_arg = arg; return;
    }
}
static void on_mouse_up(SDL_MouseButtonEvent *e) {
    int x = e->x / S, y = e->y / S, arg; mx = e->x; my = e->y;
    if (PHONE && MPAN.on) {
        MPAN.on = false; dirty = true;
        if (!MPAN.moved && MN.on && e->x >= MN.x && e->x < MN.x + MN.w && e->y >= MN.y) { int k = (e->y - MN.y - 4) / MN.ih + MN.top; if (k >= MN.top && k < MN.n && MN.id[k] >= 0) menu_activate(k); }
        if (MN.on) MN.hover = -1;
        return;
    }
    if (PHONE && PAN.on) {
        PAN.on = false; dirty = true; if (PAN.longp) return;
        if (!PAN.moved) phone_tap();
        else if (SDL_GetTicks() - PAN.lastt < 90 && fabsf(PAN.vel) > 6) { fling_v = -PAN.vel; fling_list = PAN.list; fling_acc = 0; fling_t = SDL_GetTicks(); }
        return;
    }
    if (drag) { if (drag == W_POS && audio_loaded()) audio_seek(dragpos / 219.0 * audio_len()); if (drag == W_EQB || drag == W_VOL || drag == W_BAL) settings_save(); drag = 0; dirty = true; return; }
    if (rdrag_on) {
        rdrag_on = false; int id = hot_at(x, y, &arg); dirty = true;
        if (id == W_SIDE && arg >= 3 && arg < 3 + NPLS) { if (rdrag_src == 2) rows_to_playlist(arg - 3); else queue_sel_to_playlist(arg - 3); }
        else if (id == W_QLIST && rdrag_src == 2) rows_to_queue(true);
        else if (id == W_QLIST && rdrag_src == 1) {
            int to = CLAMP(arg, 0, Q.n); TrackList mv = {0}; char *cp = qcur >= 0 ? xstrdup(Q.v[qcur].path) : NULL; int before = 0;
            for (int i = Q.n - 1; i >= 0; i--) if (Q.v[i].sel) { if (i < to) before++; tl_insert(&mv, 0, Q.v[i]); memmove(Q.v + i, Q.v + i + 1, (Q.n - i - 1) * sizeof(Track)); Q.n--; }
            to -= before; for (int i = 0; i < mv.n; i++) tl_insert(&Q, to + i, mv.v[i]);
            free(mv.v); qcur = -1; if (cp) { for (int i = 0; i < Q.n; i++) if (!strcmp(Q.v[i].path, cp)) qcur = i; free(cp); }
        }
        else if (id == W_LROWS && rdrag_src == 2 && view == V_PL) { if (sort_key || search[0]) toast("Clear sorting and search to reorder"); else move_in_playlist(arg < VN ? VR[arg].pi : 1 << 30); }
        rdrag_src = 0; return;
    }
    rdrag_src = 0;
    if (pressed) { int id = hot_at(x, y, &arg); int p = pressed, pa = press_arg; pressed = 0; dirty = true; if (id == p) button_action(p, p == B_PMINI ? arg : pa); }
}
static void on_motion(SDL_MouseMotionEvent *e) {
    mx = e->x; my = e->y;
    if (PHONE && MPAN.on) {
        int dy = e->y - MPAN.y0;
        if (!MPAN.moved && abs(dy) > MN.ih / 3) MPAN.moved = true;
        if (MPAN.moved) { int vis = menu_vis_items(); MN.top = CLAMP(MPAN.top0 - (int)lround((double)dy / MN.ih), 0, MN.n > vis ? MN.n - vis : 0); MN.hover = -1; dirty = true; }
        return;
    }
    if (PHONE && PAN.on) {
        Uint32 now = SDL_GetTicks(); int dy = e->y - PAN.y0, rp = RH * S;
        if (!PAN.moved && !PAN.longp && (abs(dy) > rp / 3 || abs(e->x - PAN.x0) > rp / 2)) PAN.moved = true;
        if (PAN.moved && !PAN.longp) {
            *pan_scroll(PAN.list) = CLAMP(PAN.scroll0 - (int)lround((double)dy / rp), 0, pan_max(PAN.list));
            if (now > PAN.lastt) { float v = (float)(e->y - PAN.lasty) / rp / ((now - PAN.lastt) / 1000.f); PAN.vel = PAN.vel * .4f + v * .6f; }
            PAN.lasty = e->y; PAN.lastt = now; dirty = true;
        }
        return;
    }
    if (drag) drag_update(e->x / S, e->y / S);
    if (rdrag_src && !rdrag_on && (abs(e->x - rdrag_x0) > 4 * S || abs(e->y - rdrag_y0) > 4 * S)) rdrag_on = true;
    if (rdrag_on) dirty = true;
    if (MN.on) { int h = -1; if (e->x >= MN.x && e->x < MN.x + MN.w && e->y >= MN.y + 4) { h = (e->y - MN.y - 4) / MN.ih + MN.top; if (h >= MN.n) h = -1; } if (h != MN.hover) { MN.hover = h; dirty = true; } }
    if (pressed) dirty = true;
}
static void on_wheel(SDL_MouseWheelEvent *e) {
    int x = mx / S, y = my / S, arg, d = -e->y;
    if (MN.on) { MN.top = CLAMP(MN.top + d, 0, MN.n > menu_vis_items() ? MN.n - menu_vis_items() : 0); dirty = true; return; }
    int id = hot_at(x, y, &arg);
    if (id == W_QLIST || id == W_QSCROLL) qscroll = CLAMP(qscroll + d * 3, 0, Q.n > q_rows() ? Q.n - q_rows() : 0);
    else if (id == W_LROWS || id == W_LSCROLL || (showlib && x >= lx0 + ltx && y >= ly0)) vscroll = CLAMP(vscroll + d * 3, 0, VN > lib_rows() ? VN - lib_rows() : 0);
    else if (x < MW && y < MH) set_vol(ST.vol - d * 4);
    dirty = true;
}
static void list_key(int key, SDL_Keymod km) {
    if (focus_list == 1 && Q.n) {
        int i = qanchor < 0 ? 0 : qanchor; i = CLAMP(i + (key == SDLK_DOWN ? 1 : key == SDLK_UP ? -1 : key == SDLK_PAGEDOWN ? q_rows() : key == SDLK_PAGEUP ? -q_rows() : 0), 0, Q.n - 1);
        if (key == SDLK_HOME) i = 0; if (key == SDLK_END) i = Q.n - 1;
        sel_click_q(i, km & KMOD_SHIFT); qanchor = i; if (i < qscroll) qscroll = i; if (i >= qscroll + q_rows()) qscroll = i - q_rows() + 1;
    } else if (focus_list == 2 && VN) {
        int i = vanchor < 0 ? 0 : vanchor; i = CLAMP(i + (key == SDLK_DOWN ? 1 : key == SDLK_UP ? -1 : key == SDLK_PAGEDOWN ? lib_rows() : key == SDLK_PAGEUP ? -lib_rows() : 0), 0, VN - 1);
        if (key == SDLK_HOME) i = 0; if (key == SDLK_END) i = VN - 1;
        sel_click_l(i, km & KMOD_SHIFT); vanchor = i; if (i < vscroll) vscroll = i; if (i >= vscroll + lib_rows()) vscroll = i - lib_rows() + 1;
    }
}
/* ---------- media keys (also reached through MPRIS and the global X11 grab, see mkeys.c) ---------- */
static int unmute_vol;
void app_now_playing(NowPlaying *np) {
    memset(np, 0, sizeof *np); bool pl = audio_playing(), ld = audio_loaded();
    np->status = pl ? 1 : (ld && audio_pos() > 0.05) ? 2 : 0;
    np->t = qcur >= 0 && qcur < Q.n ? &Q.v[qcur] : NULL; np->index = np->t ? qcur : -1; np->count = Q.n;
    np->vol = ST.vol; np->shuffle = ST.shuffle; np->repeat = ST.repeat; np->pos = ld ? audio_pos() : 0; np->len = ld ? audio_len() : 0;
}
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
void app_media_cmd(int cmd, double a, const char *s) {
    dirty = true;
    switch (cmd) {
    case MK_PLAYPAUSE: if (audio_playing()) audio_pause(); else if (audio_loaded() && qcur >= 0) audio_play(); else do_play(); break;
    case MK_PLAY: if (!audio_playing()) { if (audio_loaded() && qcur >= 0) audio_play(); else do_play(); } break;
    case MK_PAUSE: if (audio_playing()) audio_pause(); break;
    case MK_STOP: do_stop(); break;
    case MK_NEXT: do_next(true); break;
    case MK_PREV: do_prev(); break;
    case MK_SEEK_REL: if (audio_loaded()) { double p = audio_pos() + a; if (p >= audio_len()) do_next(true); else audio_seek(p < 0 ? 0 : p); } break;
    case MK_SEEK_ABS: if (audio_loaded()) audio_seek(a); break;
    case MK_VOLUME: set_vol((int)lround(CLAMP(a, 0, 1) * 100)); break;
    case MK_VOL_STEP: set_vol(ST.vol + (int)a); toast("Volume %d%%", ST.vol); break;
    case MK_MUTE: if (ST.vol > 0) { unmute_vol = ST.vol; set_vol(0); toast("Muted"); } else { set_vol(unmute_vol > 0 ? unmute_vol : 60); toast("Volume %d%%", ST.vol); } break;
    case MK_SHUFFLE: ST.shuffle = a != 0; settings_save(); break;
    case MK_LOOP: ST.repeat = CLAMP((int)a, 0, 2); settings_save(); break;
    case MK_RAISE: SDL_RestoreWindow(win); SDL_RaiseWindow(win); break;
    case MK_QUIT: quit = true; break;
    case MK_RESCAN: /* Android: storage permission just granted */
        if (!ST.music[0] || !is_dir(ST.music)) { char d[MAXP]; snprintf(d, sizeof d, "%s/Music", storage_root()); snprintf(ST.music, sizeof ST.music, "%s", is_dir(d) ? d : storage_root()); settings_save(); }
        if (lib_scanning) rescan_pending = true; else lib_start_scan(ST.music);
        if (!Q.n) { load_saved_queue(); if (Q.n) q_open(CLAMP(ST.qpos, 0, Q.n - 1)); set_marquee(); }
        skins_scan(); break;
    case MK_OPEN:
        if (s && !strncmp(s, "file://", 7)) {
            char p[MAXP]; int k = 0; const char *u = s + 7; if (!strncmp(u, "localhost/", 10)) u += 9;
            for (; *u && k < MAXP - 1; u++) { if (*u == '%' && hexv(u[1]) >= 0 && hexv(u[2]) >= 0) { p[k++] = (char)(hexv(u[1]) * 16 + hexv(u[2])); u += 2; } else p[k++] = *u; }
            p[k] = 0; int first = Q.n; char *pp = p; add_drops(&pp, 1); if (Q.n > first) q_play(first);
            SDL_RestoreWindow(win); SDL_RaiseWindow(win);
        }
        break;
    }
}
static bool media_key(SDL_KeyboardEvent *e) {
    int cmd = 0; double a = 0;
    switch (e->keysym.sym) {
    case SDLK_AUDIOPLAY: cmd = MK_PLAYPAUSE; break;
    case SDLK_AUDIOSTOP: cmd = MK_STOP; break;
    case SDLK_AUDIONEXT: cmd = MK_NEXT; break;
    case SDLK_AUDIOPREV: cmd = MK_PREV; break;
    case SDLK_AUDIOMUTE: case SDLK_MUTE: cmd = MK_MUTE; break;
    case SDLK_VOLUMEUP: cmd = MK_VOL_STEP; a = 5; break;
    case SDLK_VOLUMEDOWN: cmd = MK_VOL_STEP; a = -5; break;
    case SDLK_AUDIOREWIND: cmd = MK_SEEK_REL; a = -10; break;
    case SDLK_AUDIOFASTFORWARD: cmd = MK_SEEK_REL; a = 10; break;
    case SDLK_MEDIASELECT: return true;
    default: return false;
    }
    if (e->repeat && cmd != MK_VOL_STEP && cmd != MK_SEEK_REL) return true;
    app_media_cmd(cmd, a, NULL); return true;
}
static void on_key(SDL_KeyboardEvent *e) {
    int k = e->keysym.sym; SDL_Keymod m = e->keysym.mod; bool ctrl = m & KMOD_CTRL, shift = m & KMOD_SHIFT; dirty = true;
    if (k == SDLK_AC_BACK) { /* Android back: close what's open, step back to the playlist, then go to the home screen (the music keeps playing) */
        if (MN.on) MN.on = false;
        else if (ED.on) finish_edit(false);
        else if (search_focus) { search_focus = false; SDL_StopTextInput(); }
        else if (q_any_sel() || sel_count()) clear_sel();
        else if (PHONE && showlib) show_page(false);
        else SDL_MinimizeWindow(win);
        return;
    }
    if (media_key(e)) return;
    if (MN.on) { if (k == SDLK_ESCAPE) MN.on = false; else if (k == SDLK_DOWN || k == SDLK_UP) { int h = MN.hover < 0 ? (k == SDLK_DOWN ? MN.n - 1 : 0) : MN.hover, h0 = h; do h = (h + (k == SDLK_DOWN ? 1 : -1) + MN.n) % MN.n; while (MN.id[h] < 0 && h != h0); MN.hover = h; int vis = menu_vis_items(); if (h < MN.top) MN.top = h; if (h >= MN.top + vis) MN.top = h - vis + 1; } else if (k == SDLK_RETURN) menu_activate(MN.hover); return; }
    if (ED.on) { if (k == SDLK_RETURN || k == SDLK_KP_ENTER) finish_edit(true); else if (k == SDLK_ESCAPE) finish_edit(false); else if (k == SDLK_BACKSPACE && ED.fresh) { ED.buf[0] = 0; ED.fresh = false; } else if (k == SDLK_BACKSPACE) { int l = strlen(ED.buf); while (l > 0 && (ED.buf[l - 1] & 0xC0) == 0x80) l--; if (l > 0) ED.buf[l - 1] = 0; } return; }
    if (search_focus) {
        if (k == SDLK_ESCAPE) { search[0] = 0; search_focus = false; SDL_StopTextInput(); build_view(); }
        else if (k == SDLK_RETURN) { search_focus = false; SDL_StopTextInput(); focus_list = 2; }
        else if (k == SDLK_BACKSPACE) { int l = strlen(search); while (l > 0 && (search[l - 1] & 0xC0) == 0x80) l--; if (l > 0) search[l - 1] = 0; build_view(); }
        return;
    }
    if (ctrl && (k == SDLK_EQUALS || k == SDLK_PLUS || k == SDLK_KP_PLUS)) { set_scale(S + 1); return; }
    if (ctrl && (k == SDLK_MINUS || k == SDLK_KP_MINUS)) { set_scale(S - 1); return; }
    if (ctrl && k == SDLK_a) { if (focus_list == 1) for (int i = 0; i < Q.n; i++) Q.v[i].sel = 1; else for (int i = 0; i < VN; i++) VR[i].sel = 1; return; }
    if (ctrl && k == SDLK_f) { search_focus = true; ST.show_lib = 1; layout(); text_on(); return; }
    if (ctrl && k == SDLK_l) { choose_folder(); return; }
    if (ctrl && k == SDLK_q) { quit = true; return; }
    switch (k) {
    case SDLK_z: do_prev(); break; case SDLK_x: do_play(); break; case SDLK_c: do_pause(); break; case SDLK_v: do_stop(); break; case SDLK_b: do_next(true); break;
    case SDLK_SPACE: if (audio_playing()) audio_pause(); else do_play(); break;
    case SDLK_l: open_dialog(2); break;
    case SDLK_t: cycle_skin(shift ? -1 : 1); break;
    case SDLK_s: button_action(B_SHUF, 0); break; case SDLK_r: button_action(B_REP, 0); break;
    case SDLK_m: toggle(&ST.mini); break;
    case SDLK_p: ST.look = !ST.look; set_look(); settings_save(); toast(ST.look ? "Smooth look (P switches back to pixel)" : "Pixel look (P switches back to smooth)"); break;
    case SDLK_SLASH: search_focus = true; ST.show_lib = 1; layout(); text_on(); break;
    case SDLK_LEFT: case SDLK_RIGHT: if (audio_loaded()) audio_seek(audio_pos() + (k == SDLK_RIGHT ? 5 : -5)); break;
    case SDLK_PLUS: case SDLK_EQUALS: case SDLK_KP_PLUS: set_vol(ST.vol + 5); break;
    case SDLK_MINUS: case SDLK_KP_MINUS: set_vol(ST.vol - 5); break;
    case SDLK_UP: case SDLK_DOWN: case SDLK_PAGEUP: case SDLK_PAGEDOWN: case SDLK_HOME: case SDLK_END: if (focus_list) list_key(k, m); else set_vol(ST.vol + (k == SDLK_UP ? 5 : k == SDLK_DOWN ? -5 : 0)); break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
        if (focus_list == 1) { for (int i = 0; i < Q.n; i++) if (Q.v[i].sel) { q_play(i); break; } }
        else if (focus_list == 2) { for (int i = 0; i < VN; i++) if (VR[i].sel) { play_rows(i, false); break; } }
        break;
    case SDLK_DELETE: case SDLK_BACKSPACE: if (focus_list == 1) q_remove_sel(); else if (focus_list == 2 && view == V_PL) remove_from_playlist(); break;
    case SDLK_ESCAPE: if (search[0]) { search[0] = 0; build_view(); } break;
    case SDLK_F1: toast("Z X C V B: prev play pause stop next · L: add files · Ctrl+L: music folder · T: next skin · P: pixel/smooth · Ctrl+F: search · M: mini · Ctrl +/−: size · media keys: %s", mkeys_status()); break;
    }
}
static void on_text(const char *t) {
    ime_comp[0] = 0;
    if (ED.on) { if (ED.fresh) { ED.buf[0] = 0; ED.fresh = false; } if (strlen(ED.buf) + strlen(t) < sizeof ED.buf - 1) strcat(ED.buf, t); dirty = true; }
    else if (search_focus) { if (strlen(search) + strlen(t) < sizeof search - 1) strcat(search, t); build_view(); }
}

/* ---------- main ---------- */
static SDL_Surface *make_icon(void) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, 32, 32, 32, SDL_PIXELFORMAT_ARGB8888);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx); Uint32 c = 0;
        if (r < 15) { int h = (int)((a + M_PI) / (2 * M_PI) * 255); c = 0xFF000000 | (180 + h / 4) << 16 | (200 - h / 5) << 8 | 255; if (r < 5) c = 0xFF101018; else if (r < 7) c = 0xFFE0E6F0; }
        ((Uint32 *)s->pixels)[y * 32 + x] = c;
    }
    return s;
}
static long rss_kb(void) { FILE *f = fopen("/proc/self/status", "r"); char l[256]; long v = 0; while (f && fgets(l, sizeof l, f)) if (!strncmp(l, "VmRSS:", 6)) v = atol(l + 6); if (f) fclose(f); return v; }
int main(int argc, char **argv) {
    const char *shot = NULL, *lookarg = NULL; bool nomk = false, newinst = false; int shot_frames = 30; bool want_play = false, mem = false; const char *libarg = NULL, *skinarg = NULL; int viewpl = -1;
    char **files = NULL; int nfiles = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot = argv[++i];
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) shot_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--play")) want_play = true;
        else if (!strcmp(argv[i], "--mem")) mem = true;
        else if (!strcmp(argv[i], "--lib") && i + 1 < argc) libarg = argv[++i];
        else if (!strcmp(argv[i], "--skin") && i + 1 < argc) skinarg = argv[++i];
        else if (!strcmp(argv[i], "--view-playlist") && i + 1 < argc) viewpl = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--scale") && i + 1 < argc) ST.scale = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--look") && i + 1 < argc) lookarg = argv[++i];
        else if (!strcmp(argv[i], "--no-key-grab")) nomk = true;
        else if (!strcmp(argv[i], "--new-instance")) newinst = true;
        else if (!strcmp(argv[i], "--phone") && i + 1 < argc) { PHONE = 1; sscanf(argv[++i], "%dx%d", &phone_w, &phone_h); if (phone_w < 200 || phone_h < 300) { phone_w = 1080; phone_h = 2340; } }
        else if (!strcmp(argv[i], "--version")) { printf("LMPlayer %s\n", RP_VERSION); return 0; }
        else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) { printf("Usage: lmplayer [files or folders...]\nLMPlayer %s: a tiny skinnable music player.\nKeys: Z X C V B transport, L add files, Ctrl+L music folder, T next skin, P pixel/smooth look, Ctrl+F search, M mini mode, Ctrl +/- size, F1 help.\nMedia keys (play/pause, next, previous, stop, Fn combos, headset buttons) work through MPRIS even when the window is in the background.\nOptions: --look pixel|smooth, --skin NAME, --scale 1-4, --no-key-grab (leave the media keys to the desktop), --version\n", RP_VERSION); return 0; }
        else { files = xrealloc(files, (nfiles + 1) * sizeof(char *)); files[nfiles++] = argv[i]; }
    }
#ifdef __ANDROID__
    PHONE = 1; newinst = true;
#endif
    if (!shot && !newinst) {
        int r = mkeys_other_instance(files, nfiles);
        if (r == 1) return 0; /* the open LMPlayer took the files and came to the front */
    }
    char **skinfiles = NULL; int nskinfiles = 0; /* skins passed on the command line (double-click on a .wsz) */
    for (int i = 0; i < nfiles; i++) if (is_skin_name(files[i]) && !is_dir(files[i])) { skinfiles = xrealloc(skinfiles, (nskinfiles + 1) * sizeof(char *)); skinfiles[nskinfiles++] = files[i]; memmove(files + i, files + i + 1, (nfiles - i - 1) * sizeof(char *)); nfiles--; i--; }
    int sc = ST.scale; settings_load(); if (sc) ST.scale = sc;
    if (PHONE) { RH = 22; ST.mini = 0; }
    if (lookarg) ST.look = strcmp(lookarg, "pixel") != 0;
#ifdef M_MMAP_THRESHOLD
    mallopt(M_MMAP_THRESHOLD, 256 * 1024);
#endif
    srand((unsigned)SDL_GetPerformanceCounter());
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    SDL_SetHint("SDL_VIDEO_X11_WMCLASS", "lmplayer"); SDL_SetHint(SDL_HINT_APP_NAME, "LMPlayer");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0"); /* plain shared-memory framebuffer: no GPU driver loaded, far less RAM */
    if (PHONE) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");      /* smooth scaling of the frame to the screen */
        SDL_SetHint(SDL_HINT_ORIENTATIONS, "Portrait");
        SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");  /* back comes to us as SDLK_AC_BACK */
        SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");    /* keep running in the background: the next song has to start */
        SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
#ifndef __ANDROID__
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
#endif
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) { fprintf(stderr, "lmplayer: %s\n", SDL_GetError()); return 1; }
    DLG_EVENT = SDL_RegisterEvents(1);
#ifdef __ANDROID__
    android_map_pack();
#endif
    ttf_init(); skins_scan();
    if (skinarg) { for (int i = 0; i < NSK; i++) { char n[256]; skin_name(SKN[i], n, sizeof n); if (!strcasecmp(n, skinarg)) snprintf(ST.skin, sizeof ST.skin, "%s", SKN[i]); } }
    vismode = ST.vismode % 4;
    if (PHONE) { /* one window covering the screen; the frame is scaled to it by the renderer */
        win = SDL_CreateWindow("LMPlayer", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, phone_w, phone_h, SDL_WINDOW_RESIZABLE);
        if (!win) { fprintf(stderr, "lmplayer: %s\n", SDL_GetError()); return 1; }
        ren = SDL_CreateRenderer(win, -1, 0); if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!ren) { fprintf(stderr, "lmplayer: %s\n", SDL_GetError()); return 1; }
        set_look();
    } else {
        if (ST.scale >= 1 && ST.scale <= 4) S = ST.scale;
        else { SDL_DisplayMode dm; S = (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w >= 1600 && dm.h >= 1000) ? 2 : 1; }
        set_look();
        win = SDL_CreateWindow("LMPlayer", ST.x >= 0 ? ST.x : (int)SDL_WINDOWPOS_CENTERED, ST.y >= 0 ? ST.y : (int)SDL_WINDOWPOS_CENTERED, W1 * S, H1 * S, SDL_WINDOW_BORDERLESS | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!win) { fprintf(stderr, "lmplayer: %s\n", SDL_GetError()); return 1; }
        SDL_Surface *ic = make_icon(); SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic);
        SDL_SetWindowHitTest(win, hit, NULL);
        if (ST.ontop) SDL_SetWindowAlwaysOnTop(win, SDL_TRUE);
    }
    SDL_StopTextInput();
    audio_init(); audio_set_volume(ST.vol); audio_set_balance(ST.bal); audio_set_eq(ST.eq_on, ST.pre, ST.eq);
    lib_init(); pls_load_all(); rebuild_folders();
    if (libarg) { snprintf(ST.music, sizeof ST.music, "%s", libarg); }
    if (ST.music[0] && is_dir(ST.music)) lib_start_scan(ST.music);
    load_saved_queue();
    if (nfiles) { tl_clear(&Q); int first = Q.n; for (int i = 0; i < nfiles; i++) { char rp[MAXP]; const char *p = realpath(files[i], rp) ? rp : files[i]; if (is_dir(p)) { TrackList t = {0}; collect_audio(p, &t, 0); for (int k = 0; k < t.n; k++) q_add_path(t.v[k].path, -1); tl_clear(&t); } else q_add_path(p, -1); } if (Q.n > first) { q_open(first); want_play = true; } }
    else if (Q.n) q_open(CLAMP(ST.qpos, 0, Q.n - 1));
    set_marquee(); build_view();
    if (want_play && audio_loaded()) audio_play();
    for (int i = 0; i < nskinfiles; i++) { char rp[MAXP]; install_skin(realpath(skinfiles[i], rp) ? rp : skinfiles[i]); }
    mkeys_init(ST.mediakeys && !nomk);
    Uint32 last = 0; int frames = 0;
    while (!quit) {
        SDL_Event e;
        bool anim = audio_playing() || lib_scanning || SDL_GetTicks() < toast_until || ED.on || search_focus || (marq_w > 154) || shot || PAN.on || fling_v != 0;
        if (in_bg) anim = false; /* nothing to draw: just wake up now and then for the end of the song */
        if (SDL_WaitEventTimeout(&e, anim ? 33 : in_bg ? (audio_playing() ? 250 : 1000) : 500)) {
            do {
                switch (e.type) {
                case SDL_QUIT: quit = true; break;
                case SDL_MOUSEBUTTONDOWN: on_mouse_down(&e.button); break;
                case SDL_MOUSEBUTTONUP: on_mouse_up(&e.button); break;
                case SDL_MOUSEMOTION: on_motion(&e.motion); break;
                case SDL_MOUSEWHEEL: on_wheel(&e.wheel); break;
                case SDL_KEYDOWN: on_key(&e.key); break;
                case SDL_TEXTINPUT: on_text(e.text.text); break;
                case SDL_TEXTEDITING: snprintf(ime_comp, sizeof ime_comp, "%s", e.edit.text); dirty = true; break;
                case SDL_APP_WILLENTERBACKGROUND: case SDL_APP_DIDENTERBACKGROUND: /* Android may close a background app without warning: save now */
                    if (!in_bg) { in_bg = true; ST.qpos = qcur < 0 ? 0 : qcur; settings_save(); q_save(); } break;
                case SDL_APP_WILLENTERFOREGROUND: case SDL_APP_DIDENTERFOREGROUND: in_bg = false; dirty = true; break;
                case SDL_APP_TERMINATING: ST.qpos = qcur < 0 ? 0 : qcur; settings_save(); q_save(); break;
                case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: if (tex) { SDL_DestroyTexture(tex); tex = NULL; } layout(); break;
                case SDL_DROPBEGIN: break;
                case SDL_DROPFILE: { char *p = e.drop.file; add_drops(&p, 1); SDL_free(p); break; }
                case SDL_WINDOWEVENT:
                    if (PHONE && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_RESIZED)) set_look();
                    dirty = true; break;
                default:
                    if (e.type == MK_EVENT) { if (e.user.code == 1) mkeys_poll(true); else app_media_cmd((int)(intptr_t)e.user.data1, (double)(intptr_t)e.user.data2, NULL); }
                    else if (e.type == DLG_EVENT) {
                        dlg_busy = false; char *out = e.user.data1; bool have = e.user.data2 != NULL;
                        if (!have) { if (e.user.code == 1) { ED.on = true; ED.fresh = true; ED.purpose = E_PATH; snprintf(ED.buf, sizeof ED.buf, "%s", ST.music[0] ? ST.music : "~/Music"); ST.show_lib = 1; layout(); text_on(); toast("Type your music folder path and press Enter (or drop the folder here)"); } else if (e.user.code == 3) toast("Drop the .wsz file onto the player window to add it"); else toast("Drop music files onto the window to add them"); }
                        else if (out && *out) {
                            if (e.user.code == 1) { out[strcspn(out, "\r\n")] = 0; set_music_folder(out); }
                            else { char **ps = NULL; int n = 0; for (char *t = strtok(out, "\n"); t; t = strtok(NULL, "\n")) { ps = xrealloc(ps, (n + 1) * sizeof(char *)); ps[n++] = t; } add_drops(ps, n); free(ps); }
                        }
                        free(out); dirty = true;
                    }
                }
            } while (SDL_PollEvent(&e));
        }
        mkeys_poll(false); mkeys_update();
        if (audio_take_ended()) { if (ST.repeat == 2) { audio_seek(0); audio_play(); } else do_next(false); }
        if (rescan_pending && !lib_scanning) { rescan_pending = false; lib_start_scan(ST.music); }
        if (lib_poll()) { rebuild_folders(); build_view(); if (viewpl >= 0 && viewpl < NPLS) { set_view(V_PL, viewpl, NULL); viewpl = -1; } char b[64]; snprintf(b, sizeof b, "%d", LIB.n); toast("Library ready: %s songs", b); }
        Uint32 now = SDL_GetTicks();
        if (PHONE) phone_tick(now);
        if (!in_bg && (audio_playing() || bars[0] > 0 || peaks[0] > 0)) { update_vis(); dirty = true; }
        if (marq_w > 154 && now - marq_t > 220) { char b[1100]; snprintf(b, sizeof b, "%s  ***  ", marq); marq_off = (marq_off + 5) % skin_text_w(b); marq_t = now; dirty = true; }
        if (anim && now - last >= 30) dirty = true;
        if (dirty) { render(); dirty = false; last = now; frames++; }
        if (shot && frames >= shot_frames && !lib_scanning) {
            if (viewpl >= 0 && viewpl < NPLS) { set_view(V_PL, viewpl, NULL); viewpl = -1; render(); }
            SDL_SaveBMP(PHONE ? fb : SDL_GetWindowSurface(win), shot); quit = true;
        }
    }
    if (mem) printf("RSS %ld KB\n", rss_kb());
    if (!PHONE) SDL_GetWindowPosition(win, &ST.x, &ST.y);
    ST.qpos = qcur < 0 ? 0 : qcur; settings_save(); q_save();
    mkeys_shutdown(); audio_shutdown();
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win); SDL_Quit();
#ifdef __ANDROID__
    exit(0); /* the library stays loaded between launches: a fresh process gives every static a fresh start */
#endif
    return 0;
}
