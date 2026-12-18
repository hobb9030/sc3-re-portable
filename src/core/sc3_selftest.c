/* Self tests of the portable core.
 *
 * The values compared here are not "whatever this build produces": every
 * expected number is either the semantics of the original instruction sequence
 * (fixmul/fixdiv/fixsqrt/fsin/fcos), a documented constant of the retail image
 * (object bases, entry point, 19 225 fixups), or a checksum of the image that
 * Tools/rebuild/le.py produces from the same file.  A mismatch therefore means
 * a real regression in the port, not a stale test.
 */
#include "sc3/sc3_selftest.h"

#include "game_selftest.h"

#include "sc3/sc3_cfg.h"
#include "sc3/sc3_clock.h"
#include "sc3/sc3_data.h"
#include "sc3/sc3_fixed.h"
#include "sc3/sc3_font8.h"
#include "sc3/sc3_launcher.h"
#include "sc3/sc3_path.h"
#include "sc3/sc3_pvl.h"
#include "sc3/sc3_surface.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;
static int g_checks;
static int g_verbose;
static int g_skipped;

static void check(int cond, const char *fmt, ...)
{
    va_list ap;

    g_checks++;
    if (cond)
        return;
    g_failures++;
    fputs("FAIL: ", stderr);
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

#define CHECK_EQ(actual, expected, what)                                                   \
    do {                                                                                   \
        long long a_ = (long long)(actual);                                                \
        long long e_ = (long long)(expected);                                              \
        check(a_ == e_, "%s: got %lld (%#llx), expected %lld (%#llx)",                     \
              (what), a_, (unsigned long long)a_, e_, (unsigned long long)e_);             \
    } while (0)

/* PORT-ONLY: the plain form, for the checks that are not one number against
 * another (a string comparison, "was the write refused", "is there ink"). */
#define CHECK(cond, what) check((cond) != 0, "%s", (what))

/* PORT-ONLY: the test's own copy, so the block below cannot pull in a header. */
static void copy_for_test(char *dst, size_t cap, const char *src)
{
    snprintf(dst, cap, "%s", src != NULL ? src : "");
}

/* --- fixed point ---------------------------------------------------------- */
static void test_fixed(void)
{
    static const struct {
        int32_t a, b, product;
    } mul_cases[] = {
        { 0x010000, 0x010000, 0x010000 },   /* 1.0 * 1.0 = 1.0            */
        { 0x018000, 0x008000, 0x00C000 },   /* 1.5 * 0.5 = 0.75           */
        { 0x018000, 0x010000, 0x018000 },
        { -0x010000, 0x010000, -0x010000 },
        { 3, 0x008000, 2 },                 /* rounds 1.5 up to 2         */
        { 1, 0x008000, 1 },                 /* rounds 0.5 up to 1         */
        { 0x000100, 0x000100, 1 },          /* 1/256 * 1/256 rounds up    */
        { 0x7FFF0000, 0x00010000, 0x7FFF0000 },
    };
    size_t i;

    for (i = 0; i < SC3_ARRAY_LEN(mul_cases); i++)
        CHECK_EQ(sc3_fixmul(mul_cases[i].a, mul_cases[i].b), mul_cases[i].product, "fixmul");

    /* The rounding rule, checked against the formula on pseudo random inputs.
     * The original keeps only the low 32 bits of the shifted product (imul /
     * shrd / adc), so the reference truncates exactly the same way. */
    {
        uint32_t seed = 12345;
        int k;

        for (k = 0; k < 20000; k++) {
            int32_t a;
            int32_t b;
            int32_t want;

            seed = seed * 1103515245u + 12345u;
            a = (int32_t)(seed >> 2);
            seed = seed * 1103515245u + 12345u;
            b = (int32_t)(seed >> 2);
            want = (int32_t)((((int64_t)a * (int64_t)b) + 0x8000) >> 16);
            if (sc3_fixmul(a, b) != want) {
                check(0, "fixmul(%d, %d) = %d, expected %d", a, b, sc3_fixmul(a, b), want);
                break;
            }
        }
    }

    CHECK_EQ(sc3_fixdiv(0x018000, 0x010000), 0x018000, "fixdiv 1.5/1.0");
    CHECK_EQ(sc3_fixdiv(0x010000, 0x020000), 0x008000, "fixdiv 1.0/2.0");
    CHECK_EQ(sc3_fixdiv(0x010000, 0x030000), 0x5555, "fixdiv 1.0/3.0 (truncated)");
    CHECK_EQ(sc3_fixdiv(-0x010000, 0x020000), -0x008000, "fixdiv -1.0/2.0");
    CHECK_EQ(sc3_fixdiv(0x010000, 0), 0, "fixdiv by zero returns 0");

    /* The bitwise root of the original has exactly 8 fractional bits: its
     * result is always 256 * isqrt(s), which is the invariant to test. */
    {
        uint32_t seed = 99991;
        int k;

        for (k = 0; k < 20000; k++) {
            int32_t s;

            seed = seed * 1103515245u + 12345u;
            s = (int32_t)(seed >> 1);              /* 0 .. 2^31-1 */
            if (sc3_fixsqrt(s) != (int32_t)(256u * sc3_isqrt32((uint32_t)s))) {
                check(0, "fixsqrt(%#x) = %#x, expected %#x", (unsigned)s,
                      (unsigned)sc3_fixsqrt(s), 256u * sc3_isqrt32((uint32_t)s));
                break;
            }
        }
    }
    CHECK_EQ(sc3_fixsqrt(0x010000), 0x010000, "fixsqrt 1.0");
    CHECK_EQ(sc3_fixsqrt(0x040000), 0x020000, "fixsqrt 4.0");
    CHECK_EQ(sc3_fixsqrt(0x090000), 0x030000, "fixsqrt 9.0");
    CHECK_EQ(sc3_fixsqrt(0), 0, "fixsqrt 0");
    CHECK_EQ(sc3_isqrt32(0), 0, "isqrt 0");
    CHECK_EQ(sc3_isqrt32(1), 1, "isqrt 1");
    CHECK_EQ(sc3_isqrt32(0xFFFFFFFFu), 65535, "isqrt 2^32-1");
    CHECK_EQ(sc3_isqrt32(1000000), 1000, "isqrt 10^6");

    /* fsin/fcos are the game's table lookup: fcos(a) == fsin(a + 0x40). */
    {
        int32_t table[256];
        int a;

        sc3_fixed_build_sin_table(table);
        CHECK_EQ(table[0], 0, "sin_table[0]");
        CHECK_EQ(table[64], 0x010000, "sin_table[64] = 1.0");
        for (a = 0; a < 256; a++) {
            if (sc3_fcos(table, (uint16_t)a) != sc3_fsin(table, (uint16_t)(a + 0x40)))
                check(0, "fcos(%d) != fsin(%d + 0x40)", a, a);
            if (sc3_fsin(table, (uint16_t)(a + 512)) != sc3_fsin(table, (uint16_t)a))
                check(0, "fsin does not mask the angle to 8 bits");
        }
    }
}

/* --- surfaces and palettes ------------------------------------------------ */
static void test_surface(void)
{
    sc3_surface s;
    sc3_surface small;
    sc3_palette pal;
    sc3_palette faded;

    CHECK_EQ(sc3_surface_create(&s, 640, 480), 0, "surface create");
    CHECK_EQ(s.pitch, 640, "surface pitch");
    sc3_surface_fill(&s, 7);
    CHECK_EQ(sc3_surface_get(&s, 0, 0), 7, "fill corner");
    CHECK_EQ(sc3_surface_get(&s, 639, 479), 7, "fill corner");
    CHECK_EQ(sc3_surface_get(&s, 640, 479), -1, "get outside returns -1");

    sc3_surface_clear(&s);
    sc3_surface_rect(&s, -10, -10, 10, 10, 3);
    CHECK_EQ(sc3_surface_get(&s, 0, 0), 3, "clipped rect origin");
    CHECK_EQ(sc3_surface_get(&s, 10, 10), 3, "clipped rect far corner");
    CHECK_EQ(sc3_surface_get(&s, 11, 10), 0, "clipped rect right edge");
    CHECK_EQ(sc3_surface_get(&s, 10, 11), 0, "clipped rect bottom edge");

    CHECK_EQ(sc3_surface_create(&small, 4, 3), 0, "small create");
    sc3_surface_fill(&small, 9);
    sc3_surface_clear(&s);
    sc3_surface_blit(&s, 630, 470, &small, 0, 0, 4, 3);      /* clipped right/bottom */
    CHECK_EQ(sc3_surface_get(&s, 633, 472), 9, "blit clipped inside");
    CHECK_EQ(sc3_surface_get(&s, 632, 471), 9, "blit clipped inside");
    sc3_surface_clear(&s);
    sc3_surface_blit(&s, -2, -1, &small, 0, 0, 4, 3);        /* clipped left/top    */
    CHECK_EQ(sc3_surface_get(&s, 0, 0), 9, "blit clipped origin");
    CHECK_EQ(sc3_surface_get(&s, 1, 1), 9, "blit clipped origin+1");
    CHECK_EQ(sc3_surface_get(&s, 2, 1), 0, "blit clipped end");

    sc3_palette_grey(&pal);
    CHECK_EQ(pal.rgb[0][0], 0, "grey palette 0");
    CHECK_EQ(pal.rgb[255][0], SC3_PAL_MAX, "grey palette 255");
    CHECK_EQ(sc3_pal_to8(0), 0, "pal_to8 0");
    CHECK_EQ(sc3_pal_to8(SC3_PAL_MAX), 255, "pal_to8 63");
    sc3_palette_fade(&faded, &pal, 1, 2);
    CHECK_EQ(faded.rgb[255][0], SC3_PAL_MAX / 2, "fade half");

    sc3_surface_destroy(&small);
    sc3_surface_destroy(&s);
}

/* --- clock ---------------------------------------------------------------- */
/* PORT-ONLY: a backend with a clock of its own (the win32/sdl3 window registers
 * `ticks_ms`) keeps the game's clock running without a pump - the original's PIT
 * counts on its own too.  This is what ends a battle frame's busy wait
 * (`../src/mframe.c`: `while (get_ticks() < NEXT_FRAME());`) in a window run,
 * where the round's loop never calls `ui_get_event`; the headless backend and
 * every test install no source and drive time with `sc3_clock_update`. */
static uint32_t clock_source_value;

static uint32_t clock_source_fn(void)
{
    return clock_source_value;
}

static void test_clock_source(void)
{
    sc3_clock_reset(5000);
    sc3_clock_update(5000);
    sc3_clock_set_source(clock_source_fn);
    clock_source_value = 5000;
    CHECK_EQ(sc3_clock_ms(), 0, "a sourced clock starts at its base");
    clock_source_value = 5040;
    CHECK_EQ(sc3_clock_ms(), 40, "and follows the backend with no update at all");
    CHECK_EQ(sc3_ticks(), 4, "its 100 Hz ticks follow too");
    sc3_clock_set_source(NULL);
    CHECK_EQ(sc3_clock_ms(), 0, "without a source the last update is the time again");
    sc3_clock_update(5060);
    CHECK_EQ(sc3_clock_ms(), 60, "and sc3_clock_update drives it once more");
    sc3_clock_reset(0);
}

static void test_clock(void)
{
    sc3_clock_reset(1000);

    sc3_clock_update(1000);
    CHECK_EQ(sc3_ticks(), 0, "ticks at start");
    sc3_clock_update(1010);
    CHECK_EQ(sc3_ticks(), 1, "ticks after 10 ms");
    sc3_clock_update(1500);
    CHECK_EQ(sc3_ticks(), 50, "ticks after 500 ms");
    CHECK_EQ(sc3_clock_ms(), 500, "clock_ms");

    sc3_clock_reset(2000);
    CHECK_EQ(sc3_frame_due(2000), 0, "frame not due at t0");
    CHECK_EQ(sc3_frame_due(2039), 0, "frame not due before 40 ms");
    CHECK_EQ(sc3_frame_due(2040), 1, "frame due at 40 ms");
    CHECK_EQ(sc3_frame_due(2079), 0, "next frame not due yet");
    CHECK_EQ(sc3_frame_due(2080), 1, "next frame due at 80 ms");

    test_clock_source();
}

/* --- paths ---------------------------------------------------------------- */
static void test_path(void)
{
    char buf[SC3_PATH_MAX];

    CHECK_EQ(sc3_path_asset(buf, sizeof(buf), "D:\\", 909, "Q") , 8, "asset path length");
    check(strcmp(buf, "D:\\909.Q") == 0, "asset path: got '%s'", buf);
    sc3_path_asset(buf, sizeof(buf), "D:\\", 0x38D, "Q");
    check(strcmp(buf, "D:\\909.Q") == 0, "asset path from hex: got '%s'", buf);
    sc3_path_join(buf, sizeof(buf), "data", "SC3.EXE");
#if defined(_WIN32)
    check(strcmp(buf, "data\\SC3.EXE") == 0, "join: got '%s'", buf);
#else
    check(strcmp(buf, "data/SC3.EXE") == 0, "join: got '%s'", buf);
#endif
    sc3_path_dirname("a/b/c.txt", buf, sizeof(buf));
    check(strcmp(buf, "a/b/") == 0 || strcmp(buf, "a/b") == 0, "dirname: got '%s'", buf);
    CHECK_EQ(sc3_file_exists("this/file/does/not/exist"), 0, "file_exists on a missing file");
}

/* --- the data layer: SC3.EXE ---------------------------------------------- */
static uint64_t fnv1a64(const uint8_t *data, size_t size)
{
    uint64_t h = 1469598103934665603ull;
    size_t i;

    for (i = 0; i < size; i++)
        h = (h ^ (uint64_t)data[i]) * 1099511628211ull;
    return h;
}

static void test_data(const char *hint)
{
    char path[SC3_PATH_MAX];
    char err[256];
    sc3_data data;

    err[0] = '\0';
    if (!sc3_selftest_find_exe(hint, path, sizeof(path))) {
        g_skipped = 1;
        if (g_verbose)
            printf("data layer: SKIPPED (no SC3.EXE found; set SC3_ROOT or pass --exe)\n");
        return;
    }
    if (g_verbose)
        printf("data layer: using %s\n", path);

    if (sc3_data_open(&data, path, err, sizeof(err)) != 0) {
        check(0, "sc3_data_open(%s): %s", path, err);
        return;
    }

    /* The retail layout, as Tools/rebuild/le.py reads it. */
    CHECK_EQ(data.le.object_count, 2, "object count");
    CHECK_EQ(data.code_base, 0x10000u, "code object base");
    CHECK_EQ(data.blob_base, 0xA0000u, "data object base");
    CHECK_EQ(data.code_size, 0x81935u, "code object size");
    CHECK_EQ(data.blob_size, 0x7DAB0u, "data object size");
    CHECK_EQ(data.le.entry_va, 0x66A8Cu, "entry point (_entry)");
    CHECK_EQ(data.le.page_size, 0x1000u, "page size");
    CHECK_EQ(data.le.page_count, 194u, "page count");
    /* 19 224 offset32 fixups plus one 16-bit selector. */
    CHECK_EQ(data.le.fixup_count, 19225u, "applied fixups");
    CHECK_EQ(data.le.fixup_bad, 0u, "fixups that ran out of bounds");
    CHECK_EQ(data.le.fixup_skipped, 0u, "fixup records skipped");

    /* Both relocated objects must be byte identical to what the Python loader
     * (Tools/rebuild/le.py) produces from the same file. */
    {
        size_t n1 = (data.le.objects[0].stored > data.le.objects[0].vsize)
                        ? (size_t)data.le.objects[0].stored
                        : (size_t)data.le.objects[0].vsize;
        size_t n2 = (data.le.objects[1].stored > data.le.objects[1].vsize)
                        ? (size_t)data.le.objects[1].stored
                        : (size_t)data.le.objects[1].vsize;
        uint64_t h1 = fnv1a64(data.le.objects[0].mem, n1);
        uint64_t h2 = fnv1a64(data.le.objects[1].mem, n2);

        check(h1 == 0xE9F1DEB50AF23203ull, "code object checksum: got %016llx, expected %016llx",
              (unsigned long long)h1, (unsigned long long)0xE9F1DEB50AF23203ull);
        check(h2 == 0x4942C8A61DEABC44ull, "data object checksum: got %016llx, expected %016llx",
              (unsigned long long)h2, (unsigned long long)0x4942C8A61DEABC44ull);
    }

    /* Every game global must resolve by address - that is the whole point of
     * loading the data object. */
    check(sc3_data_at(&data, 0xA0000u) != NULL, "data at the object base");
    check(sc3_data_at(&data, 0xDF930u) != NULL, "data at _edata");
    check(sc3_data_at(&data, 0x11CAA8u) != NULL, "data at _end");
    check(sc3_data_at(&data, 0x10000u) == NULL, "code address is not data");
    check(sc3_data_at(&data, 0x200000u) == NULL, "address past the image");
    check(sc3_data_at(&data, 0xA0000u + data.blob_size) == NULL, "address at the object end");
    check(sc3_data_at_n(&data, 0xDF930u, 8) != NULL, "bounded access inside _DATA");
    check(sc3_data_at_n(&data, 0xA0000u + data.blob_size - 4, 4) != NULL,
          "bounded access to the last 4 bytes");
    check(sc3_data_at_n(&data, 0xA0000u + data.blob_size - 4, 8) == NULL,
          "bounded access across the object end");

    sc3_data_close(&data);
}

/* --- locating the game ---------------------------------------------------- */
int sc3_selftest_find_exe(const char *hint_dir, char *out, size_t cap)
{
    static const char *names[] = {
        "sc3_game/SC3.EXE",
        "sc3_game/SC3.exe",
        "DOSBox-X/sc3_run/SC3.EXE",
        "SC3.EXE"
    };
    const char *root;
    int depth;
    size_t n;

    if (hint_dir != NULL && hint_dir[0] != '\0') {
        char candidate[SC3_PATH_MAX];

        if (sc3_file_exists(hint_dir)) {
            snprintf(out, cap, "%s", hint_dir);
            return 1;
        }
        if (sc3_path_join(candidate, sizeof(candidate), hint_dir, "SC3.EXE") >= 0 &&
            sc3_file_exists(candidate)) {
            snprintf(out, cap, "%s", candidate);
            return 1;
        }
    }

    root = getenv("SC3_ROOT");
    if (root != NULL && root[0] != '\0') {
        char candidate[SC3_PATH_MAX];

        if (sc3_path_join(candidate, sizeof(candidate), root, "sc3_game/SC3.EXE") >= 0 &&
            sc3_file_exists(candidate)) {
            snprintf(out, cap, "%s", candidate);
            return 1;
        }
    }

    /* Walk up from the working directory: the tests run inside build/, several
     * levels below the repository root. */
    for (depth = 0; depth < 6; depth++) {
        for (n = 0; n < SC3_ARRAY_LEN(names); n++) {
            char candidate[SC3_PATH_MAX];
            int i;

            candidate[0] = '\0';
            for (i = 0; i <= depth; i++) {
                if (i > 0 && sc3_path_join(candidate, sizeof(candidate), candidate, "..") < 0)
                    break;
            }
            if (strlen(candidate) + strlen(names[n]) + 2 >= sizeof(candidate))
                continue;
            if (sc3_path_join(candidate, sizeof(candidate), candidate, names[n]) < 0)
                continue;
            if (sc3_file_exists(candidate)) {
                snprintf(out, cap, "%s", candidate);
                return 1;
            }
        }
    }
    return 0;
}

/* --- locating the game's CD data ----------------------------------------- */
int sc3_selftest_find_pic(const char *hint_dir, char *out, size_t cap)
{
    static const char *const dirs[] = { "sc3_data", "DOSBox-X/sc3_run" };
    const char *name = "STAR000.PIC";
    const char *root;
    int depth, d, i;

    if (hint_dir != NULL && hint_dir[0] != '\0') {
        char candidate[SC3_PATH_MAX];

        if (sc3_path_join(candidate, sizeof(candidate), hint_dir, name) >= 0
                && sc3_file_exists(candidate)) {
            snprintf(out, cap, "%s", candidate);
            return 1;
        }
    }
    root = getenv("SC3_ROOT");
    if (root != NULL && root[0] != '\0') {
        char candidate[SC3_PATH_MAX];

        if (sc3_path_join(candidate, sizeof(candidate), root, "sc3_data") >= 0
                && sc3_path_join(candidate, sizeof(candidate), candidate, name) >= 0
                && sc3_file_exists(candidate)) {
            snprintf(out, cap, "%s", candidate);
            return 1;
        }
    }
    for (depth = 0; depth < 6; depth++) {
        for (d = 0; d < (int)(sizeof(dirs) / sizeof(dirs[0])); d++) {
            char candidate[SC3_PATH_MAX];

            /* `depth` levels up: depth 0 is the working directory itself, depth 1
             * its parent.  (The loop used to join ".." with ".." on its first
             * step, so a pack directory one level up - `..\sc3_data` from the
             * build tree - was the one level it never looked at, and every
             * picture test silently skipped.) */
            candidate[0] = '\0';
            for (i = 0; i <= depth; i++) {
                if (i > 0 && sc3_path_join(candidate, sizeof(candidate), candidate, "..") < 0)
                    break;
            }
            if (sc3_path_join(candidate, sizeof(candidate), candidate, dirs[d]) < 0)
                continue;
            if (sc3_path_join(candidate, sizeof(candidate), candidate, name) < 0)
                continue;
            if (sc3_file_exists(candidate)) {
                snprintf(out, cap, "%s", candidate);
                return 1;
            }
        }
    }
    return 0;
}

/* --- PORT-ONLY: sc3_port.cfg, the 8x8 font and the launcher ---------------
 * The promise these three make is that an installed copy finds the game again
 * on the next start, so what is pinned here is exactly that: a round trip that
 * keeps every field, a path with spaces and a trailing separator, the values
 * that are not ours (a newer file is never overwritten), the folder walk, and
 * the launcher's state machine - including the rule that Play does nothing
 * until both folders are good, and says why. */
static void test_cfg_and_launcher(void)
{
    sc3_cfg a;
    sc3_cfg b;
    sc3_cfg_check chk;
    sc3_launcher l;
    char text[4096];
    char out[SC3_PATH_MAX];
    char tmp[SC3_PATH_MAX];

    /* --- the defaults --- */
    sc3_cfg_defaults(&a);
    CHECK_EQ(a.version, SC3_CFG_VERSION, "cfg: the defaults carry the version");
    CHECK_EQ(a.scale, 1, "cfg: the default window scale is 1");
    CHECK(strcmp(a.backend, "auto") == 0, "cfg: the default backend is auto");
    CHECK(strcmp(a.path, SC3_CFG_NAME) == 0, "cfg: the default file name");

    /* --- the round trip: what is written is what is read back --- */
    snprintf(a.game_dir, sizeof(a.game_dir), "G:\\My Games\\SC3\\sc3_game");
    snprintf(a.data_dir, sizeof(a.data_dir), "G:\\My Games\\SC3\\sc3_data\\");
    snprintf(a.root, sizeof(a.root), "G:\\My Games\\SC3");
    a.scale = 2;
    a.skip_intro = 1;
    a.audio_muted = 1;
    CHECK(sc3_cfg_format(&a, text, sizeof(text)) > 0, "cfg: the writer produces text");
    memset(&b, 0, sizeof(b));
    CHECK_EQ(sc3_cfg_parse(&b, text), 0, "cfg: the writer's own text parses");
    CHECK(strcmp(b.game_dir, a.game_dir) == 0, "cfg: game_dir survives the round trip");
    CHECK(strcmp(b.root, a.root) == 0, "cfg: the picked root survives");
    /* the trailing separator is dropped, the rest of the path is untouched */
    CHECK(strcmp(b.data_dir, "G:\\My Games\\SC3\\sc3_data") == 0,
          "cfg: a trailing separator is dropped and spaces are kept");
    CHECK_EQ(b.scale, 2, "cfg: the scale survives");
    CHECK_EQ(b.skip_intro, 1, "cfg: skip_intro survives");
    CHECK_EQ(b.audio_muted, 1, "cfg: audio=muted survives");
    CHECK_EQ(b.version, SC3_CFG_VERSION, "cfg: the version survives");

    /* --- what the parser refuses to invent --- */
    CHECK_EQ(sc3_cfg_parse(&b, "scale=9\n"), 0, "cfg: a value that is out of range still parses");
    CHECK_EQ(b.scale, SC3_CFG_SCALE_MAX, "cfg: and is clamped to the maximum");
    CHECK_EQ(sc3_cfg_parse(&b, "scale=0\n"), 0, "cfg: zero parses");
    CHECK_EQ(b.scale, SC3_CFG_SCALE_MIN, "cfg: and is clamped to the minimum");
    CHECK_EQ(sc3_cfg_parse(&b, "version=1\naudio=as-is\n"), 0, "cfg: audio=as-is parses");
    CHECK_EQ(b.audio_muted, 0, "cfg: audio=as-is is not muted");
    CHECK_EQ(sc3_cfg_parse(&b, "; a comment\n\n[paths]\nunknown_key=1\n"), 0,
             "cfg: comments, sections and unknown keys are tolerated");
    CHECK_EQ(sc3_cfg_parse(&b, "nothing here\n"), -1, "cfg: text with no key is not a config");
    /* a newer file is read but never written over */
    b.version = SC3_CFG_VERSION + 1;
    snprintf(b.path, sizeof(b.path), "%s", "sc3_port_should_not_be_written.cfg");
    CHECK(sc3_cfg_save(&b) < 0, "cfg: a newer file is not overwritten");
    CHECK(!sc3_file_exists("sc3_port_should_not_be_written.cfg"),
          "cfg: ... and nothing was created");

    /* --- the paths the launcher asks about --- */
    CHECK_EQ(sc3_cfg_ascii_safe("G:\\Games\\sc3"), 1, "cfg: an ASCII path is fine");
    CHECK_EQ(sc3_cfg_ascii_safe("G:\\\xC8\xE3\xF0\xFB"), 0,
             "cfg: a path outside ASCII is reported (the file layer cannot open it)");
    CHECK_EQ(sc3_path_parent(out, sizeof(out), "C:\\a\\b"), 4, "path: parent of C:\\a\\b");
    CHECK(strcmp(out, "C:\\a") == 0, "path: parent keeps two components");
    sc3_path_parent(out, sizeof(out), "C:\\a");
    CHECK(strcmp(out, "C:\\") == 0, "path: parent of C:\\a is the root");
    sc3_path_parent(out, sizeof(out), "C:\\");
    CHECK(strcmp(out, "C:\\") == 0, "path: the root is its own parent");
    sc3_path_normalize(out, sizeof(out), "C:\\a\\\\");
    CHECK(strcmp(out, "C:\\a") == 0, "path: normalize drops trailing separators");
    sc3_path_normalize(out, sizeof(out), "C:\\");
    CHECK(strcmp(out, "C:\\") == 0, "path: normalize keeps a bare root");
    CHECK(sc3_path_exe_dir(out, sizeof(out)) > 0, "path: the executable's directory is known");
    CHECK_EQ(sc3_path_is_dir(out), 1, "path: ... and it is a directory");
    CHECK(sc3_path_drive_count() >= 1, "path: there is at least one volume");

    /* --- the 8x8 font: enough of a glyph to prove the table is intact --- */
    CHECK_EQ(sc3_font8_width("ABC"), 24, "font8: three characters are three cells");
    CHECK_EQ(sc3_font8_bit('A', 0, 2), 1, "font8: 'A' has ink in its top row");
    CHECK_EQ(sc3_font8_bit('A', 0, 0), 0, "font8: ... and none in column 0");
    CHECK_EQ(sc3_font8_bit(' ', 3, 3), 0, "font8: a space is blank");
    CHECK_EQ(sc3_font8_bit('a', 6, 2), 1, "font8: a lowercase glyph has a body");
    CHECK_EQ(sc3_font8_fit("abcdef", 20), 2, "font8: only what fits");
    snprintf(tmp, sizeof(tmp), "G:\\averylongdirectoryname\\sc3_game");
    sc3_font8_elide_path(out, sizeof(out), tmp, 8 * 14);
    CHECK(strlen(out) <= 14, "font8: an elided path fits the field");
    CHECK(strcmp(out + strlen(out) - 8, "sc3_game") == 0,
          "font8: ... and keeps the end of the path, which is what says where it points");

    /* --- the launcher's state machine --- */
    sc3_cfg_defaults(&a);
    /* A folder that is there by definition of "not being there": the probe only
     * pre-fills empty fields, and this test is about the *refusal*, so the field
     * is filled with something no machine has.  The save folder is TEMP's, so a
     * run of the suite writes nothing next to the test executable. */
    snprintf(a.game_dir, sizeof(a.game_dir), "C:\\no_such_sc3_game_folder");
    snprintf(a.data_dir, sizeof(a.data_dir), "C:\\no_such_sc3_data_folder");
    sc3_launcher_init(&l, &a);
    CHECK_EQ(l.action, -1, "launcher: nothing is chosen when it opens");
    CHECK_EQ(l.row, 0, "launcher: the cursor starts on the first row");
    CHECK_EQ(sc3_launcher_button_enabled(&l, SC3_LROW_PLAY), 0,
             "launcher: Play is refused without the folders");
    CHECK(l.note[0] != '\0', "launcher: ... and the screen says why");

    l.row = SC3_LROW_SCALE;
    sc3_launcher_key(&l, 0x4D);                     /* Right */
    CHECK_EQ(l.cfg.scale, 2, "launcher: Right raises the window scale");
    sc3_launcher_key(&l, 0x4B);                     /* Left */
    sc3_launcher_key(&l, 0x4B);                     /* Left: wraps to the maximum */
    CHECK_EQ(l.cfg.scale, SC3_CFG_SCALE_MAX, "launcher: the scale wraps");

    l.row = SC3_LROW_INTRO;
    sc3_launcher_key(&l, 0x1C);                     /* Enter */
    CHECK_EQ(l.cfg.skip_intro, 1, "launcher: Enter toggles the intro");

    l.row = SC3_LROW_PLAY;
    sc3_launcher_key(&l, 0x1C);                     /* Enter: refused */
    CHECK_EQ(l.action, -1, "launcher: Play does not start a game without data");

    l.row = SC3_LROW_GAME;
    sc3_launcher_key(&l, 0x1C);                     /* Enter: the folder browser */
    CHECK_EQ(l.browsing, 1, "launcher: Enter on a folder row opens the browser");
    CHECK(l.browse_count >= 2, "launcher: the browser always offers 'up' and 'use this'");
    sc3_launcher_key(&l, 0x01);                     /* Esc */
    CHECK_EQ(l.browsing, 0, "launcher: Esc closes the browser without a choice");

    l.row = SC3_LROW_QUIT;
    sc3_launcher_key(&l, 0x1C);
    CHECK_EQ(l.action, SC3_LAUNCHER_QUIT, "launcher: Quit answers quit");

    /* --- with the game next to the tree: the folders validate and Play works --- */
    {
        char exe[SC3_PATH_MAX];
        char pic[SC3_PATH_MAX];
        char gdir[SC3_PATH_MAX];
        char ddir[SC3_PATH_MAX];

        if (sc3_selftest_find_exe(NULL, exe, sizeof(exe))
                && sc3_selftest_find_pic(NULL, pic, sizeof(pic))) {
            sc3_cfg_defaults(&a);
            sc3_path_dirname(exe, gdir, sizeof(gdir));
            sc3_path_normalize(a.game_dir, sizeof(a.game_dir), gdir);
            sc3_path_dirname(pic, ddir, sizeof(ddir));
            sc3_path_normalize(a.data_dir, sizeof(a.data_dir), ddir);
            CHECK_EQ(sc3_cfg_validate(&a, &chk), 1, "cfg: the shipped tree validates");
            CHECK_EQ(chk.exe_ok, 1, "cfg: SC3.EXE was found");
            CHECK_EQ(chk.data_ok, 1, "cfg: STAR000.PIC was found");
            CHECK(chk.fonts > 0, "cfg: the fonts were counted");
            CHECK_EQ(chk.text_ok, 1, "cfg: SC3STR.DAT was found");
            sc3_launcher_init(&l, &a);
            CHECK_EQ(sc3_launcher_button_enabled(&l, SC3_LROW_PLAY), 1,
                     "launcher: Play is offered with a good cfg");
            l.row = SC3_LROW_PLAY;
            sc3_launcher_key(&l, 0x1C);
            CHECK_EQ(l.action, SC3_LAUNCHER_PLAY, "launcher: Play answers play");
        } else {
            printf("cfg: SKIPPED (no SC3.EXE or no STAR000.PIC next to the tree)\n");
        }
    }
}

/* --- the retail disc's packed game half (STARCON3.001) ---------------------
 * The volume is an INSTALIT container whose members are raw DEFLATE streams (the
 * measurements are in `sc3/sc3_pvl.h`).  Two halves, and the first needs no data:
 *
 *   * three streams - one fixed Huffman, one dynamic, and one that is a fixed
 *     block followed by a STORED one (the byte-alignment case) - each checked by
 *     its plaintext's CRC-32, which is what `zlib` says they decode to;
 *   * a stored block built here, so the align path is covered without a fixture;
 *   * the disc's own volume whenever SC3.EXE leads to one: all 48 members decoded,
 *     each checked against the CRC-32 its record carries (inside sc3_pvl_read).
 */
/* fixed: 20 packed bytes, the plaintext's CRC-32 is 0xB329E58A */
static const uint8_t pvl_fx_fixed[] = {
    115, 244, 244, 49, 246, 117, 241, 100, 40, 75, 45, 42, 206, 204, 207,
    83, 48, 100, 0, 0
};

/* dynamic: 56 packed bytes, the plaintext's CRC-32 is 0xBAEA1A2C */
static const uint8_t pvl_fx_dynamic[] = {
    11, 46, 73, 44, 82, 112, 206, 207, 43, 41, 202, 207, 81, 48, 182, 82,
    40, 201, 72, 85, 40, 78, 204, 5, 18, 169, 121, 37, 169, 121, 201, 169,
    58, 10, 137, 233, 137, 153, 121, 10, 137, 121, 41, 16, 150, 158, 66,
    240, 168, 158, 81, 61, 100, 234, 1, 0
};

/* mixed: 48 packed bytes, the plaintext's CRC-32 is 0x4F4784DF */
static const uint8_t pvl_fx_mixed[] = {
    114, 116, 2, 4, 40, 0, 215, 255, 3, 32, 61, 90, 119, 148, 177, 206,
    235, 8, 37, 66, 95, 124, 153, 182, 211, 240, 13, 42, 71, 100, 129, 158,
    187, 216, 245, 18, 47, 76, 105, 134, 163, 192, 221, 250, 23, 52, 81,
    110
};

static void test_pvl(void)
{
    static const struct {
        const uint8_t *packed;
        size_t size;
        uint32_t crc;
    } fixtures[] = {
        { pvl_fx_fixed, sizeof(pvl_fx_fixed), 0xB329E58Au },
        { pvl_fx_dynamic, sizeof(pvl_fx_dynamic), 0xBAEA1A2Cu },
        { pvl_fx_mixed, sizeof(pvl_fx_mixed), 0x4F4784DFu },
    };
    uint8_t out[2048];
    size_t i;

    for (i = 0; i < SC3_ARRAY_LEN(fixtures); i++) {
        long got = sc3_pvl_inflate(fixtures[i].packed, fixtures[i].size, out, sizeof(out));

        check(got > 0, "pvl fixture %d did not decode", (int)i);
        if (got > 0)
            CHECK_EQ(sc3_pvl_crc32(out, (size_t)got), fixtures[i].crc,
                     "pvl fixture: the plaintext's CRC-32");
    }

    /* A stored block: one header byte, the length and its complement, the bytes.
     * Built here rather than shipped, so the "give the pre-loaded bytes back" path
     * of the reader is exercised on something obviously correct. */
    {
        uint8_t stored[64];
        uint8_t plain[40];
        size_t k;
        long got;

        for (k = 0; k < sizeof(plain); k++)
            plain[k] = (uint8_t)(k * 29 + 3);
        stored[0] = 0x01;                       /* BFINAL = 1, BTYPE = 00 */
        stored[1] = (uint8_t)(sizeof(plain) & 0xFF);      /* LEN, little endian */
        stored[2] = (uint8_t)((sizeof(plain) >> 8) & 0xFF);
        stored[3] = (uint8_t)~stored[1];        /* ~LEN: written from the values, */
        stored[4] = (uint8_t)~stored[2];        /* not from a constant, so no C4310 */
        memcpy(stored + 5, plain, sizeof(plain));
        got = sc3_pvl_inflate(stored, 5 + sizeof(plain), out, sizeof(out));
        CHECK_EQ(got, (long)sizeof(plain), "pvl stored block: length");
        CHECK(sc3_pvl_crc32(out, sizeof(plain)) == sc3_pvl_crc32(plain, sizeof(plain)),
              "pvl stored block: the bytes");
    }

    /* A buffer one byte short must be refused, not overrun. */
    CHECK(sc3_pvl_inflate(pvl_fx_fixed, sizeof(pvl_fx_fixed), out, 17) < 0,
          "pvl: the inflater accepted a buffer that is too small");

    /* And the disc itself, when the tree sits next to one. */
    {
        char exe[SC3_PATH_MAX];
        char dir[SC3_PATH_MAX];
        char path[SC3_PATH_MAX];
        char err[256];
        sc3_pvl pvl;

        if (!sc3_selftest_find_exe(NULL, exe, sizeof(exe)))
            return;
        if (sc3_path_dirname(exe, dir, sizeof(dir)) < 0)
            return;
        if (sc3_path_resolve_ci(dir, "STARCON3.001", path, sizeof(path)) < 0) {
            if (g_verbose)
                printf("pvl: no STARCON3.001 beside %s, the volume check is skipped\n", dir);
            return;
        }
        err[0] = '\0';
        if (sc3_pvl_load(path, &pvl, err, sizeof(err)) != 0) {
            check(0, "sc3_pvl_load(%s): %s", path, err);
            return;
        }
        CHECK_EQ(pvl.count, 48, "pvl: the retail volume's member count");
        {
            int k;
            int good = 0;

            for (k = 0; k < pvl.count; k++) {
                size_t size = pvl.entries[k].size;
                uint8_t *file = (uint8_t *)malloc(size != 0 ? size : 1);

                if (file != NULL && sc3_pvl_read(&pvl, k, file, size) == 0)
                    good++;
                free(file);
            }
            CHECK_EQ(good, pvl.count, "pvl: members decoded and CRC-32 checked");
        }
        /* The numbers the retail disc is known by. */
        {
            int adlib = sc3_pvl_find(&pvl, "ADLIB.MDI");
            int exe_file = sc3_pvl_find(&pvl, "SC3.EXE");

            CHECK(adlib >= 0, "pvl: the volume has ADLIB.MDI");
            CHECK(exe_file >= 0, "pvl: the volume has SC3.EXE");
            if (adlib >= 0)
                CHECK_EQ(pvl.entries[adlib].size, 15003u, "pvl: ADLIB.MDI size");
            if (exe_file >= 0)
                CHECK_EQ(pvl.entries[exe_file].size, 1189325u, "pvl: SC3.EXE size");
        }
        sc3_pvl_close(&pvl);
        if (g_verbose)
            printf("pvl: %s, 48 members, every CRC-32 matched\n", path);
    }
}

/* --- unpacking a volume: the retail CD's one optional step ------------------
 * A container is built here rather than shipped: nine records (the reader wants a
 * run of at least eight to recognise a directory), the members are STORED deflate
 * blocks, and one name appears twice - `SAMPLE.AD` does on the retail disc.  What
 * this pins is the whole contract `DISC-INSTALL-NEXT.md` section 3 states: every member
 * lands with its recorded CRC-32, a second run writes nothing, a damaged file of
 * ours is repaired, and `LEGEND.INI` - which the game rewrites - is never restored
 * over the player's copy.
 */
static const struct {
    const char *name;
    const char *text;
} pvl_test_members[] = {
    { "ADLIB.MDI", "first member of the test container" },
    { "SC3STR.DAT", "second member, longer than the first one\n" },
    { "STAR000.FNT", "font" },
    { "LEGEND.INI", "[map]\nfilter=3\n" },
    { "SAMPLE.AD", "listed twice" },
    { "SAMPLE.AD", "listed twice" },
    { "GM.XMI", "FORM and the rest" },
    { "SC3.EXE", "MZ but not really" },
    { "SC3.ICO", "icon bytes" },
};

#define PVL_TEST_COUNT (int)(sizeof(pvl_test_members) / sizeof(pvl_test_members[0]))
#define PVL_TEST_DISTINCT 8

/* One member's block: a final STORED deflate block (BFINAL=1, BTYPE=00, LEN, ~LEN). */
static size_t pvl_test_block(uint8_t *out, const char *text)
{
    size_t n = strlen(text);

    out[0] = 0x01;
    out[1] = (uint8_t)(n & 0xFF);
    out[2] = (uint8_t)((n >> 8) & 0xFF);
    out[3] = (uint8_t)~out[1];
    out[4] = (uint8_t)~out[2];
    memcpy(out + 5, text, n);
    return n + 5;
}

/* Writes the container; returns its length, or 0 when the buffer is too small. */
static size_t pvl_test_container(uint8_t *vol, size_t cap)
{
    size_t pos = 0;
    size_t ends[PVL_TEST_COUNT];
    int i;

    for (i = 0; i < PVL_TEST_COUNT; i++) {
        size_t n = strlen(pvl_test_members[i].text);

        if (pos + n + 5 > cap)
            return 0;
        pos += pvl_test_block(vol + pos, pvl_test_members[i].text);
        ends[i] = pos;
    }
    /* the five-byte prologue the retail volume carries before its directory */
    if (pos + 5 > cap)
        return 0;
    vol[pos++] = 0x1C;
    memset(vol + pos, 0, 4);
    pos += 4;
    for (i = 0; i < PVL_TEST_COUNT; i++) {
        uint8_t *rec;
        size_t clen;
        size_t start;
        size_t name_len;

        if (pos + 59 > cap)
            return 0;
        rec = vol + pos;
        memset(rec, 0, 59);
        start = (i == 0) ? 0 : ends[i - 1];
        clen = ends[i] - start;
        rec[0] = 0x42;
        name_len = strlen(pvl_test_members[i].name);
        memcpy(rec + 1, pvl_test_members[i].name,
               name_len < 13 ? name_len : 13);
        rec[14] = 0x20;
        rec[15] = (uint8_t)(clen & 0xFF);
        rec[16] = (uint8_t)((clen >> 8) & 0xFF);
        {
            uint32_t crc = sc3_pvl_crc32((const uint8_t *)pvl_test_members[i].text,
                                         strlen(pvl_test_members[i].text));
            rec[23] = (uint8_t)(crc & 0xFF);
            rec[24] = (uint8_t)((crc >> 8) & 0xFF);
            rec[25] = (uint8_t)((crc >> 16) & 0xFF);
            rec[26] = (uint8_t)((crc >> 24) & 0xFF);
        }
        {
            size_t size = strlen(pvl_test_members[i].text);
            rec[30] = (uint8_t)(size & 0xFF);
            rec[31] = (uint8_t)((size >> 8) & 0xFF);
        }
        rec[55] = (uint8_t)(ends[i] & 0xFF);
        rec[56] = (uint8_t)((ends[i] >> 8) & 0xFF);
        rec[57] = (uint8_t)((ends[i] >> 16) & 0xFF);
        pos += 59;
    }
    return pos;
}

static void pvl_test_scratch(char *out, size_t cap)
{
    const char *tmp = getenv("TEMP");

    if (tmp == NULL || tmp[0] == '\0')
        tmp = ".";
    sc3_path_join(out, cap, tmp, "sc3_pvl_test");
    sc3_path_mkdir(out);
}

static void test_pvl_unpack(void)
{
    static uint8_t vol[64 * 1024];
    char scratch[SC3_PATH_MAX];
    char dir[SC3_PATH_MAX];
    char path[SC3_PATH_MAX];
    char vol_path[SC3_PATH_MAX];
    sc3_pvl pvl;
    sc3_pvl_unpack_report rep;
    char err[256];
    size_t len;
    int rc;
    int i;

    pvl_test_scratch(scratch, sizeof(scratch));
    if (sc3_path_join(dir, sizeof(dir), scratch, "out") < 0)
        return;
    sc3_path_mkdir(dir);
    len = pvl_test_container(vol, sizeof(vol));
    CHECK(len > 0, "pvl test: the container could be built");

    if (sc3_path_join(vol_path, sizeof(vol_path), scratch, "synth.pvl") < 0)
        return;
    err[0] = '\0';
    CHECK(sc3_file_write_all(vol_path, vol, len, err, sizeof(err)) == 0,
          "pvl test: the container could be written");
    err[0] = '\0';
    rc = sc3_pvl_load(vol_path, &pvl, err, sizeof(err));
    CHECK_EQ(rc, 0, "pvl test: the container parses");
    if (rc != 0) {
        check(0, "pvl test: %s", err);
        return;
    }
    CHECK_EQ(pvl.count, PVL_TEST_COUNT, "pvl test: the record count");

    /* The scratch folder may still hold the files of an earlier run, so this one
     * starts from nothing: "the first unpack writes every member" has to mean it. */
    for (i = 0; i < PVL_TEST_COUNT; i++) {
        if (sc3_path_join(path, sizeof(path), dir, pvl_test_members[i].name) >= 0)
            remove(path);
    }

    /* 1. the first run writes every distinct name, LEGEND.INI included */
    rc = sc3_pvl_unpack_into(&pvl, dir, &rep);
    CHECK_EQ(rc, 0, "pvl test: the first unpack");
    CHECK_EQ(rep.written, PVL_TEST_DISTINCT, "pvl test: files written");
    CHECK_EQ(rep.kept, 0, "pvl test: files kept by the first run");
    CHECK_EQ(rep.seeds, 0, "pvl test: seeds by the first run");
    CHECK_EQ(rep.failed, 0, "pvl test: files that failed");
    for (i = 0; i < PVL_TEST_COUNT; i++) {
        uint8_t *data = NULL;
        size_t size = 0;

        if (sc3_path_join(path, sizeof(path), dir, pvl_test_members[i].name) < 0)
            continue;
        err[0] = '\0';
        if (sc3_file_read_all(path, &data, &size, err, sizeof(err)) != 0) {
            check(0, "pvl test: %s was not written", pvl_test_members[i].name);
            continue;
        }
        CHECK(size == strlen(pvl_test_members[i].text)
              && sc3_pvl_crc32(data, size)
                 == sc3_pvl_crc32((const uint8_t *)pvl_test_members[i].text,
                                  strlen(pvl_test_members[i].text)),
              "pvl test: the unpacked bytes");
        free(data);
    }

    /* 2. the second run writes nothing: seven files are already right, and
     *    LEGEND.INI is now the player's file, so it is left alone */
    rc = sc3_pvl_unpack_into(&pvl, dir, &rep);
    CHECK_EQ(rc, 0, "pvl test: the second unpack");
    CHECK_EQ(rep.written, 0, "pvl test: files written by the second run");
    CHECK_EQ(rep.kept, PVL_TEST_DISTINCT - 1, "pvl test: files kept by the second run");
    CHECK_EQ(rep.seeds, 1, "pvl test: LEGEND.INI is a seed, not data");

    /* 3. the game rewrote LEGEND.INI - and the unpack must not put it back */
    if (sc3_path_join(path, sizeof(path), dir, "LEGEND.INI") >= 0) {
        static const char played[] = "[map]\nfilter=3\nplayed=1\n";

        err[0] = '\0';
        CHECK(sc3_file_write_all(path, (const uint8_t *)played, sizeof(played) - 1,
                                 err, sizeof(err)) == 0, "pvl test: rewrite LEGEND.INI");
        rc = sc3_pvl_unpack_into(&pvl, dir, &rep);
        CHECK_EQ(rc, 0, "pvl test: the unpack over a played LEGEND.INI");
        CHECK_EQ(rep.written, 0, "pvl test: nothing is written over the player's INI");
        {
            uint8_t *data = NULL;
            size_t size = 0;

            err[0] = '\0';
            if (sc3_file_read_all(path, &data, &size, err, sizeof(err)) == 0) {
                CHECK(size == sizeof(played) - 1
                      && memcmp(data, played, size) == 0,
                      "pvl test: LEGEND.INI still holds what the game wrote");
                free(data);
            } else {
                check(0, "pvl test: LEGEND.INI is unreadable");
            }
        }
    }

    /* 4. a damaged file of ours is repaired */
    if (sc3_path_join(path, sizeof(path), dir, "GM.XMI") >= 0) {
        static const uint8_t half[4] = { 1, 2, 3, 4 };

        err[0] = '\0';
        CHECK(sc3_file_write_all(path, half, sizeof(half), err, sizeof(err)) == 0,
              "pvl test: damage a member");
        rc = sc3_pvl_unpack_into(&pvl, dir, &rep);
        CHECK_EQ(rc, 0, "pvl test: the repair run");
        CHECK_EQ(rep.written, 1, "pvl test: the damaged member is written again");
    }

    sc3_pvl_close(&pvl);

    /* 5. the configuration: the volume is a key of its own, and a folder with a
     *    volume but no game half is what the launcher offers Unpack for */
    {
        sc3_cfg cfg;
        sc3_cfg_check chk;

        sc3_cfg_defaults(&cfg);
        CHECK(sc3_cfg_parse(&cfg, "version=1\n[paths]\nvolume=C:\\CD\\STARCON3.001\n") == 0,
              "cfg: the volume key parses");
        CHECK(strstr(cfg.volume, "STARCON3.001") != NULL, "cfg: the volume key is kept");
        memset(&chk, 0, sizeof(chk));
        CHECK(sc3_cfg_validate(&cfg, &chk) == 0, "cfg: an empty folder cannot be played");
        CHECK_EQ(chk.volume_ok, 0, "cfg: no volume in an empty folder");
        /* a folder that holds the container and nothing else: the note names the
         * unpack step rather than a missing executable */
        {
            sc3_cfg folder;

            sc3_cfg_defaults(&folder);
            copy_for_test(folder.game_dir, sizeof(folder.game_dir), scratch);
            copy_for_test(folder.volume, sizeof(folder.volume), vol_path);
            memset(&chk, 0, sizeof(chk));
            sc3_cfg_validate(&folder, &chk);
            CHECK_EQ(chk.volume_ok, 1, "cfg: the volume beside the game folder is found");
            CHECK_EQ(chk.game_ok, 0, "cfg: ... and the game half is not unpacked yet");
            CHECK(strstr(chk.note, "not unpacked") != NULL,
                  "cfg: the note asks for the unpack");
        }
        /* The folder the volume was read from is the data folder: an unpack
         * leaves `data_dir` empty, and `Play` is gated on it (KNOWN-ISSUES A42.4). */
        {
            char pic[SC3_PATH_MAX];
            char disc[SC3_PATH_MAX];
            sc3_cfg folder;

            if (sc3_path_dirname(vol_path, disc, sizeof(disc)) < 0)
                return;
            if (sc3_path_join(pic, sizeof(pic), disc, "STAR000.PIC") < 0)
                return;
            {
                static const uint8_t one = 0;

                err[0] = '\0';
                CHECK(sc3_file_write_all(pic, &one, 1, err, sizeof(err)) == 0,
                      "cfg: a STAR000.PIC beside the volume");
            }
            sc3_cfg_defaults(&folder);
            /* `sc3_cfg_validate` answers "the game folder is not set" before it
             * ever looks at the data folder, so it needs one */
            copy_for_test(folder.game_dir, sizeof(folder.game_dir), disc);
            copy_for_test(folder.volume, sizeof(folder.volume), vol_path);
            CHECK_EQ(sc3_cfg_data_dir_from_volume(&folder), 1,
                     "cfg: the disc's folder becomes the data folder");
            CHECK(strcmp(folder.data_dir, disc) == 0,
                  "cfg: ... and it is the volume's own folder");
            memset(&chk, 0, sizeof(chk));
            sc3_cfg_validate(&folder, &chk);
            CHECK_EQ(chk.data_ok, 1, "cfg: so the data half is found");
            CHECK_EQ(sc3_cfg_data_dir_from_volume(&folder), 0,
                     "cfg: a data folder that already works is left alone");
            remove(pic);
        }
    }
}

/* --- entry ---------------------------------------------------------------- */
int sc3_selftest_run(const char *data_hint, int verbose)
{
    g_failures = 0;
    g_checks = 0;
    g_verbose = verbose;
    g_skipped = 0;

    test_fixed();
    test_surface();
    test_clock();
    test_path();
    test_cfg_and_launcher();
    {
        int game_checks = 0;

        g_failures += game_selftest_run(g_verbose, &game_checks);
        g_checks += game_checks;
    }
    test_data(data_hint);
    test_pvl();
    test_pvl_unpack();

    if (verbose) {
        printf("checks: %d, failures: %d", g_checks, g_failures);
        if (g_skipped)
            printf(" (the data layer was skipped: no SC3.EXE)");
        printf("\n");
    }
    if (g_failures != 0)
        return SC3_SELFTEST_FAILED;
    return SC3_SELFTEST_OK;
}
