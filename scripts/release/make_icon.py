#!/usr/bin/env python3
"""Draw the game's icon: a shaded ball on a transparent square. Writes, beside this script,
icon/openmkb.png (512), icon/openmkb.ico, icon/openmkb.icns and the window's copy,
src/window_icon.cpp (64x64 raw pixels). Standard library only. To use another icon, replace
icon/openmkb.png with a 512x512 RGBA png and run this with --from-png (it writes the rest).
"""
import math, os, struct, sys, zlib

here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.dirname(os.path.dirname(here))
size = 512


def shade(x, y):  # x, y in -1..1; returns (r, g, b, a) 0..1 or None outside the ball
    d2 = x * x + y * y
    if d2 > 1:
        return None
    z = math.sqrt(1 - d2)
    # light from the upper left
    lx, ly, lz = -0.45, -0.55, 0.70
    diffuse = max(0.0, x * lx + y * ly + z * lz)
    # a bright band round the ball, tilted
    band = abs(x * 0.5 + y * 0.87) < 0.11
    base = (0.96, 0.96, 0.92) if band else (0.16, 0.45, 0.85)
    rim = 0.55 + 0.45 * diffuse
    r, g, b = (c * rim for c in base)
    spec = max(0.0, x * lx + y * ly + z * lz) ** 40 * 0.9
    return (min(1, r + spec), min(1, g + spec), min(1, b + spec))


def draw():
    ss = 2
    pixels = bytearray()
    for py in range(size):
        for px in range(size):
            acc = [0.0, 0.0, 0.0, 0.0]
            for sy in range(ss):
                for sx in range(ss):
                    x = (px + (sx + 0.5) / ss) / size * 2 - 1
                    y = (py + (sy + 0.5) / ss) / size * 2 - 1
                    c = shade(x / 0.94, y / 0.94)
                    if c:
                        acc[0] += c[0]; acc[1] += c[1]; acc[2] += c[2]; acc[3] += 1
            n = acc[3]
            if n == 0:
                pixels += b"\0\0\0\0"
            else:
                pixels += bytes(int(255 * v / n) for v in acc[:3]) + bytes([int(255 * n / (ss * ss))])
    return bytes(pixels)


def png(rgba, w, h):
    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))
    rows = b"".join(b"\0" + rgba[y * w * 4:(y + 1) * w * 4] for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def unpng(data):  # 8-bit RGBA, no interlace: enough to read back our own png
    pos, idat, w, h = 8, b"", 0, 0
    while pos < len(data):
        n, tag = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if tag == b"IHDR":
            w, h, depth, ctype = struct.unpack(">IIBB", body[:10])
            if (depth, ctype) != (8, 6):
                sys.exit("make_icon: the png must be 8-bit RGBA")
        elif tag == b"IDAT":
            idat += body
        pos += 12 + n
    raw, out, stride = zlib.decompress(idat), bytearray(), w * 4
    prev = bytearray(stride)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - 4] if i >= 4 else 0
            b = prev[i]
            c = prev[i - 4] if i >= 4 else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        out += line
        prev = line
    return bytes(out), w, h


def shrink(rgba, w, factor):  # box average, premultiplied so the edge stays clean
    nw = w // factor
    out = bytearray()
    for y in range(nw):
        for x in range(nw):
            r = g = b = a = 0
            for j in range(factor):
                for i in range(factor):
                    o = ((y * factor + j) * w + x * factor + i) * 4
                    al = rgba[o + 3]
                    r += rgba[o] * al; g += rgba[o + 1] * al; b += rgba[o + 2] * al; a += al
            n = factor * factor
            if a == 0:
                out += b"\0\0\0\0"
            else:
                out += bytes([r // a, g // a, b // a, a // n])
    return bytes(out)


def at(rgba, to):
    return rgba if to == size else shrink(rgba, size, size // to)


if "--from-png" in sys.argv:
    full, w, h = unpng(open(os.path.join(here, "icon", "openmkb.png"), "rb").read())
    if (w, h) != (size, size):
        sys.exit("make_icon: the png must be 512x512")
else:
    full = draw()
os.makedirs(os.path.join(here, "icon"), exist_ok=True)
open(os.path.join(here, "icon", "openmkb.png"), "wb").write(png(full, size, size))

# .ico: png-compressed images, 16 to 256
ico_sizes = [16, 32, 48, 64, 128, 256]
images = [png(at(full, s), s, s) for s in ico_sizes]
head = struct.pack("<HHH", 0, 1, len(images))
offset = 6 + 16 * len(images)
entries = b""
for s, img in zip(ico_sizes, images):
    entries += struct.pack("<BBBBHHII", s % 256, s % 256, 0, 0, 1, 32, len(img), offset)
    offset += len(img)
open(os.path.join(here, "icon", "openmkb.ico"), "wb").write(head + entries + b"".join(images))

# .icns: png-compressed 128, 256 and 512
icns = b""
for kind, s in ((b"ic07", 128), (b"ic08", 256), (b"ic09", 512)):
    img = png(at(full, s), s, s)
    icns += kind + struct.pack(">I", len(img) + 8) + img
open(os.path.join(here, "icon", "openmkb.icns"), "wb").write(b"icns" + struct.pack(">I", len(icns) + 8) + icns)

# the window's icon, 64x64, as source
raw = at(full, 64)
lines = ["// The window's icon, 64x64 RGBA. Written by scripts/release/make_icon.py: don't edit.",
         '#include "window_icon.hpp"', "", "#include <SDL3/SDL.h>", "",
         "static const unsigned char icon_pixels[64 * 64 * 4] = {"]
for i in range(0, len(raw), 24):
    lines.append("    " + ",".join(str(v) for v in raw[i:i + 24]) + ",")
lines += ["};", "", "void set_window_icon(SDL_Window* window) {",
          "    SDL_Surface* icon = SDL_CreateSurfaceFrom(64, 64, SDL_PIXELFORMAT_RGBA32,",
          "                                              const_cast<unsigned char*>(icon_pixels), 64 * 4);",
          "    if (!icon) {", "        return;", "    }",
          "    SDL_SetWindowIcon(window, icon);", "    SDL_DestroySurface(icon);", "}", ""]
open(os.path.join(repo, "src", "window_icon.cpp"), "w").write("\n".join(lines))
print("make_icon: wrote icon/openmkb.png, .ico, .icns and src/window_icon.cpp")
