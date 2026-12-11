/* Media keys.
 *
 *  1. MPRIS2 on the session D-Bus. Desktops (GNOME, KDE, Cinnamon, XFCE, MATE, Budgie...) send the
 *     keyboard's media keys, Fn+F-key media combos and Bluetooth/wired headset buttons to MPRIS players,
 *     and playerctl / panel media widgets use it too. Works while the window is unfocused or hidden.
 *  2. On X11 window managers that don't route media keys anywhere (i3, Openbox, bspwm, dwm...),
 *     the XF86 media keys are grabbed globally, but only the ones nobody else has taken.
 *  3. The key events SDL delivers while the window is focused are handled in main.c.
 *
 * libdbus and libX11 are opened at runtime, so the player still starts on systems without them. */
#define _GNU_SOURCE
#include "rp.h"
#include <dlfcn.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

Uint32 MK_EVENT;

/* ---------------------------------------------------------------- libdbus (ABI-stable subset) */
typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef struct { void *d1, *d2; uint32_t d3; int d4, d5, d6, d7, d8, d9, d10, d11, pad1; void *pad2, *pad3, *spare[4]; } DIter;
typedef struct { const char *name, *message; unsigned int bits; void *padding1; } DErr;
enum { T_INVALID = 0, T_BOOL = 'b', T_INT32 = 'i', T_INT64 = 'x', T_DOUBLE = 'd', T_STRING = 's', T_OPATH = 'o', T_ARRAY = 'a', T_VARIANT = 'v', T_DICT = 'e' };
static struct {
    void *lib;
    int (*threads_init_default)(void);
    void (*error_init)(DErr *);
    void (*error_free)(DErr *);
    DBusConnection *(*bus_get_private)(int, DErr *);
    int (*bus_request_name)(DBusConnection *, const char *, unsigned, DErr *);
    void (*set_exit_on_disconnect)(DBusConnection *, int);
    int (*read_write)(DBusConnection *, int);
    DBusMessage *(*pop_message)(DBusConnection *);
    int (*get_dispatch_status)(DBusConnection *);
    int (*get_unix_fd)(DBusConnection *, int *);
    int (*send)(DBusConnection *, DBusMessage *, uint32_t *);
    void (*flush)(DBusConnection *);
    void (*close)(DBusConnection *);
    void (*conn_unref)(DBusConnection *);
    int (*msg_type)(DBusMessage *);
    const char *(*msg_interface)(DBusMessage *);
    const char *(*msg_member)(DBusMessage *);
    const char *(*msg_path)(DBusMessage *);
    int (*msg_no_reply)(DBusMessage *);
    DBusMessage *(*new_return)(DBusMessage *);
    DBusMessage *(*new_error)(DBusMessage *, const char *, const char *);
    DBusMessage *(*new_signal)(const char *, const char *, const char *);
    void (*msg_unref)(DBusMessage *);
    int (*iter_init)(DBusMessage *, DIter *);
    void (*iter_init_append)(DBusMessage *, DIter *);
    int (*iter_type)(DIter *);
    void (*iter_get)(DIter *, void *);
    int (*iter_next)(DIter *);
    void (*iter_recurse)(DIter *, DIter *);
    int (*iter_append)(DIter *, int, const void *);
    int (*iter_open)(DIter *, int, const char *, DIter *);
    int (*iter_close)(DIter *, DIter *);
    int (*name_has_owner)(DBusConnection *, const char *, DErr *);
    DBusMessage *(*new_call)(const char *, const char *, const char *, const char *);
    DBusMessage *(*call_block)(DBusConnection *, DBusMessage *, int, DErr *);
} D;
static DBusConnection *bus;
static char bus_name[96];
static int bus_fd = -1;
static SDL_sem *wake_sem;
static volatile int stop_threads;

static bool load_dbus(void) {
    const char *names[] = {"libdbus-1.so.3", "libdbus-1.so", NULL};
    for (int i = 0; names[i] && !D.lib; i++) D.lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!D.lib) return false;
#define S(f, n) if (!(*(void **)&D.f = dlsym(D.lib, n))) return false;
    S(threads_init_default, "dbus_threads_init_default") S(error_init, "dbus_error_init") S(error_free, "dbus_error_free")
    S(bus_get_private, "dbus_bus_get_private") S(bus_request_name, "dbus_bus_request_name") S(set_exit_on_disconnect, "dbus_connection_set_exit_on_disconnect")
    S(read_write, "dbus_connection_read_write") S(pop_message, "dbus_connection_pop_message") S(get_dispatch_status, "dbus_connection_get_dispatch_status")
    S(get_unix_fd, "dbus_connection_get_unix_fd") S(send, "dbus_connection_send") S(flush, "dbus_connection_flush") S(close, "dbus_connection_close")
    S(conn_unref, "dbus_connection_unref") S(msg_type, "dbus_message_get_type") S(msg_interface, "dbus_message_get_interface") S(msg_member, "dbus_message_get_member")
    S(msg_path, "dbus_message_get_path") S(msg_no_reply, "dbus_message_get_no_reply") S(new_return, "dbus_message_new_method_return")
    S(new_error, "dbus_message_new_error") S(new_signal, "dbus_message_new_signal") S(msg_unref, "dbus_message_unref")
    S(iter_init, "dbus_message_iter_init") S(iter_init_append, "dbus_message_iter_init_append") S(iter_type, "dbus_message_iter_get_arg_type")
    S(iter_get, "dbus_message_iter_get_basic") S(iter_next, "dbus_message_iter_next") S(iter_recurse, "dbus_message_iter_recurse")
    S(iter_append, "dbus_message_iter_append_basic") S(iter_open, "dbus_message_iter_open_container") S(iter_close, "dbus_message_iter_close_container")
    S(name_has_owner, "dbus_bus_name_has_owner") S(new_call, "dbus_message_new_method_call") S(call_block, "dbus_connection_send_with_reply_and_block")
#undef S
    return true;
}

/* libdbus aborts on invalid UTF-8, and file names on Linux can be any bytes */
static void clean_utf8(const char *in, char *out, int n) {
    const unsigned char *s = (const unsigned char *)(in ? in : ""); int k = 0;
    while (*s && k < n - 4) {
        int len = *s < 0x80 ? 1 : (*s & 0xE0) == 0xC0 ? 2 : (*s & 0xF0) == 0xE0 ? 3 : (*s & 0xF8) == 0xF0 ? 4 : 0, ok = len > 0;
        for (int i = 1; ok && i < len; i++) if ((s[i] & 0xC0) != 0x80) ok = 0;
        if (ok && len == 2 && *s < 0xC2) ok = 0;
        if (ok) { memcpy(out + k, s, len); k += len; s += len; } else { out[k++] = '?'; s++; }
    }
    out[k] = 0;
}
static void a_str(DIter *it, const char *s) { char b[2048]; clean_utf8(s, b, sizeof b); const char *p = b; D.iter_append(it, T_STRING, &p); }
static void v_begin(DIter *it, DIter *v, const char *sig) { D.iter_open(it, T_VARIANT, sig, v); }
static void v_bool(DIter *it, bool b) { DIter v; int x = b; v_begin(it, &v, "b"); D.iter_append(&v, T_BOOL, &x); D.iter_close(it, &v); }
static void v_str(DIter *it, const char *s) { DIter v; v_begin(it, &v, "s"); a_str(&v, s); D.iter_close(it, &v); }
static void v_dbl(DIter *it, double d) { DIter v; v_begin(it, &v, "d"); D.iter_append(&v, T_DOUBLE, &d); D.iter_close(it, &v); }
static void v_i64(DIter *it, int64_t x) { DIter v; v_begin(it, &v, "x"); D.iter_append(&v, T_INT64, &x); D.iter_close(it, &v); }
static void v_strs(DIter *it, const char **l) {
    DIter v, a; v_begin(it, &v, "as"); D.iter_open(&v, T_ARRAY, "s", &a);
    for (int i = 0; l[i]; i++) a_str(&a, l[i]);
    D.iter_close(&v, &a); D.iter_close(it, &v);
}
static void dict_open(DIter *arr, DIter *e, const char *key) { D.iter_open(arr, T_DICT, NULL, e); a_str(e, key); }

/* ---------------------------------------------------------------- properties */
static const char *ROOT_IF = "org.mpris.MediaPlayer2", *PLAYER_IF = "org.mpris.MediaPlayer2.Player", *OBJ = "/org/mpris/MediaPlayer2";
static const char *LM_IF = "io.github.yormask.LMPlayer", *BUS_NAME = "org.mpris.MediaPlayer2.lmplayer"; /* Version: lets a newer copy recognise an older one */
static const char *ROOT_PROPS[] = {"CanQuit", "CanRaise", "HasTrackList", "Identity", "DesktopEntry", "SupportedUriSchemes", "SupportedMimeTypes", "CanSetFullscreen", "Fullscreen", NULL};
static const char *PLAYER_PROPS[] = {"PlaybackStatus", "LoopStatus", "Rate", "Shuffle", "Metadata", "Volume", "Position", "MinimumRate", "MaximumRate",
                                     "CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek", "CanControl", NULL};
static const char *status_name(int s) { return s == 1 ? "Playing" : s == 2 ? "Paused" : "Stopped"; }
static const char *loop_name(int r) { return r == 1 ? "Playlist" : r == 2 ? "Track" : "None"; }

static void url_of(const char *path, char *o, int n) {
    int k = snprintf(o, n, "file://");
    for (const unsigned char *s = (const unsigned char *)path; *s && k < n - 4; s++) {
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("/-_.~", *s)) o[k++] = *s;
        else k += snprintf(o + k, n - k, "%%%02X", *s);
    }
    o[k] = 0;
}
static char art_dir[MAXP], art_url[MAXP * 3];
static const char *art_for(const char *path) {
    char dir[MAXP]; snprintf(dir, sizeof dir, "%s", path); char *sl = strrchr(dir, '/'); if (!sl) return NULL; *sl = 0;
    if (strcmp(dir, art_dir)) {
        snprintf(art_dir, sizeof art_dir, "%s", dir); art_url[0] = 0;
        static const char *names[] = {"cover.jpg", "Cover.jpg", "folder.jpg", "Folder.jpg", "front.jpg", "Front.jpg", "cover.png", "Cover.png", "folder.png", "album.jpg", "AlbumArt.jpg", NULL};
        for (int i = 0; names[i]; i++) { char p[MAXP + 32]; snprintf(p, sizeof p, "%s/%s", dir, names[i]); if (file_exists(p)) { url_of(p, art_url, sizeof art_url); break; } }
    }
    return art_url[0] ? art_url : NULL;
}
static void track_id(const NowPlaying *np, char *o, int n) {
    if (np->t && np->index >= 0) snprintf(o, n, "/org/lmplayer/track/%d", np->index); else snprintf(o, n, "/org/mpris/MediaPlayer2/TrackList/NoTrack");
}
static void v_metadata(DIter *it, const NowPlaying *np) {
    DIter v, a, e, x; v_begin(it, &v, "a{sv}"); D.iter_open(&v, T_ARRAY, "{sv}", &a);
    char id[96]; track_id(np, id, sizeof id); const char *idp = id;
    dict_open(&a, &e, "mpris:trackid"); v_begin(&e, &x, "o"); D.iter_append(&x, T_OPATH, &idp); D.iter_close(&e, &x); D.iter_close(&a, &e);
    if (np->t) {
        const Track *t = np->t; char url[MAXP * 3]; int64_t us = (int64_t)((np->len > 0 ? np->len : t->dur_ms / 1000.0) * 1e6);
        if (us > 0) { dict_open(&a, &e, "mpris:length"); v_i64(&e, us); D.iter_close(&a, &e); }
        dict_open(&a, &e, "xesam:title"); v_str(&e, t->title && *t->title ? t->title : base_name(t->path)); D.iter_close(&a, &e);
        if (t->artist && *t->artist) { const char *l[2] = {t->artist, NULL}; dict_open(&a, &e, "xesam:artist"); v_strs(&e, l); D.iter_close(&a, &e); }
        if (t->album && *t->album) { dict_open(&a, &e, "xesam:album"); v_str(&e, t->album); D.iter_close(&a, &e); }
        if (t->track > 0) { int tn = t->track; dict_open(&a, &e, "xesam:trackNumber"); v_begin(&e, &x, "i"); D.iter_append(&x, T_INT32, &tn); D.iter_close(&e, &x); D.iter_close(&a, &e); }
        url_of(t->path, url, sizeof url); dict_open(&a, &e, "xesam:url"); v_str(&e, url); D.iter_close(&a, &e);
        const char *art = art_for(t->path); if (art) { dict_open(&a, &e, "mpris:artUrl"); v_str(&e, art); D.iter_close(&a, &e); }
    }
    D.iter_close(&v, &a); D.iter_close(it, &v);
}
/* appends the property's value as a variant; false if there is no such property */
static bool v_prop(DIter *it, const char *iface, const char *name, const NowPlaying *np) {
    if (!strcmp(iface, ROOT_IF)) {
        static const char *schemes[] = {"file", NULL}, *mimes[] = {"audio/mpeg", "audio/mp3", "audio/flac", "audio/x-flac", "audio/ogg", "audio/vorbis", "audio/x-vorbis+ogg", "audio/wav", "audio/x-wav", "audio/x-mpegurl", NULL};
        if (!strcmp(name, "CanQuit") || !strcmp(name, "CanRaise")) v_bool(it, true);
        else if (!strcmp(name, "HasTrackList") || !strcmp(name, "CanSetFullscreen") || !strcmp(name, "Fullscreen")) v_bool(it, false);
        else if (!strcmp(name, "Identity")) v_str(it, "LMPlayer");
        else if (!strcmp(name, "DesktopEntry")) v_str(it, "lmplayer");
        else if (!strcmp(name, "SupportedUriSchemes")) v_strs(it, schemes);
        else if (!strcmp(name, "SupportedMimeTypes")) v_strs(it, mimes);
        else return false;
        return true;
    }
    if (!strcmp(iface, LM_IF)) { if (!strcmp(name, "Version")) { v_str(it, RP_VERSION); return true; } return false; }
    if (strcmp(iface, PLAYER_IF)) return false;
    if (!strcmp(name, "PlaybackStatus")) v_str(it, status_name(np->status));
    else if (!strcmp(name, "LoopStatus")) v_str(it, loop_name(np->repeat));
    else if (!strcmp(name, "Rate") || !strcmp(name, "MinimumRate") || !strcmp(name, "MaximumRate")) v_dbl(it, 1.0);
    else if (!strcmp(name, "Shuffle")) v_bool(it, np->shuffle);
    else if (!strcmp(name, "Metadata")) v_metadata(it, np);
    else if (!strcmp(name, "Volume")) v_dbl(it, np->vol / 100.0);
    else if (!strcmp(name, "Position")) v_i64(it, (int64_t)(np->pos * 1e6));
    else if (!strcmp(name, "CanGoNext") || !strcmp(name, "CanGoPrevious") || !strcmp(name, "CanPlay")) v_bool(it, np->count > 0);
    else if (!strcmp(name, "CanPause") || !strcmp(name, "CanControl")) v_bool(it, true);
    else if (!strcmp(name, "CanSeek")) v_bool(it, np->t != NULL && np->len > 0);
    else return false;
    return true;
}

static const char *INTROSPECT =
    "<!DOCTYPE node PUBLIC \"-//freedesktop//DTD D-BUS Object Introspection 1.0//EN\" \"http://www.freedesktop.org/standards/dbus/1.0/introspect.dtd\">\n"
    "<node>\n"
    " <interface name=\"org.freedesktop.DBus.Introspectable\"><method name=\"Introspect\"><arg name=\"data\" direction=\"out\" type=\"s\"/></method></interface>\n"
    " <interface name=\"org.freedesktop.DBus.Peer\"><method name=\"Ping\"/></interface>\n"
    " <interface name=\"org.freedesktop.DBus.Properties\">\n"
    "  <method name=\"Get\"><arg name=\"interface\" direction=\"in\" type=\"s\"/><arg name=\"property\" direction=\"in\" type=\"s\"/><arg name=\"value\" direction=\"out\" type=\"v\"/></method>\n"
    "  <method name=\"GetAll\"><arg name=\"interface\" direction=\"in\" type=\"s\"/><arg name=\"properties\" direction=\"out\" type=\"a{sv}\"/></method>\n"
    "  <method name=\"Set\"><arg name=\"interface\" direction=\"in\" type=\"s\"/><arg name=\"property\" direction=\"in\" type=\"s\"/><arg name=\"value\" direction=\"in\" type=\"v\"/></method>\n"
    "  <signal name=\"PropertiesChanged\"><arg name=\"interface\" type=\"s\"/><arg name=\"changed_properties\" type=\"a{sv}\"/><arg name=\"invalidated_properties\" type=\"as\"/></signal>\n"
    " </interface>\n"
    " <interface name=\"io.github.yormask.LMPlayer\"><property name=\"Version\" type=\"s\" access=\"read\"/></interface>\n"
    " <interface name=\"org.mpris.MediaPlayer2\">\n"
    "  <method name=\"Raise\"/><method name=\"Quit\"/>\n"
    "  <property name=\"CanQuit\" type=\"b\" access=\"read\"/><property name=\"CanRaise\" type=\"b\" access=\"read\"/><property name=\"HasTrackList\" type=\"b\" access=\"read\"/>\n"
    "  <property name=\"Identity\" type=\"s\" access=\"read\"/><property name=\"DesktopEntry\" type=\"s\" access=\"read\"/>\n"
    "  <property name=\"SupportedUriSchemes\" type=\"as\" access=\"read\"/><property name=\"SupportedMimeTypes\" type=\"as\" access=\"read\"/>\n"
    "  <property name=\"CanSetFullscreen\" type=\"b\" access=\"read\"/><property name=\"Fullscreen\" type=\"b\" access=\"read\"/>\n"
    " </interface>\n"
    " <interface name=\"org.mpris.MediaPlayer2.Player\">\n"
    "  <method name=\"Next\"/><method name=\"Previous\"/><method name=\"Pause\"/><method name=\"PlayPause\"/><method name=\"Stop\"/><method name=\"Play\"/>\n"
    "  <method name=\"Seek\"><arg name=\"Offset\" direction=\"in\" type=\"x\"/></method>\n"
    "  <method name=\"SetPosition\"><arg name=\"TrackId\" direction=\"in\" type=\"o\"/><arg name=\"Position\" direction=\"in\" type=\"x\"/></method>\n"
    "  <method name=\"OpenUri\"><arg name=\"Uri\" direction=\"in\" type=\"s\"/></method>\n"
    "  <signal name=\"Seeked\"><arg name=\"Position\" type=\"x\"/></signal>\n"
    "  <property name=\"PlaybackStatus\" type=\"s\" access=\"read\"/><property name=\"LoopStatus\" type=\"s\" access=\"readwrite\"/>\n"
    "  <property name=\"Rate\" type=\"d\" access=\"readwrite\"/><property name=\"Shuffle\" type=\"b\" access=\"readwrite\"/>\n"
    "  <property name=\"Metadata\" type=\"a{sv}\" access=\"read\"/><property name=\"Volume\" type=\"d\" access=\"readwrite\"/>\n"
    "  <property name=\"Position\" type=\"x\" access=\"read\"/><property name=\"MinimumRate\" type=\"d\" access=\"read\"/><property name=\"MaximumRate\" type=\"d\" access=\"read\"/>\n"
    "  <property name=\"CanGoNext\" type=\"b\" access=\"read\"/><property name=\"CanGoPrevious\" type=\"b\" access=\"read\"/><property name=\"CanPlay\" type=\"b\" access=\"read\"/>\n"
    "  <property name=\"CanPause\" type=\"b\" access=\"read\"/><property name=\"CanSeek\" type=\"b\" access=\"read\"/><property name=\"CanControl\" type=\"b\" access=\"read\"/>\n"
    " </interface>\n"
    "</node>\n";

/* ---------------------------------------------------------------- method calls */
static int arg_str(DIter *it, const char **out) { if (D.iter_type(it) != T_STRING && D.iter_type(it) != T_OPATH) return 0; D.iter_get(it, out); return 1; }
static void handle(DBusMessage *m) {
    if (D.msg_type(m) != 1 /* method call */) return;
    const char *iface = D.msg_interface(m), *mem = D.msg_member(m), *path = D.msg_path(m);
    if (!mem) return;
    DBusMessage *r = NULL; DIter it, out; bool has = D.iter_init(m, &it) != 0;
    NowPlaying np; app_now_playing(&np);
    if (iface && !strcmp(iface, "org.freedesktop.DBus.Peer")) {
        if (!strcmp(mem, "Ping")) r = D.new_return(m);
        else r = D.new_error(m, "org.freedesktop.DBus.Error.UnknownMethod", "Unknown method");
    } else if (!path || strcmp(path, OBJ)) {
        r = D.new_error(m, "org.freedesktop.DBus.Error.UnknownObject", "No such object");
    } else if (!strcmp(mem, "Introspect")) {
        r = D.new_return(m); D.iter_init_append(r, &out); D.iter_append(&out, T_STRING, &INTROSPECT);
    } else if (iface && !strcmp(iface, "org.freedesktop.DBus.Properties")) {
        const char *pi = NULL, *pn = NULL;
        if (has) { arg_str(&it, &pi); if (D.iter_next(&it)) arg_str(&it, &pn); }
        if (!strcmp(mem, "Get") && pi && pn) {
            r = D.new_return(m); D.iter_init_append(r, &out);
            if (!v_prop(&out, pi, pn, &np)) { D.msg_unref(r); r = D.new_error(m, "org.freedesktop.DBus.Error.UnknownProperty", "No such property"); }
        } else if (!strcmp(mem, "GetAll") && pi) {
            r = D.new_return(m); D.iter_init_append(r, &out); DIter a, e;
            D.iter_open(&out, T_ARRAY, "{sv}", &a);
            const char **names = !strcmp(pi, ROOT_IF) ? ROOT_PROPS : !strcmp(pi, PLAYER_IF) ? PLAYER_PROPS : NULL;
            for (int i = 0; names && names[i]; i++) { dict_open(&a, &e, names[i]); v_prop(&e, pi, names[i], &np); D.iter_close(&a, &e); }
            D.iter_close(&out, &a);
        } else if (!strcmp(mem, "Set") && pi && pn && D.iter_next(&it) && D.iter_type(&it) == T_VARIANT) {
            DIter v; D.iter_recurse(&it, &v); int t = D.iter_type(&v);
            if (!strcmp(pn, "Volume") && t == T_DOUBLE) { double d; D.iter_get(&v, &d); app_media_cmd(MK_VOLUME, d, NULL); }
            else if (!strcmp(pn, "Shuffle") && t == T_BOOL) { int b; D.iter_get(&v, &b); app_media_cmd(MK_SHUFFLE, b, NULL); }
            else if (!strcmp(pn, "LoopStatus") && t == T_STRING) { const char *s; D.iter_get(&v, &s); app_media_cmd(MK_LOOP, !strcmp(s, "Playlist") ? 1 : !strcmp(s, "Track") ? 2 : 0, NULL); }
            r = D.new_return(m); /* Rate and read-only properties are ignored, as the spec allows */
        } else r = D.new_error(m, "org.freedesktop.DBus.Error.InvalidArgs", "Bad arguments");
    } else {
        int cmd = 0; double a = 0; const char *s = NULL;
        if (!strcmp(mem, "Raise")) cmd = MK_RAISE;
        else if (!strcmp(mem, "Quit")) cmd = MK_QUIT;
        else if (!strcmp(mem, "PlayPause")) cmd = MK_PLAYPAUSE;
        else if (!strcmp(mem, "Play")) cmd = MK_PLAY;
        else if (!strcmp(mem, "Pause")) cmd = MK_PAUSE;
        else if (!strcmp(mem, "Stop")) cmd = MK_STOP;
        else if (!strcmp(mem, "Next")) cmd = MK_NEXT;
        else if (!strcmp(mem, "Previous")) cmd = MK_PREV;
        else if (!strcmp(mem, "Seek") && has && D.iter_type(&it) == T_INT64) { int64_t x; D.iter_get(&it, &x); cmd = MK_SEEK_REL; a = x / 1e6; }
        else if (!strcmp(mem, "SetPosition") && has) {
            const char *id = NULL; int64_t x = -1; char cur[96]; track_id(&np, cur, sizeof cur);
            arg_str(&it, &id); if (D.iter_next(&it) && D.iter_type(&it) == T_INT64) D.iter_get(&it, &x);
            if (id && !strcmp(id, cur) && x >= 0 && x / 1e6 <= np.len) { cmd = MK_SEEK_ABS; a = x / 1e6; }
            else { r = D.new_return(m); }
        } else if (!strcmp(mem, "OpenUri") && has) { arg_str(&it, &s); if (s) cmd = MK_OPEN; }
        if (cmd) { app_media_cmd(cmd, a, s); r = D.new_return(m); }
        else if (!r) r = D.new_error(m, "org.freedesktop.DBus.Error.UnknownMethod", "Unknown method");
    }
    if (r) { if (!D.msg_no_reply(m)) D.send(bus, r, NULL); D.msg_unref(r); }
}

/* ---------------------------------------------------------------- change notifications */
static struct { bool valid; int status, index, count, vol, shuffle, repeat, seeks; char path[MAXP]; } last;
void mkeys_update(void) {
    if (!bus) return;
    NowPlaying np; app_now_playing(&np);
    const char *p = np.t ? np.t->path : "";
    const char *changed[12]; int n = 0;
    if (!last.valid || last.status != np.status) changed[n++] = "PlaybackStatus";
    if (!last.valid || last.index != np.index || strcmp(last.path, p)) { changed[n++] = "Metadata"; changed[n++] = "CanSeek"; }
    if (!last.valid || last.vol != np.vol) changed[n++] = "Volume";
    if (!last.valid || last.shuffle != np.shuffle) changed[n++] = "Shuffle";
    if (!last.valid || last.repeat != np.repeat) changed[n++] = "LoopStatus";
    if (!last.valid || (last.count > 0) != (np.count > 0)) { changed[n++] = "CanGoNext"; changed[n++] = "CanGoPrevious"; changed[n++] = "CanPlay"; }
    int seeks = audio_seek_serial(); bool seeked = last.valid && seeks != last.seeks;
    bool first = !last.valid;
    last.valid = true; last.status = np.status; last.index = np.index; last.count = np.count; last.vol = np.vol; last.shuffle = np.shuffle; last.repeat = np.repeat; last.seeks = seeks;
    snprintf(last.path, sizeof last.path, "%s", p);
    if (n && !first) {
        DBusMessage *s = D.new_signal(OBJ, "org.freedesktop.DBus.Properties", "PropertiesChanged");
        if (s) {
            DIter it, a, e, inv; D.iter_init_append(s, &it); a_str(&it, PLAYER_IF);
            D.iter_open(&it, T_ARRAY, "{sv}", &a);
            for (int i = 0; i < n; i++) { dict_open(&a, &e, changed[i]); v_prop(&e, PLAYER_IF, changed[i], &np); D.iter_close(&a, &e); }
            D.iter_close(&it, &a); D.iter_open(&it, T_ARRAY, "s", &inv); D.iter_close(&it, &inv);
            D.send(bus, s, NULL); D.msg_unref(s);
        }
    }
    if (seeked) {
        DBusMessage *s = D.new_signal(OBJ, PLAYER_IF, "Seeked");
        if (s) { DIter it; int64_t us = (int64_t)(np.pos * 1e6); D.iter_init_append(s, &it); D.iter_append(&it, T_INT64, &us); D.send(bus, s, NULL); D.msg_unref(s); }
    }
    if ((n && !first) || seeked) D.flush(bus);
}

void mkeys_poll(bool from_wake) {
    if (!bus) return;
    if (from_wake && !D.read_write(bus, 0)) { /* the session bus went away */
        D.close(bus); D.conn_unref(bus); bus = NULL; if (wake_sem) SDL_SemPost(wake_sem); return;
    }
    DBusMessage *m; int handled = 0;
    while ((m = D.pop_message(bus))) { handle(m); D.msg_unref(m); handled++; }
    if (handled) { D.flush(bus); mkeys_update(); }
    if (from_wake && wake_sem) SDL_SemPost(wake_sem);
}

/* the main loop sleeps in SDL_WaitEvent, so a small thread watches the bus socket and wakes it */
static int bus_watch(void *u) {
    (void)u; struct pollfd p = {bus_fd, POLLIN, 0};
    while (!stop_threads) {
        int r = poll(&p, 1, 700);
        if (r > 0 && !stop_threads) {
            SDL_Event e; SDL_zero(e); e.type = MK_EVENT; e.user.code = 1; SDL_PushEvent(&e);
            SDL_SemWaitTimeout(wake_sem, 3000);
            if (p.revents & (POLLHUP | POLLERR | POLLNVAL)) break;
        }
    }
    return 0;
}

static bool mpris_init(void) {
    setenv("DBUS_FATAL_WARNINGS", "0", 0);
    if (!getenv("DBUS_SESSION_BUS_ADDRESS") && !getenv("XDG_RUNTIME_DIR")) return false;
    if (!load_dbus()) return false;
    D.threads_init_default();
    DErr err; D.error_init(&err);
    bus = D.bus_get_private(0 /* session */, &err);
    if (!bus) { D.error_free(&err); return false; }
    D.set_exit_on_disconnect(bus, 0);
    snprintf(bus_name, sizeof bus_name, "%s", BUS_NAME);
    int rc = D.bus_request_name(bus, bus_name, 4 /* DO_NOT_QUEUE */, &err);
    if (rc != 1 && rc != 4) { /* another LMPlayer owns the name: register this one as a separate instance */
        D.error_free(&err); D.error_init(&err);
        snprintf(bus_name, sizeof bus_name, "org.mpris.MediaPlayer2.lmplayer.instance%d", (int)getpid());
        rc = D.bus_request_name(bus, bus_name, 4, &err);
    }
    D.error_free(&err);
    if (rc != 1 && rc != 4) { D.close(bus); D.conn_unref(bus); bus = NULL; return false; }
    if (D.get_unix_fd(bus, &bus_fd) && bus_fd >= 0) {
        wake_sem = SDL_CreateSemaphore(0);
        SDL_Thread *t = SDL_CreateThread(bus_watch, "mpris", NULL); if (t) SDL_DetachThread(t);
    }
    mkeys_update();
    return true;
}

/* ---------------------------------------------------------------- one player at a time */
static int vercmp(const char *a, const char *b) {
    while (*a || *b) { long x = strtol(a, (char **)&a, 10), y = strtol(b, (char **)&b, 10); if (x != y) return x < y ? -1 : 1; if (*a == '.') a++; if (*b == '.') b++; if (!*a && !*b) break; if ((!*a) != (!*b)) return *a ? 1 : -1; }
    return 0;
}
static DBusMessage *call(DBusConnection *c, const char *iface, const char *method, const char *a1, const char *a2) {
    DBusMessage *m = D.new_call(BUS_NAME, OBJ, iface, method); if (!m) return NULL;
    DIter it; D.iter_init_append(m, &it); if (a1) a_str(&it, a1); if (a2) a_str(&it, a2);
    DErr err; D.error_init(&err); DBusMessage *r = D.call_block(c, m, 3000, &err); D.error_free(&err); D.msg_unref(m);
    return r;
}
int mkeys_other_instance(char **paths, int n) {
    if (!getenv("DBUS_SESSION_BUS_ADDRESS") && !getenv("XDG_RUNTIME_DIR")) return 0;
    setenv("DBUS_FATAL_WARNINGS", "0", 0);
    if (!load_dbus()) return 0;
    D.threads_init_default();
    DErr err; D.error_init(&err); DBusConnection *c = D.bus_get_private(0, &err); D.error_free(&err);
    if (!c) return 0;
    D.set_exit_on_disconnect(c, 0);
    D.error_init(&err); int owned = D.name_has_owner(c, BUS_NAME, &err); D.error_free(&err);
    int result = 0;
    if (owned) {
        char ver[64] = "0"; DBusMessage *r = call(c, "org.freedesktop.DBus.Properties", "Get", LM_IF, "Version");
        if (r) { DIter it, v; if (D.iter_init(r, &it) && D.iter_type(&it) == T_VARIANT) { D.iter_recurse(&it, &v); if (D.iter_type(&v) == T_STRING) { const char *x; D.iter_get(&v, &x); snprintf(ver, sizeof ver, "%s", x); } } D.msg_unref(r); }
        if (vercmp(ver, RP_VERSION) < 0) {
            /* an older LMPlayer is still open: close it so this version takes over */
            r = call(c, ROOT_IF, "Quit", NULL, NULL); if (r) D.msg_unref(r);
            for (int i = 0; i < 40 && owned; i++) { SDL_Delay(100); D.error_init(&err); owned = D.name_has_owner(c, BUS_NAME, &err); D.error_free(&err); }
            result = owned ? 0 : 2;
        } else {
            for (int i = 0; i < n; i++) {
                char abs[MAXP], url[MAXP * 3]; const char *p = realpath(paths[i], abs) ? abs : paths[i];
                url_of(p, url, sizeof url); r = call(c, PLAYER_IF, "OpenUri", url, NULL); if (r) D.msg_unref(r);
            }
            r = call(c, ROOT_IF, "Raise", NULL, NULL); if (r) D.msg_unref(r);
            result = 1;
        }
    }
    D.close(c); D.conn_unref(c);
    return result;
}

/* ---------------------------------------------------------------- X11 global grab (fallback) */
typedef struct { int type; unsigned long serial; int send_event; void *display; unsigned long window, root, subwindow, time; int x, y, x_root, y_root; unsigned state, keycode; int same_screen; } XKeyEv;
typedef union { int type; XKeyEv key; long pad[24]; } XEv;
typedef struct { int type; void *display; unsigned long resourceid, serial; unsigned char error_code, request_code, minor_code; } XErrEv;
static struct {
    void *lib, *dpy;
    void *(*open)(const char *);
    int (*close)(void *);
    unsigned long (*root)(void *);
    int (*display_keycodes)(void *, int *, int *);
    unsigned long *(*get_mapping)(void *, unsigned char, int, int *);
    int (*free)(void *);
    int (*grab)(void *, int, unsigned, unsigned long, int, int, int);
    int (*sync)(void *, int);
    void *(*set_handler)(void *);
    int (*pending)(void *);
    int (*next)(void *, XEv *);
    int (*conn)(void *);
} X;
static const struct { unsigned long sym; int cmd; double arg; } XKEYS[] = {
    {0x1008FF14, MK_PLAYPAUSE, 0}, /* XF86AudioPlay */  {0x1008FF31, MK_PAUSE, 0},  /* XF86AudioPause */
    {0x1008FF15, MK_STOP, 0},      /* XF86AudioStop */  {0x1008FF16, MK_PREV, 0},   /* XF86AudioPrev */
    {0x1008FF17, MK_NEXT, 0},      /* XF86AudioNext */  {0x1008FF3E, MK_SEEK_REL, -10}, /* XF86AudioRewind */
    {0x1008FF97, MK_SEEK_REL, 10}, /* XF86AudioForward */ {0x1008FF32, MK_RAISE, 0}, /* XF86AudioMedia */
};
#define NXK ((int)(sizeof XKEYS / sizeof *XKEYS))
static int xcode_cmd[256], xcode_key[256], grabbed_n;
static volatile int x_err;
static int x_handler(void *d, XErrEv *e) { (void)d; (void)e; x_err = 1; return 0; }
static int x_watch(void *u) {
    (void)u; Uint32 last_t[256] = {0};
    struct pollfd p = {X.conn(X.dpy), POLLIN, 0};
    while (!stop_threads) {
        if (!X.pending(X.dpy) && poll(&p, 1, 700) <= 0) continue;
        while (!stop_threads && X.pending(X.dpy)) {
            XEv ev; X.next(X.dpy, &ev);
            if (ev.type != 2 /* KeyPress */ || ev.key.keycode > 255) continue;
            int kc = ev.key.keycode, cmd = xcode_cmd[kc]; if (!cmd) continue;
            Uint32 now = SDL_GetTicks(), gap = (cmd == MK_NEXT || cmd == MK_PREV || cmd == MK_SEEK_REL) ? 250 : 450;
            if (last_t[kc] && now - last_t[kc] < gap) { last_t[kc] = now; continue; } /* key held down: auto-repeat */
            last_t[kc] = now;
            SDL_Event e; SDL_zero(e); e.type = MK_EVENT; e.user.code = 2; e.user.data1 = (void *)(intptr_t)cmd; e.user.data2 = (void *)(intptr_t)(int)XKEYS[xcode_key[kc]].arg;
            SDL_PushEvent(&e);
        }
    }
    return 0;
}
static bool xgrab_init(void) {
    if (!getenv("DISPLAY")) return false;
    const char *names[] = {"libX11.so.6", "libX11.so", NULL};
    for (int i = 0; names[i] && !X.lib; i++) X.lib = dlopen(names[i], RTLD_NOW | RTLD_LOCAL);
    if (!X.lib) return false;
#define S(f, n) if (!(*(void **)&X.f = dlsym(X.lib, n))) return false;
    S(open, "XOpenDisplay") S(close, "XCloseDisplay") S(root, "XDefaultRootWindow") S(display_keycodes, "XDisplayKeycodes") S(get_mapping, "XGetKeyboardMapping")
    S(free, "XFree") S(grab, "XGrabKey") S(sync, "XSync") S(set_handler, "XSetErrorHandler") S(pending, "XPending") S(next, "XNextEvent") S(conn, "XConnectionNumber")
#undef S
    X.dpy = X.open(NULL); if (!X.dpy) return false;
    int lo = 8, hi = 255; X.display_keycodes(X.dpy, &lo, &hi); if (hi > 255) hi = 255;
    int per = 0; unsigned long *map = X.get_mapping(X.dpy, (unsigned char)lo, hi - lo + 1, &per); if (!map || per < 1) { X.close(X.dpy); X.dpy = NULL; return false; }
    void *old = X.set_handler((void *)x_handler);
    unsigned long root = X.root(X.dpy);
    for (int kc = lo; kc <= hi; kc++) {
        unsigned long sym = map[(kc - lo) * per];
        for (int k = 0; k < NXK; k++) if (XKEYS[k].sym == sym) {
            x_err = 0; X.grab(X.dpy, kc, 1u << 15 /* AnyModifier */, root, 0, 1, 1 /* GrabModeAsync */); X.sync(X.dpy, 0);
            if (!x_err) { xcode_cmd[kc] = XKEYS[k].cmd; xcode_key[kc] = k; grabbed_n++; } /* else: the desktop already owns this key */
        }
    }
    X.sync(X.dpy, 0); X.set_handler(old); X.free(map);
    if (!grabbed_n) { X.close(X.dpy); X.dpy = NULL; return false; }
    SDL_Thread *t = SDL_CreateThread(x_watch, "xkeys", NULL); if (t) SDL_DetachThread(t);
    return true;
}

/* ---------------------------------------------------------------- */
static char status_txt[160];
void mkeys_init(bool grab_keys) {
    MK_EVENT = SDL_RegisterEvents(1);
    bool m = mpris_init(), g = grab_keys && xgrab_init();
    snprintf(status_txt, sizeof status_txt, "%s%s%s", m ? "desktop media keys (MPRIS)" : "", m && g ? " + " : "", g ? "global media keys" : "");
    if (!m && !g) snprintf(status_txt, sizeof status_txt, "media keys while the window is focused");
}
const char *mkeys_status(void) { return status_txt; }
void mkeys_shutdown(void) {
    stop_threads = 1;
    if (bus) { D.flush(bus); D.close(bus); D.conn_unref(bus); bus = NULL; }
}
