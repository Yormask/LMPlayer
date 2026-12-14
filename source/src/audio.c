/* Playback: miniaudio decoder -> preamp + 10-band EQ -> volume/balance, plus a sample ring for the visualizer. */
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_JACK
#include "miniaudio.h"
#include "rp.h"
#include <math.h>
#include <string.h>

static ma_device dev;
static bool dev_ok, dev_started;
static ma_decoder decs[2];
static int cur = -1;
static ma_spinlock lk;
static volatile int playing, ended;
static volatile ma_uint64 cursor;
static ma_uint64 length;
static volatile float gain = .64f, bal;

typedef struct { float b0, b1, b2, a1, a2; } BQ;
static BQ coef[10], pend[10];
static float zs[10][2][2];
static volatile int coef_dirty;
static volatile float preg = 1;
static volatile int eqon = 1;

#define RING 8192
static float ring[RING];
static volatile unsigned rw;

static const double FREQ[10] = {60, 170, 310, 600, 1000, 3000, 6000, 12000, 14000, 16000};

static void cb(ma_device *d, void *out, const void *in, ma_uint32 n) {
    (void)d; (void)in;
    float *o = out;
    memset(o, 0, sizeof(float) * 2 * n);
    ma_spinlock_lock(&lk);
    if (cur >= 0 && playing) {
        ma_uint64 got = 0;
        ma_result r = ma_decoder_read_pcm_frames(&decs[cur], o, n, &got);
        cursor += got;
        if (got < n || r == MA_AT_END) { ended = 1; playing = 0; }
        if (coef_dirty) { memcpy(coef, pend, sizeof coef); coef_dirty = 0; }
        if (eqon) {
            float pg = preg;
            for (ma_uint64 i = 0; i < got; i++) {
                for (int c = 0; c < 2; c++) {
                    float x = o[i * 2 + c] * pg;
                    for (int b = 0; b < 10; b++) {
                        BQ *q = &coef[b]; float *z = zs[b][c];
                        float y = q->b0 * x + z[0];
                        z[0] = q->b1 * x - q->a1 * y + z[1];
                        z[1] = q->b2 * x - q->a2 * y;
                        x = y;
                    }
                    o[i * 2 + c] = x;
                }
            }
        }
    }
    ma_spinlock_unlock(&lk);
    float g = gain, b = bal, gl = g * (b > 0 ? 1 - b : 1), gr = g * (b < 0 ? 1 + b : 1);
    unsigned w = rw;
    for (ma_uint32 i = 0; i < n; i++) {
        ring[w++ & (RING - 1)] = (o[i * 2] + o[i * 2 + 1]) * .5f;
        o[i * 2] *= gl; o[i * 2 + 1] *= gr;
    }
    rw = w;
}

static BQ mk(int type, double f, double fs, double db) {
    BQ q = {1, 0, 0, 0, 0};
    if (f >= fs * .49) return q;
    double A = pow(10, db / 40), w = 2 * M_PI * f / fs, cw = cos(w), sw = sin(w), b0, b1, b2, a0, a1, a2;
    if (type == 0) {
        double al = sw / 2 * sqrt(2), sq = 2 * sqrt(A) * al;
        b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq);
        a0 = (A + 1) + (A - 1) * cw + sq; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sq;
    } else if (type == 2) {
        double al = sw / 2 * sqrt(2), sq = 2 * sqrt(A) * al;
        b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq);
        a0 = (A + 1) - (A - 1) * cw + sq; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sq;
    } else {
        double al = sw / (2 * 1.1);
        b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A;
    }
    q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
    return q;
}

static float eq_pre, eq_b[10];
static bool eq_state = true;
void audio_set_eq(bool on, float pre, const float *bands) {
    eq_state = on; eq_pre = pre; memcpy(eq_b, bands, sizeof eq_b);
    double fs = dev_ok ? dev.sampleRate : 48000;
    for (int i = 0; i < 10; i++) pend[i] = mk(i == 0 ? 0 : i == 9 ? 2 : 1, FREQ[i], fs, bands[i]);
    coef_dirty = 1; preg = (float)pow(10, pre / 20); eqon = on;
}

bool audio_init(void) {
    ma_device_config c = ma_device_config_init(ma_device_type_playback);
    c.playback.format = ma_format_f32; c.playback.channels = 2; c.sampleRate = 0;
    c.dataCallback = cb; c.performanceProfile = ma_performance_profile_conservative;
    c.aaudio.usage = ma_aaudio_usage_media; c.aaudio.contentType = ma_aaudio_content_type_music; /* Android: music volume, music routing */
    dev_ok = ma_device_init(NULL, &c, &dev) == MA_SUCCESS;
    if (!dev_ok) fprintf(stderr, "lmplayer: no audio device found, running silent\n");
    audio_set_eq(eq_state, eq_pre, eq_b);
    return dev_ok;
}
void audio_shutdown(void) {
    if (dev_ok) ma_device_uninit(&dev);
    for (int i = 0; i < 2; i++) if (i == cur) ma_decoder_uninit(&decs[i]);
    cur = -1;
}
bool audio_open(const char *path) {
    int slot = cur == 0 ? 1 : 0;
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_f32, 2, dev_ok ? dev.sampleRate : 48000);
    if (ma_decoder_init_file(path, &cfg, &decs[slot]) != MA_SUCCESS) return false;
    ma_uint64 len = 0;
    ma_decoder_get_length_in_pcm_frames(&decs[slot], &len);
    ma_spinlock_lock(&lk);
    int old = cur; cur = slot; cursor = 0; length = len; ended = 0; playing = 0;
    memset(zs, 0, sizeof zs);
    ma_spinlock_unlock(&lk);
    if (old >= 0) ma_decoder_uninit(&decs[old]);
    return true;
}
void audio_close(void) {
    ma_spinlock_lock(&lk);
    int old = cur; cur = -1; playing = 0; cursor = 0; length = 0;
    ma_spinlock_unlock(&lk);
    if (old >= 0) ma_decoder_uninit(&decs[old]);
}
void audio_play(void) {
    if (cur < 0) return;
    ended = 0; playing = 1;
    if (dev_ok && !dev_started) dev_started = ma_device_start(&dev) == MA_SUCCESS;
}
void audio_pause(void) {
    playing = 0;
    if (dev_ok && dev_started) { ma_device_stop(&dev); dev_started = false; }
}
bool audio_playing(void) { return playing; }
bool audio_loaded(void) { return cur >= 0; }
bool audio_take_ended(void) { if (ended) { ended = 0; return true; } return false; }
int audio_rate(void) { return dev_ok ? (int)dev.sampleRate : 48000; }
int audio_channels(void) { return 2; }
double audio_pos(void) { return (double)cursor / audio_rate(); }
double audio_len(void) { return (double)length / audio_rate(); }
static volatile int seeks;
int audio_seek_serial(void) { return seeks; }
void audio_seek(double sec) {
    if (cur < 0) return;
    seeks++;
    if (sec < 0) sec = 0;
    ma_uint64 f = (ma_uint64)(sec * audio_rate());
    if (length && f >= length) f = length - 1;
    ma_spinlock_lock(&lk);
    if (ma_decoder_seek_to_pcm_frame(&decs[cur], f) == MA_SUCCESS) cursor = f;
    ended = 0;
    ma_spinlock_unlock(&lk);
}
void audio_set_volume(int v) { float x = v / 100.f; gain = x * x; }
void audio_set_balance(float b) { bal = b; }
void audio_samples(float *out, int n) {
    unsigned w = rw;
    for (int i = 0; i < n; i++) out[i] = playing ? ring[(w - n + i) & (RING - 1)] : 0;
}
