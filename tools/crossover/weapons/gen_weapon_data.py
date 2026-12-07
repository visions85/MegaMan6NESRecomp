#!/usr/bin/env python3
"""MM2, MM3, MM4, MM5 and MM1 weapon sprite data for the MM6 recomp (src/mm6_weapons_data.h).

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

MM5 weapons 33-42 (../mm5/mm5_weapons.json; MM5 is CHR-ROM: tile offsets index
the player's MM5 PRG + CHR, no header): 33 Gravity Hold, 34 Water Wave, 35
Power Stone, 36 Gyro Attack, 37 Star Crash, 38 Charge Kick, 39 Napalm Bomb,
40 Crystal Eye (MM5 stage order), 41 Super Arrow, 42 Beat. Their kinds go to
a third sprite bank pair (WPN_KINDS5_FIRST on). Mega Man's colours are read
from the MM5 ROM at run time (WpnInfo.pal_off: 01:$854B + 4 * menu cursor).
The menu icon is one of the weapon's own frames (MM5 draws its menu icons as
BG tiles of the menu screen, not decoded; Star Crash: one star; Gravity Hold's
only sprite is a blank tile, so its icon stays empty). MM5 weapons may have several TILE
SETS of up to 15 tiles each, all loaded at $71-$7F; the weapon file says which
set is shown (WpnDef.tileset), so sprites that never show together can share
tile ids:
  Gyro Attack: one set per propeller frame (18 tiles in all; one shot at a time).
  Crystal Eye: the eye (set 0) and its shards (set 1) never live together.
  Charge Kick: Mega Man's kick pose (MM5 sub $B0, 28 player tiles), one set per
    frame; drawn by C over MM6's hidden Mega Man while he slides.
  Beat: the blink frame 9 of sub $9C shows frame 0 (2 tiles); MM5's buster
    pellet (weapon 0's sub $18) is added: B fires it while Beat is out.
  Napalm Bomb: the explosion is MM5's own (sub $42, 7 tiles; 14 in all).

MM1 weapons 43-49 (../mm1/mm1_weapons.json; MM1 is CHR-RAM: tile offsets index
the player's MM1 PRG, no header): 43 Rolling Cutter, 44 Super Arm, 45 Ice
Slasher, 46 Hyper Bomb, 47 Fire Storm, 48 Thunder Beam, 49 Magnet Beam (MM1 $5F
ids 1 6 2 3 4 5 7). Their kinds go to a fourth sprite bank pair
(WPN_KINDS1_FIRST on). They use tile sets as MM5's do (WpnSet.raw: see the
header). MM1's sprite palette order differs (0F light dark 0F against MM6's 0F
0F light dark): tiles drawn with palettes 0-1 are remapped when poked (pixel
1/2/3 -> 2/3/1); palettes 2-3 are the MM1 room's, loaded in MM1's order by
mm6_crossover1.c, so those tiles stay raw. Fitting MM1 into $71-$7F (15 tiles):
  Thunder Beam (16): the vertical beams' near-empty tile $EB (5 px) shows $EE
    (8 px differ).
  Super Arm (17: block 16 + quarter): set 0 = the block of the Cut stage page
    (b1:$9600: its tiles $E8 $EA $EC-$EF are copies of $E0 $E2 $E4-$E7, so 10
    distinct tiles) + the quarter $FF; set 1 = Guts Man's stage
    block (MM1's page 6:$B2E1/$B2EC[5] = b1:$BE00, MM1 draws it with the room's
    palette 3 there) whose bottom-right tile $EF shows $E9 mirrored (20 of 64 px
    differ); set 2 = that stage's quarter (palette 3). Block and quarters
    never show together.
  Thunder Beam also breaks Guts blocks into Super Arm's quarters (MM1
    guts_block_pickup): those two kinds (6D, 56) are its sets 1 and 2.

usage: gen_weapon_data.py [mm2_weapons.json] [out.h]
"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
# MM1 weapons 43-49 (MM1_FRAMEWORK.md section 0): menu names; MM1 $5F ids 1 6 2 3 4 5 7
MM1_NAMES = ["R.CUTTER", "S.ARM", "I.SLASHR", "H.BOMB", "F.STORM", "T.BEAM", "M.BEAM"]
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
# MM5 weapons 33-42: (MM5 id, menu name, sprite types, options)
WEAPONS5 = [
    (0x7, "G.HOLD",   ["62"], {"icon": ("62", 0)}),
    (0x1, "W.WAVE",   ["B2"], {"icon": ("B2", 3)}),
    (0x6, "P.STONE",  ["AF"], {"icon": ("AF", 3)}),
    (0x2, "G.ATTACK", ["AA"], {"icon": ("AA", 0), "set_by_frame": ["AA"]}),
    (0x9, "S.CRASH",  ["B3", "AB"], {"icon": ("AB", 0), "icon_n": 1}),
    (0x8, "C.KICK",   ["B0"], {"icon": ("B0", 0), "set_by_frame": ["B0"]}),
    (0x4, "N.BOMB",   ["B1", "42"], {"icon": ("B1", 0)}),
    (0x3, "C.EYE",    ["AC", "AD"], {"icon": ("AC", 0), "set_by_kind": {"AD": 1}}),
    (0x5, "S.ARROW",  ["20"], {"icon": ("20", 0)}),
    (0xC, "BEAT",     ["9B", "9C"], {"icon": ("9C", 0), "merge": {"9C": {9: 0}}, "extra_kinds": [(0, "18")]}),
]
# MM1 weapons 43-49: sprite kinds (JSON sprite type; tile set; page: ROM offset of
# the tiles $E0-$EF the frames use instead of the JSON's; layout: the type whose
# frames are drawn; pal: sprite palette; merge: chr -> (chr shown, hflip $40); from:
# the weapon whose JSON has the type)
WEAPONS1 = {
    43: {"kinds": [{"type": "5B"}]},
    44: {"kinds": [{"type": "6C", "merge": {0xE8: (0xE0, 0), 0xEA: (0xE2, 0), 0xEC: (0xE4, 0), 0xED: (0xE5, 0),
                                            0xEE: (0xE6, 0), 0xEF: (0xE7, 0)}}, {"type": "6D"},
                   {"type": "32", "set": 1, "layout": "6C", "page": 0x7E00, "pal": 3, "merge": {0xEF: (0xE9, 0x40)}},
                   {"type": "56", "set": 2}]},
    45: {"kinds": [{"type": "5C"}]},
    46: {"kinds": [{"type": "5D"}, {"type": "5F"}]},
    47: {"kinds": [{"type": "60"}, {"type": "61"}]},
    48: {"kinds": [{"type": t, "merge": {0xEB: (0xEE, 0)}} for t in ("62", "63", "64", "65", "66", "67", "68", "69", "6A", "6B")] +
                  [{"type": "6D", "from": 44, "set": 1}, {"type": "56", "from": 44, "set": 2}]},
    49: {"kinds": [{"type": "5E"}]},
}
# MM5 menu cursor of each MM5 weapon id (01:$85E1 inverted): Mega Man's colours at 01:$854B + 4 * cursor
MM5_CURSOR = {0x1: 1, 0x2: 2, 0x3: 3, 0x4: 4, 0x5: 5, 0x6: 8, 0x7: 9, 0x8: 10, 0x9: 11, 0xC: 6}
MM5_PAL = 0x254B                    # 01:$854B in the headerless PRG
# sprite type -> y offset of its frames (see the docstring)
DY = {"20": -1, "3E": 13, "3F": 13, "D7": 1, "D8": 1, "D9": 1, "38": 1, "39": 2, "3A": 5, "DA": -15, "DB": -15, "DC": -15}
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
    j5 = json.load(open(os.path.join(HERE, "..", "mm5", "mm5_weapons.json")))
    weapons5 = {w["id"]: w for w in j5["weapons"]}
    todo += [(5, wid, (name, types, opt.get("merge", {}), opt), weapons5[wid]) for wid, name, types, opt in WEAPONS5]
    kinds4_first = kinds5_first = None
    sets, tset = [], []             # MM5 tile sets: (first, n) into tset (ROM offsets)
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
        opt = icon if game >= 4 else {}
        if game == 4 and kinds4_first is None:
            kinds4_first = len(kinds)
        if game == 5 and kinds5_first is None:
            kinds5_first = len(kinds)
        tile_of = {}          # MM2 chr -> MM6 tile
        tile_off = []         # PRG offsets of the tiles, in MM6 tile order
        set_of = [{} for _ in range(8)]    # MM5: per tile set, ROM offset -> MM6 tile
        set_off = [[] for _ in range(8)]
        cur_set = [0]
        def tile(s):
            if game == 5:     # MM5: keyed by the tile's ROM offset (CHR-ROM banks differ per sprite)
                d, o = set_of[cur_set[0]], set_off[cur_set[0]]
                if s["tile"] not in d:
                    if len(d) == NTILES:
                        sys.exit("%s set %d: more than %d tiles" % (w["name"], cur_set[0], NTILES))
                    d[s["tile"]] = FIRST_TILE + len(d)
                    o.append(s["tile"] - 16)
                return d[s["tile"]]
            c = s["chr"]
            if c not in tile_of:
                if len(tile_of) == NTILES:
                    sys.exit("%s: more than %d tiles" % (w["name"], NTILES))
                tile_of[c] = FIRST_TILE + len(tile_of)
                tile_off.append(s["tile"] - 16)
            return tile_of[c]
        first_kind = len(kinds)
        kind_src = [(weapons4[opt["from"]] if "from" in opt else w, t) for t in types]
        if game == 5:
            kind_src += [(weapons5[ew], et) for ew, et in opt.get("extra_kinds", [])]
        for sw, t in kind_src:
            seq = sw["sprite_types"][t]["frames"]["sequence"]
            m = merge.get(t, {})
            first_frame = len(frames)
            for f in seq:
                src = seq[m.get(f["anim_id"], f["anim_id"])]
                if game == 5:
                    cur_set[0] = src["anim_id"] if t in opt.get("set_by_frame", []) else opt.get("set_by_kind", {}).get(t, 0)
                first = len(spr)
                for si, s in enumerate(src["sprites"]):
                    if s["chr"] == BLANK and game < 4:
                        continue
                    if game == 4 and (s["chr"] in opt.get("drop", []) or si >= opt.get("first", 99)):
                        continue
                    attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                    spr.append("{%d,%d,0x%02X,0x%02X}" % (s["x"], s["y"] + DY.get(t, 0),
                                                          ride_tile(s) if t in RIDE else tile(s), attr))
                frames.append("{%d,%d,%d,%d}" % (first, len(spr) - first, f["duration"], 1 if f.get("end") else 0))
            kinds.append("{0x%s,%d,%d}" % (t[:2], first_frame, len(seq)))
        ntypes = len(kind_src)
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
        elif game == 5:
            # MM5: one of the weapon's frames, centred on the cell (cropped to 16 x 16)
            it, ia = opt["icon"]
            sp = w["sprite_types"][it]["frames"]["sequence"][ia]["sprites"][:opt.get("icon_n", 99)]
            cx = (min(s["x"] for s in sp) + max(s["x"] for s in sp) + 8) // 2
            cy = (min(s["y"] for s in sp) + max(s["y"] for s in sp) + 8) // 2
            for s in sp:
                attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                icons.append("{%d,%d,0x%05X,0x%02X}" % (s["x"] - cx, s["y"] - cy, s["tile"] - 16, attr))
        elif w["menu_icon"]:
            # MM3's / MM4's menu icon (frame 0), centred on the cell (Rush's 24x24 head is cropped)
            sp = w["menu_icon"][0]["sprites"]
            cx = (min(s["x"] for s in sp) + max(s["x"] for s in sp) + 8) // 2
            cy = (min(s["y"] for s in sp) + max(s["y"] for s in sp) + 8) // 2
            for s in sp:
                attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                icons.append("{%d,%d,0x%05X,0x%02X}" % (s["x"] - cx, s["y"] - cy, s["tile"] - 16, attr))
        pal = [int(c, 16) for c in w["megaman_palette_sprite0_colors_1_3"]] if game != 5 else [0, 0, 0]
        pal_off, first_set, nsets = 0, 0, 0
        if game == 5:
            pal_off = MM5_PAL + 4 * MM5_CURSOR[wid]
            nsets = max(i for i in range(8) if set_off[i]) + 1 if any(set_off) else 0
            first_set = len(sets)
            for i in range(nsets):
                sets.append("{%d,%d,0}" % (len(tset), len(set_off[i])))
                tset.extend(set_off[i])
            tile_off = set_off[0]
        offs = ",".join("0x%05X" % o for o in tile_off) or "0"
        infos.append('{"%s",%d,%d,%d,{%s},{0x%02X,0x%02X,0x%02X},%d,%d,%d,0x%05X,%d,%d}' % (
            name, first_kind, ntypes, len(tile_off), offs, pal[0], pal[1], pal[2], first_icon, len(icons) - first_icon, game,
            pal_off, first_set, nsets))
    # MM1 weapons 43-49 (../mm1/mm1_weapons.json; the fourth sprite bank pair)
    kinds1_first = len(kinds)
    j1 = json.load(open(os.path.join(HERE, "..", "mm1", "mm1_weapons.json")))
    weapons1 = {int(w["mod_weapon"]): w for w in j1["weapons"] if w["mod_weapon"] is not None}
    for k, name in zip(range(43, 50), MM1_NAMES):
        w = weapons1[k]
        spec = WEAPONS1[k]
        set_of = [{} for _ in range(4)]      # per tile set: ROM offset -> MM6 tile
        set_off = [[] for _ in range(4)]
        set_raw = [0] * 4
        first_kind = len(kinds)
        for kd in spec["kinds"]:
            t, st, page, merge1 = kd["type"], kd.get("set", 0), kd.get("page"), kd.get("merge", {})
            src_t = weapons1[kd.get("from", k)]["sprite_types"][kd.get("layout", t)]["frames"]
            seq = src_t["sequence"]
            first_frame = len(frames)
            for f in seq:
                first = len(spr)
                for s in f["sprites"]:
                    c, flip = s["chr"], 0
                    if c in merge1:
                        c, flip = merge1[c]
                    off = page + (c - 0xE0) * 16 if page is not None else s["tile"] - 16 + (c - s["chr"]) * 16
                    pal = kd.get("pal", s["palette"] & 3)
                    if pal >= 2:
                        set_raw[st] = 1
                    d, o = set_of[st], set_off[st]
                    if off not in d:
                        if len(d) == NTILES:
                            sys.exit("%s set %d: more than %d tiles" % (w["name"], st, NTILES))
                        d[off] = FIRST_TILE + len(d)
                        o.append(off)
                    attr = pal | (0x40 if s["hflip"] else 0) ^ flip | (0x80 if s["vflip"] else 0)
                    spr.append("{%d,%d,0x%02X,0x%02X}" % (s["x"], s["y"], d[off], attr))
                frames.append("{%d,%d,%d,%d}" % (first, len(spr) - first, max(1, f["duration"]), 1 if f.get("end") else 0))
            kinds.append("{0x%s,%d,%d}" % (t[:2], first_frame, len(seq)))
        # icon: one of the weapon's frames, centred on the cell (cropped to 16 x 16)
        first_icon = len(icons)
        it, ia = w["menu_icon"]["type"], w["menu_icon"]["anim_id"]
        sp = w["sprite_types"][it]["frames"]["sequence"][ia]["sprites"]
        cx = (min(s["x"] for s in sp) + max(s["x"] for s in sp) + 8) // 2
        cy = (min(s["y"] for s in sp) + max(s["y"] for s in sp) + 8) // 2
        for s in sp:
            attr = (s["palette"] & 3) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
            icons.append("{%d,%d,0x%05X,0x%02X}" % (s["x"] - cx, s["y"] - cy, s["tile"] - 16, attr))
        nsets = max(i for i in range(4) if set_off[i]) + 1
        first_set = len(sets)
        for i in range(nsets):
            sets.append("{%d,%d,%d}" % (len(tset), len(set_off[i]), set_raw[i]))
            tset.extend(set_off[i])
        pal = [int(c, 16) for c in w["megaman_palette_sprite0_colors_1_3"]]
        offs = ",".join("0x%05X" % o for o in set_off[0])
        infos.append('{"%s",%d,%d,%d,{%s},{0x%02X,0x%02X,0x%02X},%d,%d,1,0x00000,%d,%d}' % (
            name, first_kind, len(spec["kinds"]), len(set_off[0]), offs, pal[0], pal[1], pal[2], first_icon,
            len(icons) - first_icon, first_set, nsets))
    out = [
        "/* Generated by tools/crossover/weapons/gen_weapon_data.py from mm2_weapons.json, mm3_weapons.json, mm4_weapons.json, mm5_weapons.json and mm1_weapons.json. Do not edit. */",
        "#ifndef MM6_WEAPONS_DATA_H", "#define MM6_WEAPONS_DATA_H", "#include <stdint.h>",
        "/* sprite: offset from the object origin (MM2's, drawn facing left), MM6 tile id",
        " * ($71-$7F), OAM attribute (palette, $40 hflip, $80 vflip) */",
        "typedef struct { int8_t x, y; uint8_t tile, attr; } WpnSpr;",
        "typedef struct { uint16_t spr; uint8_t n, dur, end; } WpnFrame;     /* one MM2 anim id */",
        "typedef struct { uint8_t type; uint16_t frame; uint8_t frames; } WpnKind;   /* one MM2 sprite type */",
        "/* icon sprite: offset, offset of its tile in the game's ROM (MM2 PRG / MM3 PRG+CHR / MM4 PRG / MM5 PRG+CHR), attribute */",
        "typedef struct { int8_t x, y; uint32_t off; uint8_t attr; } WpnIconSpr;",
        "typedef struct {",
        "    const char *name;                 /* menu name, MM6 menu font */",
        "    uint8_t kind, nkinds;              /* k_wpn_kind range */",
        "    uint8_t ntiles; uint32_t tile[%d]; /* ROM offsets of tiles $71.. (MM2 PRG / MM3 PRG+CHR / MM4 PRG) */" % NTILES,
        "    uint8_t pal[3];                    /* Mega Man's sprite palette 0 colours 1-3 */",
        "    uint8_t icon, nicon;               /* k_wpn_icon range */",
        "    uint8_t game;                      /* 1 MM1, 2 MM2, 3 MM3, 4 MM4, 5 MM5 */",
        "    uint32_t pal_off;                  /* MM5: ROM offset of the 3 colours (pal[] unused) */",
        "    uint8_t set, nsets;                /* MM5 / MM1: k_wpn_set range (tile sets; set 0 = tile[]) */",
        "} WpnInfo;",
        "static const WpnSpr k_wpn_spr[] = {%s};" % ",".join(spr),
        "static const WpnFrame k_wpn_frame[] = {%s};" % ",".join(frames),
        "static const WpnKind k_wpn_kind[] = {%s};" % ",".join(kinds),
        "#define WPN_KINDS %d" % len(kinds),
        "#define WPN_KINDS4_FIRST %d    /* MM4 kinds: the second sprite bank pair */" % kinds4_first,
        "#define WPN_KINDS5_FIRST %d    /* MM5 kinds: the third sprite bank pair */" % kinds5_first,
        "#define WPN_KINDS1_FIRST %d    /* MM1 kinds: the fourth sprite bank pair */" % kinds1_first,
        "/* MM5 / MM1 tile sets: first entry in k_wpn_tset (ROM offsets of tiles $71..), count;",
        " * raw: MM1 tiles drawn with a room palette (2-3, MM1's colour order) are poked as they",
        " * are, the others (palettes 0-1, Mega Man's) with MM1's pixel values 1/2/3 -> 2/3/1 */",
        "typedef struct { uint16_t first; uint8_t n, raw; } WpnSet;",
        "static const WpnSet k_wpn_set[] = {%s};" % ",".join(sets),
        "static const uint32_t k_wpn_tset[] = {%s};" % ",".join("0x%05X" % o for o in tset),
        "static const WpnIconSpr k_wpn_icon[] = {%s};" % ",".join(icons),
        "/* MM2 weapons 1-8: Heat, Air, Wood, Bubble, Quick, Flash, Metal, Crash;",
        " * MM3 weapons 9-19: Needle, Magnet, Gemini, Hard, Top, Snake, Spark, Shadow, Rush Coil, Jet, Marine;",
        " * MM2 items 20-22: Item-1, Item-2, Item-3;",
        " * MM4 weapons 23-32: Flash, Rain, Drill, Pharaoh, Ring, Dust, Dive, Skull, Wire, Balloon;",
        " * MM5 weapons 33-42: Gravity, Water, Stone, Gyro, Star, Charge, Napalm, Crystal, Super Arrow, Beat;",
        " * MM1 weapons 43-49: Cutter, Super Arm, Ice, Bomb, Fire, Thunder, Magnet */",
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
