r"""The sound bank, read independently of the port (P2's reference numbers).

What this prints is what `test_audio` in `src/game/game_selftest.c` asserts: the
directory of `STAR001.VOC`, the 50-byte header of the records the game actually
plays, and an FNV-1a hash of the decoded samples of a few compressed ones.  The
decoder used here is `Tools/vox_extractor2/sc3devoc.py`'s, which was written
separately from the C one in `src/format/sc3_adpcm.c` - two implementations
agreeing is the point (PORTING.md, "the test is written against an independent
source").

The numbering: `id` is the *game's* (`voice_dir_lookup(id)` returns
`dir[id]`), so record `id` is the (id+1)-th offset in the file - see
`Tools/sc3_formats/voice_map.py`.

    py src_portable/tools/audio_ref.py            # the report
    py src_portable/tools/audio_ref.py --json     # the same, one line per fact
"""
import os
import struct
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(REPO, "Tools", "vox_extractor2"))
import sc3devoc  # noqa: E402

BANK = os.path.join(REPO, "sc3_game", "STAR001.VOC")

# The records the ported game code asks for, and two voices.
HEADERS = [0xE76, 0xF10, 0xF11, 0xF13, 0xF14, 0xF16, 0xF21, 0xF22, 1, 929]
# Compressed records whose decoded samples are hashed.
DECODE = [1, 2, 929, 3698]


def fnv1a(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def read_dir(fp):
    fp.seek(0)
    count = struct.unpack("<H", fp.read(2))[0]
    return count, list(struct.unpack("<%dL" % count, fp.read(4 * count)))


def main(argv):
    as_json = "--json" in argv
    fp = open(BANK, "rb")
    size = os.path.getsize(BANK)
    count, offsets = read_dir(fp)

    empty = sum(1 for o in offsets if o == 0)
    pcm = adpcm = 0
    bits8 = bits16 = 0
    rates = {}
    for i, off in enumerate(offsets):
        if off == 0 or off + 50 > size:
            continue
        fp.seek(off)
        fmt, _packed = struct.unpack("<HL", fp.read(6))
        hdr = fp.read(44)
        ch, rate = struct.unpack_from("<HL", hdr, 22)[0], struct.unpack_from("<L", hdr, 24)[0]
        bits = struct.unpack_from("<H", hdr, 34)[0]
        if fmt == 0:
            pcm += 1
        else:
            adpcm += 1
        if bits == 8:
            bits8 += 1
        else:
            bits16 += 1
        rates[(ch, rate, bits)] = rates.get((ch, rate, bits), 0) + 1

    out = []
    out.append("bank: %s" % BANK)
    out.append("size: %d" % size)
    out.append("count: %d" % count)
    out.append("empty: %d" % empty)
    out.append("pcm: %d" % pcm)
    out.append("adpcm: %d" % adpcm)
    out.append("bits8: %d" % bits8)
    out.append("bits16: %d" % bits16)
    for (ch, rate, bits), n in sorted(rates.items()):
        out.append("rate: channels=%d rate=%d bits=%d records=%d" % (ch, rate, bits, n))
    out.append("first offsets: %s" % ", ".join("%d" % offsets[i] for i in range(5)))
    out.append("step table (sc3devoc.TAB): 256 bytes, fnv1a=0x%08x"
               % fnv1a(bytes((v & 0xFF) for v in sc3devoc.TAB)))

    for rec_id in HEADERS:
        off = offsets[rec_id]
        fp.seek(off)
        fmt, packed = struct.unpack("<HL", fp.read(6))
        hdr = fp.read(44)
        ch = struct.unpack_from("<H", hdr, 22)[0]
        rate = struct.unpack_from("<L", hdr, 24)[0]
        bits = struct.unpack_from("<H", hdr, 34)[0]
        usize = struct.unpack_from("<L", hdr, 40)[0]
        ms = usize * 1000 // rate
        if ch == 2:
            ms //= 2
        if bits == 16:
            ms //= 2
        out.append("record %d: offset=%d format=%d packed=%d channels=%d rate=%d bits=%d "
                   "data=%d duration_ms=%d" % (rec_id, off, fmt, packed, ch, rate, bits, usize, ms))

    for rec_id in DECODE:
        off = offsets[rec_id]
        fp.seek(off)
        fmt, packed = struct.unpack("<HL", fp.read(6))
        hdr = fp.read(44)
        usize = struct.unpack_from("<L", hdr, 40)[0]
        data = bytearray(fp.read(packed))
        pcm_bytes = bytearray(sc3devoc.decompress(data, usize, fmt))
        out.append("decode %d: samples=%d fnv1a=0x%08x" % (rec_id, len(pcm_bytes), fnv1a(pcm_bytes)))

    fp.close()
    print("" if as_json else "\n".join(out))
    if as_json:
        for line in out:
            print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
