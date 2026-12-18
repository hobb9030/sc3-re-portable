/* The crash report of the game exe - see game_crash.c. */
#ifndef SC3_GAME_CRASH_H
#define SC3_GAME_CRASH_H

/* Installs the crash handlers (always; `SC3_CRASH_TRACE=0` turns them off).
 * Call once, early in main. */
void game_crash_trace_install(void);

/* Where the report goes: `<dir>/sc3_crash.txt`, besides the run log.  Without
 * a directory the report goes to the current directory. */
void game_crash_set_dir(const char *dir);

/* A window backend is up: a crash also shows a message box (a console that
 * closes with the process would hide the report otherwise). */
void game_crash_set_gui(int on);

/* Writes the report now (exception text, the stack, the breadcrumbs) - the
 * handlers call it; exposed for a self test. */
void game_crash_report(const char *what);

#endif /* SC3_GAME_CRASH_H */
