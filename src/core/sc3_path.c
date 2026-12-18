/* Paths and file access, portable part. */
#include "sc3/sc3_path.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

/* MSVC has no S_ISREG; glibc hides S_IFREG in strict C11 but always has S_ISREG */
#ifndef S_ISREG
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#endif
/* PORT-ONLY: the same for directories - the launcher's browser walks them. */
#ifndef S_ISDIR
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#endif

#if defined(_WIN32)
#include <windows.h>
#else
#include <dirent.h>
#endif

#if defined(_WIN32)
#define SC3_SEP '\\'
#else
#define SC3_SEP '/'
#endif

static int is_sep(char c)
{
    return c == '/' || c == '\\';
}

int sc3_path_join(char *out, size_t cap, const char *dir, const char *name)
{
    size_t dlen;
    size_t nlen;

    if (out == NULL || cap == 0)
        return -1;
    if (dir == NULL || dir[0] == '\0') {
        if (name == NULL)
            name = "";
        nlen = strlen(name);
        if (nlen + 1 > cap)
            return -1;
        memcpy(out, name, nlen + 1);
        return (int)nlen;
    }
    dlen = strlen(dir);
    nlen = (name != NULL) ? strlen(name) : 0;
    /* Drop trailing separators, but keep a bare root: "D:\" + "909.Q" must give
     * "D:\909.Q", not "D:\\909.Q" - the original's "%s%03d.%s" concatenates
     * LEGEND.INI's PICDATA/VOCDATA/QDATA value as it is. */
    while (dlen > 1 && is_sep(dir[dlen - 1]))
        dlen--;
    if (dlen + 1 + nlen + 1 > cap)
        return -1;
    memcpy(out, dir, dlen);
    if (is_sep(dir[dlen - 1])) {
        if (nlen)
            memcpy(out + dlen, name, nlen);
        out[dlen + nlen] = '\0';
        return (int)(dlen + nlen);
    }
    out[dlen] = SC3_SEP;
    if (nlen)
        memcpy(out + dlen + 1, name, nlen);
    out[dlen + 1 + nlen] = '\0';
    return (int)(dlen + 1 + nlen);
}

int sc3_path_asset(char *out, size_t cap, const char *dir, int number, const char *ext)
{
    char name[32];
    int written;

    /* build_asset_path of the original: "%s%03d.%s" */
    written = snprintf(name, sizeof(name), "%03d.%s", number, ext ? ext : "");
    if (written < 0 || (size_t)written >= sizeof(name))
        return -1;
    return sc3_path_join(out, cap, dir, name);
}

int sc3_file_exists(const char *path)
{
    struct stat st;

    if (path == NULL || path[0] == '\0')
        return 0;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

int sc3_file_read_all(const char *path, uint8_t **data, size_t *size,
                      char *err, size_t errcap)
{
    FILE *f;
    long len;
    uint8_t *buf;
    size_t got;

    *data = NULL;
    *size = 0;
    f = fopen(path, "rb");
    if (f == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "cannot open %s", path);
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        if (err && errcap)
            snprintf(err, errcap, "cannot seek %s", path);
        return -1;
    }
    len = ftell(f);
    if (len <= 0) {
        fclose(f);
        if (err && errcap)
            snprintf(err, errcap, "%s is empty", path);
        return -1;
    }
    rewind(f);
    buf = (uint8_t *)malloc((size_t)len);
    if (buf == NULL) {
        fclose(f);
        if (err && errcap)
            snprintf(err, errcap, "out of memory reading %s", path);
        return -1;
    }
    got = fread(buf, 1, (size_t)len, f);
    fclose(f);
    if (got != (size_t)len) {
        free(buf);
        if (err && errcap)
            snprintf(err, errcap, "short read on %s (%lu of %ld)",
                     path, (unsigned long)got, len);
        return -1;
    }
    *data = buf;
    *size = (size_t)len;
    return 0;
}

int sc3_file_write_all(const char *path, const uint8_t *data, size_t size,
                       char *err, size_t errcap)
{
    FILE *f;
    size_t put;

    if (path == NULL || (size != 0 && data == NULL)) {
        if (err && errcap)
            snprintf(err, errcap, "nothing to write");
        return -1;
    }
    /* The caller names the temporary file (`<name>.part`), so this is the plain
     * write; the rename into place is the caller's, because only it knows what a
     * leftover is allowed to mean. */
    f = fopen(path, "wb");
    if (f == NULL) {
        if (err && errcap)
            snprintf(err, errcap, "cannot create %s", path);
        return -1;
    }
    put = size != 0 ? fwrite(data, 1, size, f) : 0;
    if (fclose(f) != 0 || put != size) {
        if (err && errcap)
            snprintf(err, errcap, "short write on %s (%lu of %lu)",
                     path, (unsigned long)put, (unsigned long)size);
        remove(path);
        return -1;
    }
    return 0;
}

static int ieq(const char *a, const char *b)
{
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

int sc3_path_resolve_ci(const char *dir, const char *name, char *out, size_t cap)
{
    if (dir == NULL || name == NULL || out == NULL || cap == 0)
        return -1;

#if defined(_WIN32)
    {
        WIN32_FIND_DATAA fd;
        HANDLE h;
        char pattern[SC3_PATH_MAX * 2];

        if (sc3_path_join(pattern, sizeof(pattern), dir, "*") < 0)
            return -1;
        h = FindFirstFileA(pattern, &fd);
        if (h == INVALID_HANDLE_VALUE)
            return -1;
        do {
            if (ieq(fd.cFileName, name)) {
                FindClose(h);
                return sc3_path_join(out, cap, dir, fd.cFileName);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
        return -1;
    }
#else
    {
        DIR *d = opendir(dir);
        struct dirent *ent;
        int found = -1;

        if (d == NULL)
            return -1;
        while ((ent = readdir(d)) != NULL) {
            if (ieq(ent->d_name, name)) {
                found = sc3_path_join(out, cap, dir, ent->d_name);
                break;
            }
        }
        closedir(d);
        return found;
    }
#endif
}

int sc3_path_dirname(const char *path, char *out, size_t cap)
{
    size_t n;

    if (path == NULL || out == NULL || cap == 0)
        return -1;
    n = strlen(path);
    while (n > 0 && !is_sep(path[n - 1]))
        n--;
    if (n == 0) {
        if (cap < 2)
            return -1;
        strcpy(out, ".");
        return 1;
    }
    if (n >= cap)
        n = cap - 1;
    memcpy(out, path, n);
    out[n] = '\0';
    return (int)n;
}

/* --- a directory listing ------------------------------------------------ */

/* The DOS wildcard a save list uses ("*.SAV"): '*' takes any run, '?' one
 * character, and a DOS name is compared without case. */
static int wild_match(const char *pattern, const char *name)
{
    while (*pattern) {
        if (*pattern == '*') {
            pattern++;
            if (*pattern == '\0')
                return 1;
            while (*name) {
                if (wild_match(pattern, name))
                    return 1;
                name++;
            }
            return wild_match(pattern, name);
        }
        if (*name == '\0')
            return 0;
        if (*pattern != '?' && tolower((unsigned char)*pattern) != tolower((unsigned char)*name))
            return 0;
        pattern++;
        name++;
    }
    return *name == '\0';
}

#if defined(_WIN32)

int sc3_path_find_first(const char *dir, const char *pattern, sc3_find *f)
{
    char spec[SC3_PATH_MAX * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    if (f == NULL)
        return -1;
    memset(f, 0, sizeof(*f));
    snprintf(f->dir, sizeof(f->dir), "%s", (dir != NULL) ? dir : "");
    snprintf(f->pattern, sizeof(f->pattern), "%s", (pattern != NULL) ? pattern : "*");
    if (sc3_path_join(spec, sizeof(spec), dir, f->pattern) < 0)
        return -1;
    h = FindFirstFileA(spec, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    f->state = (void *)h;
    for (;;) {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            snprintf(f->name, sizeof(f->name), "%s", fd.cFileName);
            f->size = fd.nFileSizeLow;
            return 0;
        }
        if (!FindNextFileA(h, &fd))
            break;
    }
    FindClose(h);
    f->state = NULL;
    return -1;
}

int sc3_path_find_next(sc3_find *f)
{
    WIN32_FIND_DATAA fd;

    if (f == NULL || f->state == NULL)
        return -1;
    for (;;) {
        if (!FindNextFileA((HANDLE)f->state, &fd))
            return -1;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            snprintf(f->name, sizeof(f->name), "%s", fd.cFileName);
            f->size = fd.nFileSizeLow;
            return 0;
        }
    }
}

void sc3_path_find_close(sc3_find *f)
{
    if (f != NULL && f->state != NULL) {
        FindClose((HANDLE)f->state);
        f->state = NULL;
    }
}

/* PORT-ONLY: the folder walk.  Windows' FindFirstFileA does not report "." and
 * "..", so the browser's "up" is the only way out of a directory. */
int sc3_path_dir_first(const char *dir, sc3_find *f)
{
    char spec[SC3_PATH_MAX * 2];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    if (f == NULL)
        return -1;
    memset(f, 0, sizeof(*f));
    f->dirs = 1;
    snprintf(f->dir, sizeof(f->dir), "%s", (dir != NULL) ? dir : "");
    snprintf(f->pattern, sizeof(f->pattern), "*");
    if (sc3_path_join(spec, sizeof(spec), f->dir, "*") < 0)
        return -1;
    h = FindFirstFileA(spec, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return -1;
    f->state = (void *)h;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            snprintf(f->name, sizeof(f->name), "%s", fd.cFileName);
            f->size = 0;
            return 0;
        }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    f->state = NULL;
    return -1;
}

int sc3_path_dir_next(sc3_find *f)
{
    WIN32_FIND_DATAA fd;

    if (f == NULL || f->state == NULL)
        return -1;
    while (FindNextFileA((HANDLE)f->state, &fd)) {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            snprintf(f->name, sizeof(f->name), "%s", fd.cFileName);
            f->size = 0;
            return 0;
        }
    }
    return -1;
}

#else

int sc3_path_find_first(const char *dir, const char *pattern, sc3_find *f)
{
    DIR *d;

    if (f == NULL)
        return -1;
    memset(f, 0, sizeof(*f));
    snprintf(f->dir, sizeof(f->dir), "%s", (dir != NULL && dir[0] != '\0') ? dir : ".");
    snprintf(f->pattern, sizeof(f->pattern), "%s", (pattern != NULL) ? pattern : "*");
    d = opendir(f->dir);
    if (d == NULL)
        return -1;
    f->state = (void *)d;
    return sc3_path_find_next(f);
}

int sc3_path_find_next(sc3_find *f)
{
    DIR *d;
    struct dirent *ent;

    if (f == NULL || f->state == NULL)
        return -1;
    d = (DIR *)f->state;
    while ((ent = readdir(d)) != NULL) {
        struct stat st;
        char path[SC3_PATH_MAX * 2];

        if (ent->d_name[0] == '.')
            continue;
        if (!wild_match(f->pattern, ent->d_name))
            continue;
        if (sc3_path_join(path, sizeof(path), f->dir, ent->d_name) < 0)
            continue;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        snprintf(f->name, sizeof(f->name), "%s", ent->d_name);
        f->size = (unsigned long)st.st_size;
        return 0;
    }
    return -1;
}

void sc3_path_find_close(sc3_find *f)
{
    if (f != NULL && f->state != NULL) {
        closedir((DIR *)f->state);
        f->state = NULL;
    }
}

/* PORT-ONLY: the folder walk - the same, for directories only. */
int sc3_path_dir_first(const char *dir, sc3_find *f)
{
    DIR *d;

    if (f == NULL)
        return -1;
    memset(f, 0, sizeof(*f));
    f->dirs = 1;
    snprintf(f->dir, sizeof(f->dir), "%s", (dir != NULL && dir[0] != '\0') ? dir : ".");
    snprintf(f->pattern, sizeof(f->pattern), "*");
    d = opendir(f->dir);
    if (d == NULL)
        return -1;
    f->state = (void *)d;
    return sc3_path_dir_next(f);
}

int sc3_path_dir_next(sc3_find *f)
{
    DIR *d;
    struct dirent *ent;

    if (f == NULL || f->state == NULL)
        return -1;
    d = (DIR *)f->state;
    while ((ent = readdir(d)) != NULL) {
        struct stat st;
        char path[SC3_PATH_MAX * 2];

        if (ent->d_name[0] == '.')
            continue;
        if (sc3_path_join(path, sizeof(path), f->dir, ent->d_name) < 0)
            continue;
        if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))
            continue;
        snprintf(f->name, sizeof(f->name), "%s", ent->d_name);
        f->size = 0;
        return 0;
    }
    return -1;
}

#endif

/* ======================================================================== */
/* PORT-ONLY: the installer's questions                                     */
/*                                                                          */
/* The original ran from one fixed directory and asked the machine nothing: */
/* its install path was the compile-time "C:\SC3\" and its data drives came  */
/* from LEGEND.INI.  A portable copy is started from wherever it was put - a */
/* memory stick, a shortcut, a file manager - so the directory of the        */
/* running executable is what every relative answer has to hang from.       */
/* ======================================================================== */

#if !defined(_WIN32)
#include <unistd.h>
#endif

int sc3_path_is_absolute(const char *p)
{
    if (p == NULL || p[0] == '\0')
        return 0;
#if defined(_WIN32)
    if (is_sep(p[0]))
        return 1;
    return p[1] == ':';
#else
    return is_sep(p[0]);
#endif
}

int sc3_path_is_dir(const char *path)
{
    struct stat st;

    if (path == NULL || path[0] == '\0')
        return 0;
    if (stat(path, &st) != 0)
        return 0;
    return S_ISDIR(st.st_mode) ? 1 : 0;
}

int sc3_path_mkdir(const char *path)
{
    if (path == NULL || path[0] == '\0')
        return -1;
    if (sc3_path_is_dir(path))
        return 0;
#if defined(_WIN32)
    if (CreateDirectoryA(path, NULL))
        return 0;
#else
    if (mkdir(path, 0777) == 0)
        return 0;
#endif
    return sc3_path_is_dir(path) ? 0 : -1;
}

int sc3_path_writable(const char *dir)
{
    char probe[SC3_PATH_MAX * 2];
    FILE *f;

    if (dir == NULL || dir[0] == '\0' || !sc3_path_is_dir(dir))
        return 0;
    if (sc3_path_join(probe, sizeof(probe), dir, ".sc3_write_probe") < 0)
        return 0;
    f = fopen(probe, "wb");
    if (f == NULL)
        return 0;
    fclose(f);
    remove(probe);
    return 1;
}

int sc3_path_normalize(char *out, size_t cap, const char *path)
{
    size_t n;

    if (out == NULL || cap == 0)
        return -1;
    if (path == NULL) {
        out[0] = '\0';
        return 0;
    }
    snprintf(out, cap, "%s", path);
    n = strlen(out);
    while (n > 1 && is_sep(out[n - 1])) {
        if (n == 3 && out[1] == ':')       /* "D:\" is a root, not a trail */
            break;
        out[--n] = '\0';
    }
    return (int)n;
}

int sc3_path_parent(char *out, size_t cap, const char *path)
{
    char tmp[SC3_PATH_MAX * 2];
    size_t n;

    if (out == NULL || cap == 0)
        return -1;
    if (path == NULL || path[0] == '\0') {
        snprintf(out, cap, ".");
        return 1;
    }
    snprintf(tmp, sizeof(tmp), "%s", path);
    sc3_path_normalize(tmp, sizeof(tmp), tmp);
    n = strlen(tmp);
    /* already a root?  "D:", "D:\", "/" answer with themselves */
    if ((n == 2 && tmp[1] == ':')) {
        if (cap < 4)
            return -1;
        out[0] = tmp[0];
        out[1] = ':';
        out[2] = SC3_SEP;
        out[3] = '\0';
        return 3;
    }
    if (n == 1 && is_sep(tmp[0])) {
        snprintf(out, cap, "%c", SC3_SEP);
        return 1;
    }
    while (n > 0 && !is_sep(tmp[n - 1]))       /* cut the last component */
        n--;
    if (n == 0) {                              /* a bare name: no directory */
        snprintf(out, cap, ".");
        return 1;
    }
    while (n > 1 && is_sep(tmp[n - 1]))        /* keep the root's separator */
        n--;
    if (n == 2 && tmp[1] == ':') {
        if (cap < 4)
            return -1;
        out[0] = tmp[0];
        out[1] = ':';
        out[2] = SC3_SEP;
        out[3] = '\0';
        return 3;
    }
    tmp[n] = '\0';
    snprintf(out, cap, "%s", tmp);
    return (int)n;
}

#if defined(_WIN32)

int sc3_path_exe_dir(char *out, size_t cap)
{
    char buf[SC3_PATH_MAX * 2];
    DWORD n = GetModuleFileNameA(NULL, buf, (DWORD)sizeof(buf));
    size_t len;

    if (out == NULL || cap == 0)
        return -1;
    if (n == 0 || n >= (DWORD)sizeof(buf))
        return -1;
    buf[n] = '\0';
    if (sc3_path_dirname(buf, out, cap) < 0)
        return -1;
    len = strlen(out);
    while (len > 1 && is_sep(out[len - 1]) && !(len == 3 && out[1] == ':'))
        out[--len] = '\0';
    return (int)len;
}

int sc3_path_drive_count(void)
{
    char buf[512];
    DWORD n = GetLogicalDriveStringsA((DWORD)sizeof(buf), buf);
    DWORD i = 0;
    int count = 0;

    if (n == 0 || n > sizeof(buf))
        return 0;
    while (i < n && buf[i] != '\0') {
        count++;
        i += (DWORD)(strlen(buf + i) + 1);
    }
    return count;
}

int sc3_path_drive(int index, char *out, size_t cap)
{
    char buf[512];
    DWORD n = GetLogicalDriveStringsA((DWORD)sizeof(buf), buf);
    DWORD i = 0;
    int k = 0;

    if (index < 0 || out == NULL || cap == 0)
        return -1;
    if (n == 0 || n > sizeof(buf))
        return -1;
    while (i < n && buf[i] != '\0') {
        if (k == index) {
            snprintf(out, cap, "%s", buf + i);
            return 0;
        }
        i += (DWORD)(strlen(buf + i) + 1);
        k++;
    }
    return -1;
}

#else
/* PORT-ONLY, and **never compiled**: this tree has no non-Windows build
 * (MSVC, 32-bit, is the only target - see README), so the POSIX half of the
 * path layer below is here to keep the layer portable on paper, in the same
 * shape as the POSIX half above.  Whoever builds it first owes it a test; it
 * is not claimed to work. */

int sc3_path_exe_dir(char *out, size_t cap)
{
    char buf[SC3_PATH_MAX * 2];
    ssize_t n;
    size_t len;

    if (out == NULL || cap == 0)
        return -1;
    n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) {
        snprintf(out, cap, ".");
        return 1;
    }
    buf[n] = '\0';
    if (sc3_path_dirname(buf, out, cap) < 0)
        return -1;
    len = strlen(out);
    while (len > 1 && is_sep(out[len - 1]))
        out[--len] = '\0';
    return (int)len;
}

int sc3_path_drive_count(void)
{
    return 1;
}

int sc3_path_drive(int index, char *out, size_t cap)
{
    if (index != 0 || out == NULL || cap == 0)
        return -1;
    snprintf(out, cap, "/");
    return 0;
}

#endif
