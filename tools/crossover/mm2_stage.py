#!/usr/bin/env python3
"""Read a Mega Man 2 (USA) stage from the ROM and render its screens.

First step of the MM2 -> MM6 crossover: proves we read MM2's stage format
(metatiles, screen layouts, attributes, CHR upload lists, palettes) the way
the game does. Format: mm2/DATA_REFERENCE.md section 6.

usage: mm2_stage.py <Mega Man 2 (USA).nes> <stage 0-7> <out.png> [first_screen count]
"""
import struct
import sys
import zlib

STAGES = ["Heat", "Air", "Wood", "Bubble", "Quick", "Flash", "Metal", "Crash"]

# A common 2C02 palette (RGB).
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


class Rom:
    def __init__(self, path):
        data = open(path, "rb").read()
        if data[:4] != b"NES\x1a":
            raise SystemExit("not an iNES ROM")
        self.prg = data[16:16 + data[4] * 0x4000]
        if len(self.prg) != 0x40000:
            raise SystemExit("expected Mega Man 2 (USA): 256 KB PRG")

    def byte(self, bank, addr):
        base = 0xC000 if bank == 0x0F else 0x8000
        return self.prg[bank * 0x4000 + addr - base]

    def bytes(self, bank, addr, n):
        base = 0xC000 if bank == 0x0F else 0x8000
        o = bank * 0x4000 + addr - base
        return self.prg[o:o + n]


def stage_chr(rom, bank):
    """Assemble the 8 KB CHR-RAM image from the stage's upload list ($BC00)."""
    chr_ram = bytearray(0x2000)
    count = rom.byte(bank, 0xBC00)
    dest = 0
    for i in range(count):
        page, pages, src_bank = rom.bytes(bank, 0xBC01 + i * 3, 3)
        src = rom.bytes(src_bank, page << 8, pages * 0x100)
        chr_ram[dest:dest + len(src)] = src
        dest += len(src)
    return chr_ram


def render(rom, stage, first, count):
    bank = stage
    chr_ram = stage_chr(rom, bank)
    palette = rom.bytes(bank, 0xBE02, 16)          # BG palettes 0-3
    W, H = 256 * count, 256
    px = bytearray(W * H * 3)
    for s in range(count):
        screen = first + s
        layout = rom.bytes(bank, 0x8500 + screen * 0x40, 0x40)
        for col in range(8):
            for row in range(8):
                mt = layout[col * 8 + row]
                quads = rom.bytes(bank, 0x8000 + mt * 4, 4)  # TL, BL, TR, BR
                attr = rom.byte(bank, 0x8400 + mt)
                for q, (qx, qy) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
                    group = quads[q] & 0x3F
                    pal = (attr >> {(0, 0): 0, (1, 0): 2, (0, 1): 4, (1, 1): 6}[(qx, qy)]) & 3
                    for t, (tx, ty) in enumerate(((0, 0), (0, 1), (1, 0), (1, 1))):
                        tile = group * 4 + t
                        tdata = chr_ram[0x1000 + tile * 16:0x1000 + tile * 16 + 16]
                        ox = s * 256 + col * 32 + qx * 16 + tx * 8
                        oy = row * 32 + qy * 16 + ty * 8
                        for r in range(8):
                            lo, hi = tdata[r], tdata[r + 8]
                            for c in range(8):
                                v = ((lo >> (7 - c)) & 1) | (((hi >> (7 - c)) & 1) << 1)
                                rgb = NES_RGB[palette[pal * 4 + v] & 0x3F]
                                i = ((oy + r) * W + ox + c) * 3
                                px[i:i + 3] = rgb.to_bytes(3, "big")
    return W, H, px


def write_png(path, W, H, px):
    raw = b"".join(b"\x00" + bytes(px[y * W * 3:(y + 1) * W * 3]) for y in range(H))

    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b))
    png = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
    open(path, "wb").write(png)


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    rom = Rom(sys.argv[1])
    stage = int(sys.argv[2], 0)
    first = int(sys.argv[4], 0) if len(sys.argv) > 4 else 0
    count = int(sys.argv[5], 0) if len(sys.argv) > 5 else 8
    W, H, px = render(rom, stage, first, count)
    write_png(sys.argv[3], W, H, px)
    print(f"{STAGES[stage]} Man: screens {first}-{first + count - 1} -> {sys.argv[3]}")


if __name__ == "__main__":
    main()
