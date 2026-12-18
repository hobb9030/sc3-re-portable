/* The platform boundary: everything the game needs from the OS, and nothing
 * more.
 *
 * Measured on the reconstruction, the whole DOS/BIOS surface of the game is
 * ~25 services (int 10h/15h/21h/31h/33h, _dos_setvect, _dos_findfirst, 73 port
 * accesses) plus the Miles AIL sound API.  They collapse into this interface:
 * a window with an 8-bit palettized back buffer, input in scan codes, a
 * millisecond clock, and sleep.  Files go through sc3_path.h, audio is not
 * wired yet.
 *
 * Backends in this repository:
 *   null  - headless, always built, used by the tests and --frames
 *   win32 - Win32 GDI + DIB section, no external dependency
 *   sdl3  - SDL3 window + streaming texture (built when SDL3 is installed)
 */
#ifndef SC3_PLATFORM_H
#define SC3_PLATFORM_H

#include "sc3_types.h"
#include "sc3_surface.h"
#include "sc3_input.h"

typedef struct sc3_platform_config {
    const char *title;
    int32_t     width;
    int32_t     height;
    int32_t     scale;            /* window magnification, >= 1            */
    int32_t     headless_frames;  /* null backend: stop after N frames     */
} sc3_platform_config;

/* --- audio ----------------------------------------------------------------
 * The game's sound is 8/16-bit mono PCM at 22050 Hz; the mixer renders signed
 * 16-bit frames, and a backend plays them.  The core installs `fill` when it
 * opens the device; the backend calls it from whatever it owns - the Win32
 * backend tops its `waveOut` buffers up from `poll`, the SDL3 one pushes into an
 * audio stream there, and the null backend never calls it at all (so a headless
 * run stays deterministic; the mixer's own tests drive it directly).
 *
 * Audio is optional everywhere: a machine with no device must still play the
 * game, so `open_audio` failing is never fatal. */
typedef struct sc3_audio_config {
    int32_t rate;                 /* frames per second, 22050 in the game  */
    int32_t channels;             /* 1 = mono, 2 = stereo                  */
    int32_t frames;               /* frames per buffer the backend wants   */
} sc3_audio_config;

typedef void (*sc3_audio_fill_fn)(int16_t *dst, int32_t frames);

typedef struct sc3_platform {
    const char *name;

    /* 0 on success; on failure writes a reason into err. */
    int  (*init)(const sc3_platform_config *cfg, char *err, size_t errcap);
    void (*shutdown)(void);

    /* Collects input.  Returns 1 to keep running, 0 when the user closed the
     * window (in->quit is set as well). */
    int  (*poll)(sc3_input *in);

    /* Presents the back buffer with the given palette. */
    void (*present)(const sc3_surface *screen, const sc3_palette *pal);

    uint32_t (*ticks_ms)(void);
    void     (*sleep_ms)(uint32_t ms);

    /* Opens the sound device and remembers `fill`.  Returns 0 when a device is
     * playing, 1 when the backend "accepted and discarded" it (the null
     * backend), and -1 when there is no device - in which case the game runs
     * without sound. */
    int  (*open_audio)(const sc3_audio_config *cfg, sc3_audio_fill_fn fill, char *err,
                       size_t errcap);
    void (*close_audio)(void);
} sc3_platform;

/* Backends, in the order they were compiled in. */
const sc3_platform *sc3_platform_null(void);
const sc3_platform *sc3_platform_win32(void);
const sc3_platform *sc3_platform_sdl3(void);

/* Looks a backend up by name ("null" | "win32" | "sdl3" | "auto"); NULL when it
 * is not compiled in.  "auto" (or NULL) yields SC3_DEFAULT_BACKEND. */
const sc3_platform *sc3_platform_find(const char *name);

/* Names of the backends that are available, for --help. */
const char *sc3_platform_list(void);

#endif /* SC3_PLATFORM_H */
