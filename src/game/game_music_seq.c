/* The AIL 3 XMIDI sequencer of SC3.EXE: see game_music_seq.h for the map of
 * addresses.  Every function below names the one it translates; the comments
 * mark what the original does that a reader might take for a mistake (it is
 * kept, because the driver hears exactly that).
 *
 * The one deliberate difference is safety: the original trusts its data (an
 * event past the end of the sequence is read from whatever memory follows; an
 * unknown status byte loops for ever).  Here every read is bounded - a byte
 * past the end reads as 0, an interval - and a status the original cannot
 * advance over ends the sequence with an error instead of hanging.  GM.XMI
 * never reaches either case.
 */
#include "game_music_seq.h"

#include <stdio.h>
#include <string.h>

#define MSG_BUF_SIZE 0x200              /* DST+0x100: the 0x502 message buffer */

/* --- the sequence data, read with bounds ------------------------------------ */

static uint8_t sbyte(const mss_seq *s, uint32_t off)
{
    return off < s->size ? s->data[off] : 0;
}

static uint32_t be32(const mss_seq *s, uint32_t off)
{
    return ((uint32_t)sbyte(s, off) << 24) | ((uint32_t)sbyte(s, off + 1u) << 16)
           | ((uint32_t)sbyte(s, off + 2u) << 8) | sbyte(s, off + 3u);
}

static int tag_at(const mss_seq *s, uint32_t off, const char *tag)
{
    return off + 4u <= s->size && memcmp(s->data + off, tag, 4) == 0;
}

/* 0x81410: a variable-length number, at most four bytes. */
static uint32_t read_vlq(const mss_seq *s, uint32_t *ptr)
{
    uint32_t v = 0;
    int i;

    for (i = 0; i < 4; i++) {
        uint8_t b = sbyte(s, (*ptr)++);

        v = (v << 7) | (b & 0x7Fu);
        if (!(b & 0x80u))
            break;
    }
    return v;
}

/* --- the driver buffer ------------------------------------------------------ */

static uint8_t *msg_buf(mss_mdi *m)
{
    return m->drv->mem + ((m->dst + 0x100u) % (SC3_X86RM_MEM_SIZE - MSG_BUF_SIZE));
}

/* 0x811E0: hand what is buffered to the driver, CX = the number of messages
 * (the driver's 0x502 loop at 0x395A counts messages, not bytes). */
static void flush_buffer(mss_mdi *m)
{
    uint16_t in[6] = { 0, 0, 0, 0, 0, 0 };

    if (m->message_count > 0) {
        in[2] = (uint16_t)m->message_count;
        mdi_call(m->drv, 0x502, in, NULL);
        m->message_count = 0;
        m->offset = 0;
    }
}

/* 0x81230: one channel message into the buffer. */
static void buffer_message(mss_mdi *m, uint32_t status, uint32_t d1, uint32_t d2)
{
    uint8_t *buf;
    uint8_t hi = (uint8_t)(status & 0xF0u);
    int len;

    if (hi == 0x80 || hi == 0x90 || hi == 0xA0 || hi == 0xB0 || hi == 0xE0)
        len = 3;
    else if (hi == 0xC0 || hi == 0xD0)
        len = 2;
    else
        len = 0;
    if (len + m->offset > MSG_BUF_SIZE && m->message_count > 0)
        flush_buffer(m);
    buf = msg_buf(m);
    buf[m->offset++] = (uint8_t)status;
    buf[m->offset++] = (uint8_t)d1;
    if (len == 3)
        buf[m->offset++] = (uint8_t)d2;
    m->message_count++;
}

/* --- the controller log ------------------------------------------------------ */

/* 0x81740: remember the channel's state, by controller. */
static void log_controller(mss_seq *s, uint32_t status, uint32_t d1, uint32_t d2)
{
    uint32_t ch = status & 0x0Fu;
    uint32_t hi = status & 0xF0u;
    int idx = -1;

    if (hi == 0xC0) {
        s->log[MSS_LOG_PROGRAM + ch] = (int32_t)(d1 & 0xFFu);
        return;
    }
    if (hi == 0xE0) {
        s->log[MSS_LOG_PITCH_L + ch] = (int32_t)(d1 & 0xFFu);
        s->log[MSS_LOG_PITCH_H + ch] = (int32_t)(d2 & 0xFFu);
        return;
    }
    if (hi != 0xB0)
        return;
    switch (d1) {
    case 0x01: idx = MSS_LOG_MOD; break;
    case 0x06: idx = MSS_LOG_BEND; break;
    case 0x07: idx = MSS_LOG_VOL; break;
    case 0x0A: idx = MSS_LOG_PAN; break;
    case 0x0B: idx = MSS_LOG_EXP; break;
    case 0x40: idx = MSS_LOG_SUS; break;
    case 0x5B: idx = MSS_LOG_REVERB; break;
    case 0x5D: idx = MSS_LOG_CHORUS; break;
    case 0x6B: idx = MSS_LOG_MUTE; break;
    case 0x6E: idx = MSS_LOG_LOCK; break;
    case 0x6F: idx = MSS_LOG_PROTECT; break;
    case 0x70: idx = MSS_LOG_VPROTECT; break;
    case 0x72: idx = MSS_LOG_BANK; break;
    case 0x73: idx = MSS_LOG_INDIRECT; break;
    case 0x77: idx = MSS_LOG_CALLBACK; break;
    default: return;
    }
    s->log[idx + (int)ch] = (int32_t)(d2 & 0xFFu);
}

static void xmi_message(mss_seq *s, uint32_t status, uint32_t d1, int32_t d2, int history);

/* 0x81DA0: a note-off for every note in the queue, then the buffer goes out
 * (AIL_delay(3) after it when notes sounded and this is not the interrupt -
 * a wait the port does not need: nothing else runs meanwhile). */
static void flush_notes(mss_seq *s)
{
    int i;

    for (i = 0; i < 32; i++)
        if (s->note_chan[i] != -1) {
            xmi_message(s, (uint32_t)s->note_chan[i] | 0x80u, (uint32_t)s->note_num[i], 0, 0);
            s->note_chan[i] = -1;
        }
    s->note_count = 0;
    flush_buffer(s->driver);
}

/* 0x81E70: the note-offs of one channel.  The original does not lower
 * note_count here. */
static void flush_channel_notes(mss_seq *s, int32_t ch)
{
    int i;

    for (i = 0; i < 32; i++)
        if (s->note_chan[i] == ch) {
            xmi_message(s, (uint32_t)s->note_chan[i] | 0x80u, (uint32_t)s->note_num[i], 0, 0);
            s->note_chan[i] = -1;
        }
    flush_buffer(s->driver);
}

/* 0x81F20: replay the logged state of a channel. */
static void restore_channel(mss_seq *s, uint32_t ch)
{
    static const struct { int idx; uint8_t cc; } ctl[] = {
        { MSS_LOG_MUTE, 0x6B }, { MSS_LOG_PROTECT, 0x6F }, { MSS_LOG_VPROTECT, 0x70 },
        { MSS_LOG_MOD, 0x01 }, { MSS_LOG_VOL, 0x07 }, { MSS_LOG_PAN, 0x0A },
        { MSS_LOG_EXP, 0x0B }, { MSS_LOG_SUS, 0x40 }, { MSS_LOG_REVERB, 0x5B },
        { MSS_LOG_CHORUS, 0x5D }, { MSS_LOG_BEND, 0x06 }
    };
    size_t i;

    if (s->log[MSS_LOG_BANK + ch] != -1)
        xmi_message(s, ch | 0xB0u, 0x72, s->log[MSS_LOG_BANK + ch], 0);
    if (s->log[MSS_LOG_PROGRAM + ch] != -1)
        xmi_message(s, ch | 0xC0u, (uint32_t)s->log[MSS_LOG_PROGRAM + ch], 0, 0);
    if (s->log[MSS_LOG_PITCH_H + ch] != -1)
        xmi_message(s, ch | 0xE0u, (uint32_t)s->log[MSS_LOG_PITCH_L + ch],
                    s->log[MSS_LOG_PITCH_H + ch], 0);
    for (i = 0; i < SC3_ARRAY_LEN(ctl); i++)
        if (s->log[ctl[i].idx + (int)ch] != -1)
            xmi_message(s, ch | 0xB0u, ctl[i].cc, s->log[ctl[i].idx + (int)ch], 0);
}

/* 0x82160: a sequence's state from the start. */
static void reset_sequence(mss_seq *s)
{
    int i;

    for (i = 0; i < 16; i++)
        s->chan_map[i] = i;
    for (i = 0; i < MSS_LOG_SIZE; i++)
        s->log[i] = -1;
    for (i = 0; i < 4; i++)
        s->for_count[i] = -1;
    for (i = 0; i < 32; i++)
        s->note_chan[i] = -1;
    s->note_count = 0;
    s->interval_count = 0;
    s->beat_count = 0;
    s->measure_count = -1;
    s->beat_fraction = 0;
    s->time_fraction = 0;
    s->time_numerator = 4;
    s->time_per_beat = 8000000;
    s->interval_num = 0;
}

/* 0x82240: the channel volumes again (after the volume changed). */
static void resend_volumes(mss_seq *s)
{
    uint32_t ch;

    for (ch = 0; ch < 16; ch++)
        if (s->log[MSS_LOG_VOL + ch] != -1)
            xmi_message(s, ch | 0xB0u, 7, s->log[MSS_LOG_VOL + ch], 0);
}

/* --- channels ------------------------------------------------------------------ */

static void map_channel(mss_seq *s, int seq_ch, int phys_ch);
static void release_channel(mss_mdi *m, int ch1);

/* 0x840D0: AIL_lock_channel.  Physical channels 8..1 (MIDI 9..2), the one with
 * the fewest notes, not locked and not protected - or, failing that, not
 * locked.  Returns the channel + 1, or 0. */
static int lock_channel(mss_mdi *m)
{
    int best = -1;
    int32_t least = 0x7FFFFFFF;
    int ch, n, i;

    m->disable++;
    for (ch = 8; ch > 0; ch--)
        if (ch != 9 && m->lock[ch] != 1 && m->lock[ch] != 2 && m->notes[ch] < least) {
            best = ch;
            least = m->notes[ch];
        }
    if (best == -1)
        for (ch = 8; ch > 0; ch--)
            if (ch != 9 && m->lock[ch] != 1 && m->notes[ch] < least) {
                best = ch;
                least = m->notes[ch];
            }
    if (best == -1) {
        m->disable--;
        return 0;
    }
    buffer_message(m, (uint32_t)best | 0xB0u, 0x40, 0);
    for (n = 0; n < MSS_PREF_SEQUENCES; n++) {
        mss_seq *s = &m->seq[n];

        if (s->status == MSS_SEQ_FREE)
            continue;
        for (i = 0; i < 32; i++)
            if (s->note_chan[i] != -1 && s->chan_map[s->note_chan[i]] == best) {
                xmi_message(s, (uint32_t)s->note_chan[i] | 0x80u, (uint32_t)s->note_num[i], 0, 0);
                s->note_chan[i] = -1;
            }
    }
    m->locker[best] = NULL;
    m->state[best] = m->lock[best];
    m->lock[best] = 1;
    m->owner[best] = m->user[best];
    m->disable--;
    return best + 1;
}

/* 0x84270: AIL_release_channel(driver, channel + 1). */
static void release_channel(mss_mdi *m, int ch1)
{
    int ch = ch1 - 1;
    int n, i;
    mss_seq *owner;

    if (ch < 0 || ch > 15 || m->lock[ch] != 1)
        return;
    m->disable++;
    m->lock[ch] = m->state[ch];
    m->user[ch] = m->owner[ch];
    buffer_message(m, (uint32_t)ch | 0xB0u, 0x40, 0);
    for (n = 0; n < MSS_PREF_SEQUENCES; n++) {
        mss_seq *s = &m->seq[n];

        if (s->status == MSS_SEQ_FREE)
            continue;
        for (i = 0; i < 32; i++)
            if (s->note_chan[i] != -1 && s->chan_map[s->note_chan[i]] == ch) {
                xmi_message(s, (uint32_t)s->note_chan[i] | 0x80u, (uint32_t)s->note_num[i], 0, 0);
                s->note_chan[i] = -1;
            }
    }
    owner = m->owner[ch];
    if (owner != NULL && owner->status != MSS_SEQ_FREE)
        restore_channel(owner, (uint32_t)ch);
    m->disable--;
}

/* 0x843A0: AIL_map_sequence_channel(seq, seq channel + 1, physical + 1). */
static void map_channel(mss_seq *s, int seq_ch, int phys_ch)
{
    mss_mdi *m = s->driver;
    int p = phys_ch - 1;

    if (seq_ch < 1 || seq_ch > 16 || p < 0 || p > 15)
        return;
    s->chan_map[seq_ch - 1] = p;
    if (m->lock[p] == 1 && s != m->locker[p])
        m->locker[p] = s;
}

/* --- 0x81910: one channel message -------------------------------------------------
 * The log first, then AIL's own controllers, then - for what reaches the
 * hardware - the lock, the note count, the mute and the buffer.  `history` is
 * 1 for a message read from the sequence (it may take an indirect value). */
static void xmi_message(mss_seq *s, uint32_t status, uint32_t d1, int32_t d2, int history)
{
    mss_mdi *m = s->driver;
    uint32_t ch = status & 0x0Fu;
    uint32_t hi = status & 0xF0u;
    int32_t phys = s->chan_map[ch] & 0x0F;
    int i;

    if (hi == 0xB0 || hi == 0xC0 || hi == 0xE0)
        log_controller(s, hi | ch, d1, (uint32_t)d2);
    if (hi == 0xB0) {
        if (history && s->log[MSS_LOG_INDIRECT + ch] != -1) {
            d2 = s->log[MSS_LOG_INDIRECT + ch];
            s->log[MSS_LOG_INDIRECT + ch] = -1;
        }
        switch (d1) {
        case 0x06:                              /* data entry: RPN 0 first */
            xmi_message(s, ch | 0xB0u, 0x64, 0, 0);
            xmi_message(s, ch | 0xB0u, 0x65, 0, 0);
            xmi_message(s, ch | 0xB0u, 0x26, 0, 0);
            break;
        case 0x07:                              /* the sequence and master volumes */
            d2 = (int32_t)((int64_t)s->volume * d2 * m->master_volume / 0x3F01);
            if (d2 > 0x7F)
                d2 = 0x7F;
            if (d2 < 0)
                d2 = 0;
            break;
        case 0x6C:                              /* 108: callback prefix (none registered) */
            break;
        case 0x6D:                              /* 109: sequence branch */
            mss_branch_index(s, (unsigned)d2);
            return;
        case 0x6E: {                            /* 110: channel lock */
            int32_t *lk = &m->lock[phys];

            if (d2 >= 0x40) {
                int got;

                if (*lk == 1)
                    return;
                got = lock_channel(m);
                if (got == 0)
                    return;
                map_channel(s, (int)ch + 1, got);
                m->locker[got - 1] = s;
            } else {
                if (*lk != 1)
                    return;
                flush_channel_notes(s, (int32_t)ch);
                release_channel(m, phys + 1);
                map_channel(s, (int)ch + 1, (int)ch + 1);
            }
            return;
        }
        case 0x6F:                              /* 111: channel protect */
            if (m->lock[phys] == 1)
                return;
            m->lock[phys] = d2 < 0x40 ? 0 : 2;
            return;
        case 0x73:                              /* 115: indirect controller prefix */
            /* the original reads ICA[d2]; with no ICA registered (SC3 never
             * registers one) that is a read of low memory - the port reads 0 */
            s->log[MSS_LOG_INDIRECT + ch] = s->ica != NULL ? (int32_t)s->ica[d2 & 0x7F] : 0;
            break;
        case 0x74:                              /* 116: FOR loop */
            for (i = 0; i < 4; i++)
                if (s->for_count[i] == -1)
                    break;
            if (i == 4)
                return;
            s->for_count[i] = d2;
            s->for_ptr[i] = s->evnt_ptr;
            return;
        case 0x75:                              /* 117: NEXT / BREAK */
            if (d2 < 0x40)
                return;
            for (i = 3; i >= 0; i--)
                if (s->for_count[i] != -1)
                    break;
            if (i == -1)
                return;
            if (s->for_count[i] == 0) {
                s->evnt_ptr = s->for_ptr[i];
            } else if (--s->for_count[i] != 0) {
                s->evnt_ptr = s->for_ptr[i];
            } else {
                s->for_count[i] = -1;
            }
            return;
        case 0x76:                              /* 118: clear the beat/bar count */
            s->beat_count = 0;
            s->beat_fraction = 0;
            s->measure_count = 0;
            s->beat_fraction -= s->time_fraction;
            return;
        case 0x77:                              /* 119: the trigger callback */
            if (s->trigger_on && m->on_trigger != NULL)
                m->on_trigger(m->user_data, s, (int)ch, d2);
            return;
        default:
            break;
        }
    }

    if (m->lock[phys] == 1 && s != m->locker[phys])
        return;
    if (hi == 0x90)
        m->notes[phys]++;
    else if (hi == 0x80)
        m->notes[phys]--;
    m->user[phys] = s;
    if (hi == 0x90 && s->log[MSS_LOG_MUTE + ch] >= 0x40)
        return;
    buffer_message(m, hi | (uint32_t)phys, d1, (uint32_t)d2);
}

/* --- the service: 0x82280 --------------------------------------------------------- */

/* One sequence's turn.  Returns 0, or -1 when the note queue overflowed (the
 * original then leaves the whole service at once, buffer unsent). */
static int service_sequence(mss_mdi *m, mss_seq *s)
{
    int done = 0;                               /* dat_117ea8: the sequence ended */
    int i;

    s->interval_num++;
    s->tempo_error += s->tempo_percent;
    while (s->tempo_error >= 100) {
        s->tempo_error -= 100;
        if (s->note_count > 0)
            for (i = 0; i < 32; i++)
                if (s->note_chan[i] != -1 && --s->note_time[i] < 1) {
                    xmi_message(s, (uint32_t)s->note_chan[i] | 0x80u, (uint32_t)s->note_num[i],
                                0, 0);
                    s->note_chan[i] = -1;
                    if (--s->note_count == 0)
                        break;
                }
        if (--s->interval_count < 1) {
            for (;;) {
                uint32_t p = s->evnt_ptr;
                uint8_t st = sbyte(s, p);

                if (st < 0x80 || done)
                    break;
                if (st == 0xF0 || st == 0xF7) {     /* sysex: one message of its own */
                    uint32_t q = p + 1u;
                    uint32_t len = read_vlq(s, &q);
                    uint32_t n = len + (q - p);
                    uint32_t k, c;

                    flush_buffer(m);
                    c = n > MSG_BUF_SIZE ? MSG_BUF_SIZE : n;
                    for (k = 0; k < c; k++)
                        msg_buf(m)[k] = sbyte(s, p + k);
                    m->message_count++;
                    flush_buffer(m);
                    s->evnt_ptr = p + n;
                } else if (st == 0xFF) {            /* meta */
                    uint32_t type = sbyte(s, p + 1u);
                    uint32_t len;
                    uint32_t q = p + 2u;

                    s->evnt_ptr = q;
                    len = read_vlq(s, &s->evnt_ptr);
                    q = s->evnt_ptr;
                    if (type == 0x2F) {             /* the end: loop or stop */
                        done = 1;
                        if (s->loop_count == 0 || --s->loop_count != 0) {
                            s->beat_count = 0;
                            s->measure_count = -1;
                            s->beat_fraction = 0;
                            s->evnt_ptr = (uint32_t)s->evnt + 8u;
                        } else {
                            mss_stop_sequence(s);
                            s->status = MSS_SEQ_DONE;
                            if (m->on_eos != NULL)
                                m->on_eos(m->user_data, s);
                        }
                    } else if (type == 0x51) {      /* tempo: us per quarter * 16 */
                        int32_t us = (int32_t)(((uint32_t)sbyte(s, q) << 16)
                                               | ((uint32_t)sbyte(s, q + 1u) << 8)
                                               | sbyte(s, q + 2u));

                        s->time_per_beat = us * 16;
                    } else if (type == 0x58) {      /* time signature */
                        int32_t k = (int32_t)sbyte(s, q + 1u) - 2;
                        int32_t base = 16000000 / MSS_PREF_SERVICE_RATE;

                        s->time_numerator = sbyte(s, q);
                        s->time_fraction = k < 0 ? base >> ((-k) & 31) : base << (k & 31);
                        s->beat_fraction = 0;
                        s->beat_count = 0;
                        s->measure_count++;
                        s->beat_fraction -= s->time_fraction;
                    }
                    s->evnt_ptr += len;
                } else {                            /* a channel message */
                    uint8_t hi = (uint8_t)(st & 0xF0u);
                    uint32_t ch = st & 0x0Fu;

                    xmi_message(s, st, sbyte(s, p + 1u), (int32_t)sbyte(s, p + 2u), 1);
                    if (hi == 0x90) {
                        for (i = 0; i < 32; i++)
                            if (s->note_chan[i] == -1)
                                break;
                        if (i == 32) {
                            snprintf(m->error, sizeof(m->error), "Internal note queue overflow");
                            mss_stop_sequence(s);
                            m->in_service = 0;
                            s->status = MSS_SEQ_DONE;
                            return -1;
                        }
                        s->note_count++;
                        s->note_chan[i] = (int32_t)ch;
                        s->note_num[i] = sbyte(s, s->evnt_ptr + 1u);
                        s->evnt_ptr += 3u;
                        s->note_time[i] = (int32_t)read_vlq(s, &s->evnt_ptr);
                    } else {
                        uint32_t adv = 0;

                        hi = (uint8_t)(sbyte(s, s->evnt_ptr) & 0xF0u);
                        if (hi == 0x80 || hi == 0x90 || hi == 0xA0 || hi == 0xB0 || hi == 0xE0)
                            adv = 3;
                        else if (hi == 0xC0 || hi == 0xD0)
                            adv = 2;
                        if (adv == 0) {
                            /* F1..F6, F8..FE: the original never moves past it */
                            snprintf(m->error, sizeof(m->error),
                                     "status %02X the sequencer cannot step over", st);
                            s->status = MSS_SEQ_DONE;
                            return 0;
                        }
                        s->evnt_ptr += adv;
                    }
                }
                if (s->evnt_ptr >= s->size + 0x10000u)  /* runaway: stop it */
                    s->evnt_ptr = s->size;
            }
            if (!done)
                s->interval_count = sbyte(s, s->evnt_ptr++);
        }
        if (!done) {                                /* the beat and the bar */
            s->beat_fraction += s->time_fraction;
            if (s->beat_fraction >= s->time_per_beat) {
                s->beat_fraction -= s->time_per_beat;
                if (++s->beat_count >= s->time_numerator) {
                    s->beat_count = 0;
                    s->measure_count++;
                }
                /* the beat callback (AIL_register_beat_callback) - none in SC3 */
            }
        }
    }
    if (done)
        return 0;
    if (s->volume != s->volume_target) {            /* the volume ramp */
        s->volume_accum += m->interval_time;
        while (s->volume_accum >= s->volume_period) {
            s->volume_accum -= s->volume_period;
            if (s->volume_target > s->volume)
                s->volume++;
            else
                s->volume--;
            if (s->volume == s->volume_target)
                break;
        }
        /* every eighth service only: a ramp that ends between two of them
         * leaves the channels one step short of the target (the original) */
        if ((s->interval_num & 7) == 0)
            resend_volumes(s);
    }
    if (s->tempo_percent != s->tempo_target) {      /* the tempo ramp */
        s->tempo_accum += m->interval_time;
        while (s->tempo_accum >= s->tempo_period) {
            s->tempo_accum -= s->tempo_period;
            if (s->tempo_target > s->tempo_percent)
                s->tempo_percent++;
            else
                s->tempo_percent--;
            if (s->tempo_percent == s->tempo_target)
                break;
        }
    }
    return 0;
}

void mss_mdi_service(mss_mdi *m)
{
    int n;

    if (m->disable != 0 || m->in_service)
        return;
    m->in_service = 1;
    m->in_isr = 1;
    for (n = 0; n < MSS_PREF_SEQUENCES; n++) {
        mss_seq *s = &m->seq[n];

        if (s->status != MSS_SEQ_PLAYING)
            continue;
        if (service_sequence(m, s) != 0) {
            m->in_isr = 0;
            return;
        }
    }
    flush_buffer(m);
    m->in_isr = 0;
    m->in_service = 0;
}

/* --- the API ------------------------------------------------------------------------ */

/* 0x82A30: the I/O parameters into the image (+0x16), filled from the driver's
 * defaults where they are < 1, then 0x304 (detect).  Returns its AX. */
static int try_io(mss_mdi *m, const int16_t io4[4], const int32_t res4[4])
{
    mdi_driver *d = m->drv;
    uint32_t img = (uint32_t)MDI_SEG << 4;
    int16_t s4[4];
    int32_t r4[4];
    uint8_t *p;
    int i;

    memcpy(s4, io4, sizeof(s4));
    memcpy(r4, res4, sizeof(r4));
    if (mdi_peek16(d, img + 0x10) != 0) {
        uint32_t def = mdi_far_to_linear((uint32_t)mdi_peek16(d, img + 0x0C)
                                         | ((uint32_t)mdi_peek16(d, img + 0x0E) << 16));

        for (i = 0; i < 4; i++)
            if (s4[i] < 1)
                s4[i] = (int16_t)mdi_peek16(d, def + 2u * (uint32_t)i);
        for (i = 0; i < 4; i++)
            if (r4[i] < 1)
                r4[i] = (int32_t)((uint32_t)mdi_peek16(d, def + 8u + 4u * (uint32_t)i)
                                  | ((uint32_t)mdi_peek16(d, def + 10u + 4u * (uint32_t)i) << 16));
    }
    p = mdi_image(d, 0x16);
    for (i = 0; i < 4; i++) {
        p[2 * i] = (uint8_t)s4[i];
        p[2 * i + 1] = (uint8_t)((uint16_t)s4[i] >> 8);
    }
    for (i = 0; i < 4; i++) {
        p[8 + 4 * i] = (uint8_t)r4[i];
        p[9 + 4 * i] = (uint8_t)((uint32_t)r4[i] >> 8);
        p[10 + 4 * i] = (uint8_t)((uint32_t)r4[i] >> 16);
        p[11 + 4 * i] = (uint8_t)((uint32_t)r4[i] >> 24);
    }
    d->io = (uint16_t)s4[0];
    return mdi_call(d, 0x304, NULL, NULL);
}

/* 0x82B60, from message 0x301 on (AIL_install_driver ran 0x300 in mdi_open). */
int mss_mdi_install(mss_mdi *m, mdi_driver *d)
{
    static const char prefix[] = "SAMPLE";      /* AIL_set_GTL_filename_prefix: init_audio's */
    uint16_t out[6];
    uint32_t sfx, gtl;
    int16_t io4[4];
    int32_t res4[4] = { -1, -1, -1, -1 };
    int found = 0;
    int i, ch;

    memset(m, 0, sizeof(*m));
    m->drv = d;
    mdi_call(d, 0x301, NULL, out);
    m->ddt = ((uint32_t)out[3] << 4) + out[0];
    m->dst = ((uint32_t)out[2] << 4) + out[1];
    /* DDT+0: the name of an environment variable the driver wants in DST+0.
     * There is no DOS environment here (and none of the FM drivers names one). */
    /* DDT+4: the timbre file's suffix -> DST+0x80 = "SAMPLE" + suffix */
    sfx = mdi_far_to_linear((uint32_t)mdi_peek16(d, m->ddt + 4u)
                            | ((uint32_t)mdi_peek16(d, m->ddt + 6u) << 16));
    gtl = m->dst + 0x80u;
    if (sfx == 0 || d->mem[sfx] == 0) {
        d->mem[gtl] = 0;
    } else {
        size_t n = strlen(prefix);

        memcpy(d->mem + gtl, prefix, n);
        for (i = 0; i < 0x70 && d->mem[sfx + (uint32_t)i] != 0; i++)
            d->mem[gtl + n + (uint32_t)i] = d->mem[sfx + (uint32_t)i];
        d->mem[gtl + n + (uint32_t)i] = 0;
    }
    /* the I/O parameters: MDI.INI's, else (AIL_get_IO_environment: none here)
     * the driver's own list when autodetection is allowed */
    memcpy(io4, d->ini_io, sizeof(io4));
    if (try_io(m, io4, res4) != 0)
        found = 1;
#if MSS_PREF_AUTODETECT == 1
    if (!found) {
        uint32_t img = (uint32_t)MDI_SEG << 4;
        uint32_t list = mdi_far_to_linear((uint32_t)mdi_peek16(d, img + 0x0C)
                                          | ((uint32_t)mdi_peek16(d, img + 0x0E) << 16));
        int count = mdi_peek16(d, img + 0x10);

        for (i = 0; i < count && !found; i++) {
            uint32_t e = list + 0x18u * (uint32_t)i;
            int k;

            for (k = 0; k < 4; k++)
                io4[k] = (int16_t)mdi_peek16(d, e + 2u * (uint32_t)k);
            for (k = 0; k < 4; k++)
                res4[k] = (int32_t)((uint32_t)mdi_peek16(d, e + 8u + 4u * (uint32_t)k)
                                    | ((uint32_t)mdi_peek16(d, e + 10u + 4u * (uint32_t)k) << 16));
            if (try_io(m, io4, res4) != 0)
                found = 1;
        }
    }
#endif
    if (!found || d->failed) {
        snprintf(m->error, sizeof(m->error), "XMIDI sound hardware not found");
        return -1;
    }
    mdi_call(d, 0x305, NULL, NULL);
    mdi_call(d, 0x501, NULL, out);
    if (out[0] == 0 || d->failed) {
        snprintf(m->error, sizeof(m->error), "Could not initialize instrument manager");
        mdi_call(d, 0x306, NULL, NULL);
        return -1;
    }
    for (i = 0; i < MSS_PREF_SEQUENCES; i++) {
        m->seq[i].status = MSS_SEQ_FREE;
        m->seq[i].driver = m;
    }
    m->master_volume = 0x7F;
    m->interval_time = 1000000 / MSS_PREF_SERVICE_RATE;
    /* the controllers every channel starts with, sent raw (not through 0x81910:
     * the volume is the preference itself, not scaled) - one 0x502 per channel */
    for (ch = 0; ch < 16; ch++) {
        uint32_t b = (uint32_t)ch | 0xB0u;

        buffer_message(m, b, 0x72, 0);
        buffer_message(m, (uint32_t)ch | 0xC0u, 0, 0);
        buffer_message(m, (uint32_t)ch | 0xE0u, 0, 0x40);
        buffer_message(m, b, 0x70, 0);
        buffer_message(m, b, 0x01, 0);
        buffer_message(m, b, 0x07, MSS_PREF_DEFAULT_VOLUME);
        buffer_message(m, b, 0x0A, 0x40);
        buffer_message(m, b, 0x0B, 0x7F);
        buffer_message(m, b, 0x40, 0);
        buffer_message(m, b, 0x5B, 0x28);
        buffer_message(m, b, 0x5D, 0);
        buffer_message(m, b, 0x64, 0);
        buffer_message(m, b, 0x65, 0);
        buffer_message(m, b, 0x26, 0);
        buffer_message(m, b, 0x06, MSS_PREF_BEND_RANGE);
        flush_buffer(m);
        /* AIL_delay(3) every fourth channel: wall time only */
    }
    return d->failed ? -1 : 0;
}

/* 0x82B00 and AIL_uninstall_driver: every sequence ended, message 0x306. */
void mss_mdi_uninstall(mss_mdi *m)
{
    int i;

    if (m->drv == NULL)
        return;
    for (i = 0; i < MSS_PREF_SEQUENCES; i++)
        mss_end_sequence(&m->seq[i]);
    flush_buffer(m);
    mdi_call(m->drv, 0x306, NULL, NULL);
    m->drv = NULL;
}

/* 0x83480 */
mss_seq *mss_alloc_sequence(mss_mdi *m)
{
    int i;

    for (i = 0; i < MSS_PREF_SEQUENCES; i++)
        if (m->seq[i].status == MSS_SEQ_FREE)
            break;
    if (i == MSS_PREF_SEQUENCES) {
        snprintf(m->error, sizeof(m->error), "Out of sequence handles");
        return NULL;
    }
    m->seq[i].status = MSS_SEQ_DONE;
    reset_sequence(&m->seq[i]);
    return &m->seq[i];
}

/* 0x83500 */
void mss_release_sequence(mss_seq *s)
{
    if (s == NULL)
        return;
    mss_stop_sequence(s);
    s->status = MSS_SEQ_FREE;
}

/* 0x81480: the n-th FORM XMID of a FORM / CAT, -1 when there is none. */
static int32_t find_xmid(const mss_seq *s, int n)
{
    uint32_t p = 0;
    uint32_t step = 0;
    uint32_t q;

    do {
        p += step;
        if (!tag_at(s, p, "FORM") && !tag_at(s, p, "CAT "))
            return -1;
        step = be32(s, p + 4u) + 8u;
        if (p + step < p || p + step > s->size + 8u)
            return -1;
    } while (!tag_at(s, p + 8u, "XMID"));
    if (tag_at(s, p, "FORM"))
        return n == 0 ? (int32_t)p : -1;
    for (q = p + 12u; q < p + step; q += be32(s, q + 4u) + 8u) {
        if (q + 8u > s->size)
            break;
        if (tag_at(s, q + 8u, "XMID") && --n == -1)
            return (int32_t)q;
    }
    return -1;
}

/* 0x83520: AIL_init_sequence.  Returns 1, 0 (not an XMIDI sequence) or -1
 * (the driver did not take the timbres). */
int mss_init_sequence(mss_seq *s, const uint8_t *data, uint32_t size, int n)
{
    mss_mdi *m;
    int32_t form;
    uint32_t end, q;

    if (s == NULL)
        return 0;
    m = s->driver;
    s->status = MSS_SEQ_DONE;
    s->data = data;
    s->size = size;
    form = find_xmid(s, n);
    if (form < 0) {
        snprintf(m->error, sizeof(m->error), "Invalid XMIDI sequence");
        return 0;
    }
    s->timb = s->rbrn = s->evnt = -1;
    end = (uint32_t)form + be32(s, (uint32_t)form + 4u) + 8u;
    for (q = (uint32_t)form + 12u; q < end && q + 8u <= size; q += be32(s, q + 4u) + 8u) {
        if (tag_at(s, q, "TIMB"))
            s->timb = (int32_t)q;
        if (tag_at(s, q, "RBRN"))
            s->rbrn = (int32_t)q;
        if (tag_at(s, q, "EVNT"))
            s->evnt = (int32_t)q;
    }
    if (s->evnt < 0) {
        snprintf(m->error, sizeof(m->error), "Invalid XMIDI sequence");
        return 0;
    }
    s->ica = NULL;
    s->trigger_on = 0;
    s->loop_count = 1;
    reset_sequence(s);
    s->volume_period = 0;
    s->volume_accum = 0;
    s->tempo_percent = 100;
    s->tempo_target = 100;
    s->tempo_period = 0;
    s->tempo_accum = 0;
    s->tempo_error = 0;
    s->evnt_ptr = (uint32_t)s->evnt + 8u;
    s->volume = MSS_PREF_DEFAULT_VOLUME;
    s->volume_target = MSS_PREF_DEFAULT_VOLUME;
    if (s->timb >= 0) {
        uint8_t blob[0x200];
        uint32_t k;
        uint16_t out[6];

        /* 0x200 bytes from the chunk on - past its end too, as memmove did */
        for (k = 0; k < sizeof(blob); k++)
            blob[k] = sbyte(s, (uint32_t)s->timb + k);
        if ((blob[8] | (blob[9] << 8)) != 0) {
            if (m->in_isr) {
                snprintf(m->error, sizeof(m->error), "No timbres loaded");
                return -1;
            }
            m->disable++;
            flush_buffer(m);
            memcpy(msg_buf(m), blob, sizeof(blob));
            mdi_call(m->drv, 0x503, NULL, out);
            m->disable--;
            if (out[0] == 0) {
                snprintf(m->error, sizeof(m->error),
                         "Driver could not install timbre bank %u, patch %u",
                         (unsigned)(out[1] >> 8), (unsigned)(out[1] & 0xFFu));
                return -1;
            }
        }
    }
    return 1;
}

/* 0x838E0 */
void mss_start_sequence(mss_seq *s)
{
    if (s == NULL || s->status == MSS_SEQ_FREE)
        return;
    mss_stop_sequence(s);
    reset_sequence(s);
    s->status = MSS_SEQ_PLAYING;
    s->evnt_ptr = (uint32_t)s->evnt + 8u;
}

/* 0x83920 */
void mss_stop_sequence(mss_seq *s)
{
    mss_mdi *m;
    int ch;

    if (s == NULL || s->status != MSS_SEQ_PLAYING)
        return;
    m = s->driver;
    s->status = MSS_SEQ_STOPPED;
    flush_notes(s);
    for (ch = 0; ch < 16; ch++) {
        int32_t phys = s->chan_map[ch] & 0x0F;

        if (s->log[MSS_LOG_SUS + ch] >= 0x40)
            buffer_message(m, (uint32_t)phys | 0xB0u, 0x40, 0);
        if (s->log[MSS_LOG_PROTECT + ch] >= 0x40)
            m->lock[phys] = 0;
        if (s->log[MSS_LOG_VPROTECT + ch] >= 0x40)
            buffer_message(m, (uint32_t)phys | 0xB0u, 0x70, 0);
        if (s->log[MSS_LOG_LOCK + ch] >= 0x40)
            release_channel(m, phys + 1);
    }
}

/* 0x83A80 */
void mss_end_sequence(mss_seq *s)
{
    if (s == NULL || s->status == MSS_SEQ_FREE)
        return;
    mss_stop_sequence(s);
    s->status = MSS_SEQ_DONE;
    if (s->driver->on_eos != NULL)
        s->driver->on_eos(s->driver->user_data, s);
}

/* 0x83AB0 */
void mss_set_loop_count(mss_seq *s, int count)
{
    if (s != NULL)
        s->loop_count = count;
}

/* 0x83B30: a ramp of `ms` milliseconds, one step of volume at a time. */
void mss_set_volume(mss_seq *s, int volume, int ms)
{
    mss_mdi *m;
    int32_t diff;

    if (s == NULL)
        return;
    m = s->driver;
    m->disable++;
    s->volume_target = volume;
    if (s->volume == s->volume_target) {
        m->disable--;
        return;
    }
    if (ms == 0) {
        s->volume = s->volume_target;
    } else {
        diff = s->volume - s->volume_target;
        if (diff < 0)
            diff = -diff;
        s->volume_accum = 0;
        s->volume_period = (int32_t)((int64_t)ms * 1000 / diff);
    }
    resend_volumes(s);
    m->disable--;
}

/* 0x83BB0 */
int mss_sequence_status(const mss_seq *s)
{
    return s != NULL ? s->status : 0;
}

/* 0x83C00 */
void mss_set_master_volume(mss_mdi *m, int volume)
{
    int i;

    if (volume == m->master_volume)
        return;
    m->master_volume = volume;
    m->disable++;
    for (i = 0; i < MSS_PREF_SEQUENCES; i++)
        if (m->seq[i].status == MSS_SEQ_PLAYING)
            resend_volumes(&m->seq[i]);
    m->disable--;
}

/* 0x83EC0 */
void mss_sequence_position(mss_seq *s, int32_t *beat, int32_t *measure)
{
    int32_t b, ms, f;
    int i;

    if (s == NULL)
        return;
    s->driver->disable++;
    b = s->beat_count;
    ms = s->measure_count;
    f = s->beat_fraction;
    for (i = 0; i < MSS_PREF_QUANT_ADVANCE; i++) {
        f += s->time_fraction;
        if (f >= s->time_per_beat) {
            b++;
            f -= s->time_per_beat;
            if (b >= s->time_numerator) {
                ms++;
                b = 0;
            }
        }
    }
    if (ms < 0)
        ms = 0;
    if (measure != NULL)
        *measure = ms;
    if (beat != NULL)
        *beat = b;
    s->driver->disable--;
}

/* 0x83F30: jump to an RBRN marker. */
void mss_branch_index(mss_seq *s, unsigned marker)
{
    uint32_t r;
    int count, i;

    if (s == NULL || s->rbrn < 0)
        return;
    r = (uint32_t)s->rbrn;
    count = (int)(int16_t)(sbyte(s, r + 8u) | (sbyte(s, r + 9u) << 8));
    for (i = 0; i < count; i++) {
        uint32_t e = r + 10u + 6u * (uint32_t)i;

        if ((unsigned)(sbyte(s, e) | (sbyte(s, e + 1u) << 8)) == marker) {
            uint32_t off = (uint32_t)sbyte(s, e + 2u) | ((uint32_t)sbyte(s, e + 3u) << 8)
                           | ((uint32_t)sbyte(s, e + 4u) << 16) | ((uint32_t)sbyte(s, e + 5u) << 24);
            int k;

            s->interval_count = 0;
            s->evnt_ptr = (uint32_t)s->evnt + 8u + off;
#if MSS_PREF_LOOP_BRANCHING == 0
            for (k = 0; k < 4; k++)
                s->for_count[k] = -1;
#else
            SC3_UNUSED(k);
#endif
            return;
        }
    }
}

/* 0x83FE0: the port keeps only "is there one" - the callback itself is the
 * engine's (it is delivered on the game's thread, game_music.c). */
int mss_register_trigger(mss_seq *s, int on)
{
    int old;

    if (s == NULL)
        return 0;
    old = s->trigger_on;
    s->trigger_on = on;
    return old;
}
