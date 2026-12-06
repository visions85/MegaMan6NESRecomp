#!/usr/bin/env python3
"""MM2, MM3 and MM4 weapon sprite data for the MM6 recomp (src/mm6_weapons_data.h).

Weapons 1-8 are MM2's (mm2_weapons.json), 9-19 MM3's (../mm3/mm3_weapons.json):
9 Needle, 10 Magnet, 11 Gemini, 12 Hard, 13 Top, 14 Snake, 15 Spark, 16 Shadow
(MM3 stage order), 17 Rush Coil, 18 Rush Jet, 19 Rush Marine. MM3 tile offsets
index the player's MM3 PRG+CHR (no header). MM3 sets left out (too many tiles
for $71-$7F, or MM6 has its own): Top Spin's spinning body $A3, Mega Man's
punch poses $AA/$AB/$AD, the teleport beam $13, the buster pellet $18, and
Rush Marine's ridden sets $DA-$DC.

Reads mm2_weapons.json (written from the MM2 disassembly) and emits sprite
layouts (offsets, tile ids, OAM attributes), frame durations, per-weapon tile
lists as MM2 PRG offsets (the tile graphics are read from the player's MM2 ROM
at runtime), Mega Man's colours per weapon and menu icon layouts. No ROM bytes
are copied.

MM6 keeps weapon shot tiles at sprite tiles $71-$7F (15 tiles). MM2 weapons use
up to 20; the rules below drop or merge frames so each weapon fits:
  Air Shooter: the deflect puff (type $3D) is left out (a deflected shot just goes).
  Crash Bomber: bomb blink frame 3 shows frame 2; explosion frame 3 shows frame 2.
Tile $8F is MM2's blank tile: sprites using it are dropped.

MM2's Items 1-3 (ids 9-11) are our weapons 20-22, after MM3's. Some sprite types
are drawn DY px below the object's origin (DY below): the MM6 object sits that
much higher than the original's y so that MM6's class-5 rest height (player
half-height 12 + the hitbox's half-height - 1) matches the original platform
top (Rush: MM3 rests Mega Man 14 px above Rush; Items: MM2's top y-4 / y-8).
Rush Marine's ridden sets $DA-$DC (Mega Man in the Marine, MM3 CHR bank 5) get
their own tile list k_wpn_ride_tile[], loaded at MM6 sprite tiles
WPN_RIDE_FIRST.. (Mega Man's own body tiles, hidden while he rides) instead of
$71-$7F; they are drawn relative to Mega Man, 15 px above the Marine object.

MM4 weapons 23-32 (../mm4/mm4_weapons.json; MM4 is CHR-RAM, so tile offsets
index the player's MM4 PRG, no header): 23 Flash Stopper, 24 Rain Flush, 25
Drill Bomb, 26 Pharaoh Shot, 27 Ring Boomerang, 28 Dust Crusher, 29 Dive
Missile, 30 Skull Barrier (MM4 stage order), 31 Wire, 32 Balloon. Their kinds
go to a second sprite bank pair (WPN_KINDS4_FIRST on; the first is full).
Fitting MM4 into $71-$7F (15 tiles):
  Flash Stopper: no sprites (during the stop B fires MM6's buster pellet).
  Rain Flush: + the rain drop $99 (drawn by C, WPN4_RAIN_TILE).
  Drill Bomb: the third frame's nose tile $9F dropped; the explosion (type $3B
    sub $62, tiles $60-$66) is MM6's own small explosion.
  Pharaoh Shot: the 6 spark frames (tile $6F) are blank; the first growing
    frame ($90) shows the second ($91).
  Dust Crusher: the burst's centre tile $6F dropped.
  Flash Stopper: the buster pellet (weapon 0's type $18), fired during the stop.
  Wire: the hook only (the first 2 sprites); the rope ($95 rising, $92
    hooked) is drawn by C (WPN4_ROPE_TILE, WPN4_ROPE_HOOKED_TILE).
  Balloon: the pop (sub $35) is MM6's small explosion; DY 13 (platform).

usage: gen_weapon_data.py [mm2_weapons.json] [out.h]
"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "mm2_weapons.json")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "../../../src/mm6_weapons_data.h")

FIRST_TILE, NTILES = 0x71, 15
BLANK = 0x8F
# MM2 weapon id -> (menu name in MM6's menu font, sprite types, frame merges {type: {anim: anim}}, icon (type, anim))
WEAPONS = {
    1: ("A.FIRE",   ["30"],       {},                      ("30", 4)),
    2: ("A.SHOOTR", ["31"],       {},                      ("31", 0)),
    3: ("L.SHIELD", ["32", "3B"], {},                      ("3B", 0)),
    4: ("B.LEAD",   ["33"],       {},                      ("33", 0)),
    5: ("Q.BOOMER", ["34", "3C"], {},                      ("34", 0)),
    6: ("T.STOPPR", ["37"],       {},                      ("37", 0)),
    7: ("M.BLADE",  ["36"],       {},                      ("36", 0)),
    8: ("C.BOMB",   ["35", "2F"], {"35": {3: 2}, "2F": {3: 2}}, ("35", 0)),
}

# MM3 weapon id -> (menu name, sprite types, merges, unused); order = our weapons 9-19
WEAPONS3 = [
    (2,  "N.CANNON", ["A2"]),
    (4,  "M.MISSIL", ["97", "9A", "9B"]),
    (1,  "G.LASER",  ["9F", "A0", "A1"]),
    (3,  "H.KNUCKL", ["AC", "AE", "71", "AF"]),
    (5,  "T.SPIN",   []),
    (6,  "S.SNAKE",  ["A5", "A6", "A7"]),
    (8,  "S.SHOCK",  ["9C", "9D"]),
    (10, "S.BLADE",  ["9E"]),
    (7,  "R.COIL",   ["D8"]),
    (11, "R.JET",    ["D7"]),
    (9,  "R.MARINE", ["D9", "DA", "DB", "DC"]),
]

# MM2 items (our weapons 20-22): id -> (menu name, sprite types, merges, icon)
ITEMS = {
    9:  ("ITEM 1", ["38"], {}, ("38", 0)),
    10: ("ITEM 2", ["39"], {}, ("39", 0)),
    11: ("ITEM 3", ["3A"], {}, ("3A", 0)),
}
# MM4 weapons 23-32: (MM4 id, menu name, sprite types, options)
WEAPONS4 = [
    (0xC, "F.STOPPR", ["18"], {"from": 0}),
    (0x4, "R.FLUSH",  ["36", "37"], {"extra": [0x99]}),
    (0x9, "D.BOMB",   ["46"], {"drop": [0x9F]}),
    (0xB, "P.SHOT",   ["4F", "47", "48", "49"], {"drop": [0x6F], "merge": {"4F": {6: 7}}}),
    (0x8, "R.BOOMER", ["45"], {}),
    (0xA, "D.CRUSHR", ["4A", "4B", "4C", "4D", "4E"], {"drop": [0x6F]}),
    (0x7, "D.MISSIL", ["40", "41", "42", "43", "44"], {}),
    (0xD, "S.BARRIR", ["50"], {}),
    (0x5, "WIRE",     ["3C", "3D"], {"first": 2, "extra": [0x95, 0x92]}),
    (0x6, "BALLOON",  ["3E", "3F"], {}),
]
# sprite type -> y offset of its frames (see the docstring)
DY = {"3E": 13, "3F": 13, "D7": 1, "D8": 1, "D9": 1, "38": 1, "39": 2, "3A": 5, "DA": -15, "DB": -15, "DC": -15}
RIDE = ("DA", "DB", "DC")
RIDE_FIRST, RIDE_MAX = 0x10, 0x40

def main():
    j = json.load(open(SRC))
    weapons = {w["id"]: w for w in j["weapons"]}
    j3 = json.load(open(os.path.join(HERE, "..", "mm3", "mm3_weapons.json")))
    weapons3 = {w["id"]: w for w in j3["weapons"]}
    spr, frames, kinds, infos, icons = [], [], [], [], []
    todo = [(2, wid, WEAPONS[wid], weapons[wid]) for wid in range(1, 9)]
    todo += [(3, wid, (name, types, {}, None), weapons3[wid]) for wid, name, types in WEAPONS3]
    todo += [(2, wid, ITEMS[wid], weapons[wid]) for wid in sorted(ITEMS)]
    j4 = json.load(open(os.path.join(HERE, "..", "mm4", "mm4_weapons.json")))
    weapons4 = {w["id"]: w for w in j4["weapons"]}
    todo += [(4, wid, (name, types, opt.get("merge", {}), opt), weapons4[wid]) for wid, name, types, opt in WEAPONS4]
    kinds4_first = None
    defines4 = []
    ride_of, ride_off = {}, []      # Marine ridden sets: chr -> MM6 tile, ROM offsets
    def ride_tile(s):
        c = (s.get("chr_bank_1k", 0), s["chr"])
        if c not in ride_of:
            if len(ride_of) == RIDE_MAX:
                sys.exit("ridden sets: more than %d tiles" % RIDE_MAX)
            ride_of[c] = RIDE_FIRST + len(ride_of)
            ride_off.append(s["tile"] - 16)
        return ride_of[c]
    for game, wid, spec, w in todo:
        name, types, merge, icon = spec
        opt = icon if game == 4 else {}
        if game == 4 and kinds4_first is None:
            kinds4_first = len(kinds)
        tile_of = {}          # MM2 chr -> MM6 tile
        tile_off = []         # PRG offsets of the tiles, in MM6 tile order
        def tile(s):
            c = s["chr"]
            if c not in tile_of:
                if len(tile_of) == NTILES:
                    sys.exit("%s: more than %d tiles" % (w["name"], NTILES))
                tile_of[c] = FIRST_TILE + len(tile_of)
                tile_off.append(s["tile"] - 16)
            return tile_of[c]
        first_kind = len(kinds)
        for t in types:
            sw = weapons4[opt["from"]] if "from" in opt else w
            seq = sw["sprite_types"][t]["frames"]["sequence"]
            m = merge.get(t, {})
            first_frame = len(frames)
            for f in seq:
                src = seq[m.get(f["anim_id"], f["anim_id"])]
                first = len(spr)
                for si, s in enumerate(src["sprites"]):
                    if s["chr"] == BLANK and game != 4:
                        continue
                    if game == 4 and (s["chr"] in opt.get("drop", []) or si >= opt.get("first", 99)):
                        continue
                    attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                    spr.append("{%d,%d,0x%02X,0x%02X}" % (s["x"], s["y"] + DY.get(t, 0),
                                                          ride_tile(s) if t in RIDE else tile(s), attr))
                frames.append("{%d,%d,%d,%d}" % (first, len(spr) - first, f["duration"], 1 if f.get("end") else 0))
            kinds.append("{0x%s,%d,%d}" % (t[:2], first_frame, len(seq)))
        if game == 4:
            # tiles drawn by C (the rain drops, the rope): from the weapon's page
            page = int(w["chr_90_9F_page"]["file"], 16)
            for c in opt.get("extra", []):
                tile({"chr": c, "tile": page + (c - 0x90) * 16})
            if wid == 4:
                defines4.append("#define WPN4_RAIN_TILE 0x%02X" % tile_of[0x99])
            if wid == 5:
                defines4.append("#define WPN4_ROPE_TILE 0x%02X" % tile_of[0x95])
                defines4.append("#define WPN4_ROPE_HOOKED_TILE 0x%02X" % tile_of[0x92])
        # icon: the sprites of one frame, drawn into a 16x16 BG cell at runtime
        first_icon = len(icons)
        if game == 2:
            it, ia = icon
            f = w["sprite_types"][it]["frames"]["sequence"][ia]
            for s in f["sprites"]:
                if s["chr"] == BLANK:
                    continue
                attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                icons.append("{%d,%d,0x%05X,0x%02X}" % (s["x"], s["y"], s["tile"] - 16, attr))
        elif w["menu_icon"]:
            # MM3's / MM4's menu icon (frame 0), centred on the cell (Rush's 24x24 head is cropped)
            sp = w["menu_icon"][0]["sprites"]
            cx = (min(s["x"] for s in sp) + max(s["x"] for s in sp) + 8) // 2
            cy = (min(s["y"] for s in sp) + max(s["y"] for s in sp) + 8) // 2
            for s in sp:
                attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                icons.append("{%d,%d,0x%05X,0x%02X}" % (s["x"] - cx, s["y"] - cy, s["tile"] - 16, attr))
        pal = [int(c, 16) for c in w["megaman_palette_sprite0_colors_1_3"]]
        offs = ",".join("0x%05X" % o for o in tile_off) or "0"
        infos.append('{"%s",%d,%d,%d,{%s},{0x%02X,0x%02X,0x%02X},%d,%d,%d}' % (
            name, first_kind, len(types), len(tile_off), offs, pal[0], pal[1], pal[2], first_icon, len(icons) - first_icon, game))
    out = [
        "/* Generated by tools/crossover/weapons/gen_weapon_data.py from mm2_weapons.json, mm3_weapons.json and mm4_weapons.json. Do not edit. */",
        "#ifndef MM6_WEAPONS_DATA_H", "#define MM6_WEAPONS_DATA_H", "#include <stdint.h>",
        "/* sprite: offset from the object origin (MM2's, drawn facing left), MM6 tile id",
        " * ($71-$7F), OAM attribute (palette, $40 hflip, $80 vflip) */",
        "typedef struct { int8_t x, y; uint8_t tile, attr; } WpnSpr;",
        "typedef struct { uint16_t spr; uint8_t n, dur, end; } WpnFrame;     /* one MM2 anim id */",
        "typedef struct { uint8_t type; uint16_t frame; uint8_t frames; } WpnKind;   /* one MM2 sprite type */",
        "/* icon sprite: offset, offset of its tile in the game's ROM (MM2 PRG / MM3 PRG+CHR / MM4 PRG), attribute */",
        "typedef struct { int8_t x, y; uint32_t off; uint8_t attr; } WpnIconSpr;",
        "typedef struct {",
        "    const char *name;                 /* menu name, MM6 menu font */",
        "    uint8_t kind, nkinds;              /* k_wpn_kind range */",
        "    uint8_t ntiles; uint32_t tile[%d]; /* ROM offsets of tiles $71.. (MM2 PRG / MM3 PRG+CHR / MM4 PRG) */" % NTILES,
        "    uint8_t pal[3];                    /* Mega Man's sprite palette 0 colours 1-3 */",
        "    uint8_t icon, nicon;               /* k_wpn_icon range */",
        "    uint8_t game;                      /* 2 MM2, 3 MM3, 4 MM4 */",
        "} WpnInfo;",
        "static const WpnSpr k_wpn_spr[] = {%s};" % ",".join(spr),
        "static const WpnFrame k_wpn_frame[] = {%s};" % ",".join(frames),
        "static const WpnKind k_wpn_kind[] = {%s};" % ",".join(kinds),
        "#define WPN_KINDS %d" % len(kinds),
        "#define WPN_KINDS4_FIRST %d    /* MM4 kinds: the second sprite bank pair */" % kinds4_first,
        "static const WpnIconSpr k_wpn_icon[] = {%s};" % ",".join(icons),
        "/* MM2 weapons 1-8: Heat, Air, Wood, Bubble, Quick, Flash, Metal, Crash;",
        " * MM3 weapons 9-19: Needle, Magnet, Gemini, Hard, Top, Snake, Spark, Shadow, Rush Coil, Jet, Marine;",
        " * MM2 items 20-22: Item-1, Item-2, Item-3;",
        " * MM4 weapons 23-32: Flash, Rain, Drill, Pharaoh, Ring, Dust, Dive, Skull, Wire, Balloon */",
        "#define WPN_COUNT %d" % len(infos),
        "/* Rush Marine's ridden sets: ROM offsets of MM6 sprite tiles WPN_RIDE_FIRST.. */",
        "#define WPN_RIDE_FIRST 0x%02X" % RIDE_FIRST,
        "#define WPN_RIDE_TILES %d" % len(ride_off),
        "static const uint32_t k_wpn_ride_tile[%d] = {%s};" % (len(ride_off), ",".join("0x%05X" % o for o in ride_off)),
        "\n".join(defines4),
        "static const WpnInfo k_wpn[%d] = {\n    %s};" % (len(infos), ",\n    ".join(infos)),
        "#endif",
    ]
    open(OUT, "w").write("\n".join(out) + "\n")
    print("wrote", OUT, "-", len(spr), "sprites,", len(frames), "frames,", len(kinds), "kinds")

if __name__ == "__main__":
    main()
