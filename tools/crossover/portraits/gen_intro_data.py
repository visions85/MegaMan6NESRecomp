#!/usr/bin/env python3
"""Generate src/mm6_intro_data.h from mm2_bosses.json, ../mm3/mm3_bosses.json,
../mm4/mm4_bosses.json, ../mm5/mm5_bosses.json and ../mm1/mm1_bosses.json: the MM2-MM5 and MM1 boss intro
animations (frames of 8x8 sprites, durations, palettes) for MM6's boss intro.
Bosses 0-7 are MM2's, 8-15 MM3's, 16-23 MM4's, 24-31 MM5's, 32-37 MM1's.

Holds only file offsets into the player's Mega Man 2 / 3 / 4 / 5 / 1 (USA) ROMs, sprite
positions, flags and NES color numbers.

usage: gen_intro_data.py [out.h]   (default: ../../../src/mm6_intro_data.h)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "..", "..", "src", "mm6_intro_data.h")


def main():
    d = json.load(open(os.path.join(HERE, "mm2_bosses.json")))
    bosses = sorted(d["bosses"], key=lambda b: b["stage"])
    assert [b["stage"] for b in bosses] == list(range(8))
    sprites, frames, out = [], [], []
    for b in bosses:
        intro = [f for f in b["frames"]["intro"] if not f.get("drop")]   # MM6 has no drop-in
        f0 = len(frames)
        for f in intro:
            s0 = len(sprites)
            for s in f["sprites"]:
                flags = (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0) | (s["palette"] & 3)
                sprites.append("    {0x%06X, %d, %d, 0x%02X}" % (s["tile"], s["x"], s["y"], flags))
            frames.append("    {%d, %d, %d}" % (s0, len(sprites) - s0, f["duration"]))
        pals = ", ".join("{0x%02X, 0x%02X, 0x%02X, 0x%02X}" % tuple(c & 0x3F for c in p) for p in b["palettes"])
        out.append("    {\"%s\", %d, %d, {%s}}" % (b["name"], f0, len(frames) - f0, pals))
    # MM3: the intro anim up to the state MM3 holds it at (the stage-select show uses the same)
    d3 = json.load(open(os.path.join(HERE, "..", "mm3", "mm3_bosses.json")))
    bosses3 = sorted(d3["bosses"], key=lambda b: b["stage"])
    assert [b["stage"] for b in bosses3] == list(range(8))
    for b in bosses3:
        intro = b["init"]["intro"]
        hold = intro["pose_hold_anim_state"]
        seq = [f for f in b["sprite_types"][intro["intro_anim"]]["frames"]["sequence"] if f["anim_state"] <= hold]
        f0 = len(frames)
        for f in seq:
            s0 = len(sprites)
            for s in f["sprites"]:
                flags = (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0) | (s["palette"] & 3)
                sprites.append("    {0x%06X, %d, %d, 0x%02X}" % (s["tile"], s["x"], s["y"], flags))
            frames.append("    {%d, %d, %d}" % (s0, len(sprites) - s0, f["duration"]))
        pals = ", ".join("{0x%02X, 0x%02X, 0x%02X, 0x%02X}" % tuple(c & 0x3F for c in p) for p in b["room"]["sprite_palettes"])
        out.append("    {\"%s\", %d, %d, {%s}}" % (b["name"], f0, len(frames) - f0, pals))
    # MM4: the stage-select intro pose (sub $44+stage, phases 0..5, 9 frames each,
    # held on phase 5). Tile offsets are into the Rev 1 .nes (header included);
    # the intro uploads the same PRG data as the boss room (MM4_INTRO.md).
    d4 = json.load(open(os.path.join(HERE, "..", "mm4", "mm4_bosses.json")))
    bosses4 = sorted(d4["bosses"], key=lambda b: b["stage"])
    assert [b["stage"] for b in bosses4] == list(range(8))
    for b in bosses4:
        intro = b["init"]["intro"]
        hold = intro["pose_hold_anim_state"]
        seq = [f for f in b["sprite_types"][intro["intro_anim"]]["frames"]["sequence"] if f["anim_state"] <= hold]
        f0 = len(frames)
        for f in seq:
            s0 = len(sprites)
            for s in f["sprites"]:
                flags = (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0) | (s["palette"] & 3)
                sprites.append("    {0x%06X, %d, %d, 0x%02X}" % (s["tile"], s["x"], s["y"], flags))
            frames.append("    {%d, %d, %d}" % (s0, len(sprites) - s0, f["duration"]))
        pals = ", ".join("{0x%02X, 0x%02X, 0x%02X, 0x%02X}" % tuple(c & 0x3F for c in p) for p in b["room"]["sprite_palettes"])
        out.append("    {\"%s\", %d, %d, {%s}}" % (b["name"], f0, len(frames) - f0, pals))
    # MM5: the stage-select intro pose (sub $8DB3[stage], phases 0..$8DBB[stage],
    # held on the last). CHR-ROM game: each tile offset is into the .nes (header
    # included), in the boss's own 2 KB CHR pair (MM5_INTRO.md); remapped by
    # offset, not by id. SP2/SP3 from the boss room (= $8C4A but Charge's SP2,
    # whose differing colour his body does not use).
    d5 = json.load(open(os.path.join(HERE, "..", "mm5", "mm5_bosses.json")))
    bosses5 = sorted(d5["bosses"], key=lambda b: b["stage"])
    assert [b["stage"] for b in bosses5] == list(range(8))
    for b in bosses5:
        intro = b["init"]["intro"]
        hold = intro["pose_hold_anim_state"]
        seq = [f for f in b["sprite_types"][intro["intro_anim"]]["frames"]["sequence"] if f["anim_state"] <= hold]
        f0 = len(frames)
        for f in seq:
            s0 = len(sprites)
            for s in f["sprites"]:
                assert s["tile"] >= 0x40010, "MM5 sprite tiles come from CHR-ROM"
                flags = (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0) | (s["palette"] & 3)
                sprites.append("    {0x%06X, %d, %d, 0x%02X}" % (s["tile"], s["x"], s["y"], flags))
            frames.append("    {%d, %d, %d}" % (s0, len(sprites) - s0, f["duration"]))
        pals = ", ".join("{0x%02X, 0x%02X, 0x%02X, 0x%02X}" % tuple(c & 0x3F for c in p) for p in b["room"]["sprite_palettes"])
        out.append("    {\"%s\", %d, %d, {%s}}" % (b["name"], f0, len(frames) - f0, pals))
    # MM1 bosses 32-37 (cut ice bomb fire elec guts). MM1 has no intro screen: the pose is
    # the fight-start one-shot anim $ED91[stage], states 0..pose_hold_anim_state (Bomb Man
    # held on 3: the bomb is still in his hand; MM1_INTRO.md). CHR-RAM game: each tile is a
    # file offset (header included) into MM1's PRG, resolved for the boss room's sprite
    # pages. Palettes: the boss room's 4 sprite palettes in MM1 order ("0F light dark 0F"),
    # with the tiles unremapped (the intro draws only the boss with them).
    d1 = json.load(open(os.path.join(HERE, "..", "mm1", "mm1_bosses.json")))
    bosses1 = sorted(d1["bosses"], key=lambda b: b["stage"])
    assert [b["stage"] for b in bosses1] == list(range(6))
    for b in bosses1:
        intro = b["init"]["intro"]
        hold = intro["pose_hold_anim_state"]
        anim = intro["intro_anim"]
        st = b["sprite_types"][anim if anim in b["sprite_types"] else "0x%02X" % int(anim, 16)]
        seq = [f for f in st["frames"]["sequence"] if f["anim_state"] <= hold]
        assert seq, b["name"]
        f0 = len(frames)
        for f in seq:
            s0 = len(sprites)
            for s in f["sprites"]:
                assert 0x10 <= s["tile"] < 0x20010, "MM1 sprite tiles come from PRG"
                flags = (0x40 if s["hflip"] else 0) | (0x80 if s["vflip"] else 0) | (s["palette"] & 3)
                sprites.append("    {0x%06X, %d, %d, 0x%02X}" % (s["tile"], s["x"], s["y"], flags))
            frames.append("    {%d, %d, %d}" % (s0, len(sprites) - s0, f["duration"]))
        pals = ", ".join("{0x%02X, 0x%02X, 0x%02X, 0x%02X}" % tuple(c & 0x3F for c in p) for p in b["room"]["sprite_palettes"])
        out.append("    {\"%s\", %d, %d, {%s}}" % (b["name"], f0, len(frames) - f0, pals))
    lines = ["/* Generated by tools/crossover/portraits/gen_intro_data.py from mm2_bosses.json, mm3_bosses.json, mm4_bosses.json, mm5_bosses.json and mm1_bosses.json.",
             " * File offsets into the player's Mega Man 2 / 3 / 4 / 5 / 1 (USA) ROMs (bosses 0-7 / 8-15 / 16-23 / 24-31 / 32-37) and NES color numbers only.",
             " * Sprite x/y are relative to the intro origin (OAM X 128, Y 120), the same as MM6's",
             " * boss intro object (X $80, Y $78). flags: OAM attribute (palette, $40 hflip, $80 vflip). */",
             "#pragma once", "#include <stdint.h>", "",
             "typedef struct { uint32_t tile; int8_t x, y; uint8_t flags; } Mm6IntroSprite;",
             "typedef struct { uint16_t sprite, sprites, duration; } Mm6IntroFrame;",
             "typedef struct { const char *name; uint16_t frame, frames; uint8_t pal[4][4]; } Mm6IntroBoss;",
             "", "static const Mm6IntroSprite k_intro_sprites[] = {", ",\n".join(sprites), "};",
             "static const Mm6IntroFrame k_intro_frames[] = {", ",\n".join(frames), "};",
             "/* MM2 stage order: heat, air, wood, bubble, quick, flash, metal, crash;\n * then MM3: needle, magnet, gemini, hard, top, snake, spark, shadow;\n * then MM4: bright, toad, drill, pharaoh, ring, dust, dive, skull;\n * then MM5: gravity, wave, stone, gyro, star, charge, napalm, crystal;\n * then MM1: cut, ice, bomb, fire, elec, guts */",
             "static const Mm6IntroBoss k_intro_bosses[%d] = {" % len(out), ",\n".join(out), "};", ""]
    open(OUT, "w").write("\n".join(lines))
    print(f"{OUT}: {len(frames)} frames, {len(sprites)} sprites")


if __name__ == "__main__":
    main()
