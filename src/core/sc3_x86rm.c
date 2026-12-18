/* The 16-bit real-mode interpreter: see sc3/sc3_x86rm.h.
 *
 * PORT-ONLY.  Written for the port (it has no counterpart in SC3.EXE): AIL ran
 * the music driver on the real CPU through DPMI, the port runs it here.  The
 * instruction set was measured, not guessed: `tools/music_ref.py opcodes`
 * traces the driver in unicorn over every track of GM.XMI, and every opcode it
 * reports is implemented below together with its natural neighbours (the rest
 * of the 8086/80186 integer set), so that another FM driver of the same AIL
 * generation does not trip over a missing one.
 */
#include "sc3/sc3_x86rm.h"

#include <stdio.h>
#include <string.h>

#define FL_ARITH (SC3_FLAG_CF | SC3_FLAG_PF | SC3_FLAG_AF | SC3_FLAG_ZF | SC3_FLAG_SF \
                  | SC3_FLAG_OF)
#define FL_MASK  0x0FD5u            /* the flags POPF/IRET may set     */

typedef struct x86ctx {
    sc3_x86rm *c;
    int seg_ovr;                    /* -1: the instruction's default    */
    int rep;                        /* 0, 0xF2 or 0xF3                   */
    uint16_t ip0;                   /* the instruction's first byte     */
    /* the decoded ModRM operand */
    int mod, reg, rm;
    int ea_seg;
    uint16_t ea_off;
    int fail;
} x86ctx;

/* --- memory --------------------------------------------------------------- */

static uint8_t rd8l(const sc3_x86rm *c, uint32_t lin)
{
    return c->mem[lin % SC3_X86RM_MEM_SIZE];
}

static void wr8l(sc3_x86rm *c, uint32_t lin, uint8_t v)
{
    c->mem[lin % SC3_X86RM_MEM_SIZE] = v;
}

static uint8_t rd8(const sc3_x86rm *c, int seg, uint16_t off)
{
    return rd8l(c, sc3_x86rm_linear(c->seg[seg], off));
}

static void wr8(sc3_x86rm *c, int seg, uint16_t off, uint8_t v)
{
    wr8l(c, sc3_x86rm_linear(c->seg[seg], off), v);
}

/* A word wraps inside its segment, as the 8086 does at offset FFFF. */
static uint16_t rd16(const sc3_x86rm *c, int seg, uint16_t off)
{
    return (uint16_t)(rd8(c, seg, off) | ((uint16_t)rd8(c, seg, (uint16_t)(off + 1u)) << 8));
}

static void wr16(sc3_x86rm *c, int seg, uint16_t off, uint16_t v)
{
    wr8(c, seg, off, (uint8_t)v);
    wr8(c, seg, (uint16_t)(off + 1u), (uint8_t)(v >> 8));
}

static uint8_t fetch8(x86ctx *x)
{
    sc3_x86rm *c = x->c;
    uint8_t b = rd8(c, SC3_CS, c->ip);

    c->ip = (uint16_t)(c->ip + 1u);
    return b;
}

static uint16_t fetch16(x86ctx *x)
{
    uint16_t lo = fetch8(x);

    return (uint16_t)(lo | ((uint16_t)fetch8(x) << 8));
}

static void push16(sc3_x86rm *c, uint16_t v)
{
    c->r[SC3_SP] = (uint16_t)(c->r[SC3_SP] - 2u);
    wr16(c, SC3_SS, c->r[SC3_SP], v);
}

static uint16_t pop16(sc3_x86rm *c)
{
    uint16_t v = rd16(c, SC3_SS, c->r[SC3_SP]);

    c->r[SC3_SP] = (uint16_t)(c->r[SC3_SP] + 2u);
    return v;
}

/* --- registers ------------------------------------------------------------ */

static uint8_t reg8(const sc3_x86rm *c, int r)
{
    return r < 4 ? (uint8_t)c->r[r] : (uint8_t)(c->r[r - 4] >> 8);
}

static void set_reg8(sc3_x86rm *c, int r, uint8_t v)
{
    if (r < 4)
        c->r[r] = (uint16_t)((c->r[r] & 0xFF00u) | v);
    else
        c->r[r - 4] = (uint16_t)((c->r[r - 4] & 0x00FFu) | ((uint16_t)v << 8));
}

/* --- flags ---------------------------------------------------------------- */

static int parity8(uint32_t v)
{
    v &= 0xFFu;
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return (v & 1u) == 0;
}

static void set_flag(sc3_x86rm *c, uint16_t f, int on)
{
    if (on)
        c->flags = (uint16_t)(c->flags | f);
    else
        c->flags = (uint16_t)(c->flags & ~f);
}

static void flags_szp(sc3_x86rm *c, uint32_t r, int w)
{
    uint32_t mask = w ? 0xFFFFu : 0xFFu;
    uint32_t sign = w ? 0x8000u : 0x80u;

    set_flag(c, SC3_FLAG_ZF, (r & mask) == 0);
    set_flag(c, SC3_FLAG_SF, (r & sign) != 0);
    set_flag(c, SC3_FLAG_PF, parity8(r));
}

/* The eight ALU operations of 00..3F, 80..83: ADD OR ADC SBB AND SUB XOR CMP.
 * Returns the result; CMP's result is the first operand (it writes nothing). */
static uint32_t alu(sc3_x86rm *c, int op, uint32_t a, uint32_t b, int w)
{
    uint32_t mask = w ? 0xFFFFu : 0xFFu;
    uint32_t sign = w ? 0x8000u : 0x80u;
    uint32_t r;
    uint32_t cin;

    a &= mask;
    b &= mask;
    switch (op) {
    case 0:                                         /* ADD */
    case 2:                                         /* ADC */
        cin = (op == 2 && (c->flags & SC3_FLAG_CF)) ? 1u : 0u;
        r = a + b + cin;
        set_flag(c, SC3_FLAG_CF, r > mask);
        set_flag(c, SC3_FLAG_OF, ((a ^ r) & (b ^ r) & sign) != 0);
        set_flag(c, SC3_FLAG_AF, ((a ^ b ^ r) & 0x10u) != 0);
        flags_szp(c, r, w);
        return r & mask;
    case 3:                                         /* SBB */
    case 5:                                         /* SUB */
    case 7:                                         /* CMP */
        cin = (op == 3 && (c->flags & SC3_FLAG_CF)) ? 1u : 0u;
        r = a - b - cin;
        set_flag(c, SC3_FLAG_CF, (uint64_t)a < (uint64_t)b + cin);
        set_flag(c, SC3_FLAG_OF, ((a ^ b) & (a ^ r) & sign) != 0);
        set_flag(c, SC3_FLAG_AF, ((a ^ b ^ r) & 0x10u) != 0);
        flags_szp(c, r, w);
        return op == 7 ? a : (r & mask);
    case 1:                                         /* OR */
        r = a | b;
        break;
    case 4:                                         /* AND */
        r = a & b;
        break;
    default:                                        /* XOR */
        r = a ^ b;
        break;
    }
    c->flags = (uint16_t)(c->flags & ~(SC3_FLAG_CF | SC3_FLAG_OF | SC3_FLAG_AF));
    flags_szp(c, r, w);
    return r & mask;
}

/* INC/DEC: ADD/SUB of 1 that leaves CF alone. */
static uint32_t incdec(sc3_x86rm *c, uint32_t a, int dec, int w)
{
    uint16_t cf = (uint16_t)(c->flags & SC3_FLAG_CF);
    uint32_t r = alu(c, dec ? 5 : 0, a, 1, w);

    c->flags = (uint16_t)((c->flags & ~SC3_FLAG_CF) | cf);
    return r;
}

/* The shift group (C0/C1/D0..D3): ROL ROR RCL RCR SHL SHR SAL SAR.  The count
 * is masked to 5 bits, as the 80186 and later do; a count of 0 changes
 * nothing, flags included. */
static uint32_t shift(sc3_x86rm *c, int op, uint32_t a, unsigned count, int w)
{
    unsigned bits = w ? 16u : 8u;
    uint32_t mask = w ? 0xFFFFu : 0xFFu;
    uint32_t sign = w ? 0x8000u : 0x80u;
    uint32_t r = a & mask;
    unsigned n;
    int cf;

    count &= 0x1Fu;
    if (count == 0)
        return r;
    switch (op) {
    case 0:                                         /* ROL */
        n = count % bits;
        if (n != 0)
            r = ((r << n) | (r >> (bits - n))) & mask;
        cf = (int)(r & 1u);
        set_flag(c, SC3_FLAG_CF, cf);
        set_flag(c, SC3_FLAG_OF, ((r & sign) != 0) != (cf != 0));
        return r;
    case 1:                                         /* ROR */
        n = count % bits;
        if (n != 0)
            r = ((r >> n) | (r << (bits - n))) & mask;
        set_flag(c, SC3_FLAG_CF, (r & sign) != 0);
        set_flag(c, SC3_FLAG_OF, (((r << 1) ^ r) & sign) != 0);
        return r;
    case 2:                                         /* RCL */
        n = count % (bits + 1u);
        cf = (c->flags & SC3_FLAG_CF) != 0;
        while (n-- > 0) {
            int out = (r & sign) != 0;

            r = ((r << 1) | (uint32_t)cf) & mask;
            cf = out;
        }
        set_flag(c, SC3_FLAG_CF, cf);
        set_flag(c, SC3_FLAG_OF, ((r & sign) != 0) != (cf != 0));
        return r;
    case 3:                                         /* RCR */
        n = count % (bits + 1u);
        cf = (c->flags & SC3_FLAG_CF) != 0;
        set_flag(c, SC3_FLAG_OF, ((r & sign) != 0) != (cf != 0));
        while (n-- > 0) {
            int out = (int)(r & 1u);

            r = (r >> 1) | (cf ? sign : 0u);
            cf = out;
        }
        set_flag(c, SC3_FLAG_CF, cf);
        return r;
    case 4:                                         /* SHL */
    case 6:                                         /* SAL (the undocumented /6) */
        cf = count <= bits ? (int)((r >> (bits - count)) & 1u) : 0;
        r = count < 32u ? (r << count) & mask : 0u;
        set_flag(c, SC3_FLAG_CF, cf);
        set_flag(c, SC3_FLAG_OF, ((r & sign) != 0) != (cf != 0));
        c->flags = (uint16_t)(c->flags & ~SC3_FLAG_AF);
        flags_szp(c, r, w);
        return r;
    case 5:                                         /* SHR */
        cf = count <= bits ? (int)((r >> (count - 1u)) & 1u) : 0;
        set_flag(c, SC3_FLAG_OF, (r & sign) != 0);
        r = count < 32u ? r >> count : 0u;
        set_flag(c, SC3_FLAG_CF, cf);
        c->flags = (uint16_t)(c->flags & ~SC3_FLAG_AF);
        flags_szp(c, r, w);
        return r;
    default: {                                      /* SAR */
        int32_t s = w ? (int32_t)(int16_t)r : (int32_t)(int8_t)r;
        unsigned k = count < bits ? count : bits;

        cf = (int)((s >> (k - 1u)) & 1);
        r = (uint32_t)(s >> (k < bits ? k : bits - 1u)) & mask;
        if (count >= bits)
            r = (s < 0) ? mask : 0u;
        set_flag(c, SC3_FLAG_CF, cf);
        set_flag(c, SC3_FLAG_OF, 0);
        c->flags = (uint16_t)(c->flags & ~SC3_FLAG_AF);
        flags_szp(c, r, w);
        return r;
    }
    }
}

static int condition(const sc3_x86rm *c, int cc)
{
    uint16_t f = c->flags;
    int cf = (f & SC3_FLAG_CF) != 0;
    int zf = (f & SC3_FLAG_ZF) != 0;
    int sf = (f & SC3_FLAG_SF) != 0;
    int of = (f & SC3_FLAG_OF) != 0;
    int pf = (f & SC3_FLAG_PF) != 0;
    int r;

    switch (cc >> 1) {
    case 0: r = of; break;                          /* JO  */
    case 1: r = cf; break;                          /* JB  */
    case 2: r = zf; break;                          /* JE  */
    case 3: r = cf || zf; break;                    /* JBE */
    case 4: r = sf; break;                          /* JS  */
    case 5: r = pf; break;                          /* JP  */
    case 6: r = sf != of; break;                    /* JL  */
    default: r = zf || (sf != of); break;           /* JLE */
    }
    return (cc & 1) ? !r : r;
}

/* --- ModRM ---------------------------------------------------------------- */

static void decode_modrm(x86ctx *x)
{
    sc3_x86rm *c = x->c;
    uint8_t m = fetch8(x);
    uint16_t off = 0;
    int seg = SC3_DS;

    x->mod = m >> 6;
    x->reg = (m >> 3) & 7;
    x->rm = m & 7;
    if (x->mod == 3)
        return;
    switch (x->rm) {
    case 0: off = (uint16_t)(c->r[SC3_BX] + c->r[SC3_SI]); break;
    case 1: off = (uint16_t)(c->r[SC3_BX] + c->r[SC3_DI]); break;
    case 2: off = (uint16_t)(c->r[SC3_BP] + c->r[SC3_SI]); seg = SC3_SS; break;
    case 3: off = (uint16_t)(c->r[SC3_BP] + c->r[SC3_DI]); seg = SC3_SS; break;
    case 4: off = c->r[SC3_SI]; break;
    case 5: off = c->r[SC3_DI]; break;
    case 6:
        if (x->mod == 0) {
            off = fetch16(x);
        } else {
            off = c->r[SC3_BP];
            seg = SC3_SS;
        }
        break;
    default: off = c->r[SC3_BX]; break;
    }
    if (x->mod == 1)
        off = (uint16_t)(off + (uint16_t)(int16_t)(int8_t)fetch8(x));
    else if (x->mod == 2)
        off = (uint16_t)(off + fetch16(x));
    x->ea_off = off;
    x->ea_seg = x->seg_ovr >= 0 ? x->seg_ovr : seg;
}

static uint32_t rm_read(x86ctx *x, int w)
{
    if (x->mod == 3)
        return w ? x->c->r[x->rm] : reg8(x->c, x->rm);
    return w ? rd16(x->c, x->ea_seg, x->ea_off) : rd8(x->c, x->ea_seg, x->ea_off);
}

static void rm_write(x86ctx *x, int w, uint32_t v)
{
    if (x->mod == 3) {
        if (w)
            x->c->r[x->rm] = (uint16_t)v;
        else
            set_reg8(x->c, x->rm, (uint8_t)v);
        return;
    }
    if (w)
        wr16(x->c, x->ea_seg, x->ea_off, (uint16_t)v);
    else
        wr8(x->c, x->ea_seg, x->ea_off, (uint8_t)v);
}

static uint32_t reg_read(x86ctx *x, int w)
{
    return w ? x->c->r[x->reg] : reg8(x->c, x->reg);
}

static void reg_write(x86ctx *x, int w, uint32_t v)
{
    if (w)
        x->c->r[x->reg] = (uint16_t)v;
    else
        set_reg8(x->c, x->reg, (uint8_t)v);
}

/* --- errors --------------------------------------------------------------- */

static void fail(x86ctx *x, const char *what)
{
    sc3_x86rm *c = x->c;
    uint8_t b[4];
    int i;

    for (i = 0; i < 4; i++)
        b[i] = rd8(c, SC3_CS, (uint16_t)(x->ip0 + i));
    snprintf(c->error, sizeof(c->error), "%s at %04X:%04X (%02X %02X %02X %02X)", what,
             c->seg[SC3_CS], x->ip0, b[0], b[1], b[2], b[3]);
    x->fail = 1;
}

/* --- port I/O --------------------------------------------------------------- */

static uint8_t port_in(sc3_x86rm *c, uint16_t port)
{
    return c->in != NULL ? c->in(c->user, port) : 0xFFu;
}

static void port_out(sc3_x86rm *c, uint16_t port, uint8_t v)
{
    if (c->out != NULL)
        c->out(c->user, port, v);
}

static void do_in(sc3_x86rm *c, uint16_t port, int w)
{
    if (w) {
        uint8_t lo = port_in(c, port);

        c->r[SC3_AX] = (uint16_t)(lo | ((uint16_t)port_in(c, (uint16_t)(port + 1u)) << 8));
    } else {
        set_reg8(c, 0, port_in(c, port));
    }
}

static void do_out(sc3_x86rm *c, uint16_t port, int w)
{
    port_out(c, port, (uint8_t)c->r[SC3_AX]);
    if (w)
        port_out(c, (uint16_t)(port + 1u), (uint8_t)(c->r[SC3_AX] >> 8));
}

/* --- interrupts ------------------------------------------------------------- */

static void do_int(x86ctx *x, uint8_t n)
{
    sc3_x86rm *c = x->c;
    uint16_t off, seg;

    if (c->intr != NULL && c->intr(c->user, c, n))
        return;
    off = (uint16_t)(rd8l(c, (uint32_t)n * 4u) | ((uint16_t)rd8l(c, (uint32_t)n * 4u + 1u) << 8));
    seg = (uint16_t)(rd8l(c, (uint32_t)n * 4u + 2u)
                     | ((uint16_t)rd8l(c, (uint32_t)n * 4u + 3u) << 8));
    if (off == 0 && seg == 0) {
        char what[32];

        snprintf(what, sizeof(what), "unhandled INT %02Xh (AX=%04X)", n, c->r[SC3_AX]);
        fail(x, what);
        return;
    }
    push16(c, c->flags);
    push16(c, c->seg[SC3_CS]);
    push16(c, c->ip);
    c->flags = (uint16_t)(c->flags & ~(SC3_FLAG_IF | SC3_FLAG_TF));
    c->seg[SC3_CS] = seg;
    c->ip = off;
}

/* --- string instructions ------------------------------------------------------ */

static void string_op(x86ctx *x, uint8_t op)
{
    sc3_x86rm *c = x->c;
    int w = op & 1;
    int16_t step = (int16_t)((c->flags & SC3_FLAG_DF) ? -(w ? 2 : 1) : (w ? 2 : 1));
    int src = x->seg_ovr >= 0 ? x->seg_ovr : SC3_DS;
    int rep = x->rep != 0;
    int base = op & 0xFE;

    for (;;) {
        uint32_t a, b;

        if (rep && c->r[SC3_CX] == 0)
            return;
        switch (base) {
        case 0x6C:                                  /* INS */
            if (w) {
                uint8_t lo = port_in(c, c->r[SC3_DX]);

                wr16(c, SC3_ES, c->r[SC3_DI],
                     (uint16_t)(lo | ((uint16_t)port_in(c, (uint16_t)(c->r[SC3_DX] + 1u)) << 8)));
            } else {
                wr8(c, SC3_ES, c->r[SC3_DI], port_in(c, c->r[SC3_DX]));
            }
            c->r[SC3_DI] = (uint16_t)(c->r[SC3_DI] + step);
            break;
        case 0x6E:                                  /* OUTS */
            a = w ? rd16(c, src, c->r[SC3_SI]) : rd8(c, src, c->r[SC3_SI]);
            port_out(c, c->r[SC3_DX], (uint8_t)a);
            if (w)
                port_out(c, (uint16_t)(c->r[SC3_DX] + 1u), (uint8_t)(a >> 8));
            c->r[SC3_SI] = (uint16_t)(c->r[SC3_SI] + step);
            break;
        case 0xA4:                                  /* MOVS */
            if (w)
                wr16(c, SC3_ES, c->r[SC3_DI], rd16(c, src, c->r[SC3_SI]));
            else
                wr8(c, SC3_ES, c->r[SC3_DI], rd8(c, src, c->r[SC3_SI]));
            c->r[SC3_SI] = (uint16_t)(c->r[SC3_SI] + step);
            c->r[SC3_DI] = (uint16_t)(c->r[SC3_DI] + step);
            break;
        case 0xA6:                                  /* CMPS */
            a = w ? rd16(c, src, c->r[SC3_SI]) : rd8(c, src, c->r[SC3_SI]);
            b = w ? rd16(c, SC3_ES, c->r[SC3_DI]) : rd8(c, SC3_ES, c->r[SC3_DI]);
            alu(c, 7, a, b, w);
            c->r[SC3_SI] = (uint16_t)(c->r[SC3_SI] + step);
            c->r[SC3_DI] = (uint16_t)(c->r[SC3_DI] + step);
            break;
        case 0xAA:                                  /* STOS */
            if (w)
                wr16(c, SC3_ES, c->r[SC3_DI], c->r[SC3_AX]);
            else
                wr8(c, SC3_ES, c->r[SC3_DI], (uint8_t)c->r[SC3_AX]);
            c->r[SC3_DI] = (uint16_t)(c->r[SC3_DI] + step);
            break;
        case 0xAC:                                  /* LODS */
            if (w)
                c->r[SC3_AX] = rd16(c, src, c->r[SC3_SI]);
            else
                set_reg8(c, 0, rd8(c, src, c->r[SC3_SI]));
            c->r[SC3_SI] = (uint16_t)(c->r[SC3_SI] + step);
            break;
        default:                                    /* SCAS */
            b = w ? rd16(c, SC3_ES, c->r[SC3_DI]) : rd8(c, SC3_ES, c->r[SC3_DI]);
            alu(c, 7, w ? c->r[SC3_AX] : reg8(c, 0), b, w);
            c->r[SC3_DI] = (uint16_t)(c->r[SC3_DI] + step);
            break;
        }
        if (!rep)
            return;
        c->r[SC3_CX] = (uint16_t)(c->r[SC3_CX] - 1u);
        if (base == 0xA6 || base == 0xAE) {         /* REPE / REPNE */
            int zf = (c->flags & SC3_FLAG_ZF) != 0;

            if ((x->rep == 0xF3 && !zf) || (x->rep == 0xF2 && zf))
                return;
        }
        c->steps++;
    }
}

/* --- the groups ------------------------------------------------------------- */

static void group3(x86ctx *x, int w)
{
    sc3_x86rm *c = x->c;
    uint32_t v;

    decode_modrm(x);
    v = rm_read(x, w);
    switch (x->reg) {
    case 0:
    case 1:                                         /* TEST r/m, imm */
        alu(c, 4, v, w ? fetch16(x) : fetch8(x), w);
        break;
    case 2:                                         /* NOT */
        rm_write(x, w, ~v);
        break;
    case 3:                                         /* NEG */
        rm_write(x, w, alu(c, 5, 0, v, w));
        set_flag(c, SC3_FLAG_CF, v != 0);
        break;
    case 4:                                         /* MUL */
        if (w) {
            uint32_t r = (uint32_t)c->r[SC3_AX] * v;

            c->r[SC3_AX] = (uint16_t)r;
            c->r[SC3_DX] = (uint16_t)(r >> 16);
            set_flag(c, SC3_FLAG_CF | SC3_FLAG_OF, (r >> 16) != 0);
            flags_szp(c, r, 1);
        } else {
            uint32_t r = (uint32_t)reg8(c, 0) * v;

            c->r[SC3_AX] = (uint16_t)r;
            set_flag(c, SC3_FLAG_CF | SC3_FLAG_OF, (r >> 8) != 0);
            flags_szp(c, r, 0);
        }
        break;
    case 5:                                         /* IMUL */
        if (w) {
            int32_t r = (int32_t)(int16_t)c->r[SC3_AX] * (int32_t)(int16_t)v;

            c->r[SC3_AX] = (uint16_t)r;
            c->r[SC3_DX] = (uint16_t)((uint32_t)r >> 16);
            set_flag(c, SC3_FLAG_CF | SC3_FLAG_OF, r != (int32_t)(int16_t)r);
            flags_szp(c, (uint32_t)r, 1);
        } else {
            int32_t r = (int32_t)(int8_t)reg8(c, 0) * (int32_t)(int8_t)v;

            c->r[SC3_AX] = (uint16_t)r;
            set_flag(c, SC3_FLAG_CF | SC3_FLAG_OF, r != (int32_t)(int8_t)r);
            flags_szp(c, (uint32_t)r, 0);
        }
        break;
    case 6:                                         /* DIV */
        if (v == 0) {
            fail(x, "divide by zero");
            return;
        }
        if (w) {
            uint32_t n = ((uint32_t)c->r[SC3_DX] << 16) | c->r[SC3_AX];
            uint32_t q = n / v;

            if (q > 0xFFFFu) {
                fail(x, "divide overflow");
                return;
            }
            c->r[SC3_AX] = (uint16_t)q;
            c->r[SC3_DX] = (uint16_t)(n % v);
        } else {
            uint32_t n = c->r[SC3_AX];
            uint32_t q = n / v;

            if (q > 0xFFu) {
                fail(x, "divide overflow");
                return;
            }
            c->r[SC3_AX] = (uint16_t)((n % v) << 8 | q);
        }
        break;
    default:                                        /* IDIV */
        if (v == 0) {
            fail(x, "divide by zero");
            return;
        }
        if (w) {
            int32_t n = (int32_t)(((uint32_t)c->r[SC3_DX] << 16) | c->r[SC3_AX]);
            int32_t d = (int32_t)(int16_t)v;
            int32_t q, rem;

            if (n == INT32_MIN && d == -1) {
                fail(x, "divide overflow");
                return;
            }
            q = n / d;
            rem = n % d;
            if (q > 32767 || q < -32768) {
                fail(x, "divide overflow");
                return;
            }
            c->r[SC3_AX] = (uint16_t)q;
            c->r[SC3_DX] = (uint16_t)rem;
        } else {
            int32_t n = (int32_t)(int16_t)c->r[SC3_AX];
            int32_t d = (int32_t)(int8_t)v;
            int32_t q = n / d;
            int32_t rem = n % d;

            if (q > 127 || q < -128) {
                fail(x, "divide overflow");
                return;
            }
            c->r[SC3_AX] = (uint16_t)(((uint32_t)(uint8_t)rem << 8) | (uint8_t)q);
        }
        break;
    }
}

static void group5(x86ctx *x)
{
    sc3_x86rm *c = x->c;
    uint16_t v;

    decode_modrm(x);
    switch (x->reg) {
    case 0:
    case 1:
        rm_write(x, 1, incdec(c, rm_read(x, 1), x->reg, 1));
        break;
    case 2:                                         /* CALL near r/m */
        v = (uint16_t)rm_read(x, 1);
        push16(c, c->ip);
        c->ip = v;
        break;
    case 3:                                         /* CALL far m */
    case 5:                                         /* JMP far m */
        if (x->mod == 3) {
            fail(x, "far CALL/JMP through a register");
            return;
        }
        {
            uint16_t off = rd16(c, x->ea_seg, x->ea_off);
            uint16_t seg = rd16(c, x->ea_seg, (uint16_t)(x->ea_off + 2u));

            if (x->reg == 3) {
                push16(c, c->seg[SC3_CS]);
                push16(c, c->ip);
            }
            c->seg[SC3_CS] = seg;
            c->ip = off;
        }
        break;
    case 4:                                         /* JMP near r/m */
        c->ip = (uint16_t)rm_read(x, 1);
        break;
    case 6:                                         /* PUSH r/m */
        push16(c, (uint16_t)rm_read(x, 1));
        break;
    default:
        fail(x, "FF /7");
        break;
    }
}

/* --- one instruction ---------------------------------------------------------- */

static void step(sc3_x86rm *c)
{
    x86ctx x;
    uint8_t op;
    int w;

    memset(&x, 0, sizeof(x));
    x.c = c;
    x.seg_ovr = -1;
    x.ip0 = c->ip;

    for (;;) {                                      /* prefixes */
        op = fetch8(&x);
        if (op == 0x26) x.seg_ovr = SC3_ES;
        else if (op == 0x2E) x.seg_ovr = SC3_CS;
        else if (op == 0x36) x.seg_ovr = SC3_SS;
        else if (op == 0x3E) x.seg_ovr = SC3_DS;
        else if (op == 0xF2 || op == 0xF3) x.rep = op;
        else if (op == 0xF0) { /* LOCK: nothing to lock here */ }
        else break;
    }
    w = op & 1;

    if (op < 0x40 && (op & 7) < 6) {               /* the ALU block */
        int aop = op >> 3;
        uint32_t r;

        switch (op & 7) {
        case 0:
        case 1:                                     /* r/m, r */
            decode_modrm(&x);
            r = alu(c, aop, rm_read(&x, w), reg_read(&x, w), w);
            if (aop != 7)
                rm_write(&x, w, r);
            break;
        case 2:
        case 3:                                     /* r, r/m */
            decode_modrm(&x);
            r = alu(c, aop, reg_read(&x, w), rm_read(&x, w), w);
            if (aop != 7)
                reg_write(&x, w, r);
            break;
        case 4:                                     /* AL, imm8 */
            r = alu(c, aop, reg8(c, 0), fetch8(&x), 0);
            if (aop != 7)
                set_reg8(c, 0, (uint8_t)r);
            break;
        default:                                    /* AX, imm16 */
            r = alu(c, aop, c->r[SC3_AX], fetch16(&x), 1);
            if (aop != 7)
                c->r[SC3_AX] = (uint16_t)r;
            break;
        }
        goto done;
    }
    if (op >= 0x40 && op <= 0x4F) {                 /* INC/DEC r16 */
        c->r[op & 7] = (uint16_t)incdec(c, c->r[op & 7], op >= 0x48, 1);
        goto done;
    }
    if (op >= 0x50 && op <= 0x57) {                 /* PUSH r16 (286+: SP's own value) */
        push16(c, c->r[op & 7]);
        goto done;
    }
    if (op >= 0x58 && op <= 0x5F) {                 /* POP r16 */
        uint16_t v = pop16(c);

        c->r[op & 7] = v;
        goto done;
    }
    if (op >= 0x70 && op <= 0x7F) {                 /* Jcc short */
        int8_t d = (int8_t)fetch8(&x);

        if (condition(c, op & 0x0F))
            c->ip = (uint16_t)(c->ip + (uint16_t)(int16_t)d);
        goto done;
    }
    if (op >= 0x91 && op <= 0x97) {                 /* XCHG AX, r16 */
        uint16_t t = c->r[SC3_AX];

        c->r[SC3_AX] = c->r[op & 7];
        c->r[op & 7] = t;
        goto done;
    }
    if (op >= 0xB0 && op <= 0xB7) {                 /* MOV r8, imm8 */
        set_reg8(c, op & 7, fetch8(&x));
        goto done;
    }
    if (op >= 0xB8 && op <= 0xBF) {                 /* MOV r16, imm16 */
        c->r[op & 7] = fetch16(&x);
        goto done;
    }

    switch (op) {
    case 0x06: push16(c, c->seg[SC3_ES]); break;
    case 0x07: c->seg[SC3_ES] = pop16(c); break;
    case 0x0E: push16(c, c->seg[SC3_CS]); break;
    case 0x16: push16(c, c->seg[SC3_SS]); break;
    case 0x17: c->seg[SC3_SS] = pop16(c); break;
    case 0x1E: push16(c, c->seg[SC3_DS]); break;
    case 0x1F: c->seg[SC3_DS] = pop16(c); break;
    case 0x27:                                      /* DAA */
    case 0x2F: {                                    /* DAS */
        uint8_t al = reg8(c, 0);
        uint8_t old = al;
        int cf = (c->flags & SC3_FLAG_CF) != 0;
        int sub = op == 0x2F;

        if ((al & 0x0F) > 9 || (c->flags & SC3_FLAG_AF)) {
            al = (uint8_t)(sub ? al - 6 : al + 6);
            set_flag(c, SC3_FLAG_AF, 1);
        } else {
            set_flag(c, SC3_FLAG_AF, 0);
        }
        if (old > 0x99 || cf) {
            al = (uint8_t)(sub ? al - 0x60 : al + 0x60);
            cf = 1;
        } else {
            cf = 0;
        }
        set_flag(c, SC3_FLAG_CF, cf);
        set_reg8(c, 0, al);
        flags_szp(c, al, 0);
        break;
    }
    case 0x37:                                      /* AAA */
    case 0x3F: {                                    /* AAS */
        if ((reg8(c, 0) & 0x0F) > 9 || (c->flags & SC3_FLAG_AF)) {
            if (op == 0x37)
                c->r[SC3_AX] = (uint16_t)(c->r[SC3_AX] + 0x106u);
            else
                c->r[SC3_AX] = (uint16_t)(c->r[SC3_AX] - 0x106u);
            set_flag(c, SC3_FLAG_AF | SC3_FLAG_CF, 1);
        } else {
            set_flag(c, SC3_FLAG_AF | SC3_FLAG_CF, 0);
        }
        set_reg8(c, 0, (uint8_t)(reg8(c, 0) & 0x0F));
        break;
    }
    case 0x60: {                                    /* PUSHA */
        uint16_t sp = c->r[SC3_SP];
        int i;

        for (i = 0; i < 8; i++)
            push16(c, i == SC3_SP ? sp : c->r[i]);
        break;
    }
    case 0x61: {                                    /* POPA */
        int i;

        for (i = 7; i >= 0; i--) {
            uint16_t v = pop16(c);

            if (i != SC3_SP)
                c->r[i] = v;
        }
        break;
    }
    case 0x62: {                                    /* BOUND */
        int16_t v, lo, hi;

        decode_modrm(&x);
        if (x.mod == 3) {
            fail(&x, "BOUND with a register");
            break;
        }
        v = (int16_t)c->r[x.reg];
        lo = (int16_t)rd16(c, x.ea_seg, x.ea_off);
        hi = (int16_t)rd16(c, x.ea_seg, (uint16_t)(x.ea_off + 2u));
        if (v < lo || v > hi)
            fail(&x, "BOUND range exceeded");
        break;
    }
    case 0x68: push16(c, fetch16(&x)); break;
    case 0x6A: push16(c, (uint16_t)(int16_t)(int8_t)fetch8(&x)); break;
    case 0x69:                                      /* IMUL r16, r/m16, imm16 */
    case 0x6B: {                                    /* IMUL r16, r/m16, imm8 */
        int32_t a, b, r;

        decode_modrm(&x);
        a = (int32_t)(int16_t)rm_read(&x, 1);
        b = op == 0x69 ? (int32_t)(int16_t)fetch16(&x) : (int32_t)(int8_t)fetch8(&x);
        r = a * b;
        c->r[x.reg] = (uint16_t)r;
        set_flag(c, SC3_FLAG_CF | SC3_FLAG_OF, r != (int32_t)(int16_t)r);
        flags_szp(c, (uint32_t)r, 1);
        break;
    }
    case 0x6C: case 0x6D: case 0x6E: case 0x6F:
    case 0xA4: case 0xA5: case 0xA6: case 0xA7:
    case 0xAA: case 0xAB: case 0xAC: case 0xAD: case 0xAE: case 0xAF:
        string_op(&x, op);
        break;
    case 0x80:
    case 0x81:
    case 0x82:
    case 0x83: {                                    /* group 1: ALU r/m, imm */
        uint32_t imm, r;

        w = op != 0x80 && op != 0x82;
        decode_modrm(&x);
        if (op == 0x81)
            imm = fetch16(&x);
        else if (op == 0x83)
            imm = (uint16_t)(int16_t)(int8_t)fetch8(&x);
        else
            imm = fetch8(&x);
        r = alu(c, x.reg, rm_read(&x, w), imm, w);
        if (x.reg != 7)
            rm_write(&x, w, r);
        break;
    }
    case 0x84:
    case 0x85:                                      /* TEST r/m, r */
        decode_modrm(&x);
        alu(c, 4, rm_read(&x, w), reg_read(&x, w), w);
        break;
    case 0x86:
    case 0x87: {                                    /* XCHG r/m, r */
        uint32_t a, b;

        decode_modrm(&x);
        a = rm_read(&x, w);
        b = reg_read(&x, w);
        rm_write(&x, w, b);
        reg_write(&x, w, a);
        break;
    }
    case 0x88: case 0x89:                           /* MOV r/m, r */
        decode_modrm(&x);
        rm_write(&x, w, reg_read(&x, w));
        break;
    case 0x8A: case 0x8B:                           /* MOV r, r/m */
        decode_modrm(&x);
        reg_write(&x, w, rm_read(&x, w));
        break;
    case 0x8C:                                      /* MOV r/m16, sreg */
        decode_modrm(&x);
        if (x.reg > 3) {
            fail(&x, "MOV from FS/GS");
            break;
        }
        rm_write(&x, 1, c->seg[x.reg]);
        break;
    case 0x8D:                                      /* LEA */
        decode_modrm(&x);
        if (x.mod == 3) {
            fail(&x, "LEA with a register");
            break;
        }
        c->r[x.reg] = x.ea_off;
        break;
    case 0x8E:                                      /* MOV sreg, r/m16 */
        decode_modrm(&x);
        if (x.reg > 3 || x.reg == SC3_CS) {
            fail(&x, "MOV to CS/FS/GS");
            break;
        }
        c->seg[x.reg] = (uint16_t)rm_read(&x, 1);
        break;
    case 0x8F: {                                    /* POP r/m16 */
        uint16_t v = pop16(c);

        decode_modrm(&x);
        rm_write(&x, 1, v);
        break;
    }
    case 0x90: break;                               /* NOP */
    case 0x98:                                      /* CBW */
        c->r[SC3_AX] = (uint16_t)(int16_t)(int8_t)reg8(c, 0);
        break;
    case 0x99:                                      /* CWD */
        c->r[SC3_DX] = (c->r[SC3_AX] & 0x8000u) ? 0xFFFFu : 0u;
        break;
    case 0x9A: {                                    /* CALL far ptr16:16 */
        uint16_t off = fetch16(&x);
        uint16_t seg = fetch16(&x);

        push16(c, c->seg[SC3_CS]);
        push16(c, c->ip);
        c->seg[SC3_CS] = seg;
        c->ip = off;
        break;
    }
    case 0x9B: break;                               /* WAIT */
    case 0x9C: push16(c, (uint16_t)((c->flags & FL_MASK) | 0x0002u)); break;
    case 0x9D: c->flags = (uint16_t)((pop16(c) & FL_MASK) | 0x0002u); break;
    case 0x9E:                                      /* SAHF */
        c->flags = (uint16_t)((c->flags & 0xFF00u) | ((reg8(c, 4) & 0xD5u) | 0x02u));
        break;
    case 0x9F:                                      /* LAHF */
        set_reg8(c, 4, (uint8_t)((c->flags & 0xD5u) | 0x02u));
        break;
    case 0xA0: case 0xA1: {                         /* MOV AL/AX, moffs */
        uint16_t off = fetch16(&x);
        int seg = x.seg_ovr >= 0 ? x.seg_ovr : SC3_DS;

        if (w)
            c->r[SC3_AX] = rd16(c, seg, off);
        else
            set_reg8(c, 0, rd8(c, seg, off));
        break;
    }
    case 0xA2: case 0xA3: {                         /* MOV moffs, AL/AX */
        uint16_t off = fetch16(&x);
        int seg = x.seg_ovr >= 0 ? x.seg_ovr : SC3_DS;

        if (w)
            wr16(c, seg, off, c->r[SC3_AX]);
        else
            wr8(c, seg, off, reg8(c, 0));
        break;
    }
    case 0xA8: alu(c, 4, reg8(c, 0), fetch8(&x), 0); break;
    case 0xA9: alu(c, 4, c->r[SC3_AX], fetch16(&x), 1); break;
    case 0xC0: case 0xC1:                           /* shift r/m, imm8 */
    case 0xD0: case 0xD1:                           /* shift r/m, 1 */
    case 0xD2: case 0xD3: {                         /* shift r/m, CL */
        unsigned count;

        decode_modrm(&x);
        if (op <= 0xC1)
            count = fetch8(&x);
        else if (op <= 0xD1)
            count = 1;
        else
            count = reg8(c, 1);
        rm_write(&x, w, shift(c, x.reg, rm_read(&x, w), count, w));
        break;
    }
    case 0xC2: {                                    /* RET imm16 */
        uint16_t n = fetch16(&x);

        c->ip = pop16(c);
        c->r[SC3_SP] = (uint16_t)(c->r[SC3_SP] + n);
        break;
    }
    case 0xC3: c->ip = pop16(c); break;
    case 0xC4:                                      /* LES */
    case 0xC5:                                      /* LDS */
        decode_modrm(&x);
        if (x.mod == 3) {
            fail(&x, "LES/LDS with a register");
            break;
        }
        c->r[x.reg] = rd16(c, x.ea_seg, x.ea_off);
        c->seg[op == 0xC4 ? SC3_ES : SC3_DS] = rd16(c, x.ea_seg, (uint16_t)(x.ea_off + 2u));
        break;
    case 0xC6: case 0xC7:                           /* MOV r/m, imm */
        decode_modrm(&x);
        rm_write(&x, w, w ? fetch16(&x) : fetch8(&x));
        break;
    case 0xC8: {                                    /* ENTER imm16, imm8 */
        uint16_t size = fetch16(&x);
        uint8_t level = (uint8_t)(fetch8(&x) & 0x1Fu);
        uint16_t frame;

        push16(c, c->r[SC3_BP]);
        frame = c->r[SC3_SP];
        if (level > 0) {
            uint8_t i;

            for (i = 1; i < level; i++) {
                c->r[SC3_BP] = (uint16_t)(c->r[SC3_BP] - 2u);
                push16(c, rd16(c, SC3_SS, c->r[SC3_BP]));
            }
            push16(c, frame);
        }
        c->r[SC3_BP] = frame;
        c->r[SC3_SP] = (uint16_t)(c->r[SC3_SP] - size);
        break;
    }
    case 0xC9:                                      /* LEAVE */
        c->r[SC3_SP] = c->r[SC3_BP];
        c->r[SC3_BP] = pop16(c);
        break;
    case 0xCA: case 0xCB: {                         /* RETF [imm16] */
        uint16_t n = op == 0xCA ? fetch16(&x) : 0;

        c->ip = pop16(c);
        c->seg[SC3_CS] = pop16(c);
        c->r[SC3_SP] = (uint16_t)(c->r[SC3_SP] + n);
        break;
    }
    case 0xCC: do_int(&x, 3); break;
    case 0xCD: do_int(&x, fetch8(&x)); break;
    case 0xCE:
        if (c->flags & SC3_FLAG_OF)
            do_int(&x, 4);
        break;
    case 0xCF:                                      /* IRET */
        c->ip = pop16(c);
        c->seg[SC3_CS] = pop16(c);
        c->flags = (uint16_t)((pop16(c) & FL_MASK) | 0x0002u);
        break;
    case 0xD4: {                                    /* AAM imm8 */
        uint8_t base = fetch8(&x);
        uint8_t al = reg8(c, 0);

        if (base == 0) {
            fail(&x, "AAM by zero");
            break;
        }
        c->r[SC3_AX] = (uint16_t)(((al / base) << 8) | (al % base));
        flags_szp(c, c->r[SC3_AX], 0);
        break;
    }
    case 0xD5: {                                    /* AAD imm8 */
        uint8_t base = fetch8(&x);
        uint8_t al = (uint8_t)(reg8(c, 0) + reg8(c, 4) * base);

        c->r[SC3_AX] = al;
        flags_szp(c, al, 0);
        break;
    }
    case 0xD6:                                      /* SALC */
        set_reg8(c, 0, (c->flags & SC3_FLAG_CF) ? 0xFFu : 0x00u);
        break;
    case 0xD7: {                                    /* XLAT */
        int seg = x.seg_ovr >= 0 ? x.seg_ovr : SC3_DS;

        set_reg8(c, 0, rd8(c, seg, (uint16_t)(c->r[SC3_BX] + reg8(c, 0))));
        break;
    }
    case 0xE0: case 0xE1: case 0xE2: {              /* LOOPNZ, LOOPZ, LOOP */
        int8_t d = (int8_t)fetch8(&x);
        int zf = (c->flags & SC3_FLAG_ZF) != 0;
        int take;

        c->r[SC3_CX] = (uint16_t)(c->r[SC3_CX] - 1u);
        take = c->r[SC3_CX] != 0;
        if (op == 0xE0)
            take = take && !zf;
        else if (op == 0xE1)
            take = take && zf;
        if (take)
            c->ip = (uint16_t)(c->ip + (uint16_t)(int16_t)d);
        break;
    }
    case 0xE3: {                                    /* JCXZ */
        int8_t d = (int8_t)fetch8(&x);

        if (c->r[SC3_CX] == 0)
            c->ip = (uint16_t)(c->ip + (uint16_t)(int16_t)d);
        break;
    }
    case 0xE4: case 0xE5: do_in(c, fetch8(&x), w); break;
    case 0xE6: case 0xE7: do_out(c, fetch8(&x), w); break;
    case 0xE8: {                                    /* CALL rel16 */
        uint16_t d = fetch16(&x);

        push16(c, c->ip);
        c->ip = (uint16_t)(c->ip + d);
        break;
    }
    case 0xE9: {                                    /* JMP rel16 */
        uint16_t d = fetch16(&x);

        c->ip = (uint16_t)(c->ip + d);
        break;
    }
    case 0xEA: {                                    /* JMP far ptr16:16 */
        uint16_t off = fetch16(&x);

        c->seg[SC3_CS] = fetch16(&x);
        c->ip = off;
        break;
    }
    case 0xEB: {                                    /* JMP short */
        int8_t d = (int8_t)fetch8(&x);

        c->ip = (uint16_t)(c->ip + (uint16_t)(int16_t)d);
        break;
    }
    case 0xEC: case 0xED: do_in(c, c->r[SC3_DX], w); break;
    case 0xEE: case 0xEF: do_out(c, c->r[SC3_DX], w); break;
    case 0xF4: c->halted = 1; break;                /* HLT: the end of a run */
    case 0xF5: c->flags = (uint16_t)(c->flags ^ SC3_FLAG_CF); break;
    case 0xF6: case 0xF7: group3(&x, w); break;
    case 0xF8: set_flag(c, SC3_FLAG_CF, 0); break;
    case 0xF9: set_flag(c, SC3_FLAG_CF, 1); break;
    case 0xFA: set_flag(c, SC3_FLAG_IF, 0); break;
    case 0xFB: set_flag(c, SC3_FLAG_IF, 1); break;
    case 0xFC: set_flag(c, SC3_FLAG_DF, 0); break;
    case 0xFD: set_flag(c, SC3_FLAG_DF, 1); break;
    case 0xFE:                                      /* group 4: INC/DEC r/m8 */
        decode_modrm(&x);
        if (x.reg > 1) {
            fail(&x, "FE /2..7");
            break;
        }
        rm_write(&x, 0, incdec(c, rm_read(&x, 0), x.reg, 0));
        break;
    case 0xFF: group5(&x); break;
    default:
        fail(&x, "unknown opcode");
        break;
    }

done:
    if (x.fail)
        c->ip = x.ip0;                              /* stay on the culprit */
}

void sc3_x86rm_init(sc3_x86rm *cpu, uint8_t *mem)
{
    memset(cpu, 0, sizeof(*cpu));
    cpu->mem = mem;
    cpu->flags = 0x0002u;
}

int sc3_x86rm_run(sc3_x86rm *cpu, uint32_t max_steps)
{
    uint32_t n;

    cpu->error[0] = '\0';
    cpu->halted = 0;
    if (cpu->mem == NULL) {
        snprintf(cpu->error, sizeof(cpu->error), "no memory");
        return -1;
    }
    for (n = 0; n < max_steps; n++) {
        step(cpu);
        cpu->steps++;
        if (cpu->error[0] != '\0')
            return -1;
        if (cpu->halted)
            return 0;
    }
    snprintf(cpu->error, sizeof(cpu->error), "no HLT after %u instructions (at %04X:%04X)",
             (unsigned)max_steps, cpu->seg[SC3_CS], cpu->ip);
    return -1;
}
