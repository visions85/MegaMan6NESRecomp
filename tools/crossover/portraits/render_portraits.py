#!/usr/bin/env python3
"""Render a stage-select portrait JSON (tools/crossover/portraits/*.json) to a PNG.

The JSON names tiles by file offset into the game's .nes file (16-byte header
included), so no ROM bytes live in the repository; the ROM is read here.

Schema (per boss): name, cell (0-8, row-major 3x3 on that game's select,
4 = centre), w/h in tiles, tiles[] (file offset of each 16-byte 2bpp tile,
row-major), attr[] (palette index per 16x16 block, row-major), palettes[]
(lists of 4 NES colours, indexed by attr). Optional per boss: sprites[]
({x, y, tile, palette, hflip, vflip, behind}; x/y in pixels from the
portrait's top-left, colour 0 transparent). Optional top level: center
(same shape as a boss), frame_palette.

The sheet lays the portraits out on a 3x3 grid by `cell`, like the select
screen, each in a box of the frame palette's colour 1 (when given).

usage: render_portraits.py <portraits.json> <rom.nes> <out.png> [scale]
"""
import json
import struct
import sys
import zlib

# A common 2C02 palette (RGB), as in mm2_stage.py.
NES_RGB = [
    0x626262, 0x002E98, 0x0C11C2, 0x3B00C2, 0x650098, 0x7D004E, 0x7D0000, 0x651900,
    0x3B3600, 0x0C4F00, 0x005B00, 0x005900, 0x00494E, 0x000000, 0x000000, 0x000000,
    0xABABAB, 0x0064F4, 0x3539FF, 0x7621FF, 0xAE0AF4, 0xC80F86, 0xC82100, 0xAE4800,
    0x766E00, 0x359100, 0x00A200, 0x009F1E, 0x008791, 0x000000, 0x000000, 0x000000,
    0xFFFFFF, 0x4AB5FF, 0x858CFF, 0xC872FF, 0xFF58FF, 0xFF5BD6, 0xFF7262, 0xFF9A1E,
    0xC8C000, 0x85E300, 0x4AF423, 0x1FF173, 0x1ED9E5, 0x4E4E4E, 0x000000, 0x000000,
    0xFFFFFF, 0xB6E1FF, 0xCED1FF, 0xE9C3FF, 0xFFB7FF, 0xFFB9F0, 0xFFC3B6, 0xFFD39A,
    0xE9E381, 0xCEEF7C, 0xB6F68E, 0xA4F5B8, 0xA3EBEF, 0xB8B8B8, 0x000000, 0x000000,
]


def rgb(c):
    v = NES_RGB[c & 0x3F]
    return (v >> 16) & 255, (v >> 8) & 255, v & 255


def tile_pixels(rom, off):
    """8x8 colour indices (0-3) of the 2bpp tile at file offset `off`."""
    t = rom[off:off + 16]
    if len(t) != 16:
        raise SystemExit("tile offset 0x%X is outside the ROM" % off)
    return [[((t[y] >> (7 - x)) & 1) | (((t[y + 8] >> (7 - x)) & 1) << 1)
             for x in range(8)] for y in range(8)]


def draw_portrait(rom, p, canvas, ox, oy):
    w, h = p["w"], p["h"]
    pals = p.get("palettes") or [[0x0F, 0x00, 0x10, 0x30]]
    attr = p.get("attr") or [0]
    bw = (w + 1) // 2
    bg_opaque = set()
    for i, off in enumerate(p["tiles"]):
        tx, ty = i % w, i // w
        a = attr[min((ty // 2) * bw + tx // 2, len(attr) - 1)]
        pal = pals[min(a, len(pals) - 1)]
        px = tile_pixels(rom, off)
        for y in range(8):
            for x in range(8):
                v = px[y][x]
                X, Y = ox + tx * 8 + x, oy + ty * 8 + y
                canvas[Y][X] = rgb(pal[v])
                if v:
                    bg_opaque.add((X, Y))
    for s in p.get("sprites", []):
        px = tile_pixels(rom, s["tile"])
        for y in range(8):
            for x in range(8):
                v = px[7 - y if s.get("vflip") else y][7 - x if s.get("hflip") else x]
                X, Y = ox + s["x"] + x, oy + s["y"] + y
                if not v or not (0 <= Y < len(canvas) and 0 <= X < len(canvas[0])):
                    continue
                if s.get("behind") and (X, Y) in bg_opaque:
                    continue
                canvas[Y][X] = rgb(s["palette"][v])


def write_png(path, W, H, rows):
    raw = b"".join(b"\x00" + bytes(c for px in row for c in px) for row in rows)

    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b))
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    open(path, "wb").write(png)


def main():
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    doc = json.load(open(sys.argv[1]))
    rom = open(sys.argv[2], "rb").read()
    scale = int(sys.argv[4]) if len(sys.argv) > 4 else 2
    items = list(doc["bosses"])
    if doc.get("center"):
        items.append(dict(doc["center"], cell=4))
    cw = max(p["w"] for p in items) * 8 + 16
    ch = max(p["h"] for p in items) * 8 + 16
    W, H = cw * 3, ch * 3
    canvas = [[(0, 0, 0)] * W for _ in range(H)]
    fp = doc.get("frame_palette")
    box = rgb(fp[1]) if fp else (40, 40, 40)
    for p in items:
        cx, cy = (p["cell"] % 3) * cw, (p["cell"] // 3) * ch
        ox = cx + (cw - p["w"] * 8) // 2
        oy = cy + (ch - p["h"] * 8) // 2
        for y in range(oy - 2, oy + p["h"] * 8 + 2):
            for x in range(ox - 2, ox + p["w"] * 8 + 2):
                canvas[y][x] = box
        draw_portrait(rom, p, canvas, ox, oy)
    rows = [[px for px in row for _ in range(scale)] for row in canvas for _ in range(scale)]
    write_png(sys.argv[3], W * scale, H * scale, rows)
    print("%s: %d portraits -> %s (%dx%d)" % (doc.get("game", "?"), len(items), sys.argv[3], W * scale, H * scale))


if __name__ == "__main__":
    main()
