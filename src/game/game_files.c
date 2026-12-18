/* The asset-file layer on top of memory. */
#include "game_files.h"
#include "game_log.h"

#include "sc3/sc3_path.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SC3_MAX_ASSET_FILES 8

typedef struct asset_slot {
    int      used;
    int      kind;
    int      number;
    int      writable;                  /* a "w+b" path slot: write back on close */
    int      stream;                    /* backed by a FILE *, never read whole   */
    FILE    *fp;                        /* the stream's file                      */
    char     path[SC3_PATH_MAX];        /* non-empty when opened by name          */
    uint8_t *data;
    size_t   size;
    size_t   cap;
    size_t   pos;
} asset_slot;

static asset_slot slots[SC3_MAX_ASSET_FILES];
static char data_dir[SC3_PATH_MAX] = ".";
static char game_dir[SC3_PATH_MAX];
static int  game_dir_set;

/* --- ../src/files2.c: the asset path layer -------------------------------
 * `asset_base` is not a directory: the image's own initial value is the
 * *prefix* "STAR" (0x0A0060), which is what makes "%s%03d.%s" produce the CD's
 * "STAR210.PIC".  `game_paths[]` are the six per-kind directories
 * (0 PIC, 1 RGN, 2 FNT, 3 VOC, 4 Q, 5 SAV), set from LEGEND.INI's
 * PICDATA/VOCDATA/QDATA/SAVEDATA by `init_game_paths`.
 *
 * The port keeps both *and* its own data/game directories: the CD's data set
 * lives where --data says, not in the CWD the original resolved a bare name
 * against, so a prefixed name is tried in those directories as well. */
static char asset_base[SC3_PATH_MAX] = "STAR";
static char game_paths[6][SC3_PATH_MAX];

static const char *const kind_ext[] = { "PIC", "RGN", "FNT", "VOC", "Q", "SAV" };

void set_ini_base(char *base)
{
    if (base == NULL)
        asset_base[0] = '\0';
    else
        snprintf(asset_base, sizeof(asset_base), "%s", base);
}

/* ../src/files2.c:31 - the trailing separator is stripped, the path is kept */
void set_game_path(int n, char *path)
{
    size_t len;

    if (n < 0 || n >= 6)
        return;
    if (path == NULL || *path == '\0') {
        game_paths[n][0] = '\0';
        return;
    }
    snprintf(game_paths[n], sizeof(game_paths[n]), "%s", path);
    len = strlen(game_paths[n]);
    if (len > 0 && (game_paths[n][len - 1] == '\\' || game_paths[n][len - 1] == '/'))
        game_paths[n][len - 1] = '\0';
}

const char *game_files_kind_dir(int n)
{
    if (n < 0 || n >= 6)
        return NULL;
    return game_paths[n][0] != '\0' ? game_paths[n] : NULL;
}

/* ../src/files2.c:48 - "<dir>\<name>", or the name alone for an empty dir */
char *game_path_join(int n, char *name)
{
    static char path_buf[SC3_PATH_MAX];
    const char *dir;

    if (n < 0 || n >= 6 || name == NULL)
        return name;
    dir = game_paths[n];
    if (dir[0] != '\0' && sc3_path_join(path_buf, sizeof(path_buf), dir, name) >= 0)
        return path_buf;
    snprintf(path_buf, sizeof(path_buf), "%s", name);
    return path_buf;
}

/* ../src/files2.c:43 - does the file the path names exist? */
int file_exists(char *path)
{
    return path != NULL && sc3_file_exists(path);
}

/* ../src/files2.c:60 - the original's answer for an asset, verbatim:
 * sprintf("%s%03d.%s", asset_base, n, ext), and if that is not there, the same
 * name under the kind's own directory. */
char *build_asset_path(int kind, int n)
{
    static char asset_path_buf[SC3_PATH_MAX];
    char name[64];

    asset_path_buf[0] = '\0';
    if (asset_base[0] == '\0')
        return asset_path_buf;
    if (kind < 0 || kind >= (int)(sizeof(kind_ext) / sizeof(kind_ext[0])))
        return asset_path_buf;
    snprintf(name, sizeof(name), "%s%03d.%s", asset_base, n, kind_ext[kind]);
    if (file_exists(name)) {
        snprintf(asset_path_buf, sizeof(asset_path_buf), "%s", name);
        return asset_path_buf;
    }
    return game_path_join(kind, name);
}


void game_files_set_data_dir(const char *dir)
{
    if (dir == NULL || dir[0] == '\0')
        snprintf(data_dir, sizeof(data_dir), ".");
    else
        snprintf(data_dir, sizeof(data_dir), "%s", dir);
}

const char *game_files_data_dir(void)
{
    return data_dir;
}

void game_files_set_game_dir(const char *dir)
{
    if (dir == NULL || dir[0] == '\0') {
        game_dir_set = 0;
        game_dir[0] = '\0';
        return;
    }
    snprintf(game_dir, sizeof(game_dir), "%s", dir);
    game_dir_set = 1;
}

const char *game_files_game_dir(void)
{
    return game_dir_set ? game_dir : NULL;
}

/* PORT-ONLY: the port's own LEGEND.INI (see game_files.h). */
static char ini_home[SC3_PATH_MAX];
static int  ini_home_set;

void game_files_set_ini_home(const char *dir)
{
    if (dir == NULL || dir[0] == '\0') {
        ini_home_set = 0;
        ini_home[0] = '\0';
        return;
    }
    snprintf(ini_home, sizeof(ini_home), "%s", dir);
    ini_home_set = 1;
}

const char *game_files_ini_home(void)
{
    if (ini_home_set)
        return ini_home;
    /* `SC3_INI_HOME`: the same home, named by the environment.  A test run or a
     * CI job that must not touch the player's install points this at a directory
     * of its own - it is also how the suite is checked against the *reference*
     * LEGEND.INI without editing anybody's game tree. */
    {
        const char *env = getenv("SC3_INI_HOME");

        if (env != NULL && env[0] != '\0')
            return env;
    }
    return NULL;
}

int game_files_open_count(void)
{
    int i;
    int n = 0;

    for (i = 0; i < SC3_MAX_ASSET_FILES; i++)
        n += slots[i].used ? 1 : 0;
    return n;
}

/* build_asset_path + open_handle of ../src/files2.c, and then the CD's own
 * fallbacks the port has always had.  The order is: the original's answer for
 * the asset (the "STAR" prefix, then the kind's LEGEND.INI directory), then that
 * same name inside the port's data and game directories, then the CD set's two
 * spellings, then the movies' `Q\` subdirectory. */
static int resolve_asset_path(int kind, int number, char *out, size_t cap)
{
    char name[64];
    const char *ext;
    const char *dirs[2];
    char joined[SC3_PATH_MAX];
    int d;
    int pass;

    if (kind < 0 || kind >= (int)(sizeof(kind_ext) / sizeof(kind_ext[0])))
        return 0;
    if (out == NULL || cap == 0)
        return 0;
    ext = kind_ext[kind];
    dirs[0] = data_dir;
    dirs[1] = game_dir_set ? game_dir : NULL;

    /* 1. the original's own answer (build_asset_path): "<prefix><nnn>.<ext>",
     *    or "<LEGEND.INI's directory>\<that name>" when the prefix is not in
     *    the current directory.  Tested as it stands, then under both of the
     *    port's directories - a bare DOS name resolved against the CWD is not
     *    where the CD's data set lives. */
    snprintf(name, sizeof(name), "%s%03d.%s", asset_base, number, ext);
    if (asset_base[0] != '\0') {
        const char *p = build_asset_path(kind, number);

        if (p[0] != '\0' && sc3_file_exists(p)) {
            snprintf(out, cap, "%s", p);
            return 1;
        }
        if (p[0] != '\0' && (p[0] == '\\' || p[0] == '/'
                             || (p[1] == ':' && p[2] != '\0'))
                && sc3_file_exists(p)) {
            snprintf(out, cap, "%s", p);
            return 1;
        }
        for (d = 0; d < 2; d++) {
            if (dirs[d] == NULL || dirs[d][0] == '\0')
                continue;
            if (sc3_path_join(joined, sizeof(joined), dirs[d], name) >= 0
                    && sc3_file_exists(joined)) {
                snprintf(out, cap, "%s", joined);
                return 1;
            }
        }
    }

    for (d = 0; d < 2; d++) {
        if (dirs[d] == NULL || dirs[d][0] == '\0')
            continue;
        for (pass = 0; pass < 2; pass++) {
            if (pass == 0)
                snprintf(name, sizeof(name), "%03d.%s", number, ext);
            else
                snprintf(name, sizeof(name), "STAR%03d.%s", number, ext);
            if (sc3_path_join(joined, sizeof(joined), dirs[d], name) >= 0
                    && sc3_file_exists(joined)) {
                snprintf(out, cap, "%s", joined);
                return 1;
            }
            if (sc3_path_resolve_ci(dirs[d], name, out, cap) > 0)
                return 1;
            /* The movies live in a subdirectory of the data directory (the CD
             * puts them in `Q\`, LEGEND.INI's `QDATA=D:\Q\`), so a kind-4 asset
             * is looked for there too. */
            if (kind == 4) {
                char sub[SC3_PATH_MAX];
                char qname[64];

                snprintf(qname, sizeof(qname), "Q/%s", name);
                if (sc3_path_join(joined, sizeof(joined), dirs[d], qname) >= 0
                        && sc3_file_exists(joined)) {
                    snprintf(out, cap, "%s", joined);
                    return 1;
                }
                if (sc3_path_join(sub, sizeof(sub), dirs[d], "Q") >= 0
                        && sc3_path_resolve_ci(sub, name, out, cap) > 0)
                    return 1;
            }
        }
    }
    return 0;
}

static int load_asset(int kind, int number, asset_slot *slot)
{
    char path[SC3_PATH_MAX];
    char err[256];

    if (!resolve_asset_path(kind, number, path, sizeof(path)))
        return 0;
    err[0] = '\0';
    return sc3_file_read_all(path, &slot->data, &slot->size, err, sizeof(err)) == 0;
}

int open_asset_file(int kind, int n)
{
    int i;

    game_crumb("asset kind %d #%d", kind, n);
    for (i = 0; i < SC3_MAX_ASSET_FILES; i++)
        if (!slots[i].used)
            break;
    if (i == SC3_MAX_ASSET_FILES)
        return 0;

    memset(&slots[i], 0, sizeof(slots[i]));
    if (!load_asset(kind, n, &slots[i])) {
        free(slots[i].data);
        memset(&slots[i], 0, sizeof(slots[i]));
        return 0;
    }
    slots[i].used = 1;
    slots[i].kind = kind;
    slots[i].number = n;
    slots[i].pos = 0;
    return i + 1;                       /* handle 1..SC3_MAX_ASSET_FILES */
}

static asset_slot *slot_of(int fh)
{
    if (fh < 1 || fh > SC3_MAX_ASSET_FILES)
        return NULL;
    return slots[fh - 1].used ? &slots[fh - 1] : NULL;
}

/* The same asset, opened as a *stream*: the handle then seeks and reads the
 * file where it lies instead of holding it in memory.  This is what the sound
 * bank needs - `STAR001.VOC` is 276 MB, and only its directory (15 518 bytes)
 * and one record (a few hundred KB) are ever wanted. */
int open_asset_file_stream(int kind, int n)
{
    char path[SC3_PATH_MAX];
    FILE *f;
    long size;
    int i;

    if (!resolve_asset_path(kind, n, path, sizeof(path)))
        return 0;
    for (i = 0; i < SC3_MAX_ASSET_FILES; i++)
        if (!slots[i].used)
            break;
    if (i == SC3_MAX_ASSET_FILES)
        return 0;
    f = fopen(path, "rb");
    if (f == NULL)
        return 0;
    memset(&slots[i], 0, sizeof(slots[i]));
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0) {
        fclose(f);
        return 0;
    }
    fseek(f, 0, SEEK_SET);
    slots[i].fp = f;
    slots[i].stream = 1;
    slots[i].used = 1;
    slots[i].kind = kind;
    slots[i].number = n;
    slots[i].size = (size_t)size;
    slots[i].pos = 0;
    snprintf(slots[i].path, sizeof(slots[i].path), "%s", path);
    return i + 1;
}

void file_close(int fh)
{
    asset_slot *s = slot_of(fh);

    if (s == NULL)
        return;
    if (s->fp != NULL)
        fclose(s->fp);
    free(s->data);
    memset(s, 0, sizeof(*s));
}

int file_read(int fh, void *buf, unsigned n)
{
    asset_slot *s = slot_of(fh);
    size_t avail;

    if (s == NULL || buf == NULL)
        return 0;
    if (s->stream) {
        size_t got = fread(buf, 1, (size_t)n, s->fp);
        long at = ftell(s->fp);

        s->pos = at >= 0 ? (size_t)at : s->pos + got;
        return (int)got;
    }
    avail = s->size - s->pos;
    if ((size_t)n > avail)
        n = (unsigned)avail;
    if (n != 0)
        memcpy(buf, s->data + s->pos, n);
    s->pos += n;
    return (int)n;
}

int read_handle(int fh, void *buf, int n)
{
    return file_read(fh, buf, (unsigned)n);
}

/* ../src/files2.c: the bank's directory starts with a little-endian word. */
int file_read_word(int fh)
{
    unsigned char b[2];

    if (file_read(fh, b, 2) != 2)
        return -1;
    return (int)((unsigned)b[0] | ((unsigned)b[1] << 8));
}

/* ../src/files.h's seek_handle(n, pos, how) - the port only ever seeks from the
 * start (how == 0), which is what every ported caller passes. */
int seek_handle(int fh, long pos, int how)
{
    SC3_UNUSED(how);
    asset_slot *s = slot_of(fh);

    if (s == NULL)
        return -1;
    if (s->stream) {
        if (fseek(s->fp, pos, SEEK_SET) != 0)
            return -1;
        s->pos = (size_t)pos;
        return 0;
    }
    if (pos < 0 || (size_t)pos > s->size)
        return -1;
    s->pos = (size_t)pos;
    return 0;
}

void seek_asset(int fh, unsigned pos)
{
    asset_slot *s = slot_of(fh);

    if (s == NULL)
        return;
    if (s->stream) {
        (void)seek_handle(fh, (long)pos, 0);
        return;
    }
    s->pos = (pos <= s->size) ? pos : s->size;
}

unsigned tell_handle(int fh)
{
    asset_slot *s = slot_of(fh);

    if (s == NULL)
        return 0;
    if (s->stream) {
        long p = ftell(s->fp);

        return p >= 0 ? (unsigned)p : 0;
    }
    return (unsigned)s->pos;
}

int file_getc(int fh)
{
    asset_slot *s = slot_of(fh);
    unsigned char c;

    if (s == NULL)
        return -1;
    if (s->stream) {
        int ch = fgetc(s->fp);
        long at;

        if (ch == EOF)
            return -1;
        at = ftell(s->fp);
        s->pos = at >= 0 ? (size_t)at : s->pos + 1;
        return ch;
    }
    if (file_read(fh, &c, 1) != 1)
        return -1;
    return c;
}

/* --- a handle opened by path (../src 0x6AA70 and friends) ----------------- */
static int is_absolute_path(const char *p);

/* Where a save file is looked for: the name as given, the game's directory, then
 * the data directory (the CD), the way build_asset_path falls back. */
static int resolve_save_path(const char *name, char *out, size_t cap)
{
    const char *dirs[3];
    char joined[SC3_PATH_MAX];
    int d;

    if (name == NULL || name[0] == '\0')
        return 0;
    if (is_absolute_path(name)) {
        if (sc3_file_exists(name)) {
            snprintf(out, cap, "%s", name);
            return 1;
        }
        return 0;
    }
    if (sc3_path_join(out, cap, ".", name) >= 0 && sc3_file_exists(out))
        return 1;
    dirs[0] = game_dir_set ? game_dir : NULL;
    dirs[1] = data_dir;
    dirs[2] = NULL;
    for (d = 0; d < 2; d++) {
        if (dirs[d] == NULL || dirs[d][0] == '\0')
            continue;
        if (sc3_path_join(joined, sizeof(joined), dirs[d], name) < 0)
            continue;
        if (sc3_file_exists(joined)) {
            snprintf(out, cap, "%s", joined);
            return 1;
        }
        if (sc3_path_resolve_ci(dirs[d], name, out, cap) > 0)
            return 1;
    }
    return 0;
}

/* DOS and Windows both spell it with a drive letter or a leading separator. */
static int is_absolute_path(const char *p)
{
    if (p == NULL || p[0] == '\0')
        return 0;
    if (p[0] == '\\' || p[0] == '/')
        return 1;
    return p[1] == ':';
}

int game_files_open_path(const char *name, char *mode)
{
    char err[256];
    char path[SC3_PATH_MAX];
    int writing;
    int i;

    writing = (mode != NULL && (mode[0] == 'w' || mode[0] == 'a'));
    game_crumb("open %s (%s)", name != NULL ? name : "(null)", mode != NULL ? mode : "?");
    for (i = 0; i < SC3_MAX_ASSET_FILES; i++)
        if (!slots[i].used)
            break;
    if (i == SC3_MAX_ASSET_FILES)
        return 0;
    memset(&slots[i], 0, sizeof(slots[i]));

    if (name != NULL) {
        if (writing) {
            /* a new save: the directory of the game, or the name as given.  An
             * absolute name is the caller's own path and goes there unchanged -
             * the drive letter makes `sc3_path_join` produce nonsense. */
            if (is_absolute_path(name)) {
                snprintf(path, sizeof(path), "%s", name);
            } else if (!resolve_save_path(name, path, sizeof(path))) {
                const char *dir = game_dir_set ? game_dir : ".";

                if (sc3_path_join(path, sizeof(path), dir, name) < 0)
                    return 0;
            }
            snprintf(slots[i].path, sizeof(slots[i].path), "%s", path);
            slots[i].writable = 1;
        } else {
            if (!resolve_save_path(name, path, sizeof(path)))
                return 0;
            err[0] = '\0';
            if (sc3_file_read_all(path, &slots[i].data, &slots[i].size, err, sizeof(err)) != 0) {
                memset(&slots[i], 0, sizeof(slots[i]));
                return 0;
            }
            slots[i].cap = slots[i].size;
            snprintf(slots[i].path, sizeof(slots[i].path), "%s", path);
        }
    }
    slots[i].used = 1;
    slots[i].kind = -1;                 /* not an asset */
    slots[i].number = -1;
    slots[i].pos = 0;
    return i + 1;
}

void write_handle(int fh, const void *buf, int n)
{
    asset_slot *s = slot_of(fh);
    size_t need;

    if (s == NULL || buf == NULL || n <= 0)
        return;
    need = s->pos + (size_t)n;
    if (need > s->cap) {
        size_t cap = s->cap ? s->cap : 0x1000;
        uint8_t *p;

        while (cap < need)
            cap *= 2;
        p = (uint8_t *)realloc(s->data, cap);
        if (p == NULL)
            return;
        memset(p + s->cap, 0, cap - s->cap);
        s->data = p;
        s->cap = cap;
    }
    memcpy(s->data + s->pos, buf, (size_t)n);
    s->pos = need;
    if (s->pos > s->size)
        s->size = s->pos;
}

void close_handle(int fh)
{
    asset_slot *s = slot_of(fh);

    if (s == NULL)
        return;
    if (s->writable && s->path[0] != '\0') {
        FILE *f = fopen(s->path, "wb");

        if (f != NULL) {
            if (s->size != 0)
                fwrite(s->data, 1, s->size, f);
            fclose(f);
        }
    }
    file_close(fh);
}

long handle_length(int fh)
{
    asset_slot *s = slot_of(fh);

    return s ? (long)s->size : 0;
}

const unsigned char *game_files_buffer(int fh, size_t *len)
{
    asset_slot *s = slot_of(fh);

    if (s == NULL) {
        if (len != NULL)
            *len = 0;
        return NULL;
    }
    if (len != NULL)
        *len = s->size;
    return s->data;
}
