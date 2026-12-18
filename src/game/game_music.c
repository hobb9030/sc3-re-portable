/* The music engine: see game_music.h.
 *
 * PORT-ONLY.  The sequencer (game_music_seq.c) and the driver
 * (game_music_mdi.c) are the original's; what is ours is here: the clock that
 * runs the 120 Hz service from the mixer's samples, the chip and the filter
 * that takes its 49 716 Hz down to the mixer, the pull voice, the trigger queue
 * and the register log.
 */
#include "game_music.h"

#include "game_music_mdi.h"
#include "game_music_seq.h"

#include "game_audio_bank.h"
#include "game_files.h"

#include "sc3/sc3_mixer.h"
#include "sc3/sc3_path.h"
#include "sc3/sc3_selftest.h"

#include "opl3.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* --- the downsampling filter ------------------------------------------------
 * A windowed sinc (Blackman), RS_TAPS taps, RS_PHASES fractional positions,
 * Q14 coefficients with every phase summing to exactly 1.0 (no DC change).
 * The cut-off is 0.47 of the output rate: at 22 050 flat to 10 kHz (-0.15 dB),
 * -3 dB at 10.3 kHz and -75 dB from 11 025 Hz on, so the chip's band above the
 * mixer's Nyquist does not fold back.  (64 taps at 0.43 were -2.6 dB at 9 kHz
 * and -12 dB at 10 kHz: the top of a band the DOS card did play, lost to the
 * filter's slope rather than to the rate.)  The chip's own band above 11 kHz
 * the 22 050 Hz device cannot carry at all - KNOWN-ISSUES, "less authentic". */
#define RS_TAPS        256
#define RS_PHASES      128
#define RS_PHASE_SHIFT (32 - 7)
#define RS_CUTOFF      0.47
#define MUSIC_CHUNK    512              /* output frames per pull              */
#define MUSIC_TRIGGERS 16

static int16_t rs_coef[RS_PHASES][RS_TAPS];
static int32_t rs_rate;                 /* the output rate of the table       */

typedef struct music_trig {
    int seq, channel, value;
} music_trig;

static struct {
    int open;
    int render;                         /* the chip runs (not headless)       */
    mdi_driver drv;
    mss_mdi ail;
    opl3_chip chip;
    uint8_t *data[MUSIC_HANDLES];       /* each sequence's own copy           */
    music_trigger_fn trigger[MUSIC_HANDLES];
    music_trig trig_q[MUSIC_TRIGGERS];
    int trig_n;
    /* the clock */
    uint64_t native;                    /* chip samples so far                */
    uint32_t ticks;                     /* services so far                    */
    uint32_t drv_ticks;                 /* the driver's own timer (0x302)     */
    /* the filter */
    int32_t out_rate;
    uint64_t t_int;                     /* the next output sample's time, in  */
    uint32_t t_frac;                    /* chip samples (32.32)               */
    uint64_t step;                      /* chip samples per output sample     */
    int16_t win[RS_TAPS * 2];           /* the last RS_TAPS chip samples, twice */
    int win_pos;
    /* the mixer voice */
    int voice;
    int32_t quiet;                      /* silent output frames in a row     */
    int16_t pcm[MUSIC_CHUNK];
    /* the log */
    music_log_fn log;
    void *log_user;
    int reported;                       /* the driver's failure went to stderr */
    char error[200];
} me;

/* --- the log ------------------------------------------------------------------ */

static void logf_line(const char *fmt, ...)
{
    char line[160];
    va_list ap;

    if (me.log == NULL)
        return;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    me.log(me.log_user, line);
}

void music_engine_set_log(music_log_fn fn, void *user)
{
    sc3_mixer_lock();
    me.log = fn;
    me.log_user = user;
    sc3_mixer_unlock();
}

/* --- the driver's hooks --------------------------------------------------------- */

static void hook_write(void *user, uint16_t reg, uint8_t v)
{
    SC3_UNUSED(user);
    if (me.render)
        OPL3_WriteRegBuffered(&me.chip, reg, v);
}

static void hook_out(void *user, uint16_t port, uint8_t v)
{
    SC3_UNUSED(user);
    if (me.log != NULL)
        logf_line("w %03x %02x", port, v);
}

/* A 0x502 call: its messages as the driver's loop at 0x395A walks them. */
static void hook_call(void *user, uint16_t msg, uint16_t cx)
{
    uint32_t p;
    unsigned i, k;

    SC3_UNUSED(user);
    if (me.log == NULL)
        return;
    logf_line("c %04x cx=%u", msg, (unsigned)cx);
    if (msg != 0x502)
        return;
    p = me.ail.dst + 0x100u;
    for (i = 0; i < cx; i++) {
        char line[160];
        size_t n = 0;
        uint8_t st = me.drv.mem[p % SC3_X86RM_MEM_SIZE];
        unsigned len;

        if (st == 0xF0 || st == 0xF7) {
            uint32_t q = p + 1u;
            uint32_t v = 0;
            uint8_t b;

            do {
                b = me.drv.mem[q++ % SC3_X86RM_MEM_SIZE];
                v = (v << 7) | (b & 0x7Fu);
            } while (b & 0x80u);
            len = (unsigned)(q - p + v);
        } else if ((st & 0xF0u) == 0xC0u || (st & 0xF0u) == 0xD0u) {
            len = 2;
        } else {
            len = 3;
        }
        n += (size_t)snprintf(line, sizeof(line), "m");
        for (k = 0; k < len && n + 4 < sizeof(line); k++)
            n += (size_t)snprintf(line + n, sizeof(line) - n, " %02x",
                                  me.drv.mem[(p + k) % SC3_X86RM_MEM_SIZE]);
        me.log(me.log_user, line);
        p += len;
    }
}

static void hook_trigger(void *user, mss_seq *s, int channel, int value)
{
    int h = (int)(s - me.ail.seq) + 1;

    SC3_UNUSED(user);
    if (h < 1 || h > MUSIC_HANDLES || me.trigger[h - 1] == NULL)
        return;
    if (me.trig_n < MUSIC_TRIGGERS) {
        me.trig_q[me.trig_n].seq = h;
        me.trig_q[me.trig_n].channel = channel;
        me.trig_q[me.trig_n].value = value;
        me.trig_n++;
    }
}

/* --- the filter ------------------------------------------------------------------- */

static void rs_build(int32_t out_rate)
{
    const double pi = 3.14159265358979323846;
    double fc = RS_CUTOFF * (double)out_rate / (double)MUSIC_OPL_RATE;
    int p, i;

    if (fc > 0.45)
        fc = 0.45;                      /* upsampling: the chip's own band */
    for (p = 0; p < RS_PHASES; p++) {
        double c[RS_TAPS];
        double sum = 0.0;
        int total = 0;
        int centre = RS_TAPS / 2 - 1;

        for (i = 0; i < RS_TAPS; i++) {
            double x = (double)p / RS_PHASES + (RS_TAPS / 2 - 1) - i;   /* t - k */
            double u = (x + RS_TAPS / 2) / RS_TAPS;
            double h = x == 0.0 ? 2.0 * fc : sin(2.0 * pi * fc * x) / (pi * x);
            double w = 0.42 - 0.5 * cos(2.0 * pi * u) + 0.08 * cos(4.0 * pi * u);

            c[i] = h * w;
            sum += c[i];
        }
        for (i = 0; i < RS_TAPS; i++) {
            rs_coef[p][i] = (int16_t)floor(c[i] / sum * 16384.0 + 0.5);
            total += rs_coef[p][i];
        }
        rs_coef[p][centre] = (int16_t)(rs_coef[p][centre] + (16384 - total));
    }
    rs_rate = out_rate;
}

static void clock_reset(int32_t out_rate)
{
    if (out_rate <= 0)
        out_rate = SC3_MIXER_RATE;
    if (rs_rate != out_rate)
        rs_build(out_rate);
    me.out_rate = out_rate;
    me.step = ((uint64_t)MUSIC_OPL_RATE << 32) / (uint64_t)out_rate;
    /* the output clock restarts at the chip's present */
    me.t_int = me.native;
    me.t_frac = 0;
}

/* The service that is due before chip sample `n`: service k at k/120 s. */
static uint64_t tick_due(uint32_t k)
{
    return ((uint64_t)k * MUSIC_OPL_RATE + (MSS_PREF_SERVICE_RATE - 1)) / MSS_PREF_SERVICE_RATE;
}

static void engine_tick(void)
{
    if (me.log != NULL)
        logf_line("t %u", (unsigned)me.ticks);
    mss_mdi_service(&me.ail);
    me.ticks++;
    /* a driver the interpreter could not run (an instruction outside its set,
     * a runaway): it is dead from here on, the music stops, the game goes on */
    if (me.drv.failed && !me.reported) {
        me.reported = 1;
        snprintf(me.error, sizeof(me.error), "%s", me.drv.error);
        fprintf(stderr, "music: the driver stopped: %s\n", me.drv.error);
    }
}

/* One chip sample, the services that are due first. */
static void native_sample(void)
{
    int16_t s = 0;

    /* AIL's timer interrupt services its timers by handle: the driver's own
     * (registered by AIL_install_driver) before the sequencer's */
    if (me.drv.timer_hz > 0)
        while (((uint64_t)me.drv_ticks * MUSIC_OPL_RATE + (uint64_t)me.drv.timer_hz - 1u)
                   / (uint64_t)me.drv.timer_hz <= me.native) {
            mdi_call(&me.drv, 0x302, NULL, NULL);
            me.drv_ticks++;
        }
    while (tick_due(me.ticks) <= me.native)
        engine_tick();
    if (me.render) {
        int16_t lr[2];

        OPL3_Generate(&me.chip, lr);
        s = (int16_t)(((int32_t)lr[0] + lr[1]) / 2);
    }
    me.native++;
    me.win[me.win_pos] = s;
    me.win[me.win_pos + RS_TAPS] = s;
    me.win_pos = (me.win_pos + 1) % RS_TAPS;
}

static int16_t output_sample(void)
{
    uint64_t need = me.t_int + RS_TAPS / 2 + 1;
    const int16_t *w;
    const int16_t *c;
    int32_t acc = 0;
    uint64_t f;
    int i;

    while (me.native < need)
        native_sample();
    f = (uint64_t)me.t_frac + (me.step & 0xFFFFFFFFu);
    me.t_int += (me.step >> 32) + (f >> 32);
    if (!me.render) {
        me.t_frac = (uint32_t)f;
        return 0;
    }
    w = &me.win[me.win_pos];                    /* oldest .. newest */
    c = rs_coef[me.t_frac >> RS_PHASE_SHIFT];
    for (i = 0; i < RS_TAPS; i++)
        acc += (int32_t)c[i] * w[i];
    me.t_frac = (uint32_t)f;
    acc = (acc + 8192) >> 14;
    return (int16_t)SC3_CLAMP(acc, -32768, 32767);
}

static int any_playing(void)
{
    int i;

    for (i = 0; i < MSS_PREF_SEQUENCES; i++)
        if (me.ail.seq[i].status == MSS_SEQ_PLAYING)
            return 1;
    return 0;
}

/* The mixer's pull voice (under the mixer lock).  It ends - and frees the
 * voice - one second after the last sequence stopped and the chip fell
 * silent; the next start makes a new one. */
static int music_pull(void *user, const void **pcm, uint32_t *frames, int *bits)
{
    int i;

    SC3_UNUSED(user);
    if (!me.open)
        return 0;
    if (!any_playing() && me.quiet >= me.out_rate) {
        me.voice = 0;
        return 0;
    }
    for (i = 0; i < MUSIC_CHUNK; i++) {
        int16_t v = output_sample();

        me.pcm[i] = v;
        if (v > 1 || v < -1)
            me.quiet = 0;
        else if (me.quiet < 0x40000000)
            me.quiet++;
    }
    *pcm = me.pcm;
    *frames = MUSIC_CHUNK;
    *bits = 16;
    return 1;
}

/* A voice for the music, when a sequence starts and there is none (or the one
 * it had was taken away: every voice busy at the start, a stop of all). */
static void ensure_voice(void)
{
    if (!sc3_mixer_is_open())
        return;
    if (me.voice != 0 && sc3_mixer_playing(me.voice))
        return;
    clock_reset(sc3_mixer_rate());
    me.quiet = 0;
    me.voice = sc3_mixer_play_pull(music_pull, NULL, 16, sc3_mixer_rate(), 0x7F, 64, NULL, NULL);
}

/* --- open and close ------------------------------------------------------------------ */

/* Under the lock: a fresh engine on `driver` (NULL: MDI.INI's). */
static int engine_open(const char *game_dir, const char *driver, int render)
{
    music_log_fn log = me.log;
    void *log_user = me.log_user;

    memset(&me, 0, sizeof(me));
    me.log = log;
    me.log_user = log_user;
    me.render = render;
    OPL3_Reset(&me.chip, MUSIC_OPL_RATE);
    clock_reset(SC3_MIXER_RATE);
    me.drv.on_write = hook_write;
    me.drv.on_out = hook_out;
    me.drv.on_call = hook_call;
    me.drv.user = NULL;
    if (mdi_open(&me.drv, game_dir, driver) != 0) {
        snprintf(me.error, sizeof(me.error), "%s", me.drv.error);
        return -1;
    }
    if (mss_mdi_install(&me.ail, &me.drv) != 0) {
        snprintf(me.error, sizeof(me.error), "%s: %s", me.drv.name,
                 me.drv.failed ? me.drv.error : me.ail.error);
        mdi_close(&me.drv);
        return -1;
    }
    me.ail.on_trigger = hook_trigger;
    me.open = 1;
    return 0;
}

int music_engine_open(const char *game_dir, int render, char *err, size_t errcap)
{
    return music_engine_open_driver(game_dir, NULL, render, err, errcap);
}

int music_engine_open_driver(const char *game_dir, const char *driver, int render, char *err,
                             size_t errcap)
{
    int rc;

    music_engine_close();
    sc3_mixer_lock();
    rc = engine_open(game_dir, driver, render);
    sc3_mixer_unlock();
    if (rc != 0 && err != NULL && errcap > 0)
        snprintf(err, errcap, "music: %s", me.error);
    return rc;
}

void music_engine_close(void)
{
    int i, voice;

    sc3_mixer_lock();
    voice = me.voice;
    if (me.open) {
        music_log_fn log = me.log;

        me.log = NULL;                  /* the teardown is not part of a log */
        mss_mdi_uninstall(&me.ail);
        mdi_close(&me.drv);
        me.log = log;
    }
    for (i = 0; i < MUSIC_HANDLES; i++) {
        free(me.data[i]);
        me.data[i] = NULL;
        me.trigger[i] = NULL;
    }
    me.open = 0;
    me.voice = 0;
    me.trig_n = 0;
    sc3_mixer_unlock();
    if (voice != 0)
        sc3_mixer_stop(voice);
}

int music_engine_is_open(void)
{
    return me.open;
}

const char *music_engine_driver(void)
{
    return me.open ? me.drv.name : "";
}

const char *music_engine_error(void)
{
    return me.error;
}

/* --- the AIL surface ---------------------------------------------------------------------- */

static mss_seq *seq_of(int h)
{
    mss_seq *s;

    if (!me.open || h < 1 || h > MUSIC_HANDLES)
        return NULL;
    s = &me.ail.seq[h - 1];
    return s->status == MSS_SEQ_FREE ? NULL : s;
}

void music_poll(void)
{
    music_trig q[MUSIC_TRIGGERS];
    music_trigger_fn fn[MUSIC_TRIGGERS];
    int n, i;

    sc3_mixer_lock();
    n = me.trig_n;
    for (i = 0; i < n; i++) {
        q[i] = me.trig_q[i];
        fn[i] = me.trigger[q[i].seq - 1];
    }
    me.trig_n = 0;
    sc3_mixer_unlock();
    for (i = 0; i < n; i++)
        if (fn[i] != NULL)
            fn[i](q[i].seq, q[i].channel, q[i].value);
}

int music_seq_allocate(void)
{
    mss_seq *s;
    int h = 0;

    sc3_mixer_lock();
    if (me.open && (s = mss_alloc_sequence(&me.ail)) != NULL) {
        h = (int)(s - me.ail.seq) + 1;
        me.trigger[h - 1] = NULL;
    }
    sc3_mixer_unlock();
    music_poll();
    return h;
}

/* AIL_init_sequence takes no length: the FORM (or CAT) header carries it.
 * The engine keeps its own copy, so the game may free its block at will. */
int music_seq_init(int h, const void *data, int track)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t size;
    uint8_t *copy;
    uint8_t *old = NULL;
    mss_seq *s;
    int r = 0;

    if (p == NULL || (memcmp(p, "FORM", 4) != 0 && memcmp(p, "CAT ", 4) != 0))
        return 0;
    size = (((uint32_t)p[4] << 24) | ((uint32_t)p[5] << 16) | ((uint32_t)p[6] << 8) | p[7]) + 8u;
    if (size > 0x1000000u)
        return 0;
    copy = (uint8_t *)malloc(size);
    if (copy == NULL)
        return 0;
    memcpy(copy, p, size);
    sc3_mixer_lock();
    s = seq_of(h);
    if (s != NULL) {
        old = me.data[h - 1];
        me.data[h - 1] = copy;
        copy = NULL;
        r = mss_init_sequence(s, me.data[h - 1], size, track);
    }
    sc3_mixer_unlock();
    free(old);
    free(copy);
    music_poll();
    return r;
}

int music_seq_set_loop_count(int h, int count)
{
    mss_seq *s;

    sc3_mixer_lock();
    s = seq_of(h);
    mss_set_loop_count(s, count);
    sc3_mixer_unlock();
    return s != NULL;
}

int music_seq_start(int h)
{
    mss_seq *s;

    sc3_mixer_lock();
    s = seq_of(h);
    if (s != NULL) {
        mss_start_sequence(s);
        ensure_voice();
    }
    sc3_mixer_unlock();
    music_poll();
    return s != NULL;
}

int music_seq_stop(int h)
{
    mss_seq *s;

    sc3_mixer_lock();
    s = seq_of(h);
    mss_stop_sequence(s);
    sc3_mixer_unlock();
    music_poll();
    return s != NULL;
}

int music_seq_release(int h)
{
    mss_seq *s;
    uint8_t *old = NULL;

    sc3_mixer_lock();
    s = seq_of(h);
    if (s != NULL) {
        mss_release_sequence(s);
        s->data = NULL;
        s->size = 0;
        old = me.data[h - 1];
        me.data[h - 1] = NULL;
        me.trigger[h - 1] = NULL;
    }
    sc3_mixer_unlock();
    free(old);
    music_poll();
    return s != NULL;
}

int music_seq_status(int h)
{
    int st;

    sc3_mixer_lock();
    st = me.open && h >= 1 && h <= MUSIC_HANDLES ? mss_sequence_status(&me.ail.seq[h - 1]) : 0;
    if (st == MSS_SEQ_PLAYING)
        ensure_voice();             /* the game asks every frame it cares */
    sc3_mixer_unlock();
    music_poll();
    return st;
}

int music_seq_set_volume(int h, int volume, int ms)
{
    mss_seq *s;

    sc3_mixer_lock();
    s = seq_of(h);
    mss_set_volume(s, volume, ms);
    sc3_mixer_unlock();
    return s != NULL;
}

int music_set_master_volume(int volume)
{
    sc3_mixer_lock();
    if (me.open)
        mss_set_master_volume(&me.ail, volume);
    sc3_mixer_unlock();
    return volume;
}

music_trigger_fn music_seq_register_trigger(int h, music_trigger_fn fn)
{
    music_trigger_fn old = NULL;
    mss_seq *s;

    sc3_mixer_lock();
    s = seq_of(h);
    if (s != NULL) {
        old = me.trigger[h - 1];
        me.trigger[h - 1] = fn;
        mss_register_trigger(s, fn != NULL);
    }
    sc3_mixer_unlock();
    return old;
}

/* --- tests and tools ------------------------------------------------------------------------ */

void music_engine_tick(void)
{
    sc3_mixer_lock();
    if (me.open)
        engine_tick();
    sc3_mixer_unlock();
}

uint32_t music_engine_ticks(void)
{
    return me.ticks;
}

int music_engine_render(int16_t *out, int frames, int32_t rate)
{
    int i;

    sc3_mixer_lock();
    if (!me.open) {
        sc3_mixer_unlock();
        return 0;
    }
    if (rate != me.out_rate)
        clock_reset(rate);
    for (i = 0; i < frames; i++)
        out[i] = output_sample();
    sc3_mixer_unlock();
    music_poll();
    return frames;
}

/* --- --music-regs ----------------------------------------------------------------------------- */

static void file_log(void *user, const char *line)
{
    fputs(line, (FILE *)user);
    fputc('\n', (FILE *)user);
}

typedef struct regs_event {
    int tick;
    int kind;                           /* 0 fade, 1 master, 2 stop */
    int v, ms;
} regs_event;

int music_regs_main(int argc, char **argv)
{
    const char *out_path = NULL;
    const char *gdir = NULL;
    const char *exe = NULL;
    const char *xmi = NULL;
    const char *driver = NULL;
    double seconds = 10.0;
    int seq = -1;
    int loops = 0;
    regs_event ev[32];
    int nev = 0;
    char gbuf[SC3_PATH_MAX];
    char found[SC3_PATH_MAX];
    char err[256];
    uint8_t *data = NULL;
    uint32_t size = 0;
    FILE *f;
    int i, t, h, ticks, rc = 1;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--music-regs") == 0 && i + 2 < argc) {
            seq = (int)strtol(argv[i + 1], NULL, 0);
            out_path = argv[i + 2];
            i += 2;
        } else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) {
            seconds = atof(argv[++i]);
        } else if (strcmp(argv[i], "--game-dir") == 0 && i + 1 < argc) {
            gdir = argv[++i];
        } else if (strcmp(argv[i], "--exe") == 0 && i + 1 < argc) {
            exe = argv[++i];
        } else if (strcmp(argv[i], "--music-xmi") == 0 && i + 1 < argc) {
            xmi = argv[++i];
        } else if (strcmp(argv[i], "--music-driver") == 0 && i + 1 < argc) {
            driver = argv[++i];
        } else if (strcmp(argv[i], "--music-loops") == 0 && i + 1 < argc) {
            loops = atoi(argv[++i]);
        } else if ((strcmp(argv[i], "--music-fade") == 0 || strcmp(argv[i], "--music-master") == 0
                    || strcmp(argv[i], "--music-stop") == 0) && i + 1 < argc && nev < 32) {
            regs_event *e = &ev[nev++];
            const char *a = argv[i + 1];

            memset(e, 0, sizeof(*e));
            e->kind = argv[i][8] == 'f' ? 0 : (argv[i][8] == 'm' ? 1 : 2);
            if (sscanf(a, "%i:%i:%i", &e->tick, &e->v, &e->ms) < 1)
                nev--;
            i++;
        }
    }
    if (seq < 0 || out_path == NULL) {
        fprintf(stderr, "usage: --music-regs SEQ OUT.txt [--seconds S] [--game-dir DIR]\n");
        return 2;
    }
    if (gdir == NULL) {
        if (exe != NULL || sc3_selftest_find_exe(NULL, found, sizeof(found))) {
            sc3_path_dirname(exe != NULL ? exe : found, gbuf, sizeof(gbuf));
            gdir = gbuf;
        } else {
            fprintf(stderr, "music-regs: no game directory (--game-dir)\n");
            return 2;
        }
    }
    if (xmi != NULL) {
        size_t n = 0;

        if (sc3_file_read_all(xmi, &data, &n, err, sizeof(err)) != 0) {
            fprintf(stderr, "music-regs: %s\n", err);
            return 1;
        }
        size = (uint32_t)n;
    } else {
        sc3_music_bank mb;
        int fh;

        game_files_set_game_dir(gdir);
        fh = game_files_open_path("GM.XMI", "rb");
        if (fh == 0 || music_bank_open(&mb, fh) != 0) {
            fprintf(stderr, "music-regs: no GM.XMI in %s\n", gdir);
            if (fh != 0)
                file_close(fh);
            return 1;
        }
        if (music_bank_sequence(&mb, seq, &data, &size) != 0)
            data = NULL;
        music_bank_close(&mb);
        file_close(fh);
        if (data == NULL) {
            fprintf(stderr, "music-regs: no sequence %d\n", seq);
            return 1;
        }
    }
    f = fopen(out_path, "w");
    if (f == NULL) {
        free(data);
        fprintf(stderr, "music-regs: cannot write %s\n", out_path);
        return 1;
    }
    ticks = (int)(seconds * MSS_PREF_SERVICE_RATE);
    fprintf(f, "# sc3 music log v1 seq=%d ticks=%d\n", seq, ticks);
    music_engine_set_log(file_log, f);
    music_engine_close();
    sc3_mixer_lock();
    i = engine_open(gdir, driver, 0);
    sc3_mixer_unlock();
    if (i != 0) {
        fprintf(stderr, "music-regs: %s\n", me.error);
        goto done;
    }
    fprintf(f, "d %s\n", music_engine_driver());
    fprintf(f, "s %d\n", seq);
    h = music_seq_allocate();
    if (h == 0 || music_seq_init(h, data, 0) != 1) {
        fprintf(stderr, "music-regs: AIL_init_sequence failed: %s\n", me.ail.error);
        goto done;
    }
    music_seq_set_loop_count(h, loops);
    music_seq_start(h);
    for (t = 0; t < ticks; t++) {
        for (i = 0; i < nev; i++) {
            if (ev[i].tick != t)
                continue;
            fprintf(f, "e %s %d %d\n", ev[i].kind == 0 ? "fade" : (ev[i].kind == 1 ? "master" : "stop"),
                    ev[i].v, ev[i].ms);
            if (ev[i].kind == 0)
                music_seq_set_volume(h, ev[i].v, ev[i].ms);
            else if (ev[i].kind == 1)
                music_set_master_volume(ev[i].v);
            else
                music_seq_stop(h);
        }
        music_engine_tick();
    }
    rc = 0;
    printf("music-regs: %s, sequence %d, %d ticks -> %s\n", music_engine_driver(), seq, ticks,
           out_path);
done:
    music_engine_set_log(NULL, NULL);
    music_engine_close();
    fclose(f);
    free(data);
    return rc;
}
