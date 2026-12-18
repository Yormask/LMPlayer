/* LMPlayer on Android: storage paths, the skin pack and font from the APK, and the bridge to the Java side
   (notification and lock screen controls, headset buttons, the system file picker, storage permission).
   It takes the place of mkeys.c, which talks to the Linux desktop. Compiled only for Android. */
#ifdef __ANDROID__
#include "rp.h"
#include <jni.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

Uint32 MK_EVENT;

/* ---------- JNI helpers (the SDL thread is attached to Java by SDL) ---------- */
static bool jfail(JNIEnv *env) { if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionClear(env); return true; } return false; }
/* calls a method of our LMPlayerActivity; sig is its JNI signature */
static void call_activity(const char *name, const char *sig, ...) {
    JNIEnv *env = SDL_AndroidGetJNIEnv(); if (!env) return;
    jobject act = (jobject)SDL_AndroidGetActivity(); if (!act) return;
    jclass cls = (*env)->GetObjectClass(env, act);
    jmethodID m = (*env)->GetMethodID(env, cls, name, sig);
    if (m && !jfail(env)) { va_list a; va_start(a, sig); (*env)->CallVoidMethodV(env, act, m, a); va_end(a); jfail(env); }
    else jfail(env);
    (*env)->DeleteLocalRef(env, cls); (*env)->DeleteLocalRef(env, act);
}

/* ---------- paths ---------- */
static char FILES[MAXP], ROOT[MAXP];
const char *android_files_dir(void) {
    if (!FILES[0]) { const char *p = SDL_AndroidGetInternalStoragePath(); snprintf(FILES, sizeof FILES, "%s", p && *p ? p : "/data/local/tmp"); mkdirs(FILES); }
    return FILES;
}
/* shared storage of the current user: Environment.getExternalStorageDirectory(), normally /storage/emulated/0 */
const char *android_storage_root(void) {
    if (ROOT[0]) return ROOT;
    JNIEnv *env = SDL_AndroidGetJNIEnv();
    if (env) {
        jclass ec = (*env)->FindClass(env, "android/os/Environment");
        jmethodID gm = ec ? (*env)->GetStaticMethodID(env, ec, "getExternalStorageDirectory", "()Ljava/io/File;") : NULL;
        jobject f = gm ? (*env)->CallStaticObjectMethod(env, ec, gm) : NULL;
        if (!jfail(env) && f) {
            jclass fc = (*env)->GetObjectClass(env, f);
            jmethodID ap = (*env)->GetMethodID(env, fc, "getAbsolutePath", "()Ljava/lang/String;");
            jstring s = ap ? (jstring)(*env)->CallObjectMethod(env, f, ap) : NULL;
            if (!jfail(env) && s) { const char *u = (*env)->GetStringUTFChars(env, s, NULL); if (u) { snprintf(ROOT, sizeof ROOT, "%s", u); (*env)->ReleaseStringUTFChars(env, s, u); } (*env)->DeleteLocalRef(env, s); }
            (*env)->DeleteLocalRef(env, fc); (*env)->DeleteLocalRef(env, f);
        }
        jfail(env);
        if (ec) (*env)->DeleteLocalRef(env, ec);
    }
    if (!ROOT[0]) snprintf(ROOT, sizeof ROOT, "/storage/emulated/0");
    return ROOT;
}

/* ---------- assets: the skin pack is mapped straight from the APK (stored uncompressed), no copy in memory ---------- */
static AAssetManager *AM;
static jobject am_ref;
static AAssetManager *assets(void) {
    if (AM) return AM;
    JNIEnv *env = SDL_AndroidGetJNIEnv(); if (!env) return NULL;
    jobject act = (jobject)SDL_AndroidGetActivity(); if (!act) return NULL;
    jclass cls = (*env)->GetObjectClass(env, act);
    jmethodID ga = (*env)->GetMethodID(env, cls, "getAssets", "()Landroid/content/res/AssetManager;");
    jobject am = ga ? (*env)->CallObjectMethod(env, act, ga) : NULL;
    if (!jfail(env) && am) { am_ref = (*env)->NewGlobalRef(env, am); AM = AAssetManager_fromJava(env, am_ref); (*env)->DeleteLocalRef(env, am); }
    (*env)->DeleteLocalRef(env, cls); (*env)->DeleteLocalRef(env, act);
    return AM;
}
static AAsset *pack_asset;
void android_map_pack(void) {
    AAssetManager *m = assets(); if (!m || pack_asset) return;
    pack_asset = AAssetManager_open(m, "skins.pack", AASSET_MODE_BUFFER); if (!pack_asset) return;
    const void *b = AAsset_getBuffer(pack_asset); off_t n = AAsset_getLength(pack_asset);
    if (b && n > 0) skin_set_pack(b, (size_t)n); /* the asset stays open for as long as the program runs */
}
bool android_asset(const char *name, unsigned char **data, size_t *n) {
    AAssetManager *m = assets(); if (!m) return false;
    AAsset *a = AAssetManager_open(m, name, AASSET_MODE_BUFFER); if (!a) return false;
    off_t len = AAsset_getLength(a); const void *b = AAsset_getBuffer(a); bool ok = false;
    if (b && len > 0) { *data = malloc(len); if (*data) { memcpy(*data, b, len); *n = (size_t)len; ok = true; } }
    AAsset_close(a);
    return ok;
}

/* ---------- commands from Java (notification buttons, lock screen, headset, audio focus, file picker) ---------- */
typedef struct { int cmd; double arg; char *s; } Cmd;
static pthread_mutex_t qlock = PTHREAD_MUTEX_INITIALIZER;
static Cmd cq[64];
static int cqn;
static void push_cmd(int cmd, double arg, const char *s) {
    pthread_mutex_lock(&qlock);
    if (cqn < 64) { cq[cqn].cmd = cmd; cq[cqn].arg = arg; cq[cqn].s = s ? strdup(s) : NULL; cqn++; }
    pthread_mutex_unlock(&qlock);
    /* wake the player's loop; before it has started, the command simply waits in the queue */
    if (MK_EVENT && SDL_WasInit(SDL_INIT_EVENTS)) { SDL_Event e; SDL_zero(e); e.type = MK_EVENT; e.user.code = 1; SDL_PushEvent(&e); }
}
JNIEXPORT void JNICALL Java_io_github_yormask_lmplayer_LMPlayerActivity_nativeCommand(JNIEnv *env, jclass cls, jint cmd, jdouble arg) {
    (void)env; (void)cls; push_cmd(cmd, arg, NULL);
}
/* a file to open: a skin (installed and switched to) or music (added to the play list) */
JNIEXPORT void JNICALL Java_io_github_yormask_lmplayer_LMPlayerActivity_nativeOpenFile(JNIEnv *env, jclass cls, jstring path) {
    (void)cls; if (!path) return;
    const char *p = (*env)->GetStringUTFChars(env, path, NULL); if (!p) return;
    char u[MAXP + 32]; int k = snprintf(u, sizeof u, "file://");
    for (const char *c = p; *c && k < (int)sizeof u - 4; c++) { if (*c == '%') { memcpy(u + k, "%25", 3); k += 3; } else u[k++] = *c; } /* MK_OPEN decodes %XX */
    u[k] = 0;
    (*env)->ReleaseStringUTFChars(env, path, p);
    push_cmd(MK_OPEN, 0, u);
}

/* ---------- the mkeys.c interface ---------- */
void mkeys_init(bool grab_keys) { (void)grab_keys; MK_EVENT = SDL_RegisterEvents(1); }
void mkeys_poll(bool from_wake) {
    (void)from_wake; Cmd local[64]; int n;
    pthread_mutex_lock(&qlock); n = cqn; memcpy(local, cq, n * sizeof(Cmd)); cqn = 0; pthread_mutex_unlock(&qlock);
    for (int i = 0; i < n; i++) { app_media_cmd(local[i].cmd, local[i].arg, local[i].s); free(local[i].s); }
}
/* now playing -> Java: the notification, the lock screen and Bluetooth displays. Sent when something changes
   (song, play/pause, a seek); the system moves the position on by itself while playing. Text goes as UTF-8 bytes. */
static struct { int status; char path[MAXP]; long dur; double pos; Uint32 t; bool sent; } last;
static jbyteArray jbytes(JNIEnv *env, const char *s) {
    jsize n = (jsize)strlen(s ? s : ""); jbyteArray a = (*env)->NewByteArray(env, n);
    if (a && n) (*env)->SetByteArrayRegion(env, a, 0, n, (const jbyte *)s);
    return a;
}
static void send_now_playing(const NowPlaying *np) {
    JNIEnv *env = SDL_AndroidGetJNIEnv(); if (!env) return;
    const Track *t = np->t; char title[600];
    snprintf(title, sizeof title, "%s", t && t->title && *t->title ? t->title : t ? base_name(t->path) : "");
    if (t && (!t->title || !*t->title)) { char *e = strrchr(title, '.'); if (e && e != title) *e = 0; }
    jbyteArray a = jbytes(env, title), b = jbytes(env, t && t->artist ? t->artist : ""), c = jbytes(env, t && t->album ? t->album : "");
    call_activity("lmNowPlaying", "([B[B[BJJI)V", a, b, c, (jlong)(np->len * 1000), (jlong)(np->pos * 1000), (jint)np->status);
    if (a) (*env)->DeleteLocalRef(env, a);
    if (b) (*env)->DeleteLocalRef(env, b);
    if (c) (*env)->DeleteLocalRef(env, c);
}
void mkeys_update(void) {
    NowPlaying np; app_now_playing(&np);
    const char *path = np.t ? np.t->path : ""; long dur = (long)(np.len * 1000); Uint32 now = SDL_GetTicks();
    double expect = last.pos + (last.status == 1 ? (now - last.t) / 1000.0 : 0);
    bool changed = !last.sent || np.status != last.status || strcmp(path, last.path) || labs(dur - last.dur) > 500 || (np.len > 0 && (np.pos - expect > 1.5 || expect - np.pos > 1.5));
    if (!changed) return;
    send_now_playing(&np);
    last.sent = true; last.status = np.status; snprintf(last.path, sizeof last.path, "%s", path); last.dur = dur; last.pos = np.pos; last.t = now;
}
void mkeys_shutdown(void) { call_activity("lmNowPlaying", "([B[B[BJJI)V", NULL, NULL, NULL, (jlong)0, (jlong)0, (jint)-1); } /* -1: the player is closing */
const char *mkeys_status(void) { return "notification, lock screen and headset buttons"; }
int mkeys_other_instance(char **paths, int n) { (void)paths; (void)n; return 0; }

/* ---------- requests to Java ---------- */
void android_pick_skin(void) { call_activity("lmPickSkin", "()V"); }
#endif
