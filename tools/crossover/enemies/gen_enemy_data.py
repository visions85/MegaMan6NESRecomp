#!/usr/bin/env python3
"""Generate src/mm6_enemies_data.h from mm2_stage0-3.json, mm2_stage4-7.json and
../bosses/mm2_bosses.json: the MM2 enemy placements, per-room sprite CHR pages
and colours, and every enemy type's sprite frames, for the C-driven MM2
enemies in MM6 (mm6_enemies.c); plus each Robot Master as one kind.

Boss kinds: the body of boss k (stage k) is kind $80+k, its MM2 sprite types
in order with their anim ids offset (BOSS_<NAME>_<TYPE> = first anim id of
that sprite type); projectile j of boss k is kind $90+4k+j.

MM4 (stages 16-23, crossover id = MM4 stage + 16) from ../mm4/mm4_stage0-3.json,
mm4_stage4-7.json and mm4_bosses.json, as MM3: one kind per (stage, placed MM4 type)
holding its descendants' anims (+ mm4_extra_anims.json, from gen_mm4_extra_anims.py),
rooms = MM4 sections, tiles = MM4 PRG offsets. MM5 (stages 24-31) the same way from ../mm5
(+ mm5_extra_anims.json, from gen_mm5_extra_anims.py), tiles = MM5 CHR-ROM offsets.

MM3 (stages 8-15, crossover id = MM3 stage + 8) from ../mm3/mm3_stage0-3.json
and mm3_stage4-7.json: one kind per (stage, MM3 type), every MM3 animation as a
run of frames (Mm2Anim), and per room the exact sprite tiles its enemies draw
(Mm2Tile: tile id in $A0-$FF, MM3 file offset): tiles that can be on screen
together get different ids (greedy colouring per stage).

Holds only file offsets into the player's Mega Man 2 / 3 (USA) ROMs, positions,
sizes, timings and NES colour numbers.

usage: gen_enemy_data.py [out.h]   (default: ../../../src/mm6_enemies_data.h)
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "..", "src", "mm6_enemies_data.h")
HDR = 16  # iNES header in the JSON file offsets
# drawn by MM6 itself: its explosion and pickups replace MM2's; doors are not converted.
# $2D (Heat Man's Crash Bomber walls) is drawn: MM2 shows it as a 16x32 sprite filling the gap
# under a BG pillar (verified in fceux; mm6_enemies_quick.c ai_crash_wall), like Flash's $57
BLANK = {0x8F}   # MM2 sprite tiles that are all colour 0: sprites using them are dropped
NOT_DRAWN = {"06", "76", "77", "78", "79", "7A", "7B", "2F"}
# objects an MM2 enemy creates (from the behaviour notes); a stage gets every child of its kinds
CHILDREN = {
    "02": ["01"], "03": ["04"], "07": ["08"], "0A": ["0B"], "0C": ["0D"], "14": ["15"], "17": ["18"],
    "1C": ["19", "1A", "1B", "2E"], "19": ["1B"], "1E": ["1F"], "21": ["22"], "23": ["24"], "2A": ["29"],
    "2B": ["2C"], "30": ["52"], "31": ["32", "33"], "37": ["38"], "38": ["3A"], "3A": ["3B", "3C"],
    "3E": ["3D"], "3D": ["3F"], "40": ["44", "45"], "41": ["44", "45"], "47": ["48", "49"],
    "34": ["35"], "4B": ["4D"], "4C": ["4D"], "4E": ["35", "4F"], "4F": ["35"], "50": ["51"],
}


def hexnum(v):
    if isinstance(v, int):
        return v
    v = v.strip().lstrip("$")
    return int(v, 16)


def frames_of(t):
    """anim_id -> (duration, sprites) for one type, from either JSON flavour."""
    f = t.get("frames") or {}
    seq = f["sequence"] if "sequence" in f else [e for v in f.values() if isinstance(v, list) for e in v if isinstance(e, dict)]
    out = {}
    for e in seq:
        a = e.get("anim_id")
        if a is None or a in out:
            continue
        out[a] = (max(1, int(e.get("duration", 1))), [s for s in e.get("sprites", []) if s["chr"] not in BLANK])
    return out


MM3_HDR = 16
# MM3 placed items -> drawn by MM6 (mm6_enemies.c maps them to MM6's items); boss intro objects: later
MM3_ITEMS = {"50", "51", "52", "53", "54", "55"}
MM3_SKIP = MM3_ITEMS | {"47", "48", "49", "4A", "4B", "4C", "4D", "4E", "74", "78"}
# kinds that appear without a list entry: crossover stage -> {type: screens}
MM3_LOOSE = {9: {"A2": range(0x0C, 0x10)}, 10: {"A1": range(0x0B, 0x0F)}}


def mm3_anims(t):
    """[(mm3 anim number, [(duration, sprites), ...]), ...] in anim order, for either MM3 JSON flavour."""
    seq = (t.get("frames") or {}).get("sequence") or []
    out = {}
    for e in seq:
        if "mm3_anim" in e or "mm4_anim" in e or "mm5_anim" in e or "mm1_anim" in e:
            a = e.get("mm3_anim", e.get("mm4_anim", e.get("mm5_anim", e.get("mm1_anim"))))
            a, i = int(str(a), 16), int(e.get("state", 0))
        else:
            a, i = int(e["anim_id"]), int(e.get("frame_index", e.get("anim_state", 0)))
        out.setdefault(a, {})
        if i not in out[a]:
            out[a][i] = (max(1, int(e.get("duration", 1))), [] if e.get("end") else e.get("sprites", []))
    return [(a, [out[a][i] for i in sorted(out[a])]) for a in sorted(out)]


MM3_WEAK6 = [0xC, 0xB, 0x9, 0xA, 0x5, 0x7, 0x8, 0x6]   # MM6 weapon each MM3 boss is weak to (stand-in for MM3's)
MM3_W = ["buster", "gemini_laser", "needle_cannon", "hard_knuckle", "magnet_missile", "top_spin", "search_snake",
         "spark_shock", "shadow_blade"]
PROBE = {0x1E: (15, 16), 0x00: (7, 12), 0x26: (16, 20)}   # MM3 floor probe config -> (x, y)


# shared anims a boss AI uses that would otherwise not fit (in order before the rest)
COMMON_FIRST = {"Shadow Man": ("0X5A",)}   # slide dust


def mm3_bosses():
    return json.load(open(os.path.join(HERE, "..", "mm3", "mm3_bosses.json")))["bosses"]


def mm3_boss_type(b):
    """The Robot Master as one MM3 kind (type $47+stage): body and projectile anims, plus the
    shared ones ($59 impact, $5A dust, $5B debris) while they fit in 96 tiles."""
    seq = []
    def add(t):
        seq.extend(t["frames"]["sequence"])
    for grp in ("sprite_types", "projectile_sprite_types"):
        for t in b[grp].values():
            add(t)
    have = {sp["tile"] for e in seq for sp in e.get("sprites", [])}
    common = b["common_sprite_types"]
    for key in sorted(common, key=lambda k: (k.upper() not in COMMON_FIRST.get(b["name"], ()), int(k, 16))):
        t = common[key]
        more = {sp["tile"] for e in t["frames"]["sequence"] for sp in e.get("sprites", [])}
        if len(have | more) <= 96:
            add(t); have |= more
    main = b["contact_damage"][b["routine"]]["damage"]
    return {"name": b["name"], "frames": {"sequence": seq}, "hitbox": b["hitbox"], "hp": b["hp"],
            "contact_damage": main, "weapon_damage": {"buster": b["weapon_damage"]["buster"]["damage"]}}


def mm3_data():
    """MM3 stages 8-15: [(name, rooms, objs, kinds)] with rooms = (first, last, pal2, pal3, [tile ids per offset]),
    kinds = [(type, row dict)] whose sprites carry the stage's tile ids."""
    a = json.load(open(os.path.join(HERE, "..", "mm3", "mm3_stage0-3.json")))
    b = json.load(open(os.path.join(HERE, "..", "mm3", "mm3_stage4-7.json")))
    out = []
    for src in (a, b):
        for st in src["stages"]:
            si = int(st["stage"])
            types = dict(src["types"])
            k = si + 8
            boss = mm3_bosses()[si]
            btype = "%02X" % (0x47 + si)
            types[btype] = mm3_boss_type(boss)
            rooms = []
            for r in st["rooms"]:
                pal = r["sprite_palettes"]
                rooms.append((r["screens"][0], r["screens"][1], pal[2], pal[3]))
            objs = [(o["screen"], o["x"], o["y"], o["type"].upper()) for o in st["objects"]]
            children = {}
            for tk, t in types.items():
                if t.get("parent"):
                    children.setdefault(t["parent"].upper(), []).append(tk.upper())
            def closure(start):
                res, todo = set(start), list(start)
                while todo:
                    for c in children.get(todo.pop(), []):
                        if c not in res:
                            res.add(c); todo.append(c)
                return res
            # children are spawned as their parent's kind (the 4-7 file already keeps their anims there):
            # a parented pseudo type's anims join its parent's
            merged = {}
            for tk, t in types.items():
                if t.get("parent"):
                    merged.setdefault(t["parent"].upper(), []).append(tk.upper())
            children = {}
            loose = MM3_LOOSE.get(k, {})
            room_kinds = []
            for first, last, _, _ in rooms:
                ks = closure({o[3] for o in objs if first <= o[0] <= last} - MM3_SKIP)
                ks |= {t for t, scr in loose.items() if any(first <= x <= last for x in scr)}
                if first <= boss["room"]["screen"] <= last:
                    ks.add(btype)
                room_kinds.append({x for x in ks if x in types})
            ks = sorted(set().union(*room_kinds), key=lambda x: int(x, 16))
            anims = {}
            for x in ks:
                al = mm3_anims(types[x])
                have = {an for an, _ in al}
                for c in merged.get(x, []):
                    for an, fr in mm3_anims(types[c]):
                        if an not in have:
                            al.append((an, fr)); have.add(an)
                anims[x] = sorted(al)
            def tiles(x):
                return {sp["tile"] - MM3_HDR for _, fr in anims[x] for _, spr in fr for sp in spr}
            # colour: tiles on screen together (same room) get different ids
            need = [set().union(*[tiles(x) for x in rk]) if rk else set() for rk in room_kinds]
            for ri, n in enumerate(need):
                if len(n) > 96:
                    print(f"{st['name']} room {ri}: {len(n)} tiles (> 96): some will be wrong")
            ids = {}
            for off in sorted(set().union(*need) if need else set(), key=lambda o: (-sum(o in n for n in need), o)):
                used = {ids[o] for ri, n in enumerate(need) if off in n for o in n if o in ids}
                free = [i for i in range(0xA0, 0x100) if i not in used]
                ids[off] = free[0] if free else 0xFF
            room_rows = []
            for ri, (first, last, p2, p3) in enumerate(rooms):
                room_rows.append((first, last, p2, p3, sorted((ids[o], o) for o in need[ri])))
            kinds = []
            for x in ks:
                t = types[x]
                wd = t.get("weapon_damage") or {}
                bus = wd.get("buster", 0)
                bus = bus if isinstance(bus, int) else 0
                hb = t.get("hitbox")
                if isinstance(hb, dict):
                    wr = hb.get("weapon_range") or [8, 8]
                    hb = [2 * wr[0], 2 * wr[1]]
                hb = hb or [16, 16]
                hp = t.get("hp", 1)
                hp = hp if isinstance(hp, int) else 255
                kinds.append((x, {"name": t.get("name", ""), "anims": anims[x], "hit": hb, "contact": int(t.get("contact_damage") or 0),
                                  "buster": bus, "hp": hp}))
            out.append((k, st["name"].split()[0].lower(), room_rows, objs, kinds, ids))
    return sorted(out)


# ---- MM4 (stages 16-23, crossover id = MM4 stage + 16) ----
MM4_HDR = 16
MM4_ITEMS = {"C1"}                     # placed pickups: MM6's items (sub-type in Mm2Obj.secondary)
MM4_SKIP = MM4_ITEMS | {"B8", "C2"}     # intro shell (MM6's boss room runs the intro); adaptor item (weapons step)
MM4_W = ["buster", "rush_coil", "rush_jet", "rush_marine", "rain_flush", "wire", "balloon", "dive_missile",
         "ring_boomerang", "drill_bomb", "dust_crusher", "pharaoh_shot", "flash_stopper", "skull_barrier"]
# MM6 weapon (shot byte high nibble) each MM4 boss is weak to, a stand-in for MM4's weakness:
# Bright Wind, Toad Flame, Drill Yamato, Pharaoh Blizzard, Ring Centaur, Dust Tomahawk, Dive Plant, Skull Knight
MM4_WEAK6 = [0x6, 0x8, 0x5, 0x7, 0xC, 0xB, 0x9, 0xA]


def mm4_bosses():
    return json.load(open(os.path.join(HERE, "..", "mm4", "mm4_bosses.json")))["bosses"]


def mm4_boss_type(b):
    """The Robot Master as one MM4 kind (its routine type): body and projectile anims (MM6 draws
    its own hit flash instead of MM4's $DF spark)."""
    seq = []
    for grp in ("sprite_types", "projectile_sprite_types"):
        for t in b[grp].values():
            seq.extend(t["frames"]["sequence"])
    main = b["contact_damage"][b["routine"]]["damage"]
    return {"name": b["name"], "frames": {"sequence": seq}, "hitbox": b["hitbox"], "hp": b["hp"],
            "contact_damage": main, "weapon_damage": {"buster": b["weapon_damage"]["buster"]["damage"]},
            "spawn_flags": "0x90", "body_anims": [int(a, 16) for a in b["sprite_types"]]}


def mm4_data():
    """MM4 stages 16-23 as mm3_data: [(k, name, rooms, objs, kinds, ids)]; rooms are MM4 sections
    (first, last MM4 screen), objs carry the MM4 screen (MM6 page: mm6x4_layout at run time).
    Kinds are the placed types; every descendant's anims join its root kind (children are
    spawned as the parent's kind), by MM4 anim id; so do the anims gen_mm4_extra_anims.py
    decoded for it (mm4_extra_anims.json: effects and forms the research left out)."""
    a = json.load(open(os.path.join(HERE, "..", "mm4", "mm4_stage0-3.json")))
    b = json.load(open(os.path.join(HERE, "..", "mm4", "mm4_stage4-7.json")))
    extra = json.load(open(os.path.join(HERE, "mm4_extra_anims.json")))["anims"]
    out = []
    for src, other in ((a, b), (b, a)):
        for st in src["stages"]:
            si = int(st["stage"])
            k = si + 16
            types = {kk.upper(): t for kk, t in other["types"].items()}
            types.update({kk.upper(): t for kk, t in src["types"].items()})
            boss = mm4_bosses()[si]
            btype = "%02X" % int(boss["routine"], 16)
            types[btype] = mm4_boss_type(boss)
            # a child's anims join every kind that spawns it: its "parent" and the placed roots in
            # "parents" (e.g. $51's spread is fired by $50, $56, $5C and $65), from both files
            children = {}
            for f in (a, b):
                for tk, t in f["types"].items():
                    tk = tk.upper()
                    for par in [t.get("parent") or ""] + list(t.get("parents") or []):
                        par = par.upper()
                        if par in types and tk != btype and tk not in children.setdefault(par, []):
                            children[par].append(tk)
            def desc(x):
                res, todo = [], [x]
                while todo:
                    for c in children.get(todo.pop(), []):
                        if c not in res and c != x:
                            res.append(c); todo.append(c)
                return res
            rooms = [(r["screens"][0], r["screens"][1], r["sprite_palettes"][2], r["sprite_palettes"][3]) for r in st["rooms"]]
            objs = []
            for o in st["objects"]:
                t = o["type"].upper()
                if t in MM4_SKIP - MM4_ITEMS:
                    continue
                sub = int(str(o.get("sub_type") or "0"), 16) if t in MM4_ITEMS or t == "80" else 0
                objs.append((o["screen"], o["x"], o["y"], t, sub))
            bscr = boss["room"]["screen"]
            room_kinds = []
            for first, last, _, _ in rooms:
                ks = {o[3] for o in objs if first <= o[0] <= last and o[3] not in MM4_ITEMS}
                if first <= bscr <= last:
                    ks.add(btype)
                room_kinds.append({x for x in ks if x in types})
            ks = sorted(set().union(*room_kinds), key=lambda x: int(x, 16))
            anims = {}
            for x in ks:
                al = mm3_anims(types[x])
                have = {an: fr for an, fr in al}
                for c in desc(x):
                    for an, fr in mm3_anims(types[c]):
                        if an not in have:
                            al.append((an, fr)); have[an] = fr
                        elif have[an] != fr:
                            print(f"MM4 {st['name']}: ${x} child ${c} anim ${an:02X} differs from the parent's: parent's kept")
                for e in extra:                   # anims the research left out (mm4_extra_anims.json)
                    if e["stage"] == si and e["root"] == x:
                        for an, fr in mm3_anims({"frames": {"sequence": e["sequence"]}}):
                            if an not in have:
                                al.append((an, fr)); have[an] = fr
                anims[x] = sorted(al)
            def tiles(x, only=None):
                return {sp["tile"] - MM4_HDR for an, fr in anims[x] if only is None or an in only for _, spr in fr for sp in spr}
            # tiles that can be on screen together need different ids: per room, every normal kind's
            # tiles, the boss's projectiles and ONE body anim of the boss (the body shows one anim at a
            # time; mm6_enemies.c re-uploads a frame's tiles when it is shown)
            bt = types.get(btype, {})
            body = set(bt.get("body_anims", ()))
            groups, need = [], []
            for rk in room_kinds:
                base = set().union(*[tiles(x) for x in rk if x != btype]) if rk else set()
                if btype in rk:
                    base |= tiles(btype, set(an for an, _ in anims[btype]) - body)
                    gs = [base | tiles(btype, {an}) for an in sorted(body)]
                else:
                    gs = [base]
                groups.append(gs)
                need.append(set().union(*gs) if gs else set())
            conflict = {}
            for gs in groups:
                for g in gs:
                    for o in g:
                        conflict.setdefault(o, set()).update(g)
            ids = {}
            for off in sorted(set().union(*need) if need else set(), key=lambda o: (-sum(o in n for n in need), o)):
                used = [ids[o] for o in conflict[off] if o in ids]
                free = [i for i in range(0xA0, 0x100) if i not in used]
                # overflow: share the id that clashes least (the frame shown last gets its tile back)
                ids[off] = free[0] if free else min(range(0xA0, 0x100), key=lambda i: (used.count(i), i))
            for ri, gs in enumerate(groups):
                worst = max((len(g) for g in gs), default=0)
                if worst > 96:
                    print(f"MM4 {st['name']} room {ri} (screens {rooms[ri][0]}-{rooms[ri][1]}): {worst} tiles on screen at once (> 96 by {worst - 96}),"
                          f" kinds {' '.join(sorted(room_kinds[ri]))}: tiles shared, re-uploaded when a frame is shown")
            intro = tiles(btype, {int(boss["init"]["intro"]["intro_anim"], 16)}) if btype in anims else set()
            room_rows = [(first, last, p2, p3, sorted(((ids[o], o) for o in need[ri]), key=lambda t: (t[1] in intro, t)))
                         for ri, (first, last, p2, p3) in enumerate(rooms)]
            kinds = []
            for x in ks:
                t = types[x]
                bus = (t.get("weapon_damage") or {}).get("buster", 0)
                bus = bus if isinstance(bus, int) else 0
                hb = t.get("hitbox") or [16, 16]
                hp = t.get("hp")
                hp = 0x7F if not isinstance(hp, int) or (hp == 0 and not bus) else min(hp, 0x7F)
                sf = int(str(t.get("spawn_flags") or "0x90"), 16)
                kinds.append((x, {"name": t.get("name", ""), "anims": anims[x], "hit": hb, "contact": int(t.get("contact_damage") or 0),
                                  "buster": bus, "hp": hp, "sflags": sf}))
            out.append((k, st["name"].split()[0].lower(), room_rows, objs, kinds, ids))
    return sorted(out)


# ---- MM5 (stages 24-31, crossover id = MM5 stage + 24) ----
# MM5 runs MM4's engine: as mm4_data, with MM5's research (../mm5). Sprite tiles are CHR-ROM
# tiles (file offsets into the MM5 file; minus the header = offsets into PRG + CHR as
# mm6_crossover_mm5() holds them), keyed by offset (two types may share a tile id with
# different art: the offset tells them apart).
MM5_HDR = 16
MM5_ITEMS = {"B6"}                      # placed pickups ($72-$78: MM6's items; $79-$80 Beat plates: kind B6)
MM5_SKIP = {"B3"}                       # intro shell (MM6's boss room runs the intro)
MM5_PLATES = range(0x79, 0x81)          # B6 sub-types M E G A M A N V (anims $79-$80)
MM5_W = ["buster", "water_wave", "gyro_attack", "crystal_eye", "napalm_bomb", "super_arrow", "power_stone",
         "gravity_hold", "charge_kick", "star_crash", "rush_coil", "rush_jet", "beat"]
# MM6 weapon (shot byte high nibble) standing in for each MM5 boss's weakness (each used once):
# Gravity Plant (shield ~ Star Crash), Wave Knight, Stone Flame (~ Napalm), Gyro Blizzard,
# Star Wind (~ Water Wave), Charge Yamato (~ Power Stone), Napalm Tomahawk, Crystal Centaur
MM5_WEAK6 = [0x9, 0xA, 0x8, 0x7, 0x6, 0x5, 0xB, 0xC]


def mm5_bosses():
    return json.load(open(os.path.join(HERE, "..", "mm5", "mm5_bosses.json")))["bosses"]


def mm5_boss_type(b):
    """The Robot Master as one MM5 kind (its routine type): body and projectile anims (MM6 blinks
    the body on a hit instead of MM5's hit-flash record)."""
    seq = []
    for grp in ("sprite_types", "projectile_sprite_types"):
        for t in b[grp].values():
            seq.extend(t["frames"]["sequence"])
    main = b["contact_damage"][b["routine"]]["damage"]
    return {"name": b["name"], "frames": {"sequence": seq}, "hitbox": b["hitbox"], "hp": b["hp"],
            "contact_damage": main, "weapon_damage": {"buster": b["weapon_damage"]["buster"]["damage"]},
            "spawn_flags": "0x00", "body_anims": [int(a, 16) for a in b["sprite_types"]]}


def mm5_data():
    """MM5 stages 24-31 as mm4_data: [(k, name, rooms, objs, kinds, ids)]; rooms are MM5 rooms
    (first, last MM5 screen; MM6 page via mm6x5_layout at run time), tiles keyed by CHR-ROM offset.
    A kind also holds the anims gen_mm5_extra_anims.py decoded for it (mm5_extra_anims.json:
    shots, forms and effects the research left out)."""
    a = json.load(open(os.path.join(HERE, "..", "mm5", "mm5_stage0-3.json")))
    b = json.load(open(os.path.join(HERE, "..", "mm5", "mm5_stage4-7.json")))
    extra = json.load(open(os.path.join(HERE, "mm5_extra_anims.json")))["anims"]
    # MM5 type ids are global (one AI table, one anim bank per type): both files describe them;
    # a type in both keeps the union of their anims
    gtypes = {}
    for f in (a, b):
        for tk, t in f["types"].items():
            tk = tk.upper()
            if tk not in gtypes:
                gtypes[tk] = dict(t)
                gtypes[tk]["frames"] = {"sequence": list((t.get("frames") or {}).get("sequence") or [])}
            else:
                have = {(e.get("mm5_anim"), e.get("state")) for e in gtypes[tk]["frames"]["sequence"]}
                gtypes[tk]["frames"]["sequence"] += [e for e in (t.get("frames") or {}).get("sequence") or []
                                                     if (e.get("mm5_anim"), e.get("state")) not in have]
    children = {}
    for f in (a, b):
        for tk, t in f["types"].items():
            tk = tk.upper()
            for par in [t.get("parent") or ""] + list(t.get("parents") or []):
                par = par.upper()
                if par and par != tk and tk not in children.setdefault(par, []):
                    children[par].append(tk)
    out = []
    for src in (a, b):
        for st in src["stages"]:
            si = int(st["stage"])
            k = si + 24
            types = dict(gtypes)
            boss = mm5_bosses()[si]
            btype = "%02X" % int(boss["routine"], 16)
            types[btype] = mm5_boss_type(boss)
            # the plates: only their anims (the other items are MM6's)
            types["B6"] = {"name": "Beat plate", "frames": {"sequence": [e for e in gtypes["B6"]["frames"]["sequence"]
                                                                         if int(e["mm5_anim"], 16) in MM5_PLATES]},
                           "hitbox": [16, 16], "hp": 0, "contact_damage": 0, "weapon_damage": {"buster": 0}, "spawn_flags": "0x80"}
            def desc(x):
                res, todo = [], [x]
                while todo:
                    for c in children.get(todo.pop(), []):
                        if c not in res and c != x and c != btype:
                            res.append(c); todo.append(c)
                return res
            rooms = [(r["screens"][0], r["screens"][1], r["sprite_palettes"][2], r["sprite_palettes"][3]) for r in st["rooms"]]
            objs = []
            for o in st["objects"]:
                if not o.get("type"):
                    continue                  # list commands (codes >= $C0)
                t = o["type"].upper()
                if t in MM5_SKIP:
                    continue
                sub = int(str(o.get("sub_type") or "0"), 16) if t in MM5_ITEMS else 0
                objs.append((o["screen"], o["x"], o["y"], t, sub))
            bscr = boss["room"]["screen"]
            room_kinds = []
            for first, last, _, _ in rooms:
                ks = {o[3] for o in objs if first <= o[0] <= last and (o[3] not in MM5_ITEMS or o[4] in MM5_PLATES)}
                if first <= bscr <= last:
                    ks.add(btype)
                room_kinds.append({x for x in ks if x in types})
            ks = sorted(set().union(*room_kinds), key=lambda x: int(x, 16))
            anims, owner = {}, {}             # owner[x][anim] = the MM5 type (or boss part) that shows it
            for x in ks:
                al = mm3_anims(types[x])
                if x == "B6":                     # only this stage's plate(s)
                    subs = {o[4] for o in objs if o[3] == "B6"}
                    al = [(an, fr) for an, fr in al if an in subs]
                have = {an: fr for an, fr in al}
                owner[x] = {an: x for an, _ in al}
                if x == btype:                    # the boss: body anims one at a time, each projectile its own
                    for grp in ("projectile_sprite_types",):
                        for pt, t in boss[grp].items():
                            for an, _ in mm3_anims(t):
                                owner[x][an] = "P" + pt
                for c in ([] if x in ("B6", btype) else desc(x)):
                    for an, fr in mm3_anims(types[c]):
                        if an not in have:
                            al.append((an, fr)); have[an] = fr; owner[x][an] = c
                        elif have[an] != fr:
                            print(f"MM5 {st['name']}: ${x} child ${c} anim ${an:02X} differs from the parent's: parent's kept")
                for e in extra:                   # anims the research left out (mm5_extra_anims.json)
                    if e["stage"] == si and e["root"] == x:
                        for an, fr in mm3_anims({"frames": {"sequence": e["sequence"]}}):
                            if an not in have:
                                al.append((an, fr)); have[an] = fr; owner[x][an] = e["type"]
                            elif have[an] != fr:
                                print(f"MM5 {st['name']}: ${x} extra anim ${an:02X} (type ${e['type']}) differs from the kind's: kind's kept")
                anims[x] = sorted(al)
            def tiles(x, only=None):
                return {sp["tile"] - MM5_HDR for an, fr in anims[x] if only is None or an in only for _, spr in fr for sp in spr}
            # Tiles that can be on screen together need different ids. A room within 96 tiles: all
            # of them. A bigger room: an object shows one anim at a time, so two tiles used only by
            # different big anims (> 8 tiles; frames of anims > 32) of the same object type (one owner: a placed type,
            # one of its child types, the boss body or one boss projectile) may share an id;
            # mm6_enemies.c re-uploads a frame's tiles when it is shown (show_tiles).
            SMALL, FRAMEWISE = 8, 32
            conflict, need, worst = {}, [], []
            for rk in room_kinds:
                allt = set().union(*[tiles(x) for x in rk]) if rk else set()
                need.append(allt)
                if len(allt) <= 96:
                    for o in allt:
                        conflict.setdefault(o, set()).update(allt)
                    worst.append(len(allt))
                    continue
                users = {}                        # tile -> {(owner, anim or None for small)}
                ri = len(need) - 1
                count = {x: sum(1 for o in objs if o[3] == x and rooms[ri][0] <= o[0] <= rooms[ri][1]) for x in rk}
                for x in rk:
                    fw = FRAMEWISE if x == btype or count[x] <= 1 else 1 << 16   # frame by frame: one object only
                    for an, fr in anims[x]:
                        ts = {sp["tile"] - MM5_HDR for _, spr in fr for sp in spr}
                        for fi, (_, spr) in enumerate(fr):
                            # an anim of more than FRAMEWISE tiles of a type placed once in the room
                            # (big bodies: Star's crawling cannon, the missile heavy) shares ids frame by frame
                            key = (x, owner[x][an], None if len(ts) <= SMALL else (an, fi) if len(ts) > fw else an)
                            for t in {sp["tile"] - MM5_HDR for sp in spr}:
                                users.setdefault(t, set()).add(key)
                def together(u, v):
                    return any(p[:2] != q[:2] or p[2] is None or q[2] is None or p[2] == q[2] for p in users[u] for q in users[v])
                tl = sorted(allt)
                for u in tl:
                    cu = conflict.setdefault(u, set())
                    for v in tl:
                        if u == v or together(u, v):
                            cu.add(v)
                # the most on screen at once: small tiles + per owner its biggest anim
                small = {t for t, us in users.items() if any(p[2] is None for p in us)}
                big = {}
                for t, us in users.items():
                    for p in us:
                        if p[2] is not None:
                            big.setdefault(p[:2], {}).setdefault(p[2], set()).add(t)
                w = set(small)
                for o, byan in big.items():
                    w |= max(byan.values(), key=len)
                worst.append(len(w))
            ids = {}
            for off in sorted(set().union(*need) if need else set(), key=lambda o: (-len(conflict.get(o, ())), o)):
                used = [ids[o] for o in conflict[off] if o in ids]
                free = [i for i in range(0xA0, 0x100) if i not in used]
                ids[off] = free[0] if free else min(range(0xA0, 0x100), key=lambda i: (used.count(i), i))
            for ri, n in enumerate(need):
                if len(n) > 96:
                    print(f"MM5 {st['name']} room {ri} (screens {rooms[ri][0]}-{rooms[ri][1]}): {len(n)} tiles, at most {worst[ri]} on screen at once"
                          f"{' (> 96: some frames show wrong tiles)' if worst[ri] > 96 else ''}, kinds {' '.join(sorted(room_kinds[ri]))}: ids shared, re-uploaded when a frame is shown")
            intro = tiles(btype, {int(boss["init"]["intro"]["intro_anim"], 16)}) if btype in anims else set()
            room_rows = [(first, last, p2, p3, sorted(((ids[o], o) for o in need[ri]), key=lambda t: (t[1] in intro, t)))
                         for ri, (first, last, p2, p3) in enumerate(rooms)]
            kinds = []
            for x in ks:
                t = types[x]
                bus = (t.get("weapon_damage") or {}).get("buster", 0)
                bus = bus if isinstance(bus, int) else 0
                hb = t.get("hitbox") or [16, 16]
                hp = t.get("hp")
                hp = 0x7F if not isinstance(hp, int) or (hp == 0 and not bus) else min(hp, 0x7F)
                sf = int(str(t.get("spawn_flags") or "0x00"), 16)
                kinds.append((x, {"name": t.get("name", ""), "anims": anims[x], "hit": hb, "contact": int(t.get("contact_damage") or 0),
                                  "buster": bus, "hp": hp, "sflags": sf}))
            out.append((k, st["name"].split()[0].lower(), room_rows, objs, kinds, ids))
    return sorted(out)


# ---- MM1 (crossover 32-37) ------------------------------------------------------------
MM1_HDR = 16
MM1_ITEMS = {"3C", "3D", "3E", "3F", "40", "41"}   # MM6's own pickups (mm6_item; $3C bonus pearl: none)
MM1_SKIP = {"1B"}                                    # the death explosion: MM6's
# children the research lists nowhere: Crazy Razy's legs $1E drop the $1A grenade (05:$B756);
# MM1's damaging explosion $1B where an AI makes one (not the death: MM6's): the Bombombomb's
# apex burst (ai_splitter 05:$AFB5), its falling fragments $26 and Razy's bursting legs $29
# (breaker_explode 05:$B88A)
MM1_EXTRA_CHILDREN = {"1E": ["1A"], "0D": ["1B"], "26": ["1B"], "29": ["1B"]}
MM1_W = ("buster", "rolling_cutter", "ice_slasher", "hyper_bomb", "fire_storm", "thunder_beam", "super_arm")
# MM6 weapon each MM1 boss is weak to, standing in for MM1's (Cut <- Super Arm ~ Knight Crusher,
# Ice <- Thunder Beam ~ Centaur Flash, Bomb <- Fire Storm ~ Flame Blast, Fire <- Ice Slasher ~
# Blizzard Attack, Elec <- Rolling Cutter ~ Silver Tomahawk, Guts <- Hyper Bomb ~ Yamato Spear)
MM1_WEAK6 = [0xA, 0xC, 0x8, 0x7, 0xB, 0x5]


def mm1_file(v):
    """'02:$9B00' / '0:9800' (bank:addr) or '0x09B10' (file offset incl. header) -> file offset."""
    if isinstance(v, int):
        return v
    if ":" in v:
        bank, addr = v.split(":")
        a = int(addr.lstrip("$"), 16)
        return MM1_HDR + (0x1C000 + a - 0xC000 if a >= 0xC000 else int(bank, 16) * 0x4000 + a - 0x8000)
    return int(v, 16)


def mm1_data():
    """MM1 stages 32-37 as mm5_data: [(k, name, rooms, objs, kinds, boss)]. Kinds are per stage
    and MM1 type (children are real MM1 types: their own kinds), each with its MM1 anim (by the
    $FF path: anim id = type, frames = the type's slots); the Robot Master is pseudo type $80 + stage
    holding every anim of its fight by MM1 anim id. Sprite tiles are MM1's own CHR numbers, as MM1
    loads them: per room (split where a CHR stream record changes a page) the 16 sprite pages
    $0000-$0FFF (bulk list, the room's column record pages 8-C, the streams), each tile from the
    page its number falls in. A tile id per (chr, drawn with palette 0/1) and stage: chr $80-$CF
    keep id chr + $20 where they can; the rest get ids no other tile of a room it shows in uses."""
    a = json.load(open(os.path.join(HERE, "..", "mm1", "mm1_stage0-2.json")))
    b = json.load(open(os.path.join(HERE, "..", "mm1", "mm1_stage3-5.json")))
    bosses = {x["stage"]: x for x in json.load(open(os.path.join(HERE, "..", "mm1", "mm1_bosses.json")))["bosses"]}
    out = []
    for src in (a, b):
        types = {tk.upper(): t for tk, t in src["types"].items()}
        children = {}
        def edge(par, ch):
            par, ch = par.upper(), ch.upper()
            if par != ch and ch not in MM1_SKIP | MM1_ITEMS and ch not in children.setdefault(par, []):
                children[par].append(ch)
        for tk, t in types.items():
            for c in list(t.get("projectiles") or []) + list(t.get("children") or []) + [d["type"] for d in t.get("children_detail") or []]:
                edge(tk, c)
            for par in str(t.get("parent") or "").split("/"):
                if par and par != "None":
                    edge(par, tk)
        for par, chs in MM1_EXTRA_CHILDREN.items():
            for ch in chs:
                if par in types and ch in types and ch not in children.setdefault(par, []):
                    children[par].append(ch)
        for st in src["stages"]:
            si = int(st["stage"])
            k = 32 + si
            boss = bosses[si]
            btype = "%02X" % (0x80 + si)
            bscr = boss["room"]["screen"]
            # rooms: MM1 rooms split where a CHR stream record changes a sprite page
            init = st.get("initial_chr") or st.get("bulk_chr")
            base = [None] * 16
            for c in init:
                p = int(c["ppu"].lstrip("$"), 16) >> 8
                for i in range(int(c.get("pages", 1))):
                    if p + i < 16:
                        base[p + i] = mm1_file(c["file"]) + 0x100 * i
            streams = []
            for o in st["objects"]:
                if o.get("kind") != "chr_stream":
                    continue
                if isinstance(o.get("chr"), dict):
                    pg, f = int(o["chr"]["dest_ppu"].lstrip("$"), 16) >> 8, mm1_file(o["chr"]["file"])
                else:
                    m = re.search(r"\(file (0x[0-9A-Fa-f]+)\) to PPU \$([0-9A-Fa-f]{4})", o["desc"])
                    pg, f = int(m.group(2), 16) >> 8, int(m.group(1), 16)
                streams.append((o["screen"], pg, f))
            rooms = []                                   # (first, last, pages[16], pal2, pal3, record)
            for ri, r in enumerate(st["rooms"]):
                scr = r["screens"]
                first, last = (scr[0], scr[-1]) if "flags" in r else (scr[0], scr[1])
                pages = list(base)
                rec = None
                if ri > 0 and r.get("sprite_chr_pages"):
                    for c in r["sprite_chr_pages"]:
                        pages[int(c["ppu"].lstrip("$"), 16) >> 8] = mm1_file(c["file"])
                    rec = r["column_record"]
                elif ri > 0 and r.get("column_record"):
                    for i, c in enumerate(r["column_record"]["chr_pages_0800_0CFF"]):
                        pages[8 + i] = mm1_file(c["file"])
                if ri == 0:
                    rec = r.get("column_record") if "sprite_chr_pages" in r else None
                sp = r["sprite_palettes"]
                p2, p3 = (sp["2"], sp["3"]) if isinstance(sp, dict) else (sp[2], sp[3])
                if first <= bscr <= last:                # the boss room: its page map (bosses.json)
                    bp = [mm1_file(boss["room"]["chr_pages"]["%X" % i]) for i in range(16)]
                    if bp != pages:
                        print(f"MM1 {st['name']}: boss room pages differ from the column record's: bosses.json kept")
                    pages = bp
                    p2, p3 = boss["room"]["sprite_palettes"][2], boss["room"]["sprite_palettes"][3]
                s0 = first
                for s in range(first, last + 1):
                    cur = list(pages)
                    for sc, pg, f in streams:
                        if first <= sc <= s:
                            cur[pg] = f
                    if s == last or any(sc == s + 1 for sc, _, _ in streams):
                        rooms.append((s0, s, cur, p2, p3, rec))
                        s0 = s + 1
            # objects: list order; CHR streams are MM1's page loads (the rooms above); $FE
            # activators are pseudo kind $FE (secondary = the type they activate); $FF
            # multi-spawners keep their type with secondary $FF
            objs = []
            for o in st["objects"]:
                if o.get("kind") == "chr_stream":
                    continue
                t = o["type"].upper()
                if t in MM1_SKIP or t == "3C":
                    continue
                if o["y"] == 0xFE:
                    objs.append((o["screen"], o["x"], o["y"], "FE", int(t, 16)))
                    continue
                objs.append((o["screen"], o["x"], o["y"], t, 0xFF if o["y"] == 0xFF else 0))
            def closure(start):
                res, todo = set(start), list(start)
                while todo:
                    for c in children.get(todo.pop(), []):
                        if c not in res:
                            res.add(c); todo.append(c)
                return res
            kt = dict(types)
            kt["FE"] = {"name": "activator ($FE record)", "frames": {"sequence": []}, "hitbox": [16, 16], "contact_damage": 0,
                        "weapon_damage": {}, "spawn_flags": "0x00"}
            # the Robot Master: every anim of the fight (body, projectiles, common effects)
            seq = []
            for grp in ("sprite_types", "projectile_sprite_types", "common_sprite_types"):
                for t in (boss.get(grp) or {}).values():
                    seq += t["frames"]["sequence"]
            wd = {w: v["damage"] for w, v in boss["weapon_damage"].items()}
            kt[btype] = {"name": boss["name"], "frames": {"sequence": seq}, "hitbox": [2 * boss["hitbox"][0], 2 * boss["hitbox"][1]],
                         "contact_damage": boss["contact_damage"], "weapon_damage": wd, "hp": boss["hp"], "spawn_flags": "0x00"}
            room_kinds = []
            for first, last, *_ in rooms:
                ks = closure({o[3] for o in objs if first <= o[0] <= last and o[3] not in MM1_ITEMS})
                if first <= bscr <= last:
                    ks.add(btype)
                room_kinds.append({x for x in ks if x in kt})
            ks = sorted(set().union(*room_kinds), key=lambda x: int(x, 16))
            missing = {o[3] for o in objs if o[3] not in kt and o[3] not in MM1_ITEMS}
            if missing:
                print(f"MM1 {st['name']}: placed types without data: {sorted(missing)}")
            anims = {x: mm3_anims(kt[x]) for x in ks}
            def keys(x):
                return {(hexnum(sp["chr"]), (sp["palette"] & 3) < 2) for _, fr in anims[x] for _, spr in fr for sp in spr}
            need = [set().union(*[keys(x) for x in rk]) if rk else set() for rk in room_kinds]
            conflict = {}
            for n in need:
                if len(n) > 96:
                    sys.exit(f"MM1 {st['name']}: a room needs {len(n)} sprite tiles")
                for key in n:
                    conflict.setdefault(key, set()).update(n)
            ids = {}
            pref = lambda key: 0x80 <= key[0] < 0xD0 and not key[1]
            for key in sorted(conflict, key=lambda q: (not pref(q), -len(conflict[q]), q)):
                used = {ids[o] for o in conflict[key] if o in ids}
                if pref(key) and key[0] + 0x20 not in used:
                    ids[key] = key[0] + 0x20
                    continue
                free = [i for i in list(range(0xF0, 0x100)) + list(range(0xEF, 0x9F, -1)) if i not in used]
                ids[key] = free[0]
            # check the page maps against the research's resolved tiles
            bad = 0
            for ri, rk in enumerate(room_kinds):
                pages, rec = rooms[ri][2], rooms[ri][5]
                for x in rk:
                    for _, fr in anims[x]:
                        for _, spr in fr:
                            for sp in spr:
                                c = hexnum(sp["chr"])
                                if pages[c >> 4] is None:
                                    sys.exit(f"MM1 {st['name']}: no page for chr ${c:02X}")
                                want = sp.get("tile")
                                tbr = sp.get("tile_by_stage_record") or {}
                                if f"{si}/rec{rec}" in tbr:
                                    want = tbr[f"{si}/rec{rec}"]
                                elif tbr and not any(q.startswith(f"{si}/") for q in tbr):
                                    want = None
                                if want is not None and (x == btype or "tile_by_stage_record" in sp or len(types.get(x, {}).get("stages") or []) <= 1) \
                                        and want != pages[c >> 4] + (c & 15) * 16:
                                    bad += 1
            if bad:
                print(f"MM1 {st['name']}: {bad} sprite tiles differ from the research's resolved tile (page map used)")
            room_rows = []
            for ri, (first, last, pages, p2, p3, _) in enumerate(rooms):
                tl = sorted((ids[key], pages[key[0] >> 4] + (key[0] & 15) * 16 - MM1_HDR + (0x80000000 if key[1] else 0)) for key in need[ri])
                room_rows.append((first, last, p2, p3, tl))
            kinds = []
            for x in ks:
                t = kt[x]
                wd = t.get("weapon_damage") or {}
                dmg1 = [wd.get(w, 0) if isinstance(wd.get(w, 0), int) else 0 for w in MM1_W] + [0]
                hb = t.get("hitbox") or [16, 16]
                kinds.append((x, {"name": t.get("display") or t.get("name", ""), "anims": anims[x], "hit": hb,
                                  "contact": int(t.get("contact_damage") or 0), "buster": dmg1[0], "hp": int(t.get("hp") or 20),
                                  "sflags": hexnum(str(t.get("spawn_flags") or "0x00")), "dmg1": dmg1}))
            bh = boss["hitbox"]
            brow = (0x80 + si, int(boss["init"]["intro"]["pose_hold_anim_state"]), boss["dmg1"][0], MM1_WEAK6[si], max(boss["dmg1"][1:7]),
                    boss["room"]["sprite_palettes"][2], boss["room"]["sprite_palettes"][3], hexnum(boss["init"]["intro"]["intro_anim"]),
                    bh[0], bh[1], boss["dmg1"], int(boss["invincibility_after_hit"]))
            out.append((k, st.get("short") or st["name"].split()[0].lower(), room_rows, objs, kinds, ids, brow))
    return sorted(out)


def main():
    a = json.load(open(os.path.join(HERE, "mm2_stage0-3.json")))
    b = json.load(open(os.path.join(HERE, "mm2_stage4-7.json")))
    types = {}
    for src in (b, a):                     # 0-3 wins where both describe a type
        for k, t in src["types"].items():
            types[k.upper()] = t

    # stages: rooms (screen ranges, 6 CHR pages, colours of sprite palettes 2-3) and objects
    stages = [None] * 8
    for s in a["stages"]:
        rooms = []
        for r in s["rooms"]:
            pages = [hexnum(p["file"]) - HDR for p in r["enemy_chr_pages"]]
            rooms.append((r["screens"][0], r["screens"][1], pages, r["sprite_palettes"]))
        objs = [(o["screen"], o["x"], o["y"], o["type"].upper(), o["list"]) for o in s["objects"]]
        stages[s["stage"]] = (s["name"], rooms, objs)
    for s in b["stages"]:
        rooms = []
        for r in s["sprite_palettes"]:
            pages = [p["file_offset"] - HDR for p in r["chr_overlay_pages"]]
            rooms.append((min(r["screens"]), max(r["screens"]), pages, r["palettes"]))
        objs = [(o["screen"], o["x"], o["y"], o["type"].upper(), o["list"]) for o in s["objects"]]
        stages[int(s["stage"])] = (s["name"], rooms, objs)

    # kinds used per stage: placed types plus every type the data says appears in that stage
    def used_in(t):
        return t.get("stages") or t.get("stages_used") or []
    # Robot Masters: body = all of the boss's MM2 sprite types, one kind
    bosses = json.load(open(os.path.join(HERE, "..", "bosses", "mm2_bosses.json")))["bosses"]
    WEAK = {0: 0x7, 1: 0x9, 2: 0x8, 3: 0xB, 4: 0xC, 5: 0x5, 6: 0xA, 7: 0x6}   # MM6 weapon id per boss
    POSE = [15, 15, 11, 5, 9, 7, 5, 3]          # enemy_state_transition: entrance pose anim
    boss_rows, boss_enum, boss_room = [], [], {}
    for b in bosses:
        k = int(b["stage"])
        seq, base = [], 0
        tnames = b["mm2_object_types"]["boss_slot1_sprite_types"]
        for tn in tnames:
            fr = frames_of(b["sprite_types"][tn])
            boss_enum.append("BOSS_%s_%s = %d" % (b["name"].split()[0].upper(), tn.upper(), base))
            for aid in sorted(fr):
                seq.append({"anim_id": base + aid, "duration": fr[aid][0], "sprites": fr[aid][1]})
            base += max(fr) + 1
        wd = b["weapon_damage"]
        num = lambda v: v.get("difficult") if isinstance(v, dict) else v
        vals = [num(v) for kk, v in wd.items() if kk != "buster" and isinstance(num(v), int)]
        buster = num(wd["buster"])
        types["%02X" % (0x80 + k)] = {"name": b["name"], "frames": {"sequence": seq}, "hitbox": b["hitbox"],
                                      "contact_damage": b["contact_damage"], "weapon_damage": {"buster": buster}, "stages": [k]}
        projs = list(b["projectiles"].items())[:4]
        for j, (pn, pr) in enumerate(projs):
            types["%02X" % (0x90 + 4 * k + j)] = {"name": pr["name"], "frames": pr["frames"], "hitbox": pr.get("hitbox") or [8, 8],
                                                 "contact_damage": pr.get("contact_damage") or 0, "weapon_damage": {"buster": 0}, "stages": [k]}
        pal = b["room"]["sprite_palettes"]
        boss_room[k] = (b["room"]["screen"], [p["file_offset"] - HDR for p in b["room"]["chr_pages"]], pal)
        boss_rows.append("{0x%02X,%d,%d,%d,0x%X,%d,{{%s},{%s}},0,0,0,{0},{0}}" % (
            0x80 + k, len(projs), POSE[k], buster, WEAK[k], max(vals),
            ",".join("0x%02X" % (c & 0x3F) for c in pal[2][1:4]), ",".join("0x%02X" % (c & 0x3F) for c in pal[3][1:4])))
    kinds = sorted(types, key=lambda k: int(k, 16))
    kind_index = {k: i for i, k in enumerate(kinds)}

    sprites, frames, kind_rows = [], [], []
    low = {}                               # MM2 chr < $A0 -> file offset (shared sprite tiles)
    for k in kinds:
        t = types[k]
        fr = frames_of(t)
        f0 = len(frames)
        n = (max(fr) + 1) if fr else 0
        for aid in range(n):
            dur, spr = fr.get(aid, (1, []))
            s0 = len(sprites)
            for s in spr:
                attr = (s["palette"] & 3) | (0x20 if s.get("behind_bg") else 0) | (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0)
                if s["chr"] < 0xA0:
                    low[s["chr"]] = s["tile"] - HDR
                sprites.append("{%d,%d,0x%02X,0x%02X}" % (s["x"], s["y"], s["chr"], attr))
            frames.append("{%d,%d,%d}" % (s0, len(sprites) - s0, min(dur, 255)))
        wd = t.get("weapon_damage_base") or t.get("weapon_damage") or {}
        hb = t.get("hitbox") or [16, 16]
        name = t.get("name", "").replace('"', "'")
        kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",2,0,0,0,0}' % (
            k, f0, n, hb[0], hb[1], int(t.get("contact_damage", 0)), int(wd.get("buster", 0)), name[:40]))

    # per stage: objects, rooms, kinds and a tile id for each shared (low) MM2 tile
    stage_rows, obj_rows, room_rows, stage_kinds = [], [], [], []
    for si, (name, rooms, objs) in enumerate(stages):
        scr, bpages, bpal = boss_room[si]
        split = []
        for (first, last, pages, pals) in rooms:
            if first <= scr <= last:
                if first < scr: split.append((first, scr - 1, pages, pals))
                split.append((scr, scr, bpages, bpal))
                if scr < last: split.append((scr + 1, last, pages, pals))
            else:
                split.append((first, last, pages, pals))
        rooms = split
        ks = ({o[3] for o in objs} | {k for k in kinds if si in used_in(types[k])}) - NOT_DRAWN
        todo = list(ks)
        while todo:
            for c in CHILDREN.get(todo.pop(), []):
                if c not in ks:
                    ks.add(c); todo.append(c)
        ks = sorted(ks, key=lambda k: int(k, 16))
        placed = {o[3] for o in objs}
        def closure(start):
            out, todo = set(start), list(start)
            while todo:
                for c in CHILDREN.get(todo.pop(), []):
                    if c not in out:
                        out.add(c); todo.append(c)
            return out
        def tiles(k):
            return set() if k in NOT_DRAWN else {s["chr"] for _, spr in frames_of(types[k]).values() for s in spr}
        is_child = {c for v in CHILDREN.values() for c in v}
        bossk = {k for k in ks if int(k, 16) >= 0x80}                     # only in the boss room
        loose = {k for k in ks if k not in placed and k not in is_child and k not in bossk}   # could appear anywhere
        room_kinds = [closure({o[3] for o in objs if first <= o[0] <= last}) | (bossk if first == scr else loose)
                      for first, last, _, _ in rooms]
        # each shared MM2 tile (< $A0) gets a tile id free in every room where a kind drawing it can be
        lows = sorted({c for k in ks for c in tiles(k) if c < 0xA0})
        lowmap, lowmask, taken = [], [0] * len(rooms), {}
        for li, c in enumerate(lows):
            need = [ri for ri, rk in enumerate(room_kinds) if any(c in tiles(k) for k in rk)]
            free = set(range(0xA0, 0x100))
            for ri in need:
                for k in room_kinds[ri]:
                    free -= tiles(k)
                free -= taken.get(ri, set())
            if not free:   # MM6's own tile of that number (its items/explosions at $80-$9F)
                print(f"stage {name}: no free tile for shared MM2 tile ${c:02X}: MM6's tile ${c:02X} is drawn")
                lowmap.append("{0x%02X,0x%02X,0x%05X}" % (c, c, low[c]))
                continue
            t = max(free)
            for ri in need:
                taken.setdefault(ri, set()).add(t); lowmask[ri] |= 1 << li
            lowmap.append("{0x%02X,0x%02X,0x%05X}" % (c, t, low[c]))
        if len(lows) > 6:
            sys.exit(f"stage {name}: more than 6 shared tiles")
        lowmap = ", ".join(lowmap)
        o0, r0, k0 = len(obj_rows), len(room_rows), len(stage_kinds)
        for o in objs:
            y = o[2]
            # MM2's own data buries Metal's two last Springers ($46, screen 19, y $88) 8 px in the
            # floor (its top is y $80) and they have no gravity: raised 16 px to stand on it (user, 2026-12-14)
            if name == "metal" and o[0] == 19 and o[3].upper() == "46" and y == 0x88: y = 0x78
            obj_rows.append("{%d,%d,%d,0x%s,%d}" % (o[0], o[1], y, o[3], 1 if o[4] == "secondary" else 0))
        for ri, (first, last, pages, pals) in enumerate(rooms):
            p23 = [pals[2][1:4], pals[3][1:4]]
            room_rows.append("{%d,%d,0x%02X,{%s},{{%s},{%s}},0,0}" % (first, last, lowmask[ri], ",".join("0x%05X" % p for p in pages),
                                                          ",".join("0x%02X" % (c & 0x3F) for c in p23[0]),
                                                          ",".join("0x%02X" % (c & 0x3F) for c in p23[1])))
        stage_kinds += ["%d" % kind_index[k] for k in ks]
        stage_rows.append('{"%s",%d,%d,%d,%d,%d,%d,%d,{%s}}' % (name, o0, len(objs), r0, len(rooms), k0, len(ks), len(lows), lowmap or "{0,0,0}"))

    # MM3 Robot Masters: k_mm2_boss[8..15]
    for si, b in enumerate(mm3_bosses()):
        wd = {k: v["damage"] for k, v in b["weapon_damage"].items()}
        weak = max(v for k, v in wd.items() if k in MM3_W[1:])
        pal = b["room"]["sprite_palettes"]
        hx, hy = PROBE[int(b["init"]["intro"]["floor_probe_cfg"], 16)]
        boss_rows.append("{0x%02X,0,%d,%d,0x%X,%d,{{%s},{%s}},0x%02X,%d,%d,{%s},{0}}" % (
            0x47 + si, int(b["init"]["intro"]["pose_hold_anim_state"]), wd["buster"], MM3_WEAK6[si], weak,
            ",".join("0x%02X" % (c & 0x3F) for c in pal[2][1:4]), ",".join("0x%02X" % (c & 0x3F) for c in pal[3][1:4]),
            int(b["init"]["intro"]["intro_anim"], 16), hx, hy, ",".join(str(wd[w]) for w in MM3_W)))

    # ---- MM3: stages 8-15 ----
    anim_rows, tile_rows = [], []
    for k, name, rooms, objs, kinds3, ids in mm3_data():
        o0, r0, k0 = len(obj_rows), len(room_rows), len(stage_kinds)
        for o in objs:
            if o[3] in MM3_SKIP - MM3_ITEMS:
                continue
            obj_rows.append("{%d,%d,%d,0x%s,0}" % o)
        nobj = len(obj_rows) - o0
        for first, last, p2, p3, tl in rooms:
            t0 = len(tile_rows)
            tile_rows += ["{0x%02X,0x%05X}" % (i, off) for i, off in tl]
            room_rows.append("{%d,%d,0,{0,0,0,0,0,0},{{%s},{%s}},%d,%d}" % (first, last, ",".join("0x%02X" % (c & 0x3F) for c in p2[1:4]),
                                                                       ",".join("0x%02X" % (c & 0x3F) for c in p3[1:4]), t0, len(tl)))
        for x, d in kinds3:
            f0, a0 = len(frames), len(anim_rows)
            for an, fr in d["anims"]:
                anim_rows.append("{0x%02X,%d,%d}" % (an, len(frames) - f0, len(fr)))
                for dur, spr in fr:
                    s0 = len(sprites)
                    for sp in spr:
                        attr = (sp["palette"] & 3) | (0x40 if sp["hflip"] else 0) | (0x80 if sp["vflip"] else 0)
                        sprites.append("{%d,%d,0x%02X,0x%02X}" % (sp["x"], sp["y"], ids[sp["tile"] - MM3_HDR], attr))
                    frames.append("{%d,%d,%d}" % (s0, len(sprites) - s0, min(dur, 255)))
            n = len(frames) - f0
            if not n:
                frames.append("{%d,0,1}" % len(sprites)); n = 1
            stage_kinds.append("%d" % len(kind_rows))
            kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",3,%d,%d,%d,0}' % (
                x, f0, n, min(d["hit"][0], 255), min(d["hit"][1], 255), d["contact"], d["buster"], d["name"].replace('"', "'")[:40],
                d["hp"], a0, len(anim_rows) - a0))
        stage_rows.append('{"%s",%d,%d,%d,%d,%d,%d,0,{{0,0,0}}}' % (name, o0, nobj, r0, len(rooms), k0, len(kinds3)))
    # MM4 Robot Masters: k_mm2_boss[16..23] (body = MM4 routine type, dmg4 = MM4's row)
    for si, b in enumerate(mm4_bosses()):
        wd = {k: v["damage"] for k, v in b["weapon_damage"].items()}
        weak = max(v for k, v in wd.items() if k in MM4_W[4:] and v < 0x80)
        pal = b["room"]["sprite_palettes"]
        intro = b["init"]["intro"]
        fp = intro["floor_probe"]
        boss_rows.append("{0x%02X,0,%d,%d,0x%X,%d,{{%s},{%s}},0x%02X,%d,%d,{0},{%s}}" % (
            int(b["routine"], 16), int(intro["pose_hold_anim_state"]), wd["buster"], MM4_WEAK6[si], weak,
            ",".join("0x%02X" % (c & 0x3F) for c in pal[2][1:4]), ",".join("0x%02X" % (c & 0x3F) for c in pal[3][1:4]),
            int(intro["intro_anim"], 16), max(abs(x) for x in fp["x_points"]), fp["y_offset"],
            ",".join(str(wd[w]) for w in MM4_W)))

    # ---- MM4: stages 16-23 (as MM3; tiles from the MM4 PRG) ----
    spr4_0, spr4_off = len(sprites), []
    for k, name, rooms, objs, kinds4, ids in mm4_data():
        o0, r0, k0 = len(obj_rows), len(room_rows), len(stage_kinds)
        for o in objs:
            obj_rows.append("{%d,%d,%d,0x%s,%d}" % o)
        for first, last, p2, p3, tl in rooms:
            t0 = len(tile_rows)
            tile_rows += ["{0x%02X,0x%05X}" % (i, off) for i, off in tl]
            room_rows.append("{%d,%d,0,{0,0,0,0,0,0},{{%s},{%s}},%d,%d}" % (first, last, ",".join("0x%02X" % (c & 0x3F) for c in p2[1:4]),
                                                                       ",".join("0x%02X" % (c & 0x3F) for c in p3[1:4]), t0, len(tl)))
        same = {}                          # kinds with the same anims share their frames (Ring's bridges)
        for x, d in kinds4:
            key = repr(d["anims"])
            if key in same:
                f0, n, a0, na = same[key]
                stage_kinds.append("%d" % len(kind_rows))
                kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",4,%d,%d,%d,0x%02X}' % (
                    x, f0, n, min(d["hit"][0], 255), min(d["hit"][1], 255), d["contact"], d["buster"], d["name"].replace('"', "'")[:40],
                    d["hp"], a0, na, d["sflags"]))
                continue
            f0, a0 = len(frames), len(anim_rows)
            for an, fr in d["anims"]:
                anim_rows.append("{0x%02X,%d,%d}" % (an, len(frames) - f0, len(fr)))
                for dur, spr in fr:
                    s0 = len(sprites)
                    for sp in spr:
                        attr = (sp["palette"] & 3) | (0x40 if sp["hflip"] else 0) | (0x80 if sp["vflip"] else 0)
                        sprites.append("{%d,%d,0x%02X,0x%02X}" % (sp["x"], sp["y"], ids[sp["tile"] - MM4_HDR], attr))
                        spr4_off.append("0x%05X" % (sp["tile"] - MM4_HDR))
                    frames.append("{%d,%d,%d}" % (s0, len(sprites) - s0, min(dur, 255)))
            n = len(frames) - f0
            if not n:
                frames.append("{%d,0,1}" % len(sprites)); n = 1
            stage_kinds.append("%d" % len(kind_rows))
            kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",4,%d,%d,%d,0x%02X}' % (
                x, f0, n, min(d["hit"][0], 255), min(d["hit"][1], 255), d["contact"], d["buster"], d["name"].replace('"', "'")[:40],
                d["hp"], a0, len(anim_rows) - a0, d["sflags"]))
            same[key] = (f0, n, a0, len(anim_rows) - a0)
        stage_rows.append('{"%s",%d,%d,%d,%d,%d,%d,0,{{0,0,0}}}' % (name, o0, len(obj_rows) - o0, r0, len(rooms), k0, len(kinds4)))
    # MM5 Robot Masters: k_mm2_boss[24..31] (body = MM5 routine type, dmg5 = MM5's row by weapon
    # id; MM5 has no floor probe: the drop lands at land_y (MM6's probe: the floor 192 - land_y below the origin)
    for si, b in enumerate(mm5_bosses()):
        wd = {k: v["damage"] for k, v in b["weapon_damage"].items()}
        weak = max(v for k, v in wd.items() if k in MM5_W[1:10] and v < 0x80)
        pal = b["room"]["sprite_palettes"]
        intro = b["init"]["intro"]
        ia = int(intro["intro_anim"], 16)
        feet = 192 - intro["land_y"]            # MM5 snaps the drop to land_y; the boss rooms' floors are at y 192
        boss_rows.append("{0x%02X,0,%d,%d,0x%X,%d,{{%s},{%s}},0x%02X,%d,%d,{0},{0},{%s}}" % (
            int(b["routine"], 16), int(intro["pose_hold_anim_state"]), wd["buster"], MM5_WEAK6[si], weak,
            ",".join("0x%02X" % (c & 0x3F) for c in pal[2][1:4]), ",".join("0x%02X" % (c & 0x3F) for c in pal[3][1:4]),
            ia, 8, feet, ",".join(str(wd[w]) for w in MM5_W)))

    # ---- MM5: stages 24-31 (as MM4; tiles from the MM5 CHR-ROM) ----
    for k, name, rooms, objs, kinds5, ids in mm5_data():
        o0, r0, k0 = len(obj_rows), len(room_rows), len(stage_kinds)
        for o in objs:
            obj_rows.append("{%d,%d,%d,0x%s,%d}" % o)
        for first, last, p2, p3, tl in rooms:
            t0 = len(tile_rows)
            tile_rows += ["{0x%02X,0x%05X}" % (i, off) for i, off in tl]
            room_rows.append("{%d,%d,0,{0,0,0,0,0,0},{{%s},{%s}},%d,%d}" % (first, last, ",".join("0x%02X" % (c & 0x3F) for c in p2[1:4]),
                                                                       ",".join("0x%02X" % (c & 0x3F) for c in p3[1:4]), t0, len(tl)))
        for x, d in kinds5:
            f0, a0 = len(frames), len(anim_rows)
            for an, fr in d["anims"]:
                anim_rows.append("{0x%02X,%d,%d}" % (an, len(frames) - f0, len(fr)))
                for dur, spr in fr:
                    s0 = len(sprites)
                    for sp in spr:
                        attr = (sp["palette"] & 3) | (0x40 if sp["hflip"] else 0) | (0x80 if sp["vflip"] else 0)
                        sprites.append("{%d,%d,0x%02X,0x%02X}" % (sp["x"], sp["y"], ids[sp["tile"] - MM5_HDR], attr))
                        spr4_off.append("0x%05X" % (sp["tile"] - MM5_HDR))
                    frames.append("{%d,%d,%d}" % (s0, len(sprites) - s0, min(dur, 255)))
            n = len(frames) - f0
            if not n:
                frames.append("{%d,0,1}" % len(sprites)); n = 1
            stage_kinds.append("%d" % len(kind_rows))
            kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",5,%d,%d,%d,0x%02X}' % (
                x, f0, n, min(d["hit"][0], 255), min(d["hit"][1], 255), d["contact"], d["buster"], d["name"].replace('"', "'")[:40],
                d["hp"], a0, len(anim_rows) - a0, d["sflags"]))
        stage_rows.append('{"%s",%d,%d,%d,%d,%d,%d,0,{{0,0,0}}}' % (name, o0, len(obj_rows) - o0, r0, len(rooms), k0, len(kinds5)))
    if not anim_rows:
        anim_rows.append("{0,0,0}")

    # ---- MM1: stages 32-37 (cut ice bomb fire elec guts); tiles from the MM1 PRG by page map ----
    # Robot Masters k_mm2_boss[32..37]: body = pseudo type $80 + stage, pose / intro as MM3-MM5,
    # probe = the half-size (MM1's boss spawns standing: origin y + hh = the floor), dmg1 = MM1's
    # row by MM1 weapon id $5F (P C I B F E G M), iframes = MM1's invulnerability after a hit
    for k, name, rooms, objs, kinds1, ids, brow in mm1_data():
        body, pose, buster, weak, weak_dmg, p2, p3, intro, hx, hy, dmg1, iframes = brow
        boss_rows.append("{0x%02X,0,%d,%d,0x%X,%d,{{%s},{%s}},0x%02X,%d,%d,{0},{0},{0},{%s},%d}" % (
            body, pose, buster, weak, weak_dmg, ",".join("0x%02X" % (c & 0x3F) for c in p2[1:4]),
            ",".join("0x%02X" % (c & 0x3F) for c in p3[1:4]), intro, hx, hy, ",".join(str(v) for v in dmg1), iframes))
        o0, r0, k0 = len(obj_rows), len(room_rows), len(stage_kinds)
        for o in objs:
            obj_rows.append("{%d,%d,%d,0x%s,%d}" % o)
        for first, last, p2, p3, tl in rooms:
            t0 = len(tile_rows)
            tile_rows += ["{0x%02X,0x%08X}" % (i, off) for i, off in tl]
            room_rows.append("{%d,%d,0,{0,0,0,0,0,0},{{%s},{%s}},%d,%d}" % (first, last, ",".join("0x%02X" % (c & 0x3F) for c in p2[1:4]),
                                                                       ",".join("0x%02X" % (c & 0x3F) for c in p3[1:4]), t0, len(tl)))
        for x, d in kinds1:
            f0, a0 = len(frames), len(anim_rows)
            for an, fr in d["anims"]:
                anim_rows.append("{0x%02X,%d,%d}" % (an, len(frames) - f0, len(fr)))
                for dur, spr in fr:
                    s0 = len(sprites)
                    for sp in spr:
                        attr = (sp["palette"] & 3) | (0x20 if sp.get("behind") else 0) | (0x40 if sp["hflip"] else 0) | (0x80 if sp["vflip"] else 0)
                        sprites.append("{%d,%d,0x%02X,0x%02X}" % (sp["x"], sp["y"], ids[(hexnum(sp["chr"]), (sp["palette"] & 3) < 2)], attr))
                    frames.append("{%d,%d,%d}" % (s0, len(sprites) - s0, min(dur, 255)))
            n = len(frames) - f0
            if not n:
                frames.append("{%d,0,1}" % len(sprites)); n = 1
            stage_kinds.append("%d" % len(kind_rows))
            kind_rows.append('{0x%s,%d,%d,%d,%d,%d,%d,"%s",1,%d,%d,%d,0x%02X,{%s}}' % (
                x, f0, n, min(d["hit"][0], 255), min(d["hit"][1], 255), d["contact"], d["buster"], d["name"].replace('"', "'")[:40],
                d["hp"], a0, len(anim_rows) - a0, d["sflags"], ",".join(str(v) for v in d["dmg1"])))
        if len(kinds1) > 30:
            sys.exit(f"MM1 {name}: more than 30 kinds")
        stage_rows.append('{"%s",%d,%d,%d,%d,%d,%d,0,{{0,0,0}}}' % (name, o0, len(obj_rows) - o0, r0, len(rooms), k0, len(kinds1)))
    lines = [
        "/* Generated by tools/crossover/enemies/gen_enemy_data.py from mm2_stage0-3.json and",
        " * mm2_stage4-7.json, ../mm3, ../mm4, ../mm5 and ../mm1. File offsets into the player's Mega Man 1 / 2 / 3 / 4 / 5",
        " * (USA) ROMs (no header),",
        " * positions, sizes, timings and NES colour numbers only. */",
        "#pragma once", "#include <stdint.h>", "",
        "/* one 8x8 sprite of a frame: offset of its top-left from the object (MM2 draws facing",
        " * left), MM2 tile number, OAM attribute (palette, $40 hflip, $80 vflip) */",
        "typedef struct { int8_t x, y; uint8_t chr, attr; } Mm2Spr;",
        "typedef struct { uint32_t spr; uint8_t n, dur; } Mm2Frame;      /* one anim id ([S4] 32-bit: MM4 castle sprites from 0x10000) */",
        "/* hit_w/h: object box in px; contact: damage to the player; buster: MM2 base damage (x2 on Normal) */",
        "/* game 2: MM2 kind (one frame per MM2 anim id); game 3: MM3 kind of one stage, hp = MM3 hp,",
        " * anims = its MM3 animations (k_mm2_anim[anim..anim+nanims-1]) as runs of its frames */",
        "/* game 4: MM4 kind of one stage, as game 3 (anims by MM4 anim id, tiles from the MM4 PRG);",
        " * sflags = MM4 spawn flags (bit 3: may be 48 px off screen)",
        " * game 5: MM5 kind, as game 4 (anims by MM5 anim id, tiles from the MM5 CHR-ROM)",
        " * game 1: MM1 kind of one stage (one per MM1 type, children too; anim id = the type, frames = its",
        " * anim slots; the Robot Master $80 + stage: every anim of the fight by MM1 anim id), hp = 20 (MM1's",
        " * spawn hp; bosses 28), sflags = MM1 spawn flags (06:$A380: bit4 gravity, bit2 shootable, bit1 contact,",
        " * bit0 tile collision, bit5 hidden, bit6 facing right), dmg1 = MM1 damage per MM1 weapon id $5F",
        " * (P C I B F E G M; plain subtraction from hp) */",
        "typedef struct { uint8_t type; uint16_t frame; uint8_t frames, hit_w, hit_h, contact, buster; const char *name;",
        "                 uint8_t game, hp; uint16_t anim; uint8_t nanims, sflags; uint8_t dmg1[8]; } Mm2Kind;",
        "typedef struct { uint8_t id, first, n; } Mm2Anim;     /* MM3 anim id, first frame (kind-relative), frames */",
        "/* sprite tile id <- MM3 / MM4 / MM5 file offset (no header); MM1: PRG offset, bit 31 = a tile MM1 draws",
        " * with sprite palette 0 / 1 (MM6's own rows, colour order 0F 0F light dark: its pixels 1 2 3 become 2 3 1) */",
        "typedef struct { uint8_t tile; uint32_t off; } Mm2Tile;",
        "/* MM4: screen = MM4 screen (MM6 page via mm6x4_layout), secondary = sub-type of $C1 (items) and $80 (parts);",
        " * MM5: screen = MM5 screen (mm6x5_layout), secondary = sub-type of $B6 (items, Beat plates) */",
        "typedef struct { uint8_t screen, x, y, type, secondary; } Mm2Obj;",
        "/* screens first..last share six 256-byte CHR pages ($A0-$FF) and sprite palettes 2-3;",
        " * lowmask: which of the stage's shared tiles (Mm2Stage.low) its enemies need */",
        "/* MM3 rooms: tiles..tiles+ntiles-1 of k_mm2_tile are uploaded instead of pages */",
        "typedef struct { uint8_t first, last, lowmask; uint32_t page[6]; uint8_t pal[2][3]; uint16_t tiles, ntiles; } Mm2Room;",
        "/* low: MM2 tiles below $A0 used by this stage's enemies -> a free tile id, PRG offset */",
        "typedef struct { uint8_t chr, tile; uint32_t off; } Mm2Low;",
        "typedef struct { const char *name; uint16_t obj, nobj, room, nrooms, kind, nkinds, nlow; Mm2Low low[6]; } Mm2Stage;",
        "",
        "static const Mm2Spr k_mm2_spr[] = {", ",\n".join(sprites), "};",
        "static const Mm2Frame k_mm2_frame[] = {", ",\n".join(frames), "};",
        "static const Mm2Kind k_mm2_kind[] = {", ",\n".join(kind_rows), "};",
        "#define MM2_KINDS %d" % len(kinds),
        "static const Mm2Obj k_mm2_obj[] = {", ",\n".join(obj_rows), "};",
        "static const Mm2Room k_mm2_room[] = {", ",\n".join(room_rows), "};",
        "static const Mm2Anim k_mm2_anim[] = {", ",\n".join(anim_rows), "};",
        "static const Mm2Tile k_mm2_tile[] = {", ",\n".join(tile_rows or ["{0,0}"]), "};",
        "/* MM4 / MM5 sprites (k_mm2_spr[MM4_SPR0..]): the MM4 PRG / MM5 PRG+CHR offset of each one's tile",
        " * (a tile id may be shared by boss anims never shown together: re-uploaded when a frame is shown) */",
        "#define MM4_SPR0 %d" % spr4_0,
        "static const uint32_t k_mm4_spr_off[] = {", ",".join(spr4_off or ["0"]), "};",
        "static const uint16_t k_mm2_stage_kind[] = {", ",".join(stage_kinds), "};",
        "/* crossover stage order: MM2 heat, air, wood, bubble, quick, flash, metal, crash,",
        " * MM3 needle, magnet, gemini, hard, top, snake, spark, shadow,",
        " * MM4 bright, toad, drill, pharaoh, ring, dust, dive, skull (rooms = MM4 sections, by MM4 screen),",
        " * MM5 gravity, wave, stone, gyro, star, charge, napalm, crystal (rooms = MM5 rooms, by MM5 screen),",
        " * MM1 cut, ice, bomb, fire, elec, guts (rooms = MM1 rooms split at CHR streams, by MM1 screen;",
        " * pal = sprite rows 2-3 colours 1-3 in MM1's order, for reference: mm6_crossover1.c sets them;",
        " * objects: type $FE = an activate record (secondary = the type it activates), secondary $FF =",
        " * a multi-spawner record) */",
        "static const Mm2Stage k_mm2_stage[%d] = {" % len(stage_rows), ",\n".join(stage_rows), "};", "",
        "/* Robot Master of stage k: body kind ($80+k), projectile kinds $90+4k.., entrance",
        " * pose anim id, MM2 buster damage (Difficult), MM6 weapon id it is weak to and that",
        " * weapon's damage (MM2's best), sprite palettes 2-3 of the boss room.",
        " * MM3 (k 8-15): body = MM3 type $47+stage (projectiles are the same kind), pose = the",
        " * intro anim state held, intro = MM3 intro anim id, probe_x/y = MM3's floor probe",
        " * for the drop, dmg3 = MM3 damage per MM3 weapon (buster gemini needle hard magnet",
        " * top snake spark shadow; 0 = reflected), weak_dmg = MM3's best weapon damage",
        " * MM4 (k 16-23): body = MM4 routine type (projectiles the same kind), pose / intro / probe",
        " * as MM3 (MM4 intro shell), dmg4 = MM4 damage per MM4 weapon (P coil jet marine rain wire",
        " * balloon dive ring drill dust pharaoh flash skull; flash $FF = freezable)",
        " * MM5 (k 24-31): body = MM5 routine type, pose / intro as MM4; probe_x/y = the drop's landing",
        " * (the feet are probe_y below the origin), dmg5 = MM5 damage per MM5 weapon id (P water gyro",
        " * crystal napalm arrow stone gravity charge star coil jet beat)",
        " * MM1 (k 32-37): body = pseudo type $80 + stage (one kind: body, projectiles, effects by MM1 anim",
        " * id), pose / intro as MM3; probe_x/y = MM1's half-size (it spawns standing: feet probe_y below the",
        " * origin); dmg1 = MM1 damage per MM1 weapon id $5F (P C I B F E G M; 0 still counts as a hit),",
        " * iframes = MM1's invulnerability after a hit (F:$C994: 30 or 63 frames); pal in MM1's order */",
        "typedef struct { uint8_t body, nproj, pose, buster, weak, weak_dmg; uint8_t pal[2][3];",
        "                 uint8_t intro, probe_x, probe_y, dmg3[9], dmg4[14], dmg5[13], dmg1[8], iframes; } Mm2Boss;",
        "static const Mm2Boss k_mm2_boss[%d] = {" % len(boss_rows), ",\n".join(boss_rows), "};",
        "enum {", ",\n".join(boss_enum), "};", ""]
    open(OUT, "w").write("\n".join(lines))
    print(f"{OUT}: {len(kinds)} kinds, {len(frames)} frames, {len(sprites)} sprites, {len(obj_rows)} objects, {len(room_rows)} rooms")


if __name__ == "__main__":
    main()
