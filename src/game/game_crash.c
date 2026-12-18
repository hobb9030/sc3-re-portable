/* The crash report: where did the game die?
 *
 * PORT-ONLY.  A crash of a Release build used to be a window that vanished: the
 * console the exe runs in closes with it, and `SC3_CRASH_TRACE` (the old switch)
 * printed raw return addresses into that same console.  Now the handlers are
 * always installed and a crash writes `sc3_crash.txt` (and appends the same
 * report to the run log `sc3_portable.log`, game_log.c):
 *
 *   - what happened: the exception / signal, the faulting address;
 *   - the stack: function names and source lines when the build has its
 *     symbols (a PDB next to the exe on Windows - the MSVC Release build writes
 *     one; on Linux/macOS the frames are resolved with addr2line/atos), always
 *     module + offset;
 *   - the breadcrumbs: the last 64 steps the game took (screens, events,
 *     conversations, battles, files, story events - game_crumb()), so a
 *     report says *where in the game* it died even without symbols;
 *   - on Windows also `sc3_crash.dmp`, a minidump for a debugger.
 *
 * A window run also shows a message box naming the report.  `SC3_CRASH_TRACE=0`
 * turns all of it off (a debugger session may want the raw exception).
 *
 * Under AddressSanitizer the sanitizer keeps its own SEGV handler (its report is
 * better); the breadcrumbs are added to it through its death callback.
 */
/* sigaction/siginfo_t/sigaltstack and clock_gettime are POSIX, not C11 */
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif
#include "game_crash.h"
#include "game_log.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__SANITIZE_ADDRESS__)
#define SC3_CRASH_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define SC3_CRASH_ASAN 1
#endif
#endif

#if defined(SC3_CRASH_ASAN)
void __asan_set_death_callback(void (*callback)(void));
#endif

static char crash_dir[1024];
static int crash_gui;
static int crash_installed;
static volatile int crash_entered;

void game_crash_set_dir(const char *dir)
{
    snprintf(crash_dir, sizeof(crash_dir), "%s", dir != NULL ? dir : "");
}

void game_crash_set_gui(int on)
{
    crash_gui = on;
}

static void crash_report_path(char *out, size_t cap, const char *name)
{
    size_t n = strlen(crash_dir);

    if (n == 0)
        snprintf(out, cap, "%s", name);
    else if (crash_dir[n - 1] == '/' || crash_dir[n - 1] == '\\')
        snprintf(out, cap, "%s%s", crash_dir, name);
    else
        snprintf(out, cap, "%s/%s", crash_dir, name);
}

static void crash_header(FILE *f, const char *what)
{
    time_t now = time(NULL);
    char when[64];

    when[0] = '\0';
    if (now != (time_t)-1) {
        struct tm *tm = localtime(&now);

        if (tm != NULL)
            strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", tm);
    }
    fprintf(f, "==== sc3_portable crash report ====\n");
    fprintf(f, "time:  %s (%lu ms after start)\n", when, game_log_ms());
    fprintf(f, "build: %s %s\n", __DATE__, __TIME__);
    fprintf(f, "what:  %s\n", what != NULL ? what : "(unknown)");
}

static void crash_tail(FILE *f)
{
    fprintf(f, "\nthe last steps of the game, oldest first (the last line is where it was):\n");
    game_crumb_dump(f, "  ", 64);
    if (game_log_path()[0] != '\0')
        fprintf(f, "\nthe run log: %s\n", game_log_path());
    fprintf(f, "==== end of the report ====\n");
    fflush(f);
}

/* ======================================================================== */
#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>

static CONTEXT crash_ctx;               /* the faulting thread's registers  */
static int crash_have_ctx;
static EXCEPTION_POINTERS *crash_ep;

static const char *crash_exc_name(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:       return "access violation";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:  return "array bounds exceeded";
    case EXCEPTION_DATATYPE_MISALIGNMENT:  return "misaligned data";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:     return "float divide by zero";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:     return "integer divide by zero";
    case EXCEPTION_INT_OVERFLOW:           return "integer overflow";
    case EXCEPTION_ILLEGAL_INSTRUCTION:    return "illegal instruction";
    case EXCEPTION_IN_PAGE_ERROR:          return "in-page error";
    case EXCEPTION_PRIV_INSTRUCTION:       return "privileged instruction";
    case EXCEPTION_STACK_OVERFLOW:         return "stack overflow";
    case 0xC0000374ul:                     return "heap corruption (the frames are the heap "
                                                  "call that noticed it, not the bad write)";
    case 0xC0000409ul:                     return "stack buffer overrun / fail-fast";
    default:                               return "exception";
    }
}

static int crash_sym_ready;

static void crash_sym_init(void)
{
    char exe[MAX_PATH];
    char *slash;
    HANDLE proc = GetCurrentProcess();

    if (crash_sym_ready)
        return;
    crash_sym_ready = 1;
    /* the PDB lies next to the exe (the MSVC Release build writes it there) */
    exe[0] = '\0';
    GetModuleFileNameA(NULL, exe, sizeof(exe));
    slash = strrchr(exe, '\\');
    if (slash != NULL)
        *slash = '\0';
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_LOAD_LINES | SYMOPT_DEFERRED_LOADS
                  | SYMOPT_FAIL_CRITICAL_ERRORS);
    SymInitialize(proc, exe[0] != '\0' ? exe : NULL, TRUE);
}

static void crash_print_frame(FILE *f, int i, DWORD64 addr)
{
    union {
        SYMBOL_INFO si;
        char buf[sizeof(SYMBOL_INFO) + 256];
    } u;
    IMAGEHLP_LINE64 line;
    DWORD64 disp = 0;
    DWORD ldisp = 0;
    HMODULE mod = NULL;
    char modpath[MAX_PATH];
    const char *modname = "?";

    modpath[0] = '\0';
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS
                               | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(ULONG_PTR)addr, &mod) && mod != NULL) {
        GetModuleFileNameA(mod, modpath, sizeof(modpath));
        modname = strrchr(modpath, '\\') != NULL ? strrchr(modpath, '\\') + 1 : modpath;
    }
    fprintf(f, "  #%-2d %s+0x%lx", i, modname,
            mod != NULL ? (unsigned long)(addr - (DWORD64)(ULONG_PTR)mod) : 0ul);
    memset(&u, 0, sizeof(u));
    u.si.SizeOfStruct = sizeof(SYMBOL_INFO);
    u.si.MaxNameLen = 255;
    if (SymFromAddr(GetCurrentProcess(), addr, &disp, &u.si))
        fprintf(f, "  %s+0x%lx", u.si.Name, (unsigned long)disp);
    memset(&line, 0, sizeof(line));
    line.SizeOfStruct = sizeof(line);
    if (SymGetLineFromAddr64(GetCurrentProcess(), addr, &ldisp, &line))
        fprintf(f, "  (%s:%lu)", line.FileName, (unsigned long)line.LineNumber);
    fputc('\n', f);
}

static void crash_stack(FILE *f)
{
    STACKFRAME64 sf;
    CONTEXT c;
    DWORD machine;
    int i;

    if (!crash_have_ctx) {
        RtlCaptureContext(&crash_ctx);
        crash_have_ctx = 1;
    }
    crash_sym_init();
    c = crash_ctx;
    memset(&sf, 0, sizeof(sf));
#if defined(_M_IX86) || defined(__i386__)
    machine = IMAGE_FILE_MACHINE_I386;
    sf.AddrPC.Offset = c.Eip;
    sf.AddrFrame.Offset = c.Ebp;
    sf.AddrStack.Offset = c.Esp;
#elif defined(_M_X64) || defined(__x86_64__)
    machine = IMAGE_FILE_MACHINE_AMD64;
    sf.AddrPC.Offset = c.Rip;
    sf.AddrFrame.Offset = c.Rbp;
    sf.AddrStack.Offset = c.Rsp;
#elif defined(_M_ARM64) || defined(__aarch64__)
    machine = IMAGE_FILE_MACHINE_ARM64;
    sf.AddrPC.Offset = c.Pc;
    sf.AddrFrame.Offset = c.Fp;
    sf.AddrStack.Offset = c.Sp;
#else
    fprintf(f, "  (no stack walk for this CPU)\n");
    return;
#endif
    sf.AddrPC.Mode = AddrModeFlat;
    sf.AddrFrame.Mode = AddrModeFlat;
    sf.AddrStack.Mode = AddrModeFlat;
    fprintf(f, "\nthe stack (innermost first):\n");
    for (i = 0; i < 48; i++) {
        if (!StackWalk64(machine, GetCurrentProcess(), GetCurrentThread(), &sf, &c, NULL,
                         SymFunctionTableAccess64, SymGetModuleBase64, NULL))
            break;
        if (sf.AddrPC.Offset == 0)
            break;
        crash_print_frame(f, i, sf.AddrPC.Offset);
    }
}

static void crash_minidump(char *out, size_t cap)
{
    HANDLE h;
    MINIDUMP_EXCEPTION_INFORMATION mei;

    crash_report_path(out, cap, "sc3_crash.dmp");
    h = CreateFileA(out, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        out[0] = '\0';
        return;
    }
    mei.ThreadId = GetCurrentThreadId();
    mei.ExceptionPointers = crash_ep;
    mei.ClientPointers = FALSE;
    if (!MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), h,
                           (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithDataSegs),
                           crash_ep != NULL ? &mei : NULL, NULL, NULL))
        out[0] = '\0';
    CloseHandle(h);
}

static void crash_platform_body(FILE *f)
{
    if (crash_ep != NULL && crash_ep->ExceptionRecord != NULL) {
        EXCEPTION_RECORD *r = crash_ep->ExceptionRecord;

        fprintf(f, "code:  0x%08lx (%s) at %p\n", (unsigned long)r->ExceptionCode,
                crash_exc_name(r->ExceptionCode), r->ExceptionAddress);
        if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
            fprintf(f, "       a %s of address %p\n",
                    r->ExceptionInformation[0] == 0 ? "read"
                    : r->ExceptionInformation[0] == 1 ? "write" : "execution",
                    (void *)r->ExceptionInformation[1]);
    }
    fprintf(f, "exe base: %p\n", (void *)GetModuleHandleA(NULL));
    crash_stack(f);
}

#else /* ===================================== POSIX ========================= */

#include <unistd.h>
#if defined(__GLIBC__) || defined(__APPLE__)
#include <execinfo.h>
#define SC3_CRASH_BACKTRACE 1
#endif

static void crash_platform_body(FILE *f)
{
#if defined(SC3_CRASH_BACKTRACE)
    void *frames[48];
    int n = backtrace(frames, 48);

    fprintf(f, "\nthe stack (innermost first; resolve with addr2line -e <exe> or atos):\n");
    fflush(f);
    backtrace_symbols_fd(frames, n, fileno(f));
#else
    fprintf(f, "\n(no backtrace on this C library)\n");
#endif
}

#endif

/* ======================================================================== */

static void crash_write(FILE *f, const char *what)
{
    crash_header(f, what);
    crash_platform_body(f);
    crash_tail(f);
}

void game_crash_report(const char *what)
{
    char path[1100];
    FILE *f;

    crash_report_path(path, sizeof(path), "sc3_crash.txt");
    f = fopen(path, "w");
    if (f != NULL) {
        crash_write(f, what);
        fclose(f);
    }
    if (game_log_file() != NULL)
        crash_write(game_log_file(), what);
    crash_write(stderr, what);
    fprintf(stderr, "the crash report: %s\n", f != NULL ? path : "(could not be written)");
#if defined(_WIN32)
    {
        char dump[1100];

        crash_minidump(dump, sizeof(dump));
        if (dump[0] != '\0')
            fprintf(stderr, "the minidump: %s\n", dump);
        if (crash_gui) {
            char msg[1400];

            snprintf(msg, sizeof(msg),
                     "Star Control 3 (sc3_portable) has crashed.\n\n%s\n\n"
                     "The report was written to:\n%s\n%s%s",
                     what != NULL ? what : "", f != NULL ? path : "(could not be written)",
                     dump[0] != '\0' ? "and a minidump to:\n" : "", dump);
            MessageBoxA(NULL, msg, "sc3_portable crash", MB_OK | MB_ICONERROR | MB_TOPMOST);
        }
    }
#endif
}

#if defined(_WIN32)
static void crash_from_seh(EXCEPTION_POINTERS *ep)
{
    char what[160];

    if (crash_entered)
        return;
    crash_entered = 1;
    crash_ep = ep;
    if (ep != NULL && ep->ContextRecord != NULL) {
        crash_ctx = *ep->ContextRecord;
        crash_have_ctx = 1;
    }
    snprintf(what, sizeof(what), "%s (0x%08lx)",
             ep != NULL && ep->ExceptionRecord != NULL
                 ? crash_exc_name(ep->ExceptionRecord->ExceptionCode) : "exception",
             ep != NULL && ep->ExceptionRecord != NULL
                 ? (unsigned long)ep->ExceptionRecord->ExceptionCode : 0ul);
    game_crash_report(what);
}

static LONG WINAPI crash_unhandled(EXCEPTION_POINTERS *ep)
{
    crash_from_seh(ep);
    return EXCEPTION_EXECUTE_HANDLER;   /* the report is written: end the process */
}

/* The two codes the unhandled filter may never see: the heap manager and the
 * stack cookie check end the process from inside the call that noticed. */
static LONG WINAPI crash_vectored(EXCEPTION_POINTERS *ep)
{
    if (ep != NULL && ep->ExceptionRecord != NULL) {
        DWORD code = ep->ExceptionRecord->ExceptionCode;

        if (code == 0xC0000374ul || code == 0xC0000409ul)
            crash_from_seh(ep);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

static void crash_on_abort(int sig)
{
    (void)sig;
    if (crash_entered)
        return;
    crash_entered = 1;
    game_crash_report("abort() - an assertion or the C runtime gave up");
    signal(SIGABRT, SIG_DFL);
}
#else
static void crash_on_signal(int sig, siginfo_t *si, void *uc)
{
    char what[160];
    const char *name = sig == SIGSEGV ? "SIGSEGV (invalid memory access)"
                     : sig == SIGBUS ? "SIGBUS (bus error)"
                     : sig == SIGILL ? "SIGILL (illegal instruction)"
                     : sig == SIGFPE ? "SIGFPE (arithmetic error, e.g. a division by zero)"
                     : sig == SIGABRT ? "SIGABRT (abort: an assertion or the C library)"
                     : "a signal";

    (void)uc;
    if (!crash_entered) {
        crash_entered = 1;
        snprintf(what, sizeof(what), "%s, address %p", name, si != NULL ? si->si_addr : NULL);
        game_crash_report(what);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}
#endif

#if defined(SC3_CRASH_ASAN)
static void crash_asan_death(void)
{
    fprintf(stderr, "\nsc3_portable: the last steps of the game, oldest first:\n");
    game_crumb_dump(stderr, "  ", 64);
    if (game_log_file() != NULL) {
        fprintf(game_log_file(), "\n==== AddressSanitizer stopped the run; the last steps ====\n");
        game_crumb_dump(game_log_file(), "  ", 64);
        fflush(game_log_file());
    }
}
#endif

void game_crash_trace_install(void)
{
    const char *on = getenv("SC3_CRASH_TRACE");

    if (crash_installed || (on != NULL && strcmp(on, "0") == 0))
        return;
    crash_installed = 1;
#if defined(SC3_CRASH_ASAN)
    __asan_set_death_callback(crash_asan_death);
#elif defined(_WIN32)
    {
        ULONG guarantee = 64 * 1024;    /* room for the report on a stack overflow */

        SetThreadStackGuarantee(&guarantee);
    }
    SetUnhandledExceptionFilter(crash_unhandled);
    AddVectoredExceptionHandler(1, crash_vectored);
    signal(SIGABRT, crash_on_abort);
#else
    {
        static char altstack[64 * 1024];
        stack_t ss;
        struct sigaction sa;
        static const int sigs[] = { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT };
        unsigned i;

        memset(&ss, 0, sizeof(ss));
        ss.ss_sp = altstack;
        ss.ss_size = sizeof(altstack);
        sigaltstack(&ss, NULL);
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = crash_on_signal;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);
        for (i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++)
            sigaction(sigs[i], &sa, NULL);
    }
#endif
}
