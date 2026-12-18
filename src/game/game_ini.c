/* LEGEND.INI and the command line's overrides - see game_ini.h.
 *
 * The bodies are ../src/ini.c's, function for function.  The globals the
 * original keeps in the image's _DATA (ini_text 0x0DC0B8, ini_text_size
 * 0x0DC0B4, cmdline_overrides 0x114F90, the three cursors 0x115010/14/18) are
 * kept here as host state instead: nothing else in the port reads them (the
 * melee screens only call the module's writer), and host state outlives the
 * `sc3_data` a test may close - the image-bound version would dangle after
 * that close, since the game's own INI text is malloc'd and its cursors are
 * only reachable through the module.  The separator strings the parser reads
 * are the image's own bytes, copied to literals (the same approach as
 * game_tctx's strings): "rb", "%s%s", the INSTALL message, " ", "wb", "\n\r",
 * "\t =\n\r", "\t =" and "\t \n\r".
 *
 * The file layer is game_files' path handles: a handle is a buffer read into
 * memory and `close_handle` writes a "w+b" slot back, so the original's
 * sequential open/read/write/close pairs work unchanged.  The one adaptation
 * is the path buffer (SC3_PATH_MAX instead of the original's 32 bytes; its
 * overflow is not reproduced).
 */
#include "game_ini.h"

#include "game_files.h"

#include "sc3/sc3_path.h"   /* PORT-ONLY: the port's own LEGEND.INI, by path */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *ini_text;
static int ini_text_size;
static char cmdline_overrides[0x400];
static char *ini_text_pos;
static char *ini_cmd_pos;
static char *ini_found;

/* The image's strings (../src/ini.c's dat_0abcxx). */
static const char ini_open_mode_rb[] = "rb";
static const char ini_path_fmt[] = "%s%s";
static const char ini_install_msg[] = "Please run 'INSTALL.EXE' before playing the game.\n";
static const char ini_arg_sep[] = " ";
static const char ini_open_mode_wb[] = "wb";
static const char ini_eol_set[] = "\n\r";
static const char ini_copy_end_set[] = "\t =\n\r";
static const char ini_skip_set[] = "\t =";
static const char ini_key_end_set[] = "\t \n\r";

static void ini_strupr(char *s)
{
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z')
            *s = (char)(*s - 'a' + 'A');
}

/* ../src's exit_game: the start-up's "please install" path ends the game. */
static void exit_game(int code)
{
    fflush(stdout);
    exit(code);
}

int ini_init_world(const sc3_data *data)
{
    /* Host state, so there is nothing to bind; the image only has to be the
     * game's (the caller's check). */
    return data != NULL ? 0 : -1;
}

/* --- the parser (../src/ini.c:87-131) ----------------------------------- */
static int char_in_set(int c, const char *set)
{
    const char *p;

    p = set;
    while (*p) {
        if (!c || (char)c == *p)
            return 1;
        p++;
    }
    return 0;
}

static int ini_is_eol(signed char *p)
{
    if (p == NULL || char_in_set(*p, ini_eol_set))
        return 1;
    return 0;
}

static char *ini_skip_field(const char *set, signed char *s)
{
    signed char *p;
    int found, n;

    p = s;
    found = 0;
    n = 0;
    for (; !ini_is_eol(p); p++, n++) {
        if (char_in_set(*p, set))
            found = 1;
        else if (found)
            break;
    }
    return (char *)(s + n);
}

static void ini_copy_field(char *dst, int max, signed char *src)
{
    int i;

    for (i = 0; i < max && !char_in_set(*src, ini_copy_end_set); ++i, ++src)
        dst[i] = *src;
    dst[i] = 0;
}

int ini_get(char *text, char *key, int index, char *out, int outmax)
{
    signed char *p;
    int i;

    if (out)
        *out = 0;
    if (text == NULL || key == NULL) {
        ini_found = NULL;
        return -1;
    }
    p = (signed char *)text;
    for (;;) {
        p = (signed char *)strstr((char *)p, key);
        if (p == NULL) {
            ini_found = NULL;
            return -1;
        }
        if (char_in_set(p[strlen(key)], ini_copy_end_set))
            break;
        while (!ini_is_eol(p))
            p++;
        p++;
    }
    ini_found = (char *)p;
    for (i = 1; i <= index && !ini_is_eol(p); i++)
        p = (signed char *)ini_skip_field(ini_skip_set, p);
    if (ini_is_eol(p)) {
        ini_found = NULL;
        return 0;
    }
    if (out)
        ini_copy_field(out, outmax, p);
    return atoi((char *)p);
}

/* PORT-ONLY: the first run of a portable copy takes the player's own LEGEND.INI
 * as the *seed* of the one the port owns (game_files_ini_home).  A copy, never a
 * move: from then on the game's file is only read. */
static int ini_seed_copy(const char *from, const char *to)
{
    uint8_t *data = NULL;
    size_t size = 0;
    char err[128];
    FILE *f;
    int rc = -1;

    err[0] = '\0';
    if (sc3_file_read_all(from, &data, &size, err, sizeof(err)) != 0)
        return -1;
    f = fopen(to, "wb");
    if (f != NULL) {
        if (fwrite(data, 1, size, f) == size)
            rc = 0;
        fclose(f);
    }
    free(data);
    return rc;
}

/* --- the file (../src/ini.c:26-85) -------------------------------------- */
void load_ini_and_cmdline_overrides(int argc, char **argv, char *home)
{
    char path[SC3_PATH_MAX];
    char name[] = "LEGEND.INI";
    const char *port_home = game_files_ini_home();
    int fh = 0;
    int i;

    if (home == NULL)
        return;

    /* The port's own INI first: that is the one its screens write back (see
     * ini_save), so it is the one that must be read.  A game directory that is
     * read-only - a CD image, a folder under Program Files - is then safe. */
    if (port_home != NULL && port_home[0] != '\0'
            && sc3_path_join(path, sizeof(path), port_home, name) >= 0) {
        if (!sc3_file_exists(path) && *home) {
            const char *gd = game_files_game_dir();
            char seed[SC3_PATH_MAX];

            if (gd != NULL && sc3_path_join(seed, sizeof(seed), gd, name) >= 0
                    && sc3_file_exists(seed))
                ini_seed_copy(seed, path);
        }
        if (sc3_file_exists(path))
            fh = game_files_open_path(path, (char *)ini_open_mode_rb);
    }

    if (fh == 0 && *home) {
        fh = game_files_open_path(name, (char *)ini_open_mode_rb);
        if (fh == 0) {
            sprintf(path, ini_path_fmt, home, name);
            fh = game_files_open_path(path, (char *)ini_open_mode_rb);
            if (fh == 0) {
                fprintf(stderr, "%s", ini_install_msg);
                exit_game(1);
            }
        }
    }

    if (fh != 0) {
        ini_text_size = (int)handle_length(fh) + 1;
        ini_text = malloc((size_t)ini_text_size);
        read_handle(fh, ini_text, ini_text_size);
        /* `../src/ini.c:48` terminates the buffer it just filled: the last byte of
         * the allocation.  The port wrote `ini_text[ini_text_size]` - one past the
         * block - for the whole life of the module, which is the **one-byte heap
         * overflow** behind `sc3_selftest`'s `0xC0000374` (STATUS.md's "Next" item
         * 1): the byte after the block belongs to the next heap header, so every
         * test that read LEGEND.INI had a chance of corrupting it, and the crash
         * landed in whichever allocation touched that header next (usually
         * `test_player_cfg`, the next test).  It also left the buffer unterminated,
         * so `strlen` ran into whatever the allocator had there - that is why the
         * text's length came out 101 instead of 100 in some runs.  `test_ini` pins
         * the load result against the file's own 100 bytes. */
        ini_text[ini_text_size - 1] = 0;
        close_handle(fh);
    } else {
        ini_text = malloc(0x10);
        *ini_text = 0;
    }
    if (argc < 2)
        cmdline_overrides[0] = 0;
    else {
        strcpy(cmdline_overrides, argv[1]);
        for (i = 2; i < argc; i++) {
            strcat(cmdline_overrides, ini_arg_sep);
            strcat(cmdline_overrides, argv[i]);
        }
    }
    ini_strupr(ini_text);
    ini_strupr(cmdline_overrides);
}

void ini_save(char *home)
{
    char path[SC3_PATH_MAX];
    char name[] = "LEGEND.INI";
    const char *port_home = game_files_ini_home();
    int fh;

    if (ini_text == NULL)
        return;

    /* PORT-ONLY: the port's own file, when it has one.  Without this the write
     * went wherever `game_files_open_path("LEGEND.INI", "wb")` resolved a bare
     * name - the *game* directory - which is how a run of this port rewrote the
     * player's own LEGEND.INI into a 206-byte version of itself. */
    if (port_home != NULL && port_home[0] != '\0'
            && sc3_path_join(path, sizeof(path), port_home, name) >= 0) {
        fh = game_files_open_path(path, (char *)ini_open_mode_wb);
        if (fh != 0) {
            ini_text_size = (int)strlen(ini_text);
            write_handle(fh, ini_text, ini_text_size);
            close_handle(fh);
            return;
        }
    }

    if (home == NULL || *home == 0)
        return;
    fh = game_files_open_path(name, (char *)ini_open_mode_wb);
    if (fh == 0) {
        sprintf(path, ini_path_fmt, home, name);
        fh = game_files_open_path(path, (char *)ini_open_mode_wb);
        if (fh == 0)
            return;
    }
    ini_text_size = (int)strlen(ini_text);
    write_handle(fh, ini_text, ini_text_size);
    close_handle(fh);
}

/* --- the writers (../src/ini.c:169-216) --------------------------------- */
void ini_delete(char *key)
{
    char *p, *e;

    if (key == NULL || *key == 0 || ini_text == NULL)
        return;
    if (ini_get_fallback(key, 1, NULL, 0) < 0)
        return;
    e = p = strstr(ini_text, key);
    while (p != ini_text && !ini_is_eol((signed char *)(p - 1)))
        p--;
    while (!ini_is_eol((signed char *)e++))
        ;
    e++;
    ini_text_size -= (int)(e - p);
    memmove(p, e, strlen(e) + 1);
    ini_text = realloc(ini_text, (size_t)ini_text_size + 16);
}

void ini_set(short at_end, char *line)
{
    char key[0x50];
    char *d, *s;
    int len;
    int old;

    if (line == NULL || *line == 0 || ini_text == NULL)
        return;
    d = key;
    s = line;
    while (!char_in_set(*s, ini_key_end_set))
        *d++ = *s++;
    *d = 0;
    ini_strupr(key);
    ini_delete(key);
    /* PORT-ONLY accounting, and it is what the `0xC0000374` of the self test was.
     *
     * `../src/ini.c:204-215` keeps `ini_text_size` as the figure the prepend moves
     * and the `realloc` is sized from, but stores the *length* of the new text in it
     * (`strlen + len`), while `ini_delete` subtracts exactly the bytes it removed -
     * so after every writer the figure is one short of `strlen + 1`.  As long as
     * nothing reads past the NUL that is invisible ... except that the prepend
     * itself does: it copies `ini_text_size` bytes, i.e. the string *without* its
     * terminator, and the byte that then lands at `len + strlen` is whatever the
     * old heap block held there.  If it is not zero, the `ini_strupr` below walks -
     * and **writes** - past the buffer looking for a NUL: the heap corruption that
     * killed `sc3_selftest` about one run in ten.  Found through the linker map
     * (`SC3_CRASH_TRACE`): the frames were `ini_delete` (the call that noticed it)
     * called from `test_player_cfg`, whose sequence is exactly a prepend, a delete
     * of that line, then a prepend of the modem line.  The DOS build's own heap
     * never checked its blocks, so the original got away with it.
     *
     * The fix keeps the original's arithmetic and restores the invariant it assumes:
     * the figure is the text's length **plus its terminator**.  `test_ini` pins
     * `ini_text_size == strlen + 1` after a set and after a delete, and compares the
     * whole text. */
    old = (int)strlen(ini_text) + 1;        /* exactly what the prepend moves */
    len = (int)strlen(line);
    ini_text_size = old + len;              /* the new length, plus its terminator */
    ini_text = realloc(ini_text, (size_t)ini_text_size + 16);
    if (at_end)
        strcat(ini_text, line);
    else {
        memmove(ini_text + len, ini_text, (size_t)old);
        memmove(ini_text, line, (size_t)len);
    }
    ini_strupr(ini_text);
    ini_text[ini_text_size - 1] = 0;
}

/* --- the cursors (../src/ini.c:218-267) --------------------------------- */
int ini_get_next(char *key, int index, char *out, int outmax)
{
    int r;

    r = ini_get(ini_cmd_pos, key, index, out, outmax);
    ini_cmd_pos = ini_found;
    if (r != -1) {
        ini_cmd_pos += strlen(key);
        if (ini_found)
            return r;
    }
    r = ini_get(ini_text_pos, key, index, out, outmax);
    ini_text_pos = ini_found;
    if (r != -1)
        ini_text_pos += strlen(key);
    if (ini_found)
        return r;
    return -1;
}

void ini_rewind(void)
{
    ini_cmd_pos = cmdline_overrides;
    ini_text_pos = ini_text;
}

int ini_get_fallback(char *key, int index, char *out, int outmax)
{
    int r;

    r = ini_get(cmdline_overrides, key, index, out, outmax);
    if (r == -1)
        r = ini_get(ini_text, key, index, out, outmax);
    return r;
}

int ini_find_next(char *key, int index, char *out, int outmax)
{
    int r;

    r = ini_get(ini_cmd_pos, key, index, out, outmax);
    ini_cmd_pos = ini_found;
    if (r != -1 && ini_found)
        return r;
    r = ini_get(ini_text_pos, key, index, out, outmax);
    ini_text_pos = ini_found;
    if (ini_found)
        return r;
    return -1;
}

void ini_free(void)
{
    if (ini_text) {
        free(ini_text);
        ini_text = NULL;
        cmdline_overrides[0] = 0;
    }
}

/* PORT-ONLY: the tests read the bytes themselves (game_ini.h says why). */
const char *ini_text_get(void)
{
    return ini_text;
}

int ini_text_size_get(void)
{
    return ini_text_size;
}
