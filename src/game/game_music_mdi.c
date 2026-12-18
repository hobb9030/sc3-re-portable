/* The MDI driver host: see game_music_mdi.h.
 *
 * Checked against `tools/music_ref.py`, which runs the same driver file in
 * unicorn behind SC3.EXE's own AIL code: the two OPL write logs must be equal
 * line for line (portable_docs/AUDIO-SOURCES.md, "the music").
 */
#include "game_music_mdi.h"

#include "sc3/sc3_path.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#define MDI_LIN        ((uint32_t)MDI_SEG << 4)
#define MDI_RET_OFF    0xFFF0u          /* an HLT past the image: the IRET lands here */
#define MDI_STACK_SEG  0x2000u
#define MDI_STACK_TOP  0xFFF0u
#define MDI_MAX_STEPS  50000000u        /* one call; the timbre load is the longest */

uint32_t mdi_far_to_linear(uint32_t far)
{
    return ((far >> 16) << 4) + (far & 0xFFFFu);
}

uint8_t *mdi_image(mdi_driver *d, uint16_t off)
{
    return d->mem + MDI_LIN + off;
}

uint16_t mdi_peek16(const mdi_driver *d, uint32_t lin)
{
    lin %= SC3_X86RM_MEM_SIZE - 1u;
    return (uint16_t)(d->mem[lin] | ((uint16_t)d->mem[lin + 1u] << 8));
}

void mdi_poke16(mdi_driver *d, uint32_t lin, uint16_t v)
{
    lin %= SC3_X86RM_MEM_SIZE - 1u;
    d->mem[lin] = (uint8_t)v;
    d->mem[lin + 1u] = (uint8_t)(v >> 8);
}

/* --- the OPL ports -----------------------------------------------------------
 * Which bank a port is: 0x388/0x389 and base+0/+1, base+8/+9 are the first
 * (the Sound Blaster's FM pair is base+8), 0x38A/0x38B and base+2/+3 the
 * second.  Even ports latch the register number, odd ones carry the data. */
static int opl_port(const mdi_driver *d, uint16_t port, int *bank, int *data)
{
    uint16_t off;

    if (port >= 0x388u && port <= 0x38Bu) {
        off = (uint16_t)(port - 0x388u);
    } else if (port >= d->io && port < (uint16_t)(d->io + 0x10u)) {
        off = (uint16_t)(port - d->io);
        if (off == 8u || off == 9u)
            off = (uint16_t)(off - 8u);
        else if (off > 3u)
            return 0;
    } else {
        return 0;
    }
    *bank = off >= 2u ? 1 : 0;
    *data = (int)(off & 1u);
    return 1;
}

/* The status register.  The OPL timers are not run in time: a timer that is
 * started and not masked has expired by the next status read, which is what
 * every detection loop waits for (`tools/music_ref.py`'s OplStatus is the same
 * model).  Register 4 bit 7 clears the flags; with bit 7 clear it sets the
 * masks (and clears a masked flag) and starts/stops the two timers. */
static void status_write(mdi_driver *d, int data, uint8_t v)
{
    if (!data) {
        d->st_addr = v;
        return;
    }
    if (d->st_addr != 4)
        return;
    if (v & 0x80u) {
        d->st_flags = 0;
    } else {
        d->st_mask = (uint8_t)(v & 0x60u);
        d->st_run = (uint8_t)(v & 0x03u);
        d->st_flags = (uint8_t)(d->st_flags & ~d->st_mask);
    }
}

static uint8_t status_read(mdi_driver *d)
{
    uint8_t st;

    if ((d->st_run & 1u) && !(d->st_mask & 0x40u))
        d->st_flags = (uint8_t)(d->st_flags | 0x40u);
    if ((d->st_run & 2u) && !(d->st_mask & 0x20u))
        d->st_flags = (uint8_t)(d->st_flags | 0x20u);
    st = (uint8_t)(d->st_flags & 0x60u);
    return st != 0 ? (uint8_t)(st | 0x80u) : 0;
}

static uint8_t on_in(void *user, uint16_t port)
{
    mdi_driver *d = (mdi_driver *)user;
    int bank, data;

    if (opl_port(d, port, &bank, &data) && !data)
        return status_read(d);
    return 0xFFu;
}

static void on_out(void *user, uint16_t port, uint8_t v)
{
    mdi_driver *d = (mdi_driver *)user;
    int bank, data;

    if (d->on_out != NULL)
        d->on_out(d->user, port, v);
    if (!opl_port(d, port, &bank, &data))
        return;
    status_write(d, data, v);
    if (!data) {
        d->opl_addr[bank] = v;
        return;
    }
    if (d->on_write != NULL)
        d->on_write(d->user, (uint16_t)(((unsigned)bank << 8) | d->opl_addr[bank]), v);
}

/* --- INT 21h: the timbre bank ------------------------------------------------- */

static void dos_result(sc3_x86rm *c, uint16_t ax, int carry)
{
    c->r[SC3_AX] = ax;
    if (carry)
        c->flags = (uint16_t)(c->flags | SC3_FLAG_CF);
    else
        c->flags = (uint16_t)(c->flags & ~SC3_FLAG_CF);
}

static FILE *dos_file(mdi_driver *d, uint16_t h)
{
    if (h < 5u || h >= 5u + MDI_FILES)
        return NULL;
    return d->files[h - 5u];
}

static int on_int(void *user, sc3_x86rm *c, uint8_t n)
{
    mdi_driver *d = (mdi_driver *)user;
    uint8_t ah = (uint8_t)(c->r[SC3_AX] >> 8);
    uint8_t al = (uint8_t)c->r[SC3_AX];
    FILE *f;

    if (n != 0x21) {
        snprintf(c->error, sizeof(c->error), "the driver asked for INT %02Xh (AX=%04X)", n,
                 c->r[SC3_AX]);
        return 1;
    }
    switch (ah) {
    case 0x3D: {                                    /* open DS:DX */
        char name[129];
        char path[SC3_PATH_MAX];
        uint32_t lin = sc3_x86rm_linear(c->seg[SC3_DS], c->r[SC3_DX]);
        unsigned i;
        int h;

        for (i = 0; i < 128u; i++) {
            name[i] = (char)d->mem[(lin + i) % SC3_X86RM_MEM_SIZE];
            if (name[i] == '\0')
                break;
        }
        name[i] = '\0';
        f = NULL;
        if (sc3_path_resolve_ci(d->game_dir, name, path, sizeof(path)) >= 0)
            f = fopen(path, "rb");
        if (f == NULL) {
            dos_result(c, 2, 1);                    /* file not found */
            break;
        }
        for (h = 0; h < MDI_FILES && d->files[h] != NULL; h++)
            ;
        if (h == MDI_FILES) {
            fclose(f);
            dos_result(c, 4, 1);                    /* too many open files */
            break;
        }
        d->files[h] = f;
        dos_result(c, (uint16_t)(h + 5), 0);
        break;
    }
    case 0x3E:                                      /* close BX */
        f = dos_file(d, c->r[SC3_BX]);
        if (f == NULL) {
            dos_result(c, 6, 1);
            break;
        }
        fclose(f);
        d->files[c->r[SC3_BX] - 5u] = NULL;
        dos_result(c, 0, 0);
        break;
    case 0x3F: {                                    /* read BX, CX bytes to DS:DX */
        uint32_t lin = sc3_x86rm_linear(c->seg[SC3_DS], c->r[SC3_DX]);
        size_t got;

        f = dos_file(d, c->r[SC3_BX]);
        if (f == NULL) {
            dos_result(c, 6, 1);
            break;
        }
        if (lin + c->r[SC3_CX] > SC3_X86RM_MEM_SIZE) {
            dos_result(c, 5, 1);
            break;
        }
        got = fread(d->mem + lin, 1, c->r[SC3_CX], f);
        dos_result(c, (uint16_t)got, 0);
        break;
    }
    case 0x42: {                                    /* lseek BX to CX:DX, AL = whence */
        int32_t off = (int32_t)(((uint32_t)c->r[SC3_CX] << 16) | c->r[SC3_DX]);
        long base;
        long pos;

        f = dos_file(d, c->r[SC3_BX]);
        if (f == NULL) {
            dos_result(c, 6, 1);
            break;
        }
        if (al == 1) {
            base = ftell(f);
        } else if (al == 2) {
            if (fseek(f, 0, SEEK_END) != 0) {
                dos_result(c, 0x19, 1);
                break;
            }
            base = ftell(f);
        } else {
            base = 0;
        }
        pos = base + (long)off;
        if (base < 0 || pos < 0 || fseek(f, pos, SEEK_SET) != 0) {
            dos_result(c, 0x19, 1);
            break;
        }
        c->r[SC3_DX] = (uint16_t)((unsigned long)pos >> 16);
        dos_result(c, (uint16_t)pos, 0);
        break;
    }
    default:
        snprintf(c->error, sizeof(c->error), "the driver asked for INT 21h AH=%02Xh", ah);
        break;
    }
    return 1;
}

/* --- MDI.INI -------------------------------------------------------------------- */

static int ieq_n(const char *a, const char *b, size_t n)
{
    size_t i;

    for (i = 0; i < n; i++) {
        int ca = toupper((unsigned char)a[i]);
        int cb = toupper((unsigned char)b[i]);

        if (ca != cb)
            return 0;
        if (ca == 0)
            return 1;
    }
    return 1;
}

/* The INI as FUN_0007e508 parses it: a line is a key, blanks, a value; `;`
 * starts a comment; DRIVER and DEVICE are strings, IO_ADDR is hexadecimal,
 * IRQ and the two DMA keys decimal; the IO_PARMS start as 0xFF bytes. */
static void read_mdi_ini(mdi_driver *d, char *driver, size_t cap)
{
    char path[SC3_PATH_MAX];
    char line[160];
    FILE *f;

    d->ini_io[0] = d->ini_io[1] = d->ini_io[2] = d->ini_io[3] = -1;
    driver[0] = '\0';
    if (sc3_path_resolve_ci(d->game_dir, "MDI.INI", path, sizeof(path)) < 0)
        return;
    f = fopen(path, "r");
    if (f == NULL)
        return;
    while (fgets(line, sizeof(line), f) != NULL) {
        char *k = line;
        char *v;
        char *e;

        while (*k == ' ' || *k == '\t')
            k++;
        if (*k == ';' || *k == '\0' || *k == '\n' || *k == '\r')
            continue;
        v = k;
        while (*v != '\0' && *v != ' ' && *v != '\t' && *v != '\n' && *v != '\r')
            v++;
        if (*v != '\0')
            *v++ = '\0';
        while (*v == ' ' || *v == '\t')
            v++;
        e = v + strlen(v);
        while (e > v && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'))
            *--e = '\0';
        if (ieq_n(k, "DRIVER", 7))
            snprintf(driver, cap, "%s", v);
        else if (ieq_n(k, "IO_ADDR", 8))
            d->ini_io[0] = (int16_t)strtol(v, NULL, 16);
        else if (ieq_n(k, "IRQ", 4))
            d->ini_io[1] = (int16_t)strtol(v, NULL, 10);
        else if (ieq_n(k, "DMA_8_BIT", 10))
            d->ini_io[2] = (int16_t)strtol(v, NULL, 10);
        else if (ieq_n(k, "DMA_16_BIT", 11))
            d->ini_io[3] = (int16_t)strtol(v, NULL, 10);
    }
    fclose(f);
}

/* --- open, call, close ------------------------------------------------------------ */

static int load_driver(mdi_driver *d, const char *name)
{
    char path[SC3_PATH_MAX];
    FILE *f;
    long size;
    size_t i;

    if (name == NULL || name[0] == '\0')
        return -1;
    if (sc3_path_resolve_ci(d->game_dir, name, path, sizeof(path)) < 0)
        return -1;
    f = fopen(path, "rb");
    if (f == NULL)
        return -1;
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0x40 || size >= (long)MDI_RET_OFF
            || fseek(f, 0, SEEK_SET) != 0
            || fread(d->mem + MDI_LIN, 1, (size_t)size, f) != (size_t)size) {
        fclose(f);
        return -1;
    }
    fclose(f);
    if (memcmp(d->mem + MDI_LIN, "AIL3MDI", 7) != 0)
        return -1;
    d->image_size = (uint32_t)size;
    for (i = 0; i + 1 < sizeof(d->name) && name[i] != '\0'; i++)
        d->name[i] = (char)toupper((unsigned char)name[i]);
    d->name[i] = '\0';
    return 0;
}

int mdi_open(mdi_driver *d, const char *game_dir, const char *name)
{
    char ini_driver[128];
    mdi_write_fn on_write = d->on_write;    /* the hooks survive: 0x300 is logged too */
    mdi_out_fn on_out_fn = d->on_out;
    mdi_call_fn on_call = d->on_call;
    void *user = d->user;

    memset(d, 0, sizeof(*d));
    d->on_write = on_write;
    d->on_out = on_out_fn;
    d->on_call = on_call;
    d->user = user;
    snprintf(d->game_dir, sizeof(d->game_dir), "%s", game_dir != NULL ? game_dir : ".");
    d->mem = (uint8_t *)calloc(1, SC3_X86RM_MEM_SIZE);
    if (d->mem == NULL) {
        snprintf(d->error, sizeof(d->error), "no memory for the driver");
        return -1;
    }
    read_mdi_ini(d, ini_driver, sizeof(ini_driver));
    if (!(name != NULL && load_driver(d, name) == 0)
            && !(name == NULL && load_driver(d, ini_driver) == 0)
            && load_driver(d, "OPL3.MDI") != 0 && load_driver(d, "SBLASTER.MDI") != 0) {
        snprintf(d->error, sizeof(d->error), "no AIL3MDI driver (MDI.INI names '%s')",
                 name != NULL ? name : ini_driver);
        mdi_close(d);
        return -1;
    }
    d->io = d->ini_io[0] > 0 ? (uint16_t)d->ini_io[0] : 0x220u;
    d->mem[MDI_LIN + MDI_RET_OFF] = 0xF4;           /* HLT */
    sc3_x86rm_init(&d->cpu, d->mem);
    d->cpu.in = on_in;
    d->cpu.out = on_out;
    d->cpu.intr = on_int;
    d->cpu.user = d;

    /* AIL_install_driver (FUN_0007e7e9): not busy, handle 0 (the first driver
     * the game installs - init_audio installs the MDI one before the DIG one),
     * no old INT 66h vector to chain to, then message 0x300. */
    mdi_poke16(d, MDI_LIN + 0x30, 0);
    mdi_poke16(d, MDI_LIN + 0x32, 0);
    mdi_poke16(d, MDI_LIN + 0x36, 0);
    mdi_poke16(d, MDI_LIN + 0x38, 0);
    mdi_call(d, 0x300, NULL, NULL);
    if (d->failed) {
        mdi_close(d);
        return -1;
    }
    /* A driver that asks for its own timer (image+0x2E >= 1 after 0x300) gets
     * message 0x302 at that rate (AIL's FUN_0007e418); the engine runs it on the
     * same sample clock as the sequencer.  None of the game's FM drivers asks
     * (SBLASTER.MDI writes -1 there). */
    d->timer_hz = (int16_t)mdi_peek16(d, MDI_LIN + 0x2E);
    if (d->timer_hz < 1)
        d->timer_hz = 0;
    return 0;
}

void mdi_close(mdi_driver *d)
{
    int i;

    for (i = 0; i < MDI_FILES; i++)
        if (d->files[i] != NULL) {
            fclose(d->files[i]);
            d->files[i] = NULL;
        }
    free(d->mem);
    d->mem = NULL;
    d->cpu.mem = NULL;
}

int mdi_call(mdi_driver *d, uint16_t msg, const uint16_t *in, uint16_t *out)
{
    sc3_x86rm *c = &d->cpu;
    uint16_t sp = MDI_STACK_TOP;

    if (d->mem == NULL || d->failed) {
        if (out != NULL)
            memset(out, 0, 6 * sizeof(out[0]));
        return 0;
    }
    /* the INT frame: flags, CS, IP of the HLT */
    c->seg[SC3_SS] = MDI_STACK_SEG;
    sp = (uint16_t)(sp - 2u);
    mdi_poke16(d, sc3_x86rm_linear(MDI_STACK_SEG, sp), 0x0202);
    sp = (uint16_t)(sp - 2u);
    mdi_poke16(d, sc3_x86rm_linear(MDI_STACK_SEG, sp), MDI_SEG);
    sp = (uint16_t)(sp - 2u);
    mdi_poke16(d, sc3_x86rm_linear(MDI_STACK_SEG, sp), MDI_RET_OFF);
    c->r[SC3_SP] = sp;
    c->seg[SC3_DS] = 0;
    c->seg[SC3_ES] = 0;
    c->r[SC3_BP] = 0;
    c->r[SC3_AX] = msg;
    c->r[SC3_BX] = mdi_peek16(d, MDI_LIN + 0x32);
    c->r[SC3_CX] = in != NULL ? in[2] : 0;
    c->r[SC3_DX] = in != NULL ? in[3] : 0;
    c->r[SC3_SI] = in != NULL ? in[4] : 0;
    c->r[SC3_DI] = in != NULL ? in[5] : 0;
    c->seg[SC3_CS] = MDI_SEG;
    c->ip = mdi_peek16(d, MDI_LIN + 0x34);
    d->calls++;
    if (d->on_call != NULL)
        d->on_call(d->user, msg, c->r[SC3_CX]);
    if (sc3_x86rm_run(c, MDI_MAX_STEPS) != 0) {
        snprintf(d->error, sizeof(d->error), "%s, message %03Xh: %s", d->name, msg, c->error);
        d->failed = 1;
        if (out != NULL)
            memset(out, 0, 6 * sizeof(out[0]));
        return 0;
    }
    if (out != NULL) {
        out[0] = c->r[SC3_AX];
        out[1] = c->r[SC3_BX];
        out[2] = c->r[SC3_CX];
        out[3] = c->r[SC3_DX];
        out[4] = c->r[SC3_SI];
        out[5] = c->r[SC3_DI];
    }
    return (int)(int16_t)c->r[SC3_AX];
}
