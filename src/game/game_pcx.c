/* Screenshots - see game_pcx.h.
 *
 * The bodies are `../src/pcx.c` (`pcx_write_rle_pair`, 0x647F0),
 * `../src/pcxwrite.c` (`write_pcx_file`, 0x64820-0x64AAF, "match" per
 * `../src/README.md:115`) and `../src/pcxshot.c` (`save_screenshot_pcx`,
 * 0x64AB0, and `pc_speaker_beep`, which the port has no speaker for).  The two
 * image strings come from the data object: 0x0ABCF8 is the open mode ("wb") and
 * 0x0ABCFC the name format ("SCREEN%02u.PCX").
 *
 * What the port replaces, and why:
 *   - `open_handle`/`write_handle`/`handle_putc` are `game_files_open_path` and
 *     `write_handle` (whose handle is a memory buffer committed by
 *     `close_handle`), so a write cannot fail half-way: the original's
 *     "short write" path and its `remove(name)` are unreachable here and only the
 *     "cannot open" one is kept.
 *   - `pc_speaker_beep` is a no-op: the port has no PC speaker (PORTING-BACKLOG
 *     files it with the host layer).  The screenshot is silent, not broken.
 *   - `mem_lock`/`mem_unlock` are no-ops in the port (the image is one host
 *     buffer), so the pixels are read straight from the captured sprite.
 */
#include "game_pcx.h"

#include "game_draw.h"
#include "game_files.h"
#include "game_hooks.h"     /* delay_ticks */
#include "game_sprite.h"
#include "game_video.h"

#include <stdio.h>
#include <string.h>

#include "sc3/sc3_path.h"

#define PCX_MODE_VA   0x000ABCF8u     /* "wb"              */
#define PCX_NAME_VA   0x000ABCFCu     /* "SCREEN%02u.PCX"  */
#define PCX_SCREEN_W  0x280
#define PCX_SCREEN_H  0x1E0
#define PCX_MAX_FILES 100             /* the original's loop bound */

/* ../src/pcx.h's record, 0x80 bytes: it is the file's layout, so the packing is
 * behaviour (a field one short too wide and every byte after it shifts). */
SC3_PACK_PUSH
struct pcx_header {
    unsigned char manufacturer;     /* 10  */
    unsigned char version;          /* 5   */
    unsigned char encoding;         /* 1 = RLE */
    unsigned char bits;             /* 8   */
    short xmin, ymin, xmax, ymax;
    short hdpi, vdpi;
    unsigned char ega[48];
    unsigned char reserved;
    unsigned char planes;
    short bytes_per_line;
    short palette_info;
    short hscreen, vscreen;
    unsigned char filler[54];
};
SC3_PACK_POP

static const sc3_data *pcx_data;

int pcx_init_world(const sc3_data *data)
{
    if (data == NULL)
        return -1;
    if (sc3_data_at(data, PCX_MODE_VA) == NULL || sc3_data_at(data, PCX_NAME_VA) == NULL)
        return -1;
    pcx_data = data;
    return 0;
}

/* ../src/pcx.c: one RLE run - a count byte with two high bits set, then the
 * byte. */
static int pcx_write_rle_pair(int fh, int count, int c)
{
    unsigned char pair[2];

    pair[0] = (unsigned char)((count & 0x3F) | 0xC0);
    pair[1] = (unsigned char)c;
    write_handle(fh, pair, 2);
    return 1;
}

/* ../src/pcx.c's putc: a single byte, through the same handle. */
static void pcx_putc(int fh, int c)
{
    unsigned char b = (unsigned char)c;

    write_handle(fh, &b, 1);
}

/* ../src/pcxwrite.c: write_pcx_file.  Returns 1 on success, 0 when the file
 * cannot be opened (the only failure the port can see). */
int write_pcx_file(char *name, unsigned char *pixels, unsigned char *pal, int w, int h)
{
    char buf[0x301];
    struct pcx_header hdr;
    int fh, i, y, n, run, c;
    unsigned char *p;

    fh = game_files_open_path(name, (char *)"w+b");
    if (fh == 0)
        return 0;
    memset(&hdr, 0, sizeof(hdr));
    hdr.manufacturer = 10;
    hdr.version = 5;
    hdr.encoding = 1;
    hdr.xmax = (short)(w - 1);
    hdr.xmin = 0;
    hdr.ymin = 0;
    hdr.ymax = (short)(h - 1);
    hdr.bits = 8;
    hdr.hdpi = (short)((w + 2) / 4);
    hdr.vdpi = (short)((h + 2) / 3);
    for (i = 0; i < 48; i++)
        hdr.ega[i] = (unsigned char)(pal[i] ? pal[i] * 4 + 3 : 0);
    hdr.planes = 1;
    hdr.bytes_per_line = (short)w;
    hdr.hscreen = (short)w;
    hdr.palette_info = 1;
    hdr.vscreen = (short)h;
    buf[0] = 12;                       /* 0x0C: the 768-byte palette follows */
    for (n = 0; n < 0x300; n++)
        buf[n + 1] = (unsigned char)(pal[n] ? pal[n] * 4 + 3 : 0);
    write_handle(fh, &hdr, (int)sizeof(hdr));
    p = pixels;
    for (y = 0; y < h; y++) {
        n = w;
        while (n > 0) {
            if (n > 1 && p[0] == p[1]) {
                c = *p;
                run = 2;
                n -= 2;
                p += 2;
                while (n > 0 && *p == c) {
                    p++;
                    run++;
                    n--;
                    if (run == 0x3F)
                        break;
                }
                pcx_write_rle_pair(fh, run, c);
            } else {
                c = *p++;
                n--;
                if (c >= 0xC0)
                    pcx_write_rle_pair(fh, 1, c);
                else
                    pcx_putc(fh, c);
            }
        }
    }
    write_handle(fh, buf, (int)sizeof(buf));
    close_handle(fh);                  /* a "w+b" handle is written out here */
    return 1;
}

/* ../src/pcxshot.c's pc_speaker_beep: the port has no PC speaker.  Kept as the
 * named no-op so the call sites read like the original's. */
void pc_speaker_beep(int divisor, int ticks)
{
    SC3_UNUSED(divisor);
    SC3_UNUSED(ticks);
}

/* ../src/pcxshot.c: the screenshot key (0x1FF) - the whole 640x480 screen into
 * the first free "SCREENnn.PCX" next to the game. */
void save_screenshot_pcx(void)
{
    char name[0x90];
    struct sprite s;
    int i;
    int ok;

    if (pcx_data == NULL)
        return;                        /* no image: nothing to name the file with */
    for (i = 0; i < PCX_MAX_FILES; i++) {
        sprintf(name, (char *)sc3_data_at(pcx_data, PCX_NAME_VA), i);
        if (!sc3_file_exists(name))
            break;
    }
    s = sprite_init();
    push_draw_origin(0, 0);
    ok = capture_rect(&s, 0, 0, 0x27F, 0x1DF);
    if (ok && s.surf.pixels != NULL && *s.surf.pixels != NULL)
        ok = write_pcx_file(name, *s.surf.pixels, palette_lut, PCX_SCREEN_W, PCX_SCREEN_H);
    else
        ok = 0;
    sprite_free(&s);
    pop_draw_origin();
    if (ok) {
        pc_speaker_beep(0x4A9, 0x4B);
        delay_ticks(0x19);
        pc_speaker_beep(0x297, 0x4B);
    } else {
        pc_speaker_beep(0x2E9D, 0xFA);
    }
}
