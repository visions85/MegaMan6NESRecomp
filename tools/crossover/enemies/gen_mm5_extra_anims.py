#!/usr/bin/env python3
"""Decode MM5 animations the research JSON (../mm5/mm5_stage*.json) leaves out, into
mm5_extra_anims.json for gen_enemy_data.py: sub-types a placed MM5 kind, one of its
children or an effect it spawns shows that the research did not list for that kind.

Each entry is decoded as MM5's fixed bank does it (as MM4's, the tables one bank lower:
anim bank B = fixed $E33B[type], B at $8000 and B+1 at $A000; descriptor ($8600/$8700)[sub]
= [last phase | bit7 alt tables, duration, frame ids...] (each phase shows duration+1
frames, id 0 = despawn); record ($8000/$8200 or alt $8100/$8300)[id] = [1 KB CHR bank,
count-1, position set, (tile, attr)...]; positions ($8400/$8500)[set] = [dy, dx]...).
Tiles are CHR-ROM: slot tile >> 6 picks the 1 KB bank as fixed DF5E does (slot 1 = the
weapon page R3, the buster's: 01:$85F1[0]; the record's slot = its bank byte; R5
unassigned = R4 + 1, fixed DFB8), file offset 0x40010 + bank * $400 + (tile & $3F) * 16,
the same as the research JSON's frames. The output holds positions, timings, tile
numbers and file offsets only (no ROM bytes).

usage: gen_mm5_extra_anims.py MM5_ROM.nes [out.json]   (Mega Man 5 (USA))
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "mm5_extra_anims.json")

# (MM5 stage, root kind placed in the stage, MM5 type that shows it, [subs], why)
EXTRA = [
    (1, "44", "4E", ["B5"], "$44 Octoper's shot (03:$A61A: type $4E sub $B5, aimed at the player)"),
    (7, "13", "13", ["29"], "$13 bomber's flight after the drop (1C:$8E1A: sub $29)"),
    (7, "13", "01", ["2A"], "$13 bomber's drop effect (1C:$8E49: type $01 sub $2A at the bomber)"),
]


def main():
    rom = open(sys.argv[1], "rb").read()
    if len(rom) != 16 + 0x40000 + 0x40000:
        sys.exit("expected the MM5 (USA) iNES file (256 KB PRG + 256 KB CHR)")

    def prg(bank, addr):
        if addr >= 0xC000:
            return rom[16 + 0x3C000 + addr - 0xC000]
        return rom[16 + bank * 0x2000 + (addr & 0x1FFF)]

    def rd(bank, addr):          # anim bank at $8000, bank+1 at $A000
        return prg(bank if addr < 0xA000 else bank + 1, addr)

    def s8(v):
        return v - 256 if v >= 128 else v

    weapon_page = prg(1, 0x85F1)

    def decode_record(ab, fid, alt, what):
        r = rd(ab, (0x8100 if alt else 0x8000) + fid) | rd(ab, (0x8300 if alt else 0x8200) + fid) << 8
        chr1k, n, pos = rd(ab, r), rd(ab, r + 1) + 1, rd(ab, r + 2)
        pp = rd(ab, 0x8400 + pos) | rd(ab, 0x8500 + pos) << 8
        first = rd(ab, r + 3) >> 6
        sprites = []
        for k in range(n):
            tile, attr = rd(ab, r + 3 + 2 * k), rd(ab, r + 4 + 2 * k)
            slot = tile >> 6
            if slot == 1:
                b = weapon_page
            elif first == 1:
                sys.exit(f"{what}: first tile in the weapon page (record bank not used)")
            elif slot == first:
                b = chr1k
            elif first == 2 and slot == 3:
                b = chr1k + 1
            else:
                sys.exit(f"{what}: tile slot {slot} not assigned by the record (first {first})")
            sprites.append({"x": s8(rd(ab, pp + 2 * k + 1)), "y": s8(rd(ab, pp + 2 * k)),
                            "tile": 0x40010 + b * 0x400 + (tile & 0x3F) * 16, "chr": tile, "palette": attr & 3,
                            "hflip": bool(attr & 0x40), "vflip": bool(attr & 0x80), "behind": bool(attr & 0x20)})
        return sprites

    out = []
    for si, root, typ, subs, why in EXTRA:
        ab = prg(0x1F, 0xE33B + int(typ, 16))
        for sub in subs:
            s = int(sub, 16)
            d = rd(ab, 0x8600 + s) | rd(ab, 0x8700 + s) << 8
            h, dur = rd(ab, d), rd(ab, d + 1) + 1
            seq = []
            for ph in range((h & 0x7F) + 1):
                fid = rd(ab, d + 2 + ph)
                e = {"mm5_anim": "0x%02X" % s, "state": ph, "duration": dur, "sprites": []}
                if not fid:
                    e["end"] = True
                else:
                    e["sprites"] = decode_record(ab, fid, h & 0x80, f"stage {si} ${typ} sub ${sub} phase {ph}")
                seq.append(e)
            out.append({"stage": si, "root": root, "type": typ, "sub": "0x%02X" % s, "why": why,
                        "anim_bank": "0x%02X" % ab, "desc_addr": "$%04X" % d, "sequence": seq})
    json.dump({"note": __doc__.split("\n\n")[0], "anims": out}, open(OUT, "w"), indent=1)
    open(OUT, "a").write("\n")
    print(f"{OUT}: {len(out)} anims")


if __name__ == "__main__":
    main()
