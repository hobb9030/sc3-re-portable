/* File access: the asset-path model of the original, made portable.
 *
 * Two things in the original are DOS specific and have to survive the port:
 *   * the asset path is built as `%s%03d.%s` (build_asset_path, ../src/files2.c),
 *     with the directories coming from LEGEND.INI keys PICDATA / VOCDATA / QDATA;
 *   * every file name on disk is DOS 8.3 upper case, which on Linux needs a
 *     case-insensitive lookup to be found at all.
 */
#ifndef SC3_PATH_H
#define SC3_PATH_H

#include "sc3_types.h"
#include <stdio.h>

#define SC3_PATH_MAX 512

/* Joins two path components with the host separator ('/' on POSIX, '\\' on
 * Windows) and normalises redundant separators. */
int sc3_path_join(char *out, size_t cap, const char *dir, const char *name);

/* build_asset_path: dir + "%03d" + "." + ext, e.g. ("D:\\", 0x38D, "Q")
 * -> "D:\909.Q".  Returns the length, or -1 when the buffer is too small. */
int sc3_path_asset(char *out, size_t cap, const char *dir, int number, const char *ext);

int sc3_file_exists(const char *path);

/* Reads a whole file into a malloc'ed buffer (the caller frees it).
 * Returns 0 on success, -1 with *err set on failure. */
int sc3_file_read_all(const char *path, uint8_t **data, size_t *size,
                      char *err, size_t errcap);

/* Writes a whole file the careful way: a `<path>.part` next to it first, then a
 * rename over the target, so an interrupted write never leaves a half file under
 * the real name.  Returns 0 on success, -1 with *err set.  (`fopen`/`rename`, so
 * it is subject to the same ASCII-path limitation as everything else here.) */
int sc3_file_write_all(const char *path, const uint8_t *data, size_t size,
                       char *err, size_t errcap);

/* Finds `name` inside `dir`, ignoring case, so that DOS 8.3 names resolve on a
 * case-sensitive file system.  Writes the real name found into `out`. */
int sc3_path_resolve_ci(const char *dir, const char *name, char *out, size_t cap);

/* Directory part of a path (the whole string when there is no separator). */
int sc3_path_dirname(const char *path, char *out, size_t cap);

/* --- a directory listing -------------------------------------------------
 * The original lists the save directory with INT 21h AH=4E/4F through the C
 * runtime's `_dos_findfirst`/`_dos_findnext`, filling the 44-byte DTA whose
 * `name` field (at +0x1E) holds the 8.3 file name of the hit.  The port needs
 * exactly that, so this is the same walk over `struct sc3_find`; `size` is there
 * because the DTA carries the file's size too, although the save list ignores it.
 *
 * `dir` may be NULL or "" (the current directory), `pattern` is a DOS wildcard
 * ("*.SAV", "000.SAV"); only files are reported, never directories.  The pair is
 * `find_first` returning 0 on a hit and `find_next` 0 on every further one;
 * `find_close` is safe on an exhausted or never-started iterator. */
#define SC3_FIND_NAME_MAX 260

typedef struct sc3_find {
    char name[SC3_FIND_NAME_MAX];   /* the file name as found ("000.SAV") */
    unsigned long size;             /* its size, as the DTA reports it    */
    char dir[SC3_PATH_MAX];         /* what the walk was started on       */
    char pattern[64];
    int  dirs;                      /* PORT-ONLY: the walk reports folders */
    void *state;                    /* the platform's iterator (private)  */
} sc3_find;

int  sc3_path_find_first(const char *dir, const char *pattern, sc3_find *f);
int  sc3_path_find_next(sc3_find *f);
void sc3_path_find_close(sc3_find *f);

/* --- PORT-ONLY: the folder walk ------------------------------------------
 * The launcher's folder browser (src/port/sc3_launcher.c) needs the opposite of
 * the save list: the *directories* of a directory, never the files.  Same
 * iterator, same "0 on a hit" convention.  "." and ".." are never reported: the
 * browser has its own "up", which stops at the root instead of walking out. */
int  sc3_path_dir_first(const char *dir, sc3_find *f);
int  sc3_path_dir_next(sc3_find *f);

/* --- PORT-ONLY: the few questions an installer asks about a path ---------
 * Everything below is about *installing* the port - where the executable is,
 * whether a directory can be written to, what a path's parent is - and none of
 * it has a counterpart in ../src, which ran from one fixed directory. */

/* The directory the running executable sits in (no trailing separator).  This
 * is the anchor a portable install needs: every relative answer in this port
 * used to come from the *current* directory, so a shortcut, or a file manager
 * that started the exe from elsewhere, changed what the port found. */
int sc3_path_exe_dir(char *out, size_t cap);

int sc3_path_is_dir(const char *path);
int sc3_path_is_absolute(const char *path);

/* One level; 0 when it exists afterwards (created or already a directory). */
int sc3_path_mkdir(const char *path);

/* Can a file be created in `dir`?  (A probe file is made and removed.) */
int sc3_path_writable(const char *dir);

/* The directory that contains `path`, without a trailing separator; the root
 * answers with itself, so a browser that walks up stops there. */
int sc3_path_parent(char *out, size_t cap, const char *path);

/* Drops trailing separators (keeping a bare root: "D:\" stays "D:\"). */
int sc3_path_normalize(char *out, size_t cap, const char *path);

/* The volumes a browser can start from: "D:\" on Windows, "/" elsewhere. */
int sc3_path_drive_count(void);
int sc3_path_drive(int i, char *out, size_t cap);

#endif /* SC3_PATH_H */
