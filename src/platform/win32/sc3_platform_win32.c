/* Win32 backend: a window, an 8-bit DIB section and the message queue.
 *
 * No external dependency, so the Windows build always has a backend that can
 * show a frame.  It is the smallest possible replacement for the DOS video and
 * input layers of the original:
 *   set_video_mode / outp(0x3C8) / set_video_bank  -> an 8-bit DIB + SetDIBColorTable
 *   the int 9 keyboard handler                     -> WM_KEYDOWN/UP, scan code from lParam
 *   int 33h mouse driver                           -> WM_MOUSEMOVE / WM_LBUTTONDOWN ...
 *   the PIT 100 Hz counter                         -> QueryPerformanceCounter
 *   the AIL/DIG sound device                       -> waveOut, fed by its own thread
 */
#include <windows.h>
#include <mmsystem.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sc3/sc3_platform.h"
#include "sc3/sc3_clock.h"
#include "sc3/sc3_mixer.h"

#define SC3_WIN_CLASS "Sc3PortableWindow"
#define SC3_WIN_AUDIO_BUFFERS 4

static uint32_t win_ticks_ms(void);    /* the clock source, registered in init */

static struct {
    HWND      hwnd;
    HDC       memdc;
    HBITMAP   dib;
    uint8_t  *bits;
    int32_t   w, h;
    int32_t   scale;
    int       quit;
    sc3_input *input;          /* valid only while poll() pumps messages */
    LARGE_INTEGER qpc_freq;
    LARGE_INTEGER qpc_start;

    /* audio: four waveOut buffers, refilled by the audio thread */
    HWAVEOUT  wave;
    HANDLE    audio_event;     /* waveOut signals it when a buffer is done  */
    HANDLE    audio_thread;
    volatile LONG audio_quit;
    int       timer_period;    /* timeBeginPeriod(1) is in force            */
    WAVEHDR   hdr[SC3_WIN_AUDIO_BUFFERS];
    int16_t  *pcm[SC3_WIN_AUDIO_BUFFERS];
    int       audio_open;
    sc3_audio_fill_fn audio_fill;
    int32_t   audio_frames;
    int32_t   audio_channels;
} win;

static void win_close_audio(void);
static void win_audio_service(void);
static void win_blit_now(void);
static void win_shutdown(void);

static void win_palette_upload(const sc3_palette *pal)
{
    RGBQUAD quad[256];
    int i;

    if (win.memdc == NULL)
        return;
    memset(quad, 0, sizeof(quad));
    if (pal != NULL) {
        for (i = 0; i < 256; i++) {
            quad[i].rgbRed = sc3_pal_to8(pal->rgb[i][0]);
            quad[i].rgbGreen = sc3_pal_to8(pal->rgb[i][1]);
            quad[i].rgbBlue = sc3_pal_to8(pal->rgb[i][2]);
        }
    }
    SetDIBColorTable(win.memdc, 0, 256, quad);
}

static LRESULT CALLBACK win_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
    sc3_input *in = win.input;

    switch (msg) {
    case WM_CLOSE:
        win.quit = 1;
        return 0;
    case WM_DESTROY:
        /* PORT-ONLY: no `PostQuitMessage`.  The port never runs a GetMessage
         * loop - `win_poll` peeks and checks `win.quit` - so the only thing that
         * call ever did was leave a WM_QUIT in the thread's queue, which the
         * *next* window's first poll read as "the player closed this one".  That
         * is why a scale change (which rebuilds the window) came up black and
         * only a restart helped: the game presented nothing at all. */
        win.quit = 1;
        return 0;
    /* PORT-ONLY: the window has to be able to paint *itself*.  Windows asks for
     * a repaint whenever it likes - activation, another window moving over this
     * one, the compositor rebuilding it - and this class has no background brush
     * (the back buffer is the background) and no WM_PAINT handler, so the answer
     * was "erase with the DC's own background colour", which is white.  A screen
     * that presents 60 times a second hid it; a start-up that draws once and then
     * waits 2 500 ms did not - the splash, the three messages and the music
     * played over a white window (the reported "sound but a white screen").
     * Both messages now answer from the DIB, so the picture survives. */
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        win_blit_now();
        ValidateRect(hwnd, NULL);
        return 0;
    case WM_SIZE:
        if (win.memdc != NULL)
            win_blit_now();
        return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
        /* Bits 16..23 of lParam are the PC scan code - the numbering the game's
         * keyboard tables use, so no translation table is needed here. */
        int scan = (int)((lparam >> 16) & 0xFF);
        int down = (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
        int was_down = ((lparam >> 30) & 1) != 0;

        if (in != NULL && scan > 0 && scan < SC3_SCAN_MAX) {
            in->key_down[scan] = (uint8_t)(down ? 1 : 0);
            if (down && !was_down)
                sc3_input_push_key(in, (uint8_t)scan);
            else if (!down)
                /* the DOS convention int 9 uses: the scan code with bit 7 set is a
                 * release.  Without it the port's key machine never learns that a
                 * key went up, and a key touched once stays down for ever - the
                 * battle's `key_down` then holds turn/thrust and the ship spirals
                 * (`input_frame` reconciles against `in->key_down` as well). */
                sc3_input_push_key(in, (uint8_t)(scan | 0x80));
        }
        /* Esc is the *game's* key (the melee leaves the battle with it, the main
         * menu quits with it), so the backend must not turn it into a quit: this
         * used to end the process the moment a player pressed Escape. */
        return 0;
    }
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP: {
        RECT rc;

        if (in == NULL)
            return 0;
        if (GetClientRect(hwnd, &rc) && rc.right > 0 && rc.bottom > 0) {
            int x = (int)(short)LOWORD(lparam);
            int y = (int)(short)HIWORD(lparam);

            in->mouse_x = x * win.w / rc.right;
            in->mouse_y = y * win.h / rc.bottom;
        }
        if (msg == WM_LBUTTONDOWN)
            in->mouse_buttons |= SC3_MOUSE_LEFT;
        else if (msg == WM_LBUTTONUP)
            in->mouse_buttons = (uint8_t)(in->mouse_buttons & ~SC3_MOUSE_LEFT);
        else if (msg == WM_RBUTTONDOWN)
            in->mouse_buttons |= SC3_MOUSE_RIGHT;
        else if (msg == WM_RBUTTONUP)
            in->mouse_buttons = (uint8_t)(in->mouse_buttons & ~SC3_MOUSE_RIGHT);
        else if (msg == WM_MBUTTONDOWN)
            in->mouse_buttons |= SC3_MOUSE_MIDDLE;
        else if (msg == WM_MBUTTONUP)
            in->mouse_buttons = (uint8_t)(in->mouse_buttons & ~SC3_MOUSE_MIDDLE);
        if (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN) {
            /* a press is remembered until the game has framed it (sc3_input.h):
             * a click released before the next frame still counts */
            in->mouse_pressed |= (uint8_t)(msg == WM_LBUTTONDOWN ? SC3_MOUSE_LEFT
                                           : msg == WM_RBUTTONDOWN ? SC3_MOUSE_RIGHT
                                           : SC3_MOUSE_MIDDLE);
            /* PORT-ONLY: keep the mouse while a button is held, so the release
             * reaches this window even outside it.  Without the capture a button
             * let go outside stayed down in `mouse_buttons` - every `poll_event`
             * then skipped by itself, and the next click inside only released
             * it (no press edge for `ui_get_event`). */
            SetCapture(hwnd);
        } else if (msg != WM_MOUSEMOVE && in->mouse_buttons == 0) {
            ReleaseCapture();
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        /* another window took the mouse while a button was held (a task switch):
         * the release will never come here, so the buttons are up */
        if (in != NULL && (HWND)lparam != hwnd)
            in->mouse_buttons = 0;
        break;
    default:
        break;
    }
    return DefWindowProcA(hwnd, msg, wparam, lparam);
}

static int win_init(const sc3_platform_config *cfg, char *err, size_t errcap)
{
    WNDCLASSA wc;
    RECT rc;
    BITMAPINFO bmi;
    HDC screen_dc;
    int32_t scale = (cfg->scale > 0) ? cfg->scale : 1;
    int32_t want_w = cfg->width > 0 ? cfg->width : 640;
    int32_t want_h = cfg->height > 0 ? cfg->height : 480;

    /* Whatever the window that was here left in the queue - its WM_QUIT, a key
     * posted at it - belongs to it and not to this one. */
    {
        MSG stale;

        while (PeekMessageA(&stale, NULL, 0, 0, PM_REMOVE))
            ;
    }

    /* PORT-ONLY: one window per process.  A copy of this port shows its
     * launcher on every start and then plays in the same window, so "open a
     * second window" is the normal case, not the exception - and recreating it
     * threw away the back buffer, its colour table and every frame in it, so the
     * game went on presenting into a fresh, zeroed buffer while the window showed
     * something else (the reported white screen, then black).  Same geometry =
     * same window; a different size or scale rebuilds it, which is the only
     * case that needs a new one. */
    if (win.hwnd != NULL && win.w == want_w && win.h == want_h && win.scale == scale) {
        if (cfg->title != NULL)
            SetWindowTextA(win.hwnd, cfg->title);
        win.quit = 0;
        sc3_clock_set_source(win_ticks_ms);
        if (!win.timer_period)
            win.timer_period = timeBeginPeriod(1) == TIMERR_NOERROR;
        ShowWindow(win.hwnd, SW_SHOW);
        return 0;
    }
    if (win.hwnd != NULL)
        win_shutdown();               /* a new size needs a new window */

    memset(&win, 0, sizeof(win));
    win.w = want_w;
    win.h = want_h;
    win.scale = scale;

    QueryPerformanceFrequency(&win.qpc_freq);
    QueryPerformanceCounter(&win.qpc_start);

    memset(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = win_proc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    wc.lpszClassName = SC3_WIN_CLASS;
    if (RegisterClassA(&wc) == 0) {
        DWORD last = GetLastError();

        /* PORT-ONLY: one process opens more than one window in its life now - the
         * launcher's, then the game's, and the launcher again after "Game
         * settings" - and a window class stays registered for the whole process,
         * so the second RegisterClassA answers ERROR_CLASS_ALREADY_EXISTS (1410).
         * That is not a failure.  Treating it as one is what made Play leave the
         * program: `win_init` returned -1, `system_init` failed, and the reason
         * was printed into a console that closed with the process - the player's
         * report was "I press Play and the application just exits". */
        if (last != ERROR_CLASS_ALREADY_EXISTS) {
            if (err && errcap)
                snprintf(err, errcap, "RegisterClass failed (%lu)", (unsigned long)last);
            return -1;
        }
    }

    rc.left = 0;
    rc.top = 0;
    rc.right = win.w * scale;
    rc.bottom = win.h * scale;
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);

    win.hwnd = CreateWindowExA(0, SC3_WIN_CLASS,
                               cfg->title ? cfg->title : "Star Control 3 - portable core",
                               WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                               rc.right - rc.left, rc.bottom - rc.top,
                               NULL, NULL, GetModuleHandleA(NULL), NULL);
    if (win.hwnd == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "CreateWindow failed (%lu)", (unsigned long)GetLastError());
        return -1;
    }

    screen_dc = GetDC(win.hwnd);
    win.memdc = CreateCompatibleDC(screen_dc);

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = win.w;
    bmi.bmiHeader.biHeight = -win.h;          /* top-down rows, like the game  */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 8;
    bmi.bmiHeader.biCompression = BI_RGB;
    bmi.bmiHeader.biClrUsed = 256;
    win.dib = CreateDIBSection(screen_dc, &bmi, DIB_RGB_COLORS, (void **)&win.bits, NULL, 0);
    ReleaseDC(win.hwnd, screen_dc);
    if (win.dib == NULL || win.bits == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "CreateDIBSection failed (%lu)", (unsigned long)GetLastError());
        return -1;
    }
    SelectObject(win.memdc, win.dib);
    memset(win.bits, 0, (size_t)win.w * (size_t)win.h);

    ShowWindow(win.hwnd, SW_SHOW);
    UpdateWindow(win.hwnd);
    /* The original's PIT counts while the game works, not while somebody pumps a
     * frame: a battle's `while (get_ticks() < NEXT_FRAME());` must end by itself
     * (a `--play` battle never calls `ui_get_event`, so nothing else would
     * advance the port's clock - it hung on its second frame). */
    sc3_clock_set_source(win_ticks_ms);
    /* PORT-ONLY: Windows' default timer tick is 15.6 ms, so every `Sleep(1)` of
     * the frame pacing and of the movie/clip waits slept up to 16 ms - the clip
     * frames and the battle's 25 fps wait ran late and uneven.  1 ms is what the
     * original's 100 Hz PIT counter needs. */
    win.timer_period = timeBeginPeriod(1) == TIMERR_NOERROR;
    /* One frame of palette entry 0 (black) before anybody presents: a window
     * that has never been blitted shows whatever the video memory held, and
     * that is what the white screen was. */
    win_palette_upload(NULL);
    win_blit_now();
    return 0;
}

static void win_shutdown(void)
{
    sc3_clock_set_source(NULL);
    win_close_audio();
    if (win.timer_period)
        timeEndPeriod(1);
    if (win.dib != NULL)
        DeleteObject(win.dib);
    if (win.memdc != NULL)
        DeleteDC(win.memdc);
    if (win.hwnd != NULL)
        DestroyWindow(win.hwnd);
    memset(&win, 0, sizeof(win));
}

static int win_poll(sc3_input *in)
{
    MSG msg;

    win.input = in;
    if (in != NULL) {
        /* Edges are events, the held state is level: key_down[] is maintained by
         * the window procedure, so nothing has to be reset here. */
        in->quit = win.quit;
    }

    while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT)
            win.quit = 1;
        TranslateMessage(&msg);
        DispatchMessageA(&msg);
    }

    /* The sound device is fed by its own thread (win_audio_thread); what the
     * game's thread does here is fire the end-of-sample callbacks the mixer
     * queued there, so the game sees a sample end on its own thread. */
    sc3_mixer_dispatch();

    if (in != NULL)
        in->quit = win.quit;
    return win.quit ? 0 : 1;
}

/* One blit of the back buffer into the window: `present` and the WM_PAINT answer
 * are the same operation (a repaint must show the last frame, not a blank). */
static void win_blit_now(void)
{
    HDC dc;
    RECT rc;

    if (win.hwnd == NULL || win.memdc == NULL)
        return;
    dc = GetDC(win.hwnd);
    if (dc == NULL)
        return;
    if (GetClientRect(win.hwnd, &rc) && rc.right > 0 && rc.bottom > 0) {
        SetStretchBltMode(dc, COLORONCOLOR);
        StretchBlt(dc, 0, 0, rc.right, rc.bottom, win.memdc, 0, 0, win.w, win.h, SRCCOPY);
    }
    ReleaseDC(win.hwnd, dc);
}

static void win_present(const sc3_surface *screen, const sc3_palette *pal)
{
    if (win.hwnd == NULL || screen == NULL || screen->pixels == NULL)
        return;

    /* The back buffer is normally the DIB itself, so this copy is usually a
     * no-op check rather than a copy. */
    if (screen->pixels != win.bits) {
        int32_t y;

        for (y = 0; y < screen->h && y < win.h; y++)
            memcpy(win.bits + (size_t)y * (size_t)win.w,
                   screen->pixels + (size_t)y * (size_t)screen->pitch,
                   (size_t)SC3_MIN(screen->w, win.w));
    }

    win_palette_upload(pal);

    /* `SC3_PRESENT_TRACE=<file>`: the first few frames as the window receives
     * them - how many palette entries are near-white, how many back-buffer
     * pixels are not black, and what the first entries are.  A white window with
     * a sane palette is a different bug from a white window whose palette is
     * white, and the frame dumps of `--dump` cannot tell the two apart (they go
     * through the same conversion the DIB does, from a different place). */
    {
        const char *trace = getenv("SC3_PRESENT_TRACE");

        if (trace != NULL && trace[0] != '\0') {
            static int traced;
            int log_now = (traced < 8) || (traced % 100 == 0 && traced < 3000);

            traced++;
            if (log_now) {
                FILE *f = fopen(trace, "a");

                if (f != NULL) {
                    int i;
                    int near_white = 0;
                    long nonblack = 0;

                    for (i = 0; i < 256; i++) {
                        if (pal != NULL && pal->rgb[i][0] >= 60 && pal->rgb[i][1] >= 60
                                && pal->rgb[i][2] >= 60)
                            near_white++;
                    }
                    for (i = 0; i < win.w * win.h; i++) {
                        if (win.bits[i] != 0)
                            nonblack++;
                    }
                    fprintf(f, "present %d: %dx%d pal=%s white_entries=%d nonblack=%ld",
                            traced, (int)win.w, (int)win.h, pal != NULL ? "yes" : "NULL",
                            near_white, nonblack);
                    if (pal != NULL) {
                        fprintf(f, " e0=%d,%d,%d e1=%d,%d,%d e7=%d,%d,%d",
                                pal->rgb[0][0], pal->rgb[0][1], pal->rgb[0][2],
                                pal->rgb[1][0], pal->rgb[1][1], pal->rgb[1][2],
                                pal->rgb[7][0], pal->rgb[7][1], pal->rgb[7][2]);
                    }
                    fprintf(f, " first=%d,%d,%d\n", win.bits[0], win.bits[1], win.bits[2]);
                    fclose(f);
                }
            }
        }
    }

    win_blit_now();

    /* `SC3_PRESENT_TRACE`: and now *read the window back*.  The back buffer and
     * the palette can both be right while the window shows something else - a
     * repaint the class never answers, an erase that wins the race - and that is
     * a question no dump of the surface can answer.  `match` is the share of
     * sampled pixels whose colour in the window DC is the colour the palette says
     * the DIB holds; `white` is how many of them came back as white. */
    {
        const char *trace = getenv("SC3_PRESENT_TRACE");

        if (trace != NULL && trace[0] != '\0') {
            static int verified;
            int log_now = (verified < 8) || (verified % 100 == 0 && verified < 3000);

            verified++;
            if (log_now) {
                RECT rc;
                HDC dc = GetDC(win.hwnd);

                if (dc != NULL && GetClientRect(win.hwnd, &rc)
                        && rc.right > 0 && rc.bottom > 0) {
                    BITMAPINFO bmi;
                    HDC memdc2 = NULL;
                    HBITMAP bmp = NULL;
                    unsigned char *bits = NULL;
                    long same = 0;
                    long white = 0;
                    long total = 0;
                    int x;
                    int y;

                    memset(&bmi, 0, sizeof(bmi));
                    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
                    bmi.bmiHeader.biWidth = rc.right;
                    bmi.bmiHeader.biHeight = -rc.bottom;
                    bmi.bmiHeader.biPlanes = 1;
                    bmi.bmiHeader.biBitCount = 24;
                    bmi.bmiHeader.biCompression = BI_RGB;
                    memdc2 = CreateCompatibleDC(dc);
                    bmp = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void **)&bits,
                                           NULL, 0);
                    if (bmp != NULL && bits != NULL) {
                        SelectObject(memdc2, bmp);
                        BitBlt(memdc2, 0, 0, rc.right, rc.bottom, dc, 0, 0, SRCCOPY);
                        for (y = 0; y < rc.bottom; y += 8) {
                            for (x = 0; x < rc.right; x += 8) {
                                int sx = x * win.w / rc.right;
                                int sy = y * win.h / rc.bottom;
                                unsigned char *p = bits + (size_t)y * (size_t)rc.right * 3
                                                   + (size_t)x * 3;
                                int idx = win.bits[(size_t)sy * (size_t)win.w + (size_t)sx];
                                int er = pal != NULL ? sc3_pal_to8(pal->rgb[idx][0]) : 0;
                                int eg = pal != NULL ? sc3_pal_to8(pal->rgb[idx][1]) : 0;
                                int eb = pal != NULL ? sc3_pal_to8(pal->rgb[idx][2]) : 0;

                                total++;
                                if (abs((int)p[2] - er) <= 8 && abs((int)p[1] - eg) <= 8
                                        && abs((int)p[0] - eb) <= 8)
                                    same++;
                                if (p[0] > 200 && p[1] > 200 && p[2] > 200)
                                    white++;
                            }
                        }
                    }
                    if (bmp != NULL)
                        DeleteObject(bmp);
                    if (memdc2 != NULL)
                        DeleteDC(memdc2);
                    {
                        FILE *f = fopen(trace, "a");

                        if (f != NULL) {
                            fprintf(f, "verify %d: window %ldx%ld match %ld/%ld white %ld\n",
                                    verified, (long)rc.right, (long)rc.bottom, same, total,
                                    white);
                            fclose(f);
                        }
                    }
                }
                ReleaseDC(win.hwnd, dc);
            }
        }
    }
}

static uint32_t win_ticks_ms(void)
{
    LARGE_INTEGER now;
    unsigned long long elapsed;

    QueryPerformanceCounter(&now);
    elapsed = (unsigned long long)(now.QuadPart - win.qpc_start.QuadPart);
    if (win.qpc_freq.QuadPart <= 0)
        return 0;
    return (uint32_t)(elapsed * 1000ull / (unsigned long long)win.qpc_freq.QuadPart);
}

static void win_sleep_ms(uint32_t ms)
{
    Sleep(ms);
}

/* --- audio: waveOut ------------------------------------------------------
 * Four buffers of `cfg->frames` frames (1024 at 22050 Hz: 46 ms each, 186 ms of
 * queue) are filled by a thread of their own, woken by waveOut's event each time
 * a buffer is done.  PORT-ONLY, and why: the buffers used to be refilled from
 * `poll`, i.e. only when the game's thread came round to pump its window - and
 * the game waits without pumping in many places (a dialogue clip sleeps a whole
 * frame of its rate, a file is read, a picture decoded).  With three 46 ms
 * buffers any such wait over ~140 ms let the device run dry: the spoken lines
 * came out with gaps and stutters.  The mixer is thread-safe for this
 * (`sc3_mixer_lock`); the end-of-sample callbacks still reach the game on its
 * own thread, from `poll` (`sc3_mixer_dispatch`). */

/* Fills and queues every buffer the device has finished with.  Called from the
 * audio thread only (and once from open, before the thread exists). */
static void win_audio_service(void)
{
    int i;

    if (!win.audio_open || win.audio_fill == NULL)
        return;
    for (i = 0; i < SC3_WIN_AUDIO_BUFFERS; i++) {
        if ((win.hdr[i].dwFlags & WHDR_DONE) == 0)
            continue;
        win.audio_fill(win.pcm[i], win.audio_frames);
        win.hdr[i].dwFlags &= ~WHDR_DONE;
        if (waveOutWrite(win.wave, &win.hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
            return;
    }
}

static DWORD WINAPI win_audio_thread(LPVOID param)
{
    (void)param;
    while (!win.audio_quit) {
        /* the event is the device's "a buffer is done"; the timeout only bounds
         * how late a stop request is noticed */
        WaitForSingleObject(win.audio_event, 20);
        if (win.audio_quit)
            break;
        win_audio_service();
    }
    return 0;
}

static int win_open_audio(const sc3_audio_config *cfg, sc3_audio_fill_fn fill, char *err,
                          size_t errcap)
{
    WAVEFORMATEX wf;
    MMRESULT rc;
    int i;

    if (cfg == NULL || fill == NULL)
        return -1;
    if (win.audio_open)
        win_close_audio();

    memset(&wf, 0, sizeof(wf));
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = (WORD)(cfg->channels == 2 ? 2 : 1);
    wf.nSamplesPerSec = (DWORD)(cfg->rate > 0 ? cfg->rate : 22050);
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = (WORD)(wf.nChannels * 2);
    wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign;
    wf.cbSize = 0;

    win.audio_event = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (win.audio_event == NULL) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "CreateEvent: %lu", (unsigned long)GetLastError());
        return -1;
    }
    rc = waveOutOpen(&win.wave, WAVE_MAPPER, &wf, (DWORD_PTR)win.audio_event, 0,
                     CALLBACK_EVENT);
    if (rc != MMSYSERR_NOERROR) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "waveOutOpen: %u", (unsigned)rc);
        win.wave = NULL;
        CloseHandle(win.audio_event);
        win.audio_event = NULL;
        return -1;
    }
    win.audio_frames = cfg->frames > 0 ? cfg->frames : 1024;
    win.audio_channels = (int32_t)wf.nChannels;
    win.audio_fill = fill;
    for (i = 0; i < SC3_WIN_AUDIO_BUFFERS; i++) {
        win.pcm[i] = (int16_t *)calloc((size_t)win.audio_frames * (size_t)win.audio_channels,
                                       sizeof(int16_t));
        if (win.pcm[i] == NULL) {
            win_close_audio();
            return -1;
        }
        memset(&win.hdr[i], 0, sizeof(win.hdr[i]));
        win.hdr[i].lpData = (LPSTR)win.pcm[i];
        win.hdr[i].dwBufferLength = (DWORD)(win.audio_frames * win.audio_channels
                                           * (int32_t)sizeof(int16_t));
        if (waveOutPrepareHeader(win.wave, &win.hdr[i], sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
            win_close_audio();
            return -1;
        }
        win.hdr[i].dwFlags |= WHDR_DONE;        /* ready to be filled */
    }
    win.audio_open = 1;
    /* the render runs on the thread from now on: end-of-sample callbacks wait
     * for the game's `poll` */
    sc3_mixer_set_threaded(1);
    win_audio_service();                        /* prime the queue */
    win.audio_quit = 0;
    win.audio_thread = CreateThread(NULL, 0, win_audio_thread, NULL, 0, NULL);
    if (win.audio_thread == NULL) {
        if (err != NULL && errcap > 0)
            snprintf(err, errcap, "CreateThread: %lu", (unsigned long)GetLastError());
        win_close_audio();
        return -1;
    }
    SetThreadPriority(win.audio_thread, THREAD_PRIORITY_HIGHEST);
    return 0;
}

static void win_close_audio(void)
{
    int i;

    if (win.audio_thread != NULL) {
        InterlockedExchange(&win.audio_quit, 1);
        if (win.audio_event != NULL)
            SetEvent(win.audio_event);
        WaitForSingleObject(win.audio_thread, INFINITE);
        CloseHandle(win.audio_thread);
        win.audio_thread = NULL;
    }
    win.audio_open = 0;
    sc3_mixer_set_threaded(0);
    if (win.wave != NULL) {
        waveOutReset(win.wave);
        for (i = 0; i < SC3_WIN_AUDIO_BUFFERS; i++)
            if (win.hdr[i].lpData != NULL)
                waveOutUnprepareHeader(win.wave, &win.hdr[i], sizeof(WAVEHDR));
        waveOutClose(win.wave);
        win.wave = NULL;
    }
    if (win.audio_event != NULL) {
        CloseHandle(win.audio_event);
        win.audio_event = NULL;
    }
    for (i = 0; i < SC3_WIN_AUDIO_BUFFERS; i++) {
        free(win.pcm[i]);
        win.pcm[i] = NULL;
        memset(&win.hdr[i], 0, sizeof(win.hdr[i]));
    }
    win.audio_fill = NULL;
}

static const sc3_platform win32_platform = {
    "win32", win_init, win_shutdown, win_poll, win_present, win_ticks_ms, win_sleep_ms,
    win_open_audio, win_close_audio
};

const sc3_platform *sc3_platform_win32(void)
{
    return &win32_platform;
}

/* The back buffer the backend owns: the game draws straight into the DIB, so no
 * per-frame copy is needed. */
uint8_t *sc3_platform_win32_backbuffer(int32_t *w, int32_t *h, int32_t *pitch);
uint8_t *sc3_platform_win32_backbuffer(int32_t *w, int32_t *h, int32_t *pitch)
{
    if (w)
        *w = win.w;
    if (h)
        *h = win.h;
    if (pitch)
        *pitch = win.w;
    return win.bits;
}
