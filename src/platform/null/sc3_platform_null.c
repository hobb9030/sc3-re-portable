/* Headless backend: no window, no input, a synthetic 40 ms clock.
 *
 * It exists so that the frame loop, the drawing code and the data layer can be
 * exercised without a display - by ctest, by CI, and by `--frames N`.  With
 * cfg->headless_frames > 0 it runs exactly that many frames and then reports a
 * quit, which is what the smoke test checks.
 */
#include "sc3/sc3_platform.h"
#include "sc3/sc3_clock.h"

#include <stdio.h>
#include <string.h>

static struct {
    int32_t  frames;
    int32_t  limit;
    uint32_t now_ms;
    uint64_t checksum;
} null_state;

static int null_init(const sc3_platform_config *cfg, char *err, size_t errcap)
{
    (void)err;
    (void)errcap;
    memset(&null_state, 0, sizeof(null_state));
    null_state.limit = cfg ? cfg->headless_frames : 0;
    /* A deterministic clock: one frame per poll, 40 ms each, so a headless run
     * does not depend on how fast the host is. */
    null_state.now_ms = 1000;
    sc3_clock_reset(null_state.now_ms);
    return 0;
}

static void null_shutdown(void)
{
}

static int null_poll(sc3_input *in)
{
    if (in != NULL) {
        in->quit = 0;
        in->mouse_buttons = 0;
    }
    null_state.frames++;
    null_state.now_ms += (uint32_t)SC3_FRAME_MS;
    sc3_clock_update(null_state.now_ms);

    /* Exactly `headless_frames` frames are rendered: the (N+1)-th poll reports
     * a quit, so `--frames 30` prints frames=30. */
    if (null_state.limit > 0 && null_state.frames > null_state.limit) {
        if (in != NULL)
            in->quit = 1;
        return 0;
    }
    return 1;
}

static void null_present(const sc3_surface *screen, const sc3_palette *pal)
{
    (void)pal;
    if (screen == NULL || screen->pixels == NULL)
        return;
    /* Fold the frame into a checksum: a headless run still proves the software
     * renderer produced the same bytes on every platform. */
    {
        uint64_t sum = 1469598103934665603ull;
        size_t i;
        size_t n = (size_t)screen->w * (size_t)screen->h;

        for (i = 0; i < n; i++)
            sum = (sum ^ screen->pixels[i]) * 1099511628211ull;
        null_state.checksum = sum;
    }
}

static uint32_t null_ticks_ms(void)
{
    return null_state.now_ms;
}

static void null_sleep_ms(uint32_t ms)
{
    /* A headless run has no wall clock, so sleeping is what advances the virtual
     * one.  Without this the game clock stood still while a screen waited (the
     * start-up chain's `delay_ticks`, a movie's `q_movie_sync_frame`), and every
     * such wait burned its spin guard instead of waiting - which is how a
     * faithfully played intro turned into a ten-minute run. */
    null_state.now_ms += ms;
    sc3_clock_update(null_state.now_ms);
}

/* Audio: accepted and discarded.  1 (not 0) tells the core that no device is
 * playing - a headless run must not pay for loading samples nobody will hear,
 * and the mixer's tests then drive `sc3_mixer_render` themselves. */
static int null_open_audio(const sc3_audio_config *cfg, sc3_audio_fill_fn fill, char *err,
                           size_t errcap)
{
    (void)cfg;
    (void)fill;
    if (err != NULL && errcap > 0)
        err[0] = '\0';
    return 1;
}

static void null_close_audio(void)
{
}

static const sc3_platform null_platform = {
    "null", null_init, null_shutdown, null_poll, null_present, null_ticks_ms, null_sleep_ms,
    null_open_audio, null_close_audio
};

const sc3_platform *sc3_platform_null(void)
{
    return &null_platform;
}
