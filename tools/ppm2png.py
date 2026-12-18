"""Convert a --dump PPM (P6, RGB 8 bit) into a truecolour PNG.

`sc3_portable --dump frame.ppm` writes the frame buffer as a binary PPM so a
headless run can be looked at without a window; most viewers (and the DSH
`read_image` tool) want a PNG, so this turns one into the other with nothing but
the standard library (`zlib`).

    py tools/ppm2png.py frame.ppm [frame.png]
"""
import struct
import sys
import zlib


def read_ppm(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if not data.startswith(b"P6"):
        raise SystemExit("%s: not a binary PPM (P6)" % path)
    fields = []
    pos = 2
    while len(fields) < 3:
        while pos < len(data) and data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            while pos < len(data) and data[pos:pos + 1] != b"\n":
                pos += 1
            continue
        start = pos
        while pos < len(data) and not data[pos:pos + 1].isspace():
            pos += 1
        fields.append(int(data[start:pos]))
    pos += 1                                          # the single whitespace byte
    w, h, maxval = fields
    if maxval != 255:
        raise SystemExit("%s: only 8-bit PPM is supported (maxval %d)" % (path, maxval))
    pixels = data[pos:pos + w * h * 3]
    if len(pixels) != w * h * 3:
        raise SystemExit("%s: truncated (%d of %d bytes)" % (path, len(pixels), w * h * 3))
    return w, h, pixels


def write_png(path, w, h, rgb):
    raw = bytearray()
    stride = w * 3
    for y in range(h):
        raw.append(0)                                 # filter: none
        raw += rgb[y * stride:(y + 1) * stride]

    def chunk(tag, payload):
        return (struct.pack(">I", len(payload)) + tag + payload +
                struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF))

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)   # 8 bit, truecolour
    with open(path, "wb") as fh:
        fh.write(b"\x89PNG\r\n\x1a\n")
        fh.write(chunk(b"IHDR", ihdr))
        fh.write(chunk(b"IDAT", zlib.compress(bytes(raw), 9)))
        fh.write(chunk(b"IEND", b""))


def main(argv):
    if len(argv) < 2:
        raise SystemExit(__doc__)
    src = argv[1]
    dst = argv[2] if len(argv) > 2 else src.rsplit(".", 1)[0] + ".png"
    w, h, rgb = read_ppm(src)
    write_png(dst, w, h, rgb)
    print("%s -> %s (%dx%d)" % (src, dst, w, h))


if __name__ == "__main__":
    main(sys.argv)
