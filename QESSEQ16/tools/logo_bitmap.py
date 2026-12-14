#!/usr/bin/env python3
"""Make the panel's boot logo bitmap from tools/Logo.jpeg.

The badge spins on the panel, so the picture is stored at two samples per panel
pixel (280 for the panel's 140 px badge) and the firmware averages a 2 x 2
group per pixel.  Two planes come out of here:

  kLogoDisc  inside the round badge (drawn in the card's grey, so the mark
             reads as a disc on the black page)
  kLogoInk   the white ink of the mark (the arcs and the wordmark)

Everything outside the badge is background in both planes: the JPEG's white
paper would otherwise come out as a white square, and a square cannot turn.

Usage (macOS: the resize goes through sips):
    python3 tools/logo_bitmap.py                 # tools/Logo.jpeg -> the header
    python3 tools/logo_bitmap.py --preview /tmp/logo.png
"""

import argparse
import os
import struct
import subprocess
import tempfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
FW = os.path.dirname(HERE)


def read_bmp(path):
    """(w, h, rows) of a 24/32-bit uncompressed BMP, rows top-down, as RGB."""
    d = open(path, 'rb').read()
    off = struct.unpack('<I', d[10:14])[0]
    w = struct.unpack('<i', d[18:22])[0]
    h = struct.unpack('<i', d[22:26])[0]
    bpp = struct.unpack('<H', d[28:30])[0]
    comp = struct.unpack('<I', d[30:34])[0]
    if bpp not in (24, 32) or comp not in (0, 3):
        raise SystemExit('unsupported BMP: %d bpp, compression %d' % (bpp, comp))
    step = bpp // 8
    stride = (w * step + 3) // 4 * 4
    H = abs(h)
    top = h < 0
    rows = []
    for y in range(H):
        yy = y if top else H - 1 - y
        base = off + yy * stride
        row = []
        for x in range(w):
            p = base + x * step
            row.append((d[p + 2], d[p + 1], d[p]))     # BGR -> RGB
        rows.append(row)
    return w, H, rows


def to_bmp(src, size, out):
    subprocess.run(['sips', '-z', str(size), str(size), '-s', 'format', 'bmp',
                    src, '--out', out],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def lum(px):
    return (px[0] * 299 + px[1] * 587 + px[2] * 114) // 1000


def build(rows, size):
    """Two 1-bit planes, packed MSB first, row by row."""
    # The badge is the dark disc on the white paper: its extent gives the
    # centre and the radius, so the mask follows the picture and not a guess.
    x0 = y0 = size
    x1 = y1 = -1
    for y in range(size):
        for x in range(size):
            if lum(rows[y][x]) < 128:
                x0 = min(x0, x)
                x1 = max(x1, x)
                y0 = min(y0, y)
                y1 = max(y1, y)
    cx = (x0 + x1 + 1) / 2.0
    cy = (y0 + y1 + 1) / 2.0
    r = min(x1 - x0, y1 - y0) / 2.0

    disc = bytearray(size * (size // 8))
    ink = bytearray(size * (size // 8))
    inside = 0
    white = 0
    for y in range(size):
        for x in range(size):
            dx = x + 0.5 - cx
            dy = y + 0.5 - cy
            if dx * dx + dy * dy > (r - 0.5) ** 2:
                continue                                 # the paper, not the mark
            i = y * (size // 8) + (x >> 3)
            bit = 0x80 >> (x & 7)
            disc[i] |= bit
            inside += 1
            if lum(rows[y][x]) >= 128:
                ink[i] |= bit
                white += 1
    return disc, ink, (cx, cy, r, inside, white)


def c_array(name, data, per_line=16):
    lines = []
    for k in range(0, len(data), per_line):
        chunk = ', '.join('0x%02X' % b for b in data[k:k + per_line])
        lines.append('  ' + chunk + ',')
    return 'static const uint8_t %s[%d] = {\n%s\n};\n' % (
        name, len(data), '\n'.join(lines))


def png(path, w, h, rgb):
    """A minimal PNG writer: rgb is a list of rows of (r, g, b) tuples."""
    raw = bytearray()
    for row in rgb:
        raw.append(0)
        for r, g, b in row:
            raw.extend((r, g, b))

    def chunk(tag, data):
        c = struct.pack('>I', len(data)) + tag + data
        return c + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)

    body = (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
            + chunk(b'IEND', b''))
    open(path, 'wb').write(body)


def preview(path, disc, ink, size, scale=4, angle_deg=0):
    """What the panel shows, at `scale`, for one rotation angle.

    It follows the firmware's own rotation (source sampled backwards, 2 x 2
    average, 2 of 4 samples decide the pixel) so the picture here is the
    picture the panel draws.
    """
    import math
    a = math.radians(angle_deg)
    ca, sa = math.cos(a), math.sin(a)

    def bit(plane, x, y):
        if x < 0 or y < 0 or x >= size or y >= size:
            return False
        return bool(plane[y * (size // 8) + (x >> 3)] & (0x80 >> (x & 7)))

    w = size * scale
    rows = []
    for j in range(w):
        row = []
        for i in range(w):
            u = (i + 0.5 - w / 2.0) / scale * 2.0
            v = (j + 0.5 - w / 2.0) / scale * 2.0
            su = u * ca + v * sa + size / 2.0
            sv = -u * sa + v * ca + size / 2.0
            bx, by = int(math.floor(su)), int(math.floor(sv))
            d = k = 0
            for oy in (0, 1):
                for ox in (0, 1):
                    if bit(disc, bx + ox, by + oy):
                        d += 1
                    if bit(ink, bx + ox, by + oy):
                        k += 1
            if d >= 2:
                row.append((255, 255, 255) if k >= 2 else (28, 28, 28))
            else:
                row.append((0, 0, 0))
        rows.append(row)
    png(path, w, w, rows)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--src', default=os.path.join(HERE, 'Logo.jpeg'))
    ap.add_argument('--out', default=os.path.join(FW, 'fonts', 'logo_wipidim.h'))
    ap.add_argument('--size', type=int, default=140, help='badge, in panel pixels')
    ap.add_argument('--preview', default='', help='write a PNG of the mark here')
    ap.add_argument('--angle', type=float, default=0.0, help='preview angle, degrees')
    args = ap.parse_args()

    src_size = args.size * 2          # 2 samples per panel pixel
    tmp = tempfile.mkdtemp(prefix='logo_')
    bmp = os.path.join(tmp, 'logo%d.bmp' % src_size)
    to_bmp(args.src, src_size, bmp)
    w, h, rows = read_bmp(bmp)
    if w != src_size or h != src_size:
        raise SystemExit('sips gave %dx%d, wanted %d' % (w, h, src_size))
    disc, ink, (cx, cy, r, inside, white) = build(rows, src_size)

    header = '''// The panel's boot logo - generated, do not edit.
//
// tools/logo_bitmap.py turned tools/Logo.jpeg into these two 1-bit planes at
// %d x %d (two samples per panel pixel of the %d px badge), packed MSB first,
// %d bytes a row:
//
//   kLogoDisc  inside the round badge
//   kLogoInk   the white ink: the arcs and the wordmark
//
// The firmware samples them 2 x 2 per panel pixel and turns them about the
// badge's centre, so a new angle costs no flash (see drawBootLogo() in
// ScreenPanel.cpp).
#pragma once

#include <stdint.h>

#define LOGO_SRC       %d
#define LOGO_ROW_BYTES %d

%s
%s''' % (src_size, src_size, args.size, src_size // 8,
         src_size, src_size // 8,
         c_array('kLogoDisc', disc), c_array('kLogoInk', ink))
    open(args.out, 'w').write(header)
    print('%s: %d px badge, disc %d px at (%.1f, %.1f), %d inside, %d inked'
          % (os.path.relpath(args.out, FW), args.size, round(r * 2),
             cx / 2.0, cy / 2.0, inside, white))

    if args.preview:
        preview(args.preview, disc, ink, src_size, angle_deg=args.angle)
        print('preview: %s' % args.preview)


if __name__ == '__main__':
    main()
