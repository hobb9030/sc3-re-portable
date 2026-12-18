"""Look at a --dump frame from the console: an ASCII view and region statistics.

The port can render a screen headless with the game's own drawing code
(`--dump frame.ppm`), and this prints what the frame contains without a window:
a luminance map that is readable as text, plus the ink coverage of a few regions
of interest.

    py src_portable/tools/ppm_ascii.py frame.ppm [--width 80] [--top 0] [--rows 40]
"""
import sys
import zlib  # noqa: F401  (kept so the module also reads PNG-free workflows)

RAMP = " .:-=+*#%@"


def read_ppm(path):
    with open(path, "rb") as fh:
        data = fh.read()
    if not data.startswith(b"P6"):
        raise SystemExit("%s: not a binary PPM (P6)" % path)
    pos = 2
    fields = []
    while len(fields) < 3:
        while data[pos:pos + 1].isspace():
            pos += 1
        start = pos
        while not data[pos:pos + 1].isspace():
            pos += 1
        fields.append(int(data[start:pos]))
    pos += 1
    w, h, maxval = fields
    if maxval != 255:
        raise SystemExit("%s: only 8-bit PPM is supported" % path)
    return w, h, data[pos:pos + w * h * 3]


def main(argv):
    path = argv[1]
    width = 80
    top = 0
    rows = 30
    ink = False
    left = 0
    fixed_step = 0
    for i, a in enumerate(argv):
        if a == "--width":
            width = int(argv[i + 1])
        elif a == "--top":
            top = int(argv[i + 1])
        elif a == "--rows":
            rows = int(argv[i + 1])
        elif a == "--left":
            left = int(argv[i + 1])
        elif a == "--step":
            fixed_step = int(argv[i + 1])
        elif a == "--ink":
            ink = True
    w, h, rgb = read_ppm(path)
    print("%s: %dx%d" % (path, w, h))

    if fixed_step > 0:
        step_x = step_y = fixed_step
    else:
        step_x = max(1, w // width)
        step_y = max(1, h // rows)

    print("ASCII %dx%d pixels per cell, rows %d..%d" % (step_x, step_y, top, top + rows * step_y))

    if ink:
        # structure, not brightness: '#' a cell with anything but the frame's
        # dominant colour, '+' a cell whose colours are all dark, ' ' plain
        counts = {}
        for i in range(0, w * h * 3, 3):
            px = rgb[i:i + 3]
            counts[px] = counts.get(px, 0) + 1
        bg = max(counts.items(), key=lambda kv: kv[1])[0]
        print("dominant colour %02X%02X%02X (%.1f%%), ink mode"
              % (bg[0], bg[1], bg[2], 100.0 * counts[bg] / (w * h)))
    for cy in range(rows):
        line = []
        for cx in range(width):
            x = left + cx * step_x
            y = top + cy * step_y
            if x >= w or y >= h:
                line.append(" ")
                continue
            r, g, b = rgb[(y * w + x) * 3:(y * w + x) * 3 + 3]
            if ink:
                if (r, g, b) == bg:
                    line.append(" ")
                else:
                    lit = (r * 30 + g * 59 + b * 11) // 100
                    line.append("#" if lit > 96 else ("+" if lit > 32 else "."))
            else:
                lit = (r * 30 + g * 59 + b * 11) // 100
                line.append(RAMP[min(len(RAMP) - 1, lit * len(RAMP) // 256)])
        print("|%s|" % "".join(line))

    # ink: how much of a region is not the dominant colour
    def region(name, x0, y0, x1, y1):
        counts = {}
        for y in range(y0, min(y1, h)):
            base = y * w
            for x in range(x0, min(x1, w)):
                px = rgb[(base + x) * 3:(base + x) * 3 + 3]
                counts[px] = counts.get(px, 0) + 1
        total = sum(counts.values())
        if not total:
            print("  %-22s empty" % name)
            return
        top_px, top_n = max(counts.items(), key=lambda kv: kv[1])
        print("  %-22s %5d px, %3d colours, dominant %02X%02X%02X %5.1f%%"
              % (name, total, len(counts), top_px[0], top_px[1], top_px[2],
                 100.0 * top_n / total))

    print("regions:")
    region("whole frame", 0, 0, w, h)
    region("planet area", 0, 0, w, 240)
    region("text band", 180, 180, 598, 232)
    region("panel 0,240-598,480", 0, 240, 598, 480)
    region("button column", 598, 240, w, 480)
    region("bottom bar", 0, 460, w, h)


if __name__ == "__main__":
    main(sys.argv)
