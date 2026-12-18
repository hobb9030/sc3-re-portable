/* The port's run log and its breadcrumbs - see game_log.h.
 *
 * PORT-ONLY: the original has nothing like it.  It exists because a player's
 * crash report used to be "it closed": a Release build on Windows dies without
 * a word (the console window closes with it), and the only trace was what a
 * session could reproduce headless.  Now every run leaves `sc3_portable.log`
 * next to the game, and a crash appends a report to it (game_crash.c) with the
 * last steps the game took.
 *
 * The stamps come from the platform's monotonic clock (GetTickCount64 /
 * clock_gettime), not from the game's `get_ticks`, so a line is stamped even
 * before the game's clock exists and while it is paused.
 */
/* clock_gettime is POSIX, not C11 */
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif
#include "game_log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <time.h>
#endif

#define CRUMB_COUNT 256                 /* a power of two                   */
#define CRUMB_TEXT  56

struct crumb {
    unsigned long ms;
    unsigned long seq;
    unsigned      tag;              /* 0 = a plain crumb                */
    unsigned long repeats;          /* how many more with the same tag  */
    char          text[CRUMB_TEXT];
};

static FILE *log_file;
static char log_path_buf[1024];
static struct crumb crumbs[CRUMB_COUNT];
static unsigned long crumb_seq;         /* how many were ever recorded      */
static int log_clock_started;
#if defined(_WIN32)
static ULONGLONG log_t0;
#else
static struct timespec log_t0;
#endif

static void log_clock_start(void)
{
    if (log_clock_started)
        return;
    log_clock_started = 1;
#if defined(_WIN32)
    log_t0 = GetTickCount64();
#else
    clock_gettime(CLOCK_MONOTONIC, &log_t0);
#endif
}

unsigned long game_log_ms(void)
{
    log_clock_start();
#if defined(_WIN32)
    return (unsigned long)(GetTickCount64() - log_t0);
#else
    {
        struct timespec now;

        clock_gettime(CLOCK_MONOTONIC, &now);
        return (unsigned long)((now.tv_sec - log_t0.tv_sec) * 1000L
                               + (now.tv_nsec - log_t0.tv_nsec) / 1000000L);
    }
#endif
}

int game_log_open(const char *path)
{
    if (path == NULL || path[0] == '\0')
        return -1;
    if (log_file != NULL)
        game_log_close();
    log_clock_start();
    log_file = fopen(path, "w");
    if (log_file == NULL)
        return -1;
    snprintf(log_path_buf, sizeof(log_path_buf), "%s", path);
    return 0;
}

void game_log_close(void)
{
    if (log_file != NULL) {
        fflush(log_file);
        fclose(log_file);
        log_file = NULL;
    }
    log_path_buf[0] = '\0';
}

const char *game_log_path(void)
{
    return log_path_buf;
}

FILE *game_log_file(void)
{
    return log_file;
}

void game_log(const char *fmt, ...)
{
    va_list ap;
    unsigned long ms;

    if (log_file == NULL)
        return;
    ms = game_log_ms();
    fprintf(log_file, "[%6lu.%03lu] ", ms / 1000ul, ms % 1000ul);
    va_start(ap, fmt);
    vfprintf(log_file, fmt, ap);
    va_end(ap);
    fputc('\n', log_file);
    /* flushed per line: the point of the file is to survive the crash */
    fflush(log_file);
}

static void crumb_put(unsigned tag, const char *fmt, va_list ap)
{
    struct crumb *c;

    if (tag != 0 && crumb_seq > 0) {
        c = &crumbs[(crumb_seq - 1) & (CRUMB_COUNT - 1)];
        if (c->tag == tag) {
            c->ms = game_log_ms();
            c->repeats++;
            vsnprintf(c->text, sizeof(c->text), fmt, ap);
            return;
        }
    }
    c = &crumbs[crumb_seq & (CRUMB_COUNT - 1)];
    c->ms = game_log_ms();
    c->seq = crumb_seq;
    c->tag = tag;
    c->repeats = 0;
    vsnprintf(c->text, sizeof(c->text), fmt, ap);
    crumb_seq++;
}

void game_crumb(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    crumb_put(0, fmt, ap);
    va_end(ap);
}

void game_crumb_tagged(unsigned tag, const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    crumb_put(tag, fmt, ap);
    va_end(ap);
}

void game_crumb_dump(FILE *f, const char *prefix, int last_n)
{
    unsigned long n, first, i;

    if (f == NULL)
        return;
    n = crumb_seq < CRUMB_COUNT ? crumb_seq : CRUMB_COUNT;
    if (last_n > 0 && (unsigned long)last_n < n)
        n = (unsigned long)last_n;
    first = crumb_seq - n;
    for (i = first; i < crumb_seq; i++) {
        const struct crumb *c = &crumbs[i & (CRUMB_COUNT - 1)];

        fprintf(f, "%s#%-6lu [%6lu.%03lu] %s", prefix != NULL ? prefix : "", c->seq,
                c->ms / 1000ul, c->ms % 1000ul, c->text);
        if (c->repeats > 0)
            fprintf(f, "  (and %lu more like it before)", c->repeats);
        fputc('\n', f);
    }
}
