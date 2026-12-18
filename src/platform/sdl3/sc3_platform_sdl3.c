/* SDL3 backend: the cross-platform window, input and clock.
 *
 * This file is compiled only when CMake found SDL3 (see cmake/Sc3Platform.cmake),
 * which is the intended backend for Linux and macOS and the primary one for
 * Windows once an SDL3 development package is available.  Until then the Win32
 * backend covers Windows without any dependency.
 *
 * STATUS: verified against SDL 3.4.20 (the official `SDL3-devel-*-VC.zip`
 * package): it compiles clean with MSVC (x86, /W4) and renders frames that are
 * byte identical to the Win32 backend's.  The complete list of what it needs
 * from SDL3:
 *
 *   init/shutdown   SDL_Init(SDL_INIT_VIDEO), SDL_Quit
 *   window          SDL_CreateWindow(title,w,h,flags), SDL_DestroyWindow,
 *                   SDL_GetWindowSurface, SDL_UpdateWindowSurface
 *   frame surface   SDL_CreateSurface(w,h,SDL_PIXELFORMAT_INDEX8),
 *                   SDL_DestroySurface, SDL_LockSurface, SDL_UnlockSurface
 *   palette         SDL_CreatePalette(256), SDL_DestroyPalette,
 *                   SDL_SetPaletteColors, SDL_SetSurfacePalette, SDL_Color
 *   presentation    SDL_BlitSurfaceScaled(src,NULL,dst,NULL,SDL_SCALEMODE_NEAREST)
 *                   (SDL2 equivalent, without scaling: SDL_BlitScaled /
 *                   SDL_BlitSurface)
 *   events          SDL_PollEvent, SDL_EVENT_QUIT, SDL_EVENT_KEY_DOWN,
 *                   SDL_EVENT_KEY_UP, SDL_EVENT_MOUSE_MOTION,
 *                   SDL_EVENT_MOUSE_BUTTON_DOWN/UP, SDL_Scancode, SDL_BUTTON_LEFT...
 *   time            SDL_GetTicks, SDL_Delay
 *
 * Nothing outside this file has to change to swap backends.
 *
 * What it replaces from the original, one to one:
 *   set_video_mode + palette ports + bank switching -> an index-8 SDL surface
 *                                                      blitted scaled onto the
 *                                                      window surface
 *   the int 9 keyboard handler                      -> SDL_EVENT_KEY_* translated
 *                                                      to PC scan code set 1
 *   int 33h mouse driver                            -> SDL_EVENT_MOUSE_*
 *   the PIT counter / AIL timer                     -> SDL_GetTicks
 */
#include "sc3/sc3_platform.h"
#include "sc3/sc3_clock.h"
#include "sc3/sc3_mixer.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t sdl_ticks_ms(void);    /* the clock source, registered in init */

static struct {
    SDL_Window  *window;
    SDL_Surface *frame;         /* INDEX8, w x h - the game's back buffer   */
    SDL_Palette *palette;       /* 256 entries, refreshed from present()    */
    int32_t      w, h;
    int          quit;
    int          palette_dirty;

    /* audio: a device stream that SDL's audio thread asks for data */
    SDL_AudioStream *audio;
    sc3_audio_fill_fn audio_fill;
    int16_t     *pcm;
    int32_t      audio_frames;
    int32_t      audio_channels;
    int          audio_ok;
} sdl;

static void sdl_close_audio(void);

/* SDL3 scancodes follow the USB usage page, not PC scan code set 1, so the keys
 * the game's tables actually use are translated here.  Extend the table (not a
 * formula) when a ported module reads a key that is missing. */
static uint8_t sc3_scan_from_sdl(SDL_Scancode k)
{
    switch (k) {
    case SDL_SCANCODE_ESCAPE:       return 0x01;
    case SDL_SCANCODE_1:            return 0x02;
    case SDL_SCANCODE_2:            return 0x03;
    case SDL_SCANCODE_3:            return 0x04;
    case SDL_SCANCODE_4:            return 0x05;
    case SDL_SCANCODE_5:            return 0x06;
    case SDL_SCANCODE_6:            return 0x07;
    case SDL_SCANCODE_7:            return 0x08;
    case SDL_SCANCODE_8:            return 0x09;
    case SDL_SCANCODE_9:            return 0x0A;
    case SDL_SCANCODE_0:            return 0x0B;
    case SDL_SCANCODE_MINUS:        return 0x0C;
    case SDL_SCANCODE_EQUALS:       return 0x0D;
    case SDL_SCANCODE_BACKSPACE:    return 0x0E;
    case SDL_SCANCODE_TAB:          return 0x0F;
    case SDL_SCANCODE_Q:            return 0x10;
    case SDL_SCANCODE_W:            return 0x11;
    case SDL_SCANCODE_E:            return 0x12;
    case SDL_SCANCODE_R:            return 0x13;
    case SDL_SCANCODE_T:            return 0x14;
    case SDL_SCANCODE_Y:            return 0x15;
    case SDL_SCANCODE_U:            return 0x16;
    case SDL_SCANCODE_I:            return 0x17;
    case SDL_SCANCODE_O:            return 0x18;
    case SDL_SCANCODE_P:            return 0x19;
    case SDL_SCANCODE_RETURN:       return 0x1C;
    case SDL_SCANCODE_LCTRL:        return 0x1D;
    case SDL_SCANCODE_A:            return 0x1E;
    case SDL_SCANCODE_S:            return 0x1F;
    case SDL_SCANCODE_D:            return 0x20;
    case SDL_SCANCODE_F:            return 0x21;
    case SDL_SCANCODE_G:            return 0x22;
    case SDL_SCANCODE_H:            return 0x23;
    case SDL_SCANCODE_J:            return 0x24;
    case SDL_SCANCODE_K:            return 0x25;
    case SDL_SCANCODE_L:            return 0x26;
    case SDL_SCANCODE_SPACE:        return 0x39;
    case SDL_SCANCODE_LSHIFT:       return 0x2A;
    case SDL_SCANCODE_Z:            return 0x2C;
    case SDL_SCANCODE_X:            return 0x2D;
    case SDL_SCANCODE_C:            return 0x2E;
    case SDL_SCANCODE_V:            return 0x2F;
    case SDL_SCANCODE_B:            return 0x30;
    case SDL_SCANCODE_N:            return 0x31;
    case SDL_SCANCODE_M:            return 0x32;
    case SDL_SCANCODE_COMMA:        return 0x33;
    case SDL_SCANCODE_PERIOD:       return 0x34;
    case SDL_SCANCODE_SLASH:        return 0x35;
    case SDL_SCANCODE_RSHIFT:       return 0x36;
    case SDL_SCANCODE_LALT:         return 0x38;
    case SDL_SCANCODE_F1:           return 0x3B;
    case SDL_SCANCODE_F2:           return 0x3C;
    case SDL_SCANCODE_F3:           return 0x3D;
    case SDL_SCANCODE_F4:           return 0x3E;
    case SDL_SCANCODE_F5:           return 0x3F;
    case SDL_SCANCODE_F6:           return 0x40;
    case SDL_SCANCODE_F7:           return 0x41;
    case SDL_SCANCODE_F8:           return 0x42;
    case SDL_SCANCODE_F9:           return 0x43;
    case SDL_SCANCODE_F10:          return 0x44;
    case SDL_SCANCODE_UP:           return 0x48;
    case SDL_SCANCODE_LEFT:         return 0x4B;
    case SDL_SCANCODE_RIGHT:        return 0x4D;
    case SDL_SCANCODE_DOWN:         return 0x50;
    case SDL_SCANCODE_INSERT:       return 0x52;
    case SDL_SCANCODE_DELETE:       return 0x53;
    case SDL_SCANCODE_HOME:         return 0x47;
    case SDL_SCANCODE_END:          return 0x4F;
    case SDL_SCANCODE_PAGEUP:       return 0x49;
    case SDL_SCANCODE_PAGEDOWN:     return 0x51;
    default:                        return 0;
    }
}

static int sdl_init(const sc3_platform_config *cfg, char *err, size_t errcap)
{
    int32_t scale = (cfg->scale > 0) ? cfg->scale : 1;
    SDL_Color colors[256];
    int i;

    memset(&sdl, 0, sizeof(sdl));
    sdl.w = cfg->width > 0 ? cfg->width : 640;
    sdl.h = cfg->height > 0 ? cfg->height : 480;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        if (err && errcap)
            snprintf(err, errcap, "SDL_Init: %s", SDL_GetError());
        return -1;
    }
    sdl.window = SDL_CreateWindow(cfg->title ? cfg->title : "Star Control 3 - portable core",
                                  sdl.w * scale, sdl.h * scale, SDL_WINDOW_RESIZABLE);
    if (sdl.window == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "SDL_CreateWindow: %s", SDL_GetError());
        return -1;
    }

    sdl.frame = SDL_CreateSurface(sdl.w, sdl.h, SDL_PIXELFORMAT_INDEX8);
    sdl.palette = SDL_CreatePalette(256);
    if (sdl.frame == NULL || sdl.palette == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "SDL surface/palette: %s", SDL_GetError());
        return -1;
    }
    for (i = 0; i < 256; i++) {
        colors[i].r = (Uint8)i;
        colors[i].g = (Uint8)i;
        colors[i].b = (Uint8)i;
        colors[i].a = 255;
    }
    SDL_SetPaletteColors(sdl.palette, colors, 0, 256);
    SDL_SetSurfacePalette(sdl.frame, sdl.palette);
    /* see the win32 backend: the port's clock ticks on its own, as the PIT does,
     * or a battle frame's `while (get_ticks() < NEXT_FRAME());` never ends */
    sc3_clock_set_source(sdl_ticks_ms);
    return 0;
}

static void sdl_shutdown(void)
{
    sc3_clock_set_source(NULL);
    sdl_close_audio();
    if (sdl.frame != NULL)
        SDL_DestroySurface(sdl.frame);
    if (sdl.palette != NULL)
        SDL_DestroyPalette(sdl.palette);
    if (sdl.window != NULL)
        SDL_DestroyWindow(sdl.window);
    SDL_Quit();
    memset(&sdl, 0, sizeof(sdl));
}

static int sdl_poll(sc3_input *in)
{
    SDL_Event ev;

    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_EVENT_QUIT:
            sdl.quit = 1;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            uint8_t scan = sc3_scan_from_sdl(ev.key.scancode);

            if (scan != 0 && in != NULL) {
                in->key_down[scan] = (uint8_t)(ev.key.down ? 1 : 0);
                if (ev.key.down && !ev.key.repeat)
                    sc3_input_push_key(in, scan);
                else if (!ev.key.down)
                    /* a release, the DOS way (bit 7): see the win32 backend and
                     * `input_frame` - without it a key stays down for ever and the
                     * battle's ship turns and thrusts on its own */
                    sc3_input_push_key(in, (uint8_t)(scan | 0x80));
            }
            /* Esc belongs to the game (it leaves a battle, quits the menu); it is
             * not a request to end the process - only SDL_EVENT_QUIT is. */
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
            if (in != NULL) {
                float sx = (float)sdl.w / (float)SDL_GetWindowSurface(sdl.window)->w;
                float sy = (float)sdl.h / (float)SDL_GetWindowSurface(sdl.window)->h;

                in->mouse_x = (int32_t)(ev.motion.x * sx);
                in->mouse_y = (int32_t)(ev.motion.y * sy);
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (in != NULL) {
                int bit = 0;

                if (ev.button.button == SDL_BUTTON_LEFT)
                    bit = SC3_MOUSE_LEFT;
                else if (ev.button.button == SDL_BUTTON_RIGHT)
                    bit = SC3_MOUSE_RIGHT;
                else if (ev.button.button == SDL_BUTTON_MIDDLE)
                    bit = SC3_MOUSE_MIDDLE;
                if (bit) {
                    if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                        in->mouse_buttons |= (uint8_t)bit;
                        /* until the game frames it (sc3_input.h): a click
                         * released before the next frame still counts */
                        in->mouse_pressed |= (uint8_t)bit;
                    } else
                        in->mouse_buttons = (uint8_t)(in->mouse_buttons & ~bit);
                }
            }
            break;
        default:
            break;
        }
    }

    if (in != NULL)
        in->quit = sdl.quit;
    /* the stream is fed on SDL's audio thread; the game's thread fires the
     * end-of-sample callbacks the mixer queued there */
    sc3_mixer_dispatch();
    return sdl.quit ? 0 : 1;
}

static void sdl_present(const sc3_surface *screen, const sc3_palette *pal)
{
    SDL_Surface *window_surface;
    SDL_Color colors[256];
    int i;
    int32_t y;

    if (sdl.window == NULL || sdl.frame == NULL || screen == NULL)
        return;

    if (pal != NULL) {
        for (i = 0; i < 256; i++) {
            colors[i].r = sc3_pal_to8(pal->rgb[i][0]);
            colors[i].g = sc3_pal_to8(pal->rgb[i][1]);
            colors[i].b = sc3_pal_to8(pal->rgb[i][2]);
            colors[i].a = 255;
        }
        SDL_SetPaletteColors(sdl.palette, colors, 0, 256);
    }

    /* Lock unconditionally: in SDL3 a surface may be locked even when its
     * pixels are already directly accessible, so this needs no SDL_MUSTLOCK. */
    SDL_LockSurface(sdl.frame);
    for (y = 0; y < sdl.h && y < screen->h; y++)
        memcpy((uint8_t *)sdl.frame->pixels + (size_t)y * (size_t)sdl.frame->pitch,
               screen->pixels + (size_t)y * (size_t)screen->pitch,
               (size_t)SC3_MIN(sdl.w, screen->w));
    SDL_UnlockSurface(sdl.frame);

    window_surface = SDL_GetWindowSurface(sdl.window);
    if (window_surface == NULL)
        return;
    SDL_BlitSurfaceScaled(sdl.frame, NULL, window_surface, NULL, SDL_SCALEMODE_NEAREST);
    SDL_UpdateWindowSurface(sdl.window);
}

static uint32_t sdl_ticks_ms(void)
{
    return (uint32_t)SDL_GetTicks();
}

static void sdl_sleep_ms(uint32_t ms)
{
    SDL_Delay(ms);
}

/* --- audio ---------------------------------------------------------------
 * A device stream with a callback: SDL's own audio thread asks for what the
 * device needs and the mixer renders it there.  PORT-ONLY, and why: the stream
 * used to be topped up from `poll` with two bursts of latency, so any wait of the
 * game's thread that did not poll (a dialogue clip's frame sleep, a file read)
 * let it run dry and the spoken lines stuttered.  The mixer is thread-safe for
 * this (`sc3_mixer_lock`); the end-of-sample callbacks reach the game from
 * `poll` (`sc3_mixer_dispatch`). */

static void SDLCALL sdl_audio_callback(void *user, SDL_AudioStream *stream, int additional,
                                       int total)
{
    int per_burst;
    int guard;

    (void)user;
    (void)total;
    if (sdl.audio_fill == NULL || sdl.pcm == NULL)
        return;
    per_burst = sdl.audio_frames * sdl.audio_channels * (int32_t)sizeof(int16_t);
    for (guard = 0; additional > 0 && guard < 16; guard++) {
        int bytes = additional < per_burst ? additional : per_burst;
        int frames = bytes / (sdl.audio_channels * (int)sizeof(int16_t));

        if (frames <= 0)
            frames = 1;
        bytes = frames * sdl.audio_channels * (int)sizeof(int16_t);
        sdl.audio_fill(sdl.pcm, frames);
        if (!SDL_PutAudioStreamData(stream, sdl.pcm, bytes))
            break;
        additional -= bytes;
    }
}

static int sdl_open_audio(const sc3_audio_config *cfg, sc3_audio_fill_fn fill, char *err,
                          size_t errcap)
{
    SDL_AudioSpec spec;

    if (cfg == NULL || fill == NULL)
        return -1;
    if (sdl.audio_ok)
        sdl_close_audio();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "SDL_InitSubSystem(audio): %s", SDL_GetError());
        return -1;
    }
    memset(&spec, 0, sizeof(spec));
    spec.format = SDL_AUDIO_S16LE;
    spec.channels = cfg->channels == 2 ? 2 : 1;
    spec.freq = cfg->rate > 0 ? cfg->rate : 22050;
    sdl.audio_frames = cfg->frames > 0 ? cfg->frames : 1024;
    sdl.audio_channels = spec.channels;
    sdl.pcm = (int16_t *)calloc((size_t)sdl.audio_frames * (size_t)sdl.audio_channels,
                                sizeof(int16_t));
    if (sdl.pcm == NULL) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return -1;
    }
    sdl.audio_fill = fill;
    /* the render runs on SDL's thread from the first callback on */
    sc3_mixer_set_threaded(1);
    sdl.audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
                                          sdl_audio_callback, NULL);
    if (sdl.audio == NULL) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "SDL_OpenAudioDeviceStream: %s", SDL_GetError());
        sc3_mixer_set_threaded(0);
        free(sdl.pcm);
        sdl.pcm = NULL;
        sdl.audio_fill = NULL;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        sdl.audio = NULL;
        return -1;
    }
    sdl.audio_ok = 1;
    SDL_ResumeAudioStreamDevice(sdl.audio);
    return 0;
}

static void sdl_close_audio(void)
{
    sdl.audio_ok = 0;
    if (sdl.audio != NULL) {
        /* destroying the stream waits for a running callback and stops the
         * device, so nothing renders after this */
        SDL_DestroyAudioStream(sdl.audio);
        sdl.audio = NULL;
    }
    sc3_mixer_set_threaded(0);
    free(sdl.pcm);
    sdl.pcm = NULL;
    sdl.audio_fill = NULL;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

static const sc3_platform sdl3_platform = {
    "sdl3", sdl_init, sdl_shutdown, sdl_poll, sdl_present, sdl_ticks_ms, sdl_sleep_ms,
    sdl_open_audio, sdl_close_audio
};

const sc3_platform *sc3_platform_sdl3(void)
{
    return &sdl3_platform;
}
