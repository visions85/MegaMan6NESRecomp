#!/usr/bin/env python3
"""Decode MM4 animations the research JSON (../mm4/mm4_stage*.json) leaves out, into
mm4_extra_anims.json for gen_enemy_data.py: sub-types a child or effect of a placed MM4
kind shows (forms, splashes, puffs, blasts) that the research did not list for that type.

Each entry is decoded as MM4's fixed bank does it ($DC67: anim bank = $DFFA[type];
descriptor ($BE00/$BF00)[sub] = [last phase | bit7 alt tables, duration, record ids...];
record ($B800/$BA00 or $B900/$BB00)[id] = [count-1, position set, (tile, attr)...];
positions ($BC00/$BD00)[set] = [dy, dx]...), and its tile numbers resolved through the
sprite CHR of the room where the root kind is placed (the stage JSON's sprite_chr runs),
the same as the research JSON's frames. The output holds positions, timings, tile
numbers and file offsets only (no ROM bytes).

usage: gen_mm4_extra_anims.py MM4_ROM.nes [out.json]   (Mega Man 4 (USA) Rev 1)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "mm4_extra_anims.json")

# (MM4 stage, root kind placed in the stage, MM4 type that shows it, [subs], why)
EXTRA = [
    (0, "37", "80", ["4A"], "$38 light bulb's three blasts (3A:$9F38: type $80 sub $4A)"),
    (1, "18", "19", ["32", "33", "34", "35"], "$19 follower's aimed sprites (subs $32-$35)"),
    (1, "70", "80", ["A4"], "$70 water leaper's splash (type $80 sub $A4)"),
    (3, "12", "80", ["07"], "$12 sand block's puff at the press turn (type $80 sub $07)"),
    (3, "15", "14", ["14"], "$14 sand creature's drift form (sub $14)"),
    (3, "15", "80", ["48"], "$14 sand creature's splash (type $80 sub $48)"),
    (4, "24", "80", ["62"], "$24 pillar's death debris ($4B -> $3C -> $3B: type $80 sub $62, 3A:$9F85)"),
    (5, "A7", "A7", ["61", "62"], "$A7 gunner's attack forms (the 4-7 research lists only $60)"),
    (6, "91", "91", ["64", "65"], "$91 skimmer's forms by heading class (3B:$B170: $64/$65/$66)"),
    (6, "70", "80", ["A4"], "$70 water leaper's splash (type $80 sub $A4)"),
]


def main():
    rom = open(sys.argv[1], "rb").read()
    if len(rom) != 16 + 0x80000:
        sys.exit("expected the MM4 (USA) iNES file (512 KB PRG)")

    def prg(bank, addr):
        if addr >= 0xC000:
            return rom[16 + 0x3E * 0x2000 + addr - 0xC000]
        return rom[16 + bank * 0x2000 + (addr & 0x1FFF)]

    def rd(bank, addr):          # anim bank at $A000, bank-1 at $8000
        return prg(bank if addr >= 0xA000 else bank - 1, addr)

    def s8(v):
        return v - 256 if v >= 128 else v

    stages = {}
    for f in ("mm4_stage0-3.json", "mm4_stage4-7.json"):
        for st in json.load(open(os.path.join(HERE, "..", "mm4", f)))["stages"]:
            stages[int(st["stage"])] = st

    def chr_map(room):
        m = {}
        for run in room["sprite_chr"]:
            a, b = run["tile_slots"].split("$")[1:3]
            first = int(a.strip("- "), 16)
            for i in range(int(run["tiles"])):
                m[first + i] = int(run["file"], 16) + 16 * i
        return m

    out = []
    for si, root, typ, subs, why in EXTRA:
        st = stages[si]
        objs = [o for o in st["objects"] if o["type"].upper() == root]
        if not objs:
            sys.exit(f"stage {si}: ${root} not placed")
        room = next(r for r in st["rooms"] if r["room"] == objs[0]["room"])
        chr_of = chr_map(room)
        bank = prg(0x3E, 0xDFFA + int(typ, 16))
        for sub in subs:
            s = int(sub, 16)
            p = rd(bank, 0xBF00 + s) << 8 | rd(bank, 0xBE00 + s)
            b0, dur = rd(bank, p), rd(bank, p + 1) + 1
            alt = b0 & 0x80
            seq = []
            for ph in range((b0 & 0x7F) + 1):
                fid = rd(bank, p + 2 + ph)
                e = {"mm4_anim": "0x%02X" % s, "state": ph, "duration": dur, "sprites": []}
                if not fid:
                    e["end"] = True
                    seq.append(e)
                    continue
                q = rd(bank, (0xBB00 if alt else 0xBA00) + fid) << 8 | rd(bank, (0xB900 if alt else 0xB800) + fid)
                n, pos = rd(bank, q) + 1, rd(bank, q + 1)
                pp = rd(bank, 0xBD00 + pos) << 8 | rd(bank, 0xBC00 + pos)
                for k in range(n):
                    tile, attr = rd(bank, q + 2 + 2 * k), rd(bank, q + 3 + 2 * k)
                    if tile not in chr_of:
                        sys.exit(f"stage {si} ${typ} sub ${sub}: tile ${tile:02X} not in room {room['room']}'s sprite CHR")
                    e["sprites"].append({"x": s8(rd(bank, pp + 2 * k + 1)), "y": s8(rd(bank, pp + 2 * k)), "tile": chr_of[tile],
                                         "chr": tile, "palette": attr & 3, "hflip": bool(attr & 0x40), "vflip": bool(attr & 0x80)})
                seq.append(e)
            out.append({"stage": si, "root": root, "type": typ, "sub": "0x%02X" % s, "room": room["room"], "why": why,
                        "anim_bank": "0x%02X" % bank, "desc_addr": "$%04X" % p, "sequence": seq})
    json.dump({"note": __doc__.split("\n\n")[0], "anims": out}, open(OUT, "w"), indent=1)
    open(OUT, "a").write("\n")
    print(f"{OUT}: {len(out)} anims")


if __name__ == "__main__":
    main()
