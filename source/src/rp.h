/* LMPlayer — a tiny skinnable music player for Linux. */
#pragma once
#include <SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#define RP_VERSION "1.3.1"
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
    int scale, look, mediakeys, vol, eq_on, show_eq, show_pl, show_lib, shuffle, repeat, remain, ontop, vismode, qpos, x, y, mini;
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
int audio_seek_serial(void);
void audio_set_volume(int v);
void audio_set_balance(float b);
void audio_set_eq(bool on, float pre, const float *bands);
int audio_rate(void);
int audio_channels(void);
void audio_samples(float *out, int n);

/* ---------- skin (skin.c) ---------- */
typedef struct {
    SDL_Surface *main, *title, *cb, *num, *text, *pp, *ms, *vol, *bal, *pos, *sr, *eq, *pl;
    bool numex;
    Uint32 vis[24], eqline[19];
    Uint32 pl_normal, pl_current, pl_bg, pl_sel;
    SDL_Surface *anim; /* optional display animation (anim.bmp / anim@4x.png): frames of 76x16 in a grid */
    int anim_n, anim_cols, anim_fps;
    char name[256];
} Skin;
extern Skin SK;
extern int ZM;      /* drawing zoom: 1 in the pixel look, the window scale in the smooth look */
extern bool SMOOTH; /* smooth look: HD sheets for built-in skins, Scale2x/3x for classic ones */
int skin_builtin_count(void);
const char *skin_builtin_name(int i);
const char *skin_builtin_group(int i);
bool skin_load_builtin(const char *name);
bool skin_load_default(void);
bool skin_load_file(const char *path);
bool skin_file_is_skin(const char *path); /* a zip with a main sheet in it */
void fill_px(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c);
void skin_text(SDL_Surface *dst, int x, int y, const char *utf8, int maxw);
int skin_text_w(const char *utf8);
void blit(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy);
void tile_h(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dw);
void tile_v(SDL_Surface *src, int sx, int sy, int w, int h, SDL_Surface *dst, int dx, int dy, int dh);
void fill(SDL_Surface *dst, int x, int y, int w, int h, Uint32 c);
bool ttf_init(void);
int ttf_draw(SDL_Surface *dst, int x, int y, const char *utf8, Uint32 color, int px, int maxw);
int ttf_width(const char *utf8, int px);

/* ---------- media keys and MPRIS (mkeys.c) ---------- */
enum { MK_PLAYPAUSE = 1, MK_PLAY, MK_PAUSE, MK_STOP, MK_NEXT, MK_PREV, MK_SEEK_REL, MK_SEEK_ABS, MK_VOLUME, MK_VOL_STEP, MK_MUTE, MK_SHUFFLE, MK_LOOP, MK_RAISE, MK_QUIT, MK_OPEN,
       MK_RESCAN /* Android: storage permission granted, read the music folder again */ };
typedef struct { int status; /* 0 stopped, 1 playing, 2 paused */ int index, count, vol, shuffle, repeat; double pos, len; const Track *t; } NowPlaying;
void app_now_playing(NowPlaying *np);                   /* main.c */
void app_media_cmd(int cmd, double arg, const char *s); /* main.c */
extern Uint32 MK_EVENT;                                  /* SDL event: code 1 = D-Bus has data, code 2 = global key (data1 = command) */
void mkeys_init(bool grab_keys);
void mkeys_poll(bool from_wake);
void mkeys_update(void);
void mkeys_shutdown(void);
const char *mkeys_status(void);
int mkeys_other_instance(char **paths, int n); /* 1: handed the files to the LMPlayer already open; 2: closed an older open copy; 0: none open */

/* ---------- skins built into the program: linked in on Linux, an APK asset on Android ---------- */
void skin_set_pack(const unsigned char *p, size_t n);

/* ---------- Android (android.c) ---------- */
#ifdef __ANDROID__
const char *android_files_dir(void);    /* the app's private folder: settings, playlists, skins */
const char *android_storage_root(void); /* shared storage, /storage/emulated/0 */
void android_map_pack(void);            /* points the skin code at assets/skins.pack */
bool android_asset(const char *name, unsigned char **data, size_t *n); /* whole asset in memory (free() it) */
void android_pick_skin(void);           /* system file picker; the chosen skin comes back as an MK_OPEN */
#endif
