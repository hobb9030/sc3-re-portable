/* The self test runner used by ctest. */
#include "sc3/sc3_selftest.h"

#include <stdio.h>
#include <stdlib.h>

/* --- `SC3_CRASH_TRACE`: where did it die? -------------------------------
 * A crash of the suite is a bare `0xC0000374` (heap corruption) with no stack:
 * Windows' heap manager raises it inside whatever allocation touched the corrupted
 * block, and without a debugger there is nothing to read.  With this switch the
 * runner installs its own last-chance filter and prints the exception code and the
 * faulting instruction address, which the linker's map file resolves to a function
 * (`/MAP`, see `STATUS.md`'s "Next" item 1).  Win32 is declared here rather than
 * including `windows.h`, which the tests' own target does not need. */
#if defined(_WIN32)
typedef struct sc3_exception_record {
    unsigned long code;
    unsigned long flags;
    struct sc3_exception_record *next;
    void *address;
    unsigned long nparams;
    unsigned long long info[15];
} sc3_exception_record;

typedef struct sc3_exception_pointers {
    sc3_exception_record *record;
    void *context;
} sc3_exception_pointers;

typedef long (__stdcall *sc3_top_level_filter)(sc3_exception_pointers *);
__declspec(dllimport) sc3_top_level_filter __stdcall SetUnhandledExceptionFilter(
    sc3_top_level_filter filter);
/* A `0xC0000374` never reaches the unhandled filter (the heap manager reports it
 * as a fatal failure), so the switch installs a *vectored* handler as well: that
 * one sees every first-chance exception and prints the address before the process
 * dies. */
__declspec(dllimport) void *__stdcall AddVectoredExceptionHandler(
    unsigned long first, sc3_top_level_filter handler);
__declspec(dllimport) unsigned short __stdcall RtlCaptureStackBackTrace(unsigned long skip,
                                                                       unsigned long count,
                                                                       void **frames,
                                                                       unsigned long *hash);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *name);

static long __stdcall crash_filter(sc3_exception_pointers *ep)
{
    if (ep != NULL && ep->record != NULL) {
        void *frames[24];
        unsigned short n, i;

        fprintf(stderr, "SC3_CRASH_TRACE: exception %#lx at instruction %p\n",
                (unsigned long)ep->record->code, ep->record->address);
        fprintf(stderr, "SC3_CRASH_TRACE: the image is based at %p (the map file's "
                        "addresses are RVA + 0x00400000)\n", GetModuleHandleA(NULL));
        if (ep->record->code == 0xC0000374ul)
            fputs("SC3_CRASH_TRACE: that is STATUS_HEAP_CORRUPTION - the address is "
                  "the heap call that noticed it, not the write; the frames below are "
                  "the callers to resolve against the map file\n", stderr);
        n = RtlCaptureStackBackTrace(0, 24, frames, NULL);
        for (i = 0; i < n; i++)
            fprintf(stderr, "  frame %2u: %p\n", (unsigned)i, frames[i]);
        fflush(stderr);
    }
    return 0;                           /* EXCEPTION_CONTINUE_SEARCH: die as usual */
}
#endif

int main(void)
{
    int rc;

    /* Unbuffered: a crash in a test must still show which test was running. */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
#if defined(_WIN32)
    if (getenv("SC3_CRASH_TRACE") != NULL) {
        SetUnhandledExceptionFilter(crash_filter);
        AddVectoredExceptionHandler(1, crash_filter);
    }
#endif
    rc = sc3_selftest_run(NULL, 1);

    if (rc == SC3_SELFTEST_SKIPPED) {
        printf("SKIPPED: no SC3.EXE to check the data layer against\n");
        return SC3_SELFTEST_SKIPPED;
    }
    return rc == SC3_SELFTEST_OK ? 0 : 1;
}
