/* PORT-ONLY: sc3_port.cfg - see include/sc3/sc3_cfg.h for why this file exists.
 *
 * The parser is deliberately dumb: `key=value` lines (sections are decoration),
 * ';' and '#' start a comment, white space around a key or a value is dropped,
 * everything else is kept verbatim - a path with spaces in it is the normal
 * case, not an exception.  Unknown keys are *ignored*, and a file written by a
 * newer build is never overwritten (see sc3_cfg_save), so an old executable
 * cannot silently eat the settings a newer one wrote.
 */
#include "sc3/sc3_cfg.h"
#include "sc3/sc3_pvl.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

/* --- small helpers -------------------------------------------------------- */

static void copy_str(char *dst, size_t cap, const char *src)
{
    if (dst == NULL || cap == 0)
        return;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    snprintf(dst, cap, "%s", src);
}

static char *trim(char *s)
{
    char *end;

    while (*s == ' ' || *s == '\t')
        s++;
    end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
        *--end = '\0';
    return s;
}

static int key_is(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

/* Is `name` in `dir`, in any case?  The CD is 8.3 upper case, the drive it was
 * copied to is not. */
static int has_file(const char *dir, const char *name)
{
    char found[SC3_PATH_MAX];

    if (dir == NULL || dir[0] == '\0')
        return 0;
    return sc3_path_resolve_ci(dir, name, found, sizeof(found)) > 0;
}

static int current_dir(char *out, size_t cap)
{
#if defined(_WIN32)
    if (_getcwd(out, (int)cap) != NULL)
        return 0;
#else
    if (getcwd(out, cap) != NULL)
        return 0;
#endif
    return -1;
}

/* --- the defaults and the file -------------------------------------------- */

void sc3_cfg_defaults(sc3_cfg *c)
{
    if (c == NULL)
        return;
    memset(c, 0, sizeof(*c));
    c->version = SC3_CFG_VERSION;
    copy_str(c->backend, sizeof(c->backend), "auto");
    c->scale = 1;
    c->skip_intro = 0;
    c->audio_muted = 0;
    copy_str(c->path, sizeof(c->path), SC3_CFG_NAME);
}

int sc3_cfg_format(const sc3_cfg *c, char *out, size_t cap)
{
    int n;

    if (c == NULL || out == NULL || cap == 0)
        return -1;
    n = snprintf(out, cap,
                 "; %s - written by sc3_portable, read back on every start.\n"
                 "; Hand edits are honoured.  Unknown keys are ignored.\n"
                 "; [paths] where the game is   [port] how the port shows it\n"
                 "version=%d\n"
                 "\n[paths]\n"
                 "root=%s\n"
                 "game_dir=%s\n"
                 "data_dir=%s\n"
                 "volume=%s\n"
                 "\n[port]\n"
                 "backend=%s\n"
                 "scale=%d\n"
                 "skip_intro=%d\n"
                 "audio=%s\n"
                 "log=%s\n",
                 SC3_CFG_NAME, c->version,
                 c->root, c->game_dir, c->data_dir, c->volume,
                 c->backend[0] != '\0' ? c->backend : "auto",
                 c->scale, c->skip_intro ? 1 : 0,
                 c->audio_muted ? "muted" : "as-is", c->log_path);
    if (n < 0 || (size_t)n >= cap)
        return -1;
    return n;
}

int sc3_cfg_parse(sc3_cfg *c, const char *text)
{
    const char *p = text;
    char line[SC3_PATH_MAX * 2];
    int version = -1;
    int seen = 0;

    if (c == NULL || text == NULL)
        return -1;
    while (*p != '\0') {
        const char *eol = strchr(p, '\n');
        size_t len = (eol != NULL) ? (size_t)(eol - p) : strlen(p);
        char *key;
        char *value;
        char *eq;

        if (len >= sizeof(line))
            len = sizeof(line) - 1;
        memcpy(line, p, len);
        line[len] = '\0';
        p += (eol != NULL) ? (long)(eol - p) + 1 : (long)len;

        key = trim(line);
        if (*key == '\0' || *key == ';' || *key == '#')
            continue;
        if (*key == '[')                        /* a section header: decoration */
            continue;
        eq = strchr(key, '=');
        if (eq == NULL)
            continue;
        *eq = '\0';
        key = trim(key);
        value = trim(eq + 1);
        seen++;

        if (key_is(key, "version")) {
            version = atoi(value);
        } else if (key_is(key, "root")) {
            copy_str(c->root, sizeof(c->root), value);
        } else if (key_is(key, "game_dir")) {
            sc3_path_normalize(c->game_dir, sizeof(c->game_dir), value);
        } else if (key_is(key, "data_dir")) {
            sc3_path_normalize(c->data_dir, sizeof(c->data_dir), value);
        } else if (key_is(key, "volume")) {
            sc3_path_normalize(c->volume, sizeof(c->volume), value);
        } else if (key_is(key, "backend")) {
            copy_str(c->backend, sizeof(c->backend), value);
        } else if (key_is(key, "scale")) {
            c->scale = atoi(value);
        } else if (key_is(key, "skip_intro")) {
            c->skip_intro = atoi(value) != 0;
        } else if (key_is(key, "audio")) {
            c->audio_muted = key_is(value, "muted") ? 1 : 0;
        } else if (key_is(key, "log")) {
            copy_str(c->log_path, sizeof(c->log_path), value);
        }
        /* anything else belongs to a newer build: ignored on purpose */
    }

    if (version > 0)
        c->version = version;
    /* a scale outside the range is pulled to the nearest end, not to the
     * minimum: "9" in a hand-edited file means "as large as it goes" */
    if (c->scale > SC3_CFG_SCALE_MAX)
        c->scale = SC3_CFG_SCALE_MAX;
    if (c->scale < SC3_CFG_SCALE_MIN)
        c->scale = SC3_CFG_SCALE_MIN;
    if (c->backend[0] == '\0')
        copy_str(c->backend, sizeof(c->backend), "auto");
    return (seen > 0) ? 0 : -1;
}

int sc3_cfg_load(sc3_cfg *c, const char *path)
{
    char err[128];
    uint8_t *data = NULL;
    size_t size = 0;
    char *text;
    int rc;

    if (c == NULL || path == NULL || path[0] == '\0')
        return -1;
    sc3_cfg_defaults(c);
    copy_str(c->path, sizeof(c->path), path);

    err[0] = '\0';
    if (sc3_file_read_all(path, &data, &size, err, sizeof(err)) != 0)
        return -1;
    text = (char *)malloc(size + 1);
    if (text == NULL) {
        free(data);
        return -1;
    }
    memcpy(text, data, size);
    text[size] = '\0';
    rc = sc3_cfg_parse(c, text);
    free(text);
    free(data);
    return rc;
}

int sc3_cfg_home(char *out, size_t cap)
{
    char dir[SC3_PATH_MAX];
    const char *appdata;

    if (out == NULL || cap == 0)
        return -1;

    /* 1. next to the executable - what "portable" means */
    if (sc3_path_exe_dir(dir, sizeof(dir)) >= 0 && sc3_path_writable(dir)) {
        copy_str(out, cap, dir);
        return 0;
    }
    /* 2. the current directory (a shortcut whose target folder is the port's) */
    if (current_dir(dir, sizeof(dir)) == 0 && sc3_path_writable(dir)) {
        copy_str(out, cap, dir);
        return 0;
    }
    /* 3. the user's profile: a port started from a read-only medium still has
     *    somewhere to keep its settings */
    appdata = getenv("APPDATA");
    if (appdata != NULL && appdata[0] != '\0'
            && sc3_path_join(dir, sizeof(dir), appdata, "sc3_portable") >= 0) {
        if (sc3_path_mkdir(dir) == 0 && sc3_path_writable(dir)) {
            copy_str(out, cap, dir);
            return 0;
        }
    }
    copy_str(out, cap, ".");
    return 0;
}

int sc3_cfg_load_default(sc3_cfg *c)
{
    char home[SC3_PATH_MAX];
    char file[SC3_PATH_MAX];

    if (c == NULL)
        return -1;
    sc3_cfg_home(home, sizeof(home));

    if (sc3_path_join(file, sizeof(file), home, SC3_CFG_NAME) >= 0
            && sc3_file_exists(file) && sc3_cfg_load(c, file) == 0)
        return 0;
    if (sc3_path_join(file, sizeof(file), ".", SC3_CFG_NAME) >= 0
            && sc3_file_exists(file) && sc3_cfg_load(c, file) == 0)
        return 0;

    sc3_cfg_defaults(c);
    if (sc3_path_join(c->path, sizeof(c->path), home, SC3_CFG_NAME) < 0)
        copy_str(c->path, sizeof(c->path), SC3_CFG_NAME);
    return -1;
}

int sc3_cfg_save(const sc3_cfg *c)
{
    char text[4096];
    char tmp[SC3_PATH_MAX + 8];
    int len;
    FILE *f;

    if (c == NULL || c->path[0] == '\0')
        return -1;
    /* A newer build wrote the file on disk: its keys are not ours to drop. */
    if (c->version > SC3_CFG_VERSION)
        return -1;
    len = sc3_cfg_format(c, text, sizeof(text));
    if (len < 0)
        return -1;
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", c->path) >= (int)sizeof(tmp))
        return -1;
    f = fopen(tmp, "wb");
    if (f == NULL)
        return -1;
    if (fwrite(text, 1, (size_t)len, f) != (size_t)len) {
        fclose(f);
        remove(tmp);
        return -1;
    }
    fclose(f);
#if defined(_WIN32)
    if (!MoveFileExA(tmp, c->path, MOVEFILE_REPLACE_EXISTING)) {
        remove(tmp);
        return -1;
    }
#else
    if (rename(tmp, c->path) != 0) {
        remove(tmp);
        return -1;
    }
#endif
    return 0;
}

/* --- the directories ------------------------------------------------------ */

int sc3_cfg_exe_path(const sc3_cfg *c, char *out, size_t cap)
{
    char found[SC3_PATH_MAX];

    if (c == NULL || out == NULL || cap == 0)
        return -1;
    if (c->game_dir[0] == '\0')
        return -1;
    if (sc3_path_resolve_ci(c->game_dir, "SC3.EXE", found, sizeof(found)) > 0) {
        copy_str(out, cap, found);
        return 0;
    }
    return sc3_path_join(out, cap, c->game_dir, "SC3.EXE") >= 0 ? 0 : -1;
}

/* Is `path` a volume this reader can parse?  Fills `members` when it is.  Parsing
 * costs one 1.3 MB load, which happens at start-up and only until the first hit. */
static int volume_ok_at(const char *path, int *members)
{
    sc3_pvl pvl;
    char err[128];
    int ok;

    if (path == NULL || path[0] == '\0' || !sc3_file_exists(path))
        return 0;
    err[0] = '\0';
    if (sc3_pvl_load(path, &pvl, err, sizeof(err)) != 0)
        return 0;
    ok = pvl.count > 0;
    if (ok && members != NULL)
        *members = pvl.count;
    sc3_pvl_close(&pvl);
    return ok;
}

/* Where the packed game half is.  An explicit path wins, then the executable's own
 * folder (where the unpack puts everything and where a player would naturally drop
 * the file), then the data folder - which is the disc, where `STARCON3.001` lives -
 * and last the game folder. */
static int find_volume_path(const sc3_cfg *c, char *out, size_t cap, int *members)
{
    char exe_dir[SC3_PATH_MAX];
    char joined[SC3_PATH_MAX];
    const char *dirs[3];
    int d;

    if (members != NULL)
        *members = 0;
    if (c == NULL || out == NULL || cap == 0)
        return 0;
    if (volume_ok_at(c->volume, members)) {
        copy_str(out, cap, c->volume);
        return 1;
    }
    dirs[0] = NULL;
    dirs[1] = c->data_dir[0] != '\0' ? c->data_dir : NULL;
    dirs[2] = c->game_dir[0] != '\0' ? c->game_dir : NULL;
    if (sc3_path_exe_dir(exe_dir, sizeof(exe_dir)) >= 0)
        dirs[0] = exe_dir;
    for (d = 0; d < 3; d++) {
        if (dirs[d] == NULL)
            continue;
        if (sc3_path_join(joined, sizeof(joined), dirs[d], "STARCON3.001") < 0)
            continue;
        if (volume_ok_at(joined, members)) {
            copy_str(out, cap, joined);
            return 1;
        }
    }
    return 0;
}

int sc3_cfg_find_volume(sc3_cfg *c)
{
    char found[SC3_PATH_MAX];
    int members = 0;

    if (c == NULL)
        return 0;
    if (!find_volume_path(c, found, sizeof(found), &members))
        return 0;
    copy_str(c->volume, sizeof(c->volume), found);
    return 1;
}

/* The disc, found rather than asked for: a drive whose root carries the data half.
 * This is the retail launcher's `autorun.loc` question in the port's words, and it
 * saves a player from having to know what a drive letter is. */
int sc3_cfg_probe_disc(char *out, size_t cap)
{
    int drives;
    int i;

    if (out == NULL || cap == 0)
        return 0;
    drives = sc3_path_drive_count();
    for (i = 0; i < drives; i++) {
        char root[SC3_PATH_MAX];
        char sub[SC3_PATH_MAX];

        if (sc3_path_drive(i, root, sizeof(root)) < 0)
            continue;
        if (!has_file(root, "STAR000.PIC"))
            continue;
        if (sc3_path_join(sub, sizeof(sub), root, "Q") < 0 || !sc3_path_is_dir(sub))
            continue;
        copy_str(out, cap, root);
        return 1;
    }
    return 0;
}

int sc3_cfg_unpack_dir(char *out, size_t cap)
{
    char dir[SC3_PATH_MAX];

    if (out == NULL || cap == 0)
        return -1;
    if (sc3_path_exe_dir(dir, sizeof(dir)) < 0)
        return -1;
    if (sc3_path_writable(dir)) {
        copy_str(out, cap, dir);
        return 0;
    }
    /* The executable sits somewhere that does not take files: a disc, a read-only
     * share, Program Files.  The port's own writable home is the answer - the same
     * rule `sc3_cfg_home` applies to the configuration file itself. */
    {
        const char *base = getenv("LOCALAPPDATA");

        if (base != NULL && base[0] != '\0') {
            char app[SC3_PATH_MAX];
            char game[SC3_PATH_MAX];

            if (sc3_path_join(app, sizeof(app), base, "sc3_portable") >= 0
                    && sc3_path_mkdir(app) == 0
                    && sc3_path_join(game, sizeof(game), app, "game") >= 0
                    && sc3_path_mkdir(game) == 0) {
                copy_str(out, cap, game);
                return 0;
            }
        }
    }
    copy_str(out, cap, dir);        /* let the attempt fail with its own words */
    return 0;
}

int sc3_cfg_validate(const sc3_cfg *c, sc3_cfg_check *out)
{
    char path[SC3_PATH_MAX];

    if (out == NULL)
        return 0;
    memset(out, 0, sizeof(*out));
    if (c == NULL || c->game_dir[0] == '\0') {
        copy_str(out->note, sizeof(out->note), "the game folder is not set");
        return 0;
    }
    if (!sc3_path_is_dir(c->game_dir)) {
        snprintf(out->note, sizeof(out->note), "no such folder: %s", c->game_dir);
        return 0;
    }
    if (sc3_cfg_exe_path(c, out->exe_path, sizeof(out->exe_path)) == 0
            && sc3_file_exists(out->exe_path)) {
        out->exe_ok = 1;
    }
    if (sc3_path_resolve_ci(c->game_dir, "SC3STR.DAT", path, sizeof(path)) > 0)
        out->text_ok = 1;
    {
        sc3_find f;

        if (sc3_path_find_first(c->game_dir, "*.FNT", &f) == 0) {
            do {
                out->fonts++;
            } while (out->fonts < 32 && sc3_path_find_next(&f) == 0);
            sc3_path_find_close(&f);
        }
    }
    /* "The game half is unpacked" is a *shape*: the image, the text database and
     * the fonts.  Anything less is a folder the unpack has not finished with. */
    out->game_ok = out->exe_ok && out->text_ok && out->fonts > 0;

    if (c->data_dir[0] == '\0') {
        if (out->note[0] == '\0')
            copy_str(out->note, sizeof(out->note), "the data folder is not set");
    } else if (!sc3_path_is_dir(c->data_dir)) {
        if (out->note[0] == '\0')
            snprintf(out->note, sizeof(out->note), "no such folder: %s", c->data_dir);
    } else if (has_file(c->data_dir, "STAR000.PIC")) {
        out->data_ok = 1;
    } else if (out->note[0] == '\0') {
        snprintf(out->note, sizeof(out->note), "STAR000.PIC is not in %s", c->data_dir);
    }
    /* The saves are the game's own: `resolve_save_path` puts a new save into the
     * game directory, so *that* is the folder which has to take files. */
    out->save_ok = sc3_path_is_dir(c->game_dir) && sc3_path_writable(c->game_dir);

    /* The packed game half: where it is, and whether it is what this folder is
     * missing.  Finding it is what turns "the game is not here" into "press
     * Unpack", so the note says that in words rather than naming a missing file. */
    if (find_volume_path(c, out->volume_path, sizeof(out->volume_path), &out->members)) {
        out->volume_ok = 1;
        if (!out->game_ok) {
            snprintf(out->note, sizeof(out->note),
                     "the game half is not unpacked: 46 files inside STARCON3.001");
        }
    } else if (!out->game_ok && out->note[0] == '\0') {
        snprintf(out->note, sizeof(out->note), "SC3.EXE is not in %s", c->game_dir);
    }
    return (out->exe_ok && out->data_ok) ? 1 : 0;
}

int sc3_cfg_probe(sc3_cfg *c)
{
    char exe_dir[SC3_PATH_MAX];
    char dir[SC3_PATH_MAX];
    char sub[SC3_PATH_MAX];
    char parent[SC3_PATH_MAX];
    int found_game = 0;
    int found_data = 0;
    int level;

    if (c == NULL)
        return 0;
    if (sc3_path_exe_dir(exe_dir, sizeof(exe_dir)) < 0)
        copy_str(exe_dir, sizeof(exe_dir), ".");
    copy_str(dir, sizeof(dir), exe_dir);

    for (level = 0; level < 4; level++) {
        if (!found_game) {
            if (has_file(dir, "SC3.EXE")) {
                copy_str(c->game_dir, sizeof(c->game_dir), dir);
                copy_str(c->root, sizeof(c->root), dir);
                found_game = 1;
            } else if (sc3_path_join(sub, sizeof(sub), dir, "sc3_game") >= 0
                       && has_file(sub, "SC3.EXE")) {
                copy_str(c->game_dir, sizeof(c->game_dir), sub);
                copy_str(c->root, sizeof(c->root), dir);
                found_game = 1;
            }
        }
        if (!found_data) {
            if (has_file(dir, "STAR000.PIC")) {
                copy_str(c->data_dir, sizeof(c->data_dir), dir);
                if (c->root[0] == '\0')
                    copy_str(c->root, sizeof(c->root), dir);
                found_data = 1;
            } else if (sc3_path_join(sub, sizeof(sub), dir, "sc3_data") >= 0
                       && has_file(sub, "STAR000.PIC")) {
                copy_str(c->data_dir, sizeof(c->data_dir), sub);
                if (c->root[0] == '\0')
                    copy_str(c->root, sizeof(c->root), dir);
                found_data = 1;
            }
        }
        if (found_game && found_data)
            break;
        if (sc3_path_parent(parent, sizeof(parent), dir) < 0)
            break;
        if (key_is(parent, dir))               /* the root: nothing above it */
            break;
        copy_str(dir, sizeof(dir), parent);
    }
    /* Last resort for the data half: the disc.  A player who just unzipped the port
     * has no idea which drive letter the CD took, and the retail launcher did not ask
     * either - `autorun.loc` found the disc.  Same question here: a root holding
     * `STAR000.PIC` and a `Q\` of movies. */
    if (!found_data) {
        char disc[SC3_PATH_MAX];

        if (sc3_cfg_probe_disc(disc, sizeof(disc))) {
            copy_str(c->data_dir, sizeof(c->data_dir), disc);
            if (c->root[0] == '\0')
                copy_str(c->root, sizeof(c->root), disc);
            found_data = 1;
        }
    }
    return (found_game && found_data) ? 1 : 0;
}

int sc3_cfg_data_dir_from_volume(sc3_cfg *c)
{
    char dir[SC3_PATH_MAX];

    if (c == NULL || c->volume[0] == '\0')
        return 0;
    if (c->data_dir[0] != '\0' && has_file(c->data_dir, "STAR000.PIC"))
        return 0;                   /* the player's folder works: leave it */
    if (sc3_path_dirname(c->volume, dir, sizeof(dir)) < 0)
        return 0;
    if (!has_file(dir, "STAR000.PIC"))
        return 0;                   /* the volume did not come from the disc */
    copy_str(c->data_dir, sizeof(c->data_dir), dir);
    return 1;
}

int sc3_cfg_ascii_safe(const char *path)
{
    const unsigned char *p = (const unsigned char *)path;

    if (p == NULL)
        return 1;
    for (; *p != '\0'; p++) {
        if (*p >= 0x80)
            return 0;
    }
    return 1;
}
