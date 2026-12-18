/* The `.Q` movies of Legend Entertainment: the container and its frame decoder.
 *
 * `../src/qmovie.c` has the *player* (open, the chunk loop, sync, wait); the
 * decoder itself, `q_frame_decode` at 0x75E60 (2 846 bytes of unrolled FSM), was
 * never rewritten in the reconstruction - it exists twice: as machine code
 * (`sc3analysis/decomp/q_decoder.asm`) and as a verified Python port
 * (`Tools/sc3_formats/q_decode.py`, checked byte for byte against the game's own
 * code running under a Ghidra emulator: 129 frames of 5 files).
 *
 * This file is a port of *that* Python, which is the reason it can be trusted
 * at all: the FSM has 11 "sites" with per-site handler tables, a cell counter
 * packed into one 32-bit register, and an `esi` register that carries a *source
 * address* between commands - the kind of code no one reads from a disassembly
 * in one sitting.
 *
 * The format (sc3analysis/notes/video.md, "Анимации и ролики"): a 26-byte
 * header, then a stream of chunks {u16 op, u16 len_lo, u16 len_hi}:
 *
 *   op 1   the 768-byte palette (once per file)
 *   op 2   a frame (absolute)
 *   op 5   the pattern table (<= 512 bytes; a cell's pattern index points here)
 *   op 8   the movie's RIFF/WAVE header (the soundtrack)
 *   op 9   the *base* frame: decoded, but never shown (the first chunk of every
 *          file) - the frames after it are deltas over it
 *   op 10  a chunk of the soundtrack (4 410 bytes = 100 ms)
 *   op 11  a delta frame
 *   0xFFFF end
 *
 * A frame is drawn as 4x4 cells; `STRIDE` is the game's 640-pixel screen and a
 * cell's four rows are 0x280 bytes apart, so a cell is 4 dwords.
 */
#ifndef SC3_QVIDEO_H
#define SC3_QVIDEO_H

#include "sc3/sc3_types.h"

#define SC3_Q_STRIDE   640      /* the game's screen width (video_init 0x6BDE0) */
#define SC3_Q_MAGIC    0x6839u  /* the u16 a .Q file starts with               */
#define SC3_Q_HEADER   0x1A     /* the header's size; the chunk stream starts there */

/* The 26-byte header, decoded. */
typedef struct sc3_q_header {
    int      width_blocks;      /* +0x04: width in 4x4 blocks   */
    int      height_blocks;     /* +0x06: height in 4x4 blocks  */
    int      frames;            /* +0x0A: the frame count       */
    uint32_t loop_offset;       /* +0x0C: where the loop starts */
    int      fps;               /* +0x10: frames per second     */
    int      flags;             /* +0x12: 0x8000 = the intro's "extended" mode */
} sc3_q_header;

/* Returns 0 on success; -1 when the file is not a .Q movie. */
int sc3_q_parse_header(const uint8_t *data, size_t size, sc3_q_header *out);

typedef struct sc3_q_chunk {
    int      op;
    uint32_t len;
    uint32_t off;               /* the payload's offset in the file buffer */
} sc3_q_chunk;

/* Walks the chunk stream.  `*pos` is the offset of the chunk header; on return
 * it points past the payload.  Returns 0 when the stream has ended, -1 when a
 * chunk runs past the end of the buffer. */
int sc3_q_chunk_next(const uint8_t *data, size_t size, size_t *pos, sc3_q_chunk *out);

/* A surface: `height_blocks * 4` rows of SC3_Q_STRIDE bytes. */
typedef struct sc3_q_surface {
    uint8_t *pixels;
    size_t   size;
} sc3_q_surface;

/* What a decode did, for the tests and for `--qmovie`. */
typedef struct sc3_q_stats {
    uint32_t consumed;          /* bytes of the chunk the decoder read       */
    uint32_t cells;             /* cells painted                             */
    uint32_t hi_pattern;        /* pattern indices >= 128 (the table's tail)  */
    int      out_of_surface;    /* reads/writes the original did past the edge */
    int      steps;
} sc3_q_stats;

#define SC3_Q_STATES 12

typedef struct sc3_q_decoder {
    int      w, h;              /* in 4x4 blocks                             */
    int      n;                 /* w * h cells                               */
    const int32_t *offs;        /* the 256 offsets at 0xDD25C, from the image */
    uint8_t  patterns[512];     /* the `op 5` chunk                          */
    size_t   patterns_len;
    /* the machine's registers */
    uint32_t ctr;
    uint32_t rowstep;
    uint32_t dest;
    uint32_t rowptr;
    uint32_t esi;
    uint32_t ctx_a, ctx_b;
    int      delta;
    const uint8_t *data;
    size_t   data_len;
    int32_t  dp;                /* the read position; can go to -1 (u8 reads 0) */
    const sc3_q_surface *frame;
    const sc3_q_surface *prev;
    sc3_q_stats stats;
} sc3_q_decoder;

/* The ADPCM step table's companion: `q_cell_table_build`'s sibling table of
 * neighbour offsets, 256 int32 at 0xDD25C in the image (`game_movie.c` binds
 * it).  Without it `op 0xFC` (case 4) and the relative copies cannot work. */
void sc3_q_bind_offsets(sc3_q_decoder *d, const int32_t *offs);

/* Prepares a decode of a `width_blocks x height_blocks` clip. */
void sc3_q_decoder_init(sc3_q_decoder *d, int width_blocks, int height_blocks);

/* Sets the `op 5` pattern chunk (at most 512 bytes). */
void sc3_q_set_patterns(sc3_q_decoder *d, const uint8_t *patterns, size_t len);

/* Decodes one chunk (a frame, `op 2`/`op 9`/`op 11`) into `frame`, reading the
 * previous frame through `prev` (pass the same surface for an absolute frame,
 * a separate one for a delta).  `delta` selects the delta handler of case 3
 * exactly as `q_movie_render_frame` does for `op 11`.  Returns 0 on success. */
int sc3_q_decode_frame(sc3_q_decoder *d, const sc3_q_surface *frame, const sc3_q_surface *prev,
                       const uint8_t *data, size_t size, int delta, sc3_q_stats *stats);

#endif /* SC3_QVIDEO_H */
