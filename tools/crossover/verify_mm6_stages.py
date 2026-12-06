#!/usr/bin/env python3
"""Check the MM2 -> MM6 stage conversion end to end, from MM6's side.

Reads the patched PRG the game wrote with --mm2-dump and decodes every
converted stage the way MM6's engine does (collision lookup 3E:DA6F, CHR set
table 37:8000, palette format, object lists, scroll configs 39:82EB), then
compares each 16x16 cell with the Mega Man 2 source (tiles, palette,
collision) and renders every stage to PNG.

usage: verify_mm6_stages.py <patched_prg.bin> <Mega Man 2 (USA).nes> <out_dir>
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mm2_stage  # noqa: E402

NAMES = ["heat", "air", "wood", "bubble", "quick", "flash", "metal", "crash"]
AIR, WALL, LTOP, LADDER, ICE, WATER, SPIKE = 0, 1, 3, 4, 5, 8, 15
CLASS23 = [(LADDER, SPIKE), (LADDER, SPIKE), (LADDER, AIR), (WATER, SPIKE),
           (AIR, SPIKE), (LADDER, ICE), (WALL, WALL), (LADDER, SPIKE)]


def mm2_type(rom, k, page, x16, y16):
    if not (0 <= x16 < 16 and 0 <= y16 < 16):
        return None
    mt = rom.byte(k, 0x8500 + page * 0x40 + (x16 >> 1) * 8 + (y16 >> 1))
    q = rom.byte(k, 0x8000 + mt * 4 + (x16 & 1) * 2 + (y16 & 1))
    c = q >> 6
    return c if c < 2 else CLASS23[k][c - 2]


def expected_type(rom, k, page, x16, y16):
    t = mm2_type(rom, k, page, x16, y16)
    if t == LADDER and y16 > 0 and mm2_type(rom, k, page, x16, y16 - 1) != LADDER:
        t = LTOP
    if t in (LADDER, LTOP) and y16 < 15:
        below = mm2_type(rom, k, page, x16, y16 + 1)
        if below not in (LADDER, AIR):
            t = AIR
    return t


def mm2_rooms(rom, k):
    rooms, screen = [], 0
    for r in range(44):
        f = rom.byte(k, 0xB400 + r)
        rooms.append((screen, screen + (f & 0x1F), f & 0xE0))
        screen += (f & 0x1F) + 1
        if not f & 0xE0:
            return rooms
    raise SystemExit(f"{NAMES[k]}: no boss room")


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    prg = open(sys.argv[1], "rb").read()
    rom = mm2_stage.Rom(sys.argv[2])
    out = sys.argv[3]
    os.makedirs(out, exist_ok=True)
    at = lambda bank, addr: bank * 0x2000 + (addr & 0x1FFF)
    rd = lambda bank, addr: prg[at(bank, addr)]
    failures = 0
    list_addr = 0x95E0
    for k, name in enumerate(NAMES):
        tsa = prg[(96 + 2 * k) * 0x2000:(96 + 2 * k) * 0x2000 + 0x900]
        mp = prg[(97 + 2 * k) * 0x2000:(97 + 2 * k) * 0x2000 + 0x800]
        # CHR set $E0+k: [count 0=256][dest][src tile][bank<<1 | half | $80 ppu $1000]
        c, dst, src, bk = prg[at(0x37, 0x8000 + (0xE0 + k) * 4):at(0x37, 0x8000 + (0xE0 + k) * 4) + 4]
        chr_base = ((bk >> 1) & 0x3F) * 0x2000 + (bk & 1) * 0x1000 + src * 16
        chr_bg = prg[chr_base:chr_base + 0x1000]
        # Palette at 37:$8400+32k: [start][colors; bit6 inserts $0F first; bit7 last]
        a, pal = 0x8400 + 32 * k + 1, []
        while True:
            b = rd(0x37, a); a += 1
            if b & 0x40:
                pal.append(0x0F)
            pal.append(b & 0x3F)
            if b & 0x80:
                break
        rooms = mm2_rooms(rom, k)
        pages = rooms[-1][1] + 1
        mm2_chr = mm2_stage.stage_chr(rom, k)
        bad = {"collision": 0, "tiles": 0, "palette": 0}
        W, H = pages * 256, 256
        px = bytearray(W * H * 3)
        for page in range(pages):
            for x16 in range(16):
                for y16 in range(16):
                    # MM6 lookup (3E:DA6F): map byte, then 32x32 quadrant, then 16x16 attr
                    wx, wy = page * 256 + x16 * 16, y16 * 16
                    id32 = mp[(wy >> 5) * 0x100 + (wx >> 5)]
                    q = ((wx >> 4) & 1) + 2 * ((wy >> 4) & 1)
                    id16 = tsa[0x500 + id32 * 4 + q]
                    attr = tsa[0x400 + id16]
                    tiles = [tsa[0x000 + id16], tsa[0x100 + id16], tsa[0x200 + id16], tsa[0x300 + id16]]
                    if attr >> 4 != expected_type(rom, k, page, x16, y16):
                        bad["collision"] += 1
                    mt = rom.byte(k, 0x8500 + page * 0x40 + (x16 >> 1) * 8 + (y16 >> 1))
                    g = rom.byte(k, 0x8000 + mt * 4 + (x16 & 1) * 2 + (y16 & 1)) & 0x3F
                    if tiles != [g * 4, g * 4 + 2, g * 4 + 1, g * 4 + 3]:
                        bad["tiles"] += 1
                    mm2_pal = (rom.byte(k, 0x8400 + mt) >> ((x16 & 1) * 2 + (y16 & 1) * 4)) & 3
                    if attr & 3 != mm2_pal:
                        bad["palette"] += 1
                    if chr_bg != bytes(mm2_chr[0x1000:0x2000]):
                        pass
                    for sub, (tx, ty) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1))):
                        t = chr_bg[tiles[sub] * 16:tiles[sub] * 16 + 16]
                        for r in range(8):
                            for cbit in range(8):
                                v = ((t[r] >> (7 - cbit)) & 1) | (((t[r + 8] >> (7 - cbit)) & 1) << 1)
                                rgb = mm2_stage.NES_RGB[pal[(attr & 3) * 4 + v] & 0x3F]
                                i = ((wy + ty * 8 + r) * W + wx + tx * 8 + cbit) * 3
                                px[i:i + 3] = rgb.to_bytes(3, "big")
        chr_ok = chr_bg == bytes(mm2_chr[0x1000:0x2000])
        pal_ok = pal[:16] == list(b & 0x3F for b in rom.bytes(k, 0xBE02, 16))
        # Object list: [FF][pages][FF][x][FF][cfg][FF][ids $80][FF], sequential from 3A:$95E0.
        n = 0
        while rd(0x3A, list_addr + 1 + n) != 0xFF:
            n += 1
        base = list_addr
        pg = [rd(0x3A, base + 1 + i) for i in range(n)]
        xs = [rd(0x3A, base + 2 + n + i) for i in range(n)]
        cf = [rd(0x3A, base + 3 + 2 * n + i) for i in range(n)]
        ids = [rd(0x3A, base + 4 + 3 * n + i) for i in range(n)]
        list_addr += 5 + 4 * n
        want = []
        for r, (first, last, exit_) in enumerate(rooms):
            ex = {0x40: 1, 0x80: 2, 0x20: 5, 0: 0}[exit_]
            prev = rooms[r - 1][2] if r else 0
            back = {0x40: 4, 0x80: 3}.get(prev, 0)
            if first == last:
                want.append((first, 0x80, 0, {ex, back} - {0}))
            else:
                want.append((first, 0x40, 1, {back} - {0}))
                want.append((last, 0xC0, 2, {ex} - {0}))
        got = []
        for i in range(n):
            ptr = rd(0x39, 0x82EB + cf[i]) | rd(0x39, 0x836B + cf[i]) << 8
            flags, j, kinds = rd(0x39, ptr), ptr + 3, set()
            while rd(0x39, j) and rd(0x39, j) < 0x80:
                kinds.add(rd(0x39, j)); j += 3
            got.append((pg[i], xs[i], flags, kinds))
        rooms_ok = got == want and all(x == 0x80 for x in ids)
        mm2_stage.write_png(os.path.join(out, f"mm6_{name}.png"), W, H, px)
        ok = not any(bad.values()) and chr_ok and pal_ok and rooms_ok
        failures += not ok
        print(f"{name:6} {pages:2} pages  collision/tiles/palette mismatches {bad['collision']}/{bad['tiles']}/{bad['palette']}"
              f"  chr {'ok' if chr_ok else 'BAD'}  palette {'ok' if pal_ok else 'BAD'}"
              f"  scroll objects {n} {'ok' if rooms_ok else 'BAD'}")
        if not rooms_ok:
            print("   want", want, "\n   got ", got)
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
