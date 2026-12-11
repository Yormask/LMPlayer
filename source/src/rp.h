/* LMPlayer — a tiny skinnable music player for Linux. */
#pragma once
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define RP_VERSION "1.0"
#define MAXP 4096

/* ---------- utils (media.c) ---------- */
char *xstrdup(const char *s);
void *xrealloc(void *p, size_t n);
const char *cfg_dir(void);   /* ~/.config/lmplayer */
const char *data_dir(void);  /* ~/.local/share/lmplayer */
const char *exe_dir(void);
bool is_audio_file(const char *name);
bool is_dir(const char *p);
bool file_exists(const char *p);
void mkdirs(const char *p);
int utf8_next(const char **s);
int utf8_put(char *o, int cp);
const char *base_name(const char *p);
void run_detached(const char *prog, const char *arg);

/* ---------- tracks, tags ---------- */
typedef struct {
    char *path, *title, *artist, *album;
    int track, dur_ms;
    int64_t size, mtime;
    unsigned char sel;
} Track;
typedef struct { Track *v; int n, cap; } TrackList;
void track_free(Track *t);
Track track_dup(const Track *t);
void tl_push(TrackList *l, Track t);
void tl_insert(TrackList *l, int at, Track t);
void tl_remove(TrackList *l, int i);
void tl_clear(TrackList *l);
void track_from_file(const char *path, Track *t, const char *root); /* reads tags + duration */
void track_fallback_names(Track *t, const char *root);
const char *track_label(const Track *t, char *buf, int n);

/* ---------- library ---------- */
extern TrackList LIB;
extern char lib_dir[MAXP];
extern volatile int lib_scanning, lib_scan_count;
void lib_init(void);
void lib_start_scan(const char *dir);
bool lib_poll(void);
Track *lib_find(const char *path);
void collect_audio(const char *dir, TrackList *out, int depth); /* paths only */

/* ---------- playlists (.m3u8 files that only point at songs) ---------- */
typedef struct { char name[160]; char file[MAXP]; TrackList items; } Playlist;
extern Playlist *PLS;
extern int NPLS;
void pls_load_all(void);
bool pls_save(Playlist *p);
int pls_new(const char *name);
void pls_delete(int i);
bool pls_rename(int i, const char *name);
bool m3u_load(const char *file, TrackList *out);
bool m3u_save(const char *file, const TrackList *l);

/* ---------- settings ---------- */
typedef struct {
    char skin[MAXP];
    int scale, vol, eq_on, show_eq, show_pl, show_lib, shuffle, repeat, remain, ontop, vismode, qpos, x, y, mini;
    float bal, pre, eq[10];
    char music[MAXP];
} Settings;
extern Settings ST;
void settings_load(void);
void settings_save(void);

/* ---------- audio (audio.c) ---------- */
bool audio_init(void);
void audio_shutdown(void);
bool audio_open(const char *path);
void audio_close(void);
void audio_play(void);
void audio_pause(void);
bool audio_playing(void);
bool audio_loaded(void);
bool audio_take_ended(void);
double audio_pos(void);
double audio_len(void);
void audio_seek(double sec);
void audio_set_volume(int v);
void audio_set_balance(float b);
void audio_set_eq(bool on, float pre, const float *bands);
int audio_rate(void);
int audio_channels(void);
void audio_samples(float *out, int n);

/* ---------- skin (skin.c) ---------- */
typedef struct {
    SDL_Surface *main, *title, *cb, *num, *text, *pp, *ms, *vol, *bal, *pos, *sr, *eq, *pl;
    bool owned[13];
    bool numex;
    Uint32 vis[24], eqline[19];
    Uint32 pl_normal, pl_current, pl_bg, pl_sel;
    char name[256];
} Skin;
extern Skin SK;
bool skin_load_default(void);
bool skin_load_file(const char *path);
void skin_text(SDL_Surface *dst, int x, int y, const char *utf8, int maxw);
int skin_text_w(const char *utf8);
void blit(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy);
void tile_h(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dw);
void tile_v(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dh);
void fill(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c);
bool ttf_init(void);
int ttf_draw(SDL_Surface *dst, int x, int y, const char *utf8, Uint32 color, int px, int maxw);
int ttf_width(const char *utf8, int px);
