# Mega Man 1: boss intro and stage-start presentation (R3)

**Stage order (MM1 stage id = `current_stage` $31 = boss AI selector `game_mode` $AC in the boss room):** 0 Cut Man, 1 Ice Man, 2 Bomb Man, 3 Fire Man, 4 Elec Man, 5 Guts Man.

All offsets are byte offsets into `Mega Man (USA).nes` (SHA-1 2f88381557339a14c20428455f6991c1eb902c99) **including** the 16-byte header. UNROM: bank n, CPU addr a -> 0x10 + n*0x4000 + (a - $8000); fixed bank 7 ($C000-$FFFF) -> 0x1C010 + (a - $C000). Addresses are written BANK:ADDR. Decoded from the ROM with mm1-plasticsmoke as a map; not checked in an emulator.

**MM1 has no boss intro screen.** The stage-select screen flashes the chosen box and the stage loads; no pose, name or stats are shown. The only "intro" is the in-room drop, pose and meter fill at the start of the fight. MM6's intro screen therefore has to be built from the fight's pose anim (below), the room palettes and new name text.

## 1. Stage start

READY text for $C0 (192) frames, then Mega Man teleports down (R1 / R2 own the player and stage-start details). There is nothing boss-specific here.

## 2. In-stage intro (the fight start)

Code: boss-room entry in bank5 scroll_right, then the fight controller 7:DB8C (fixed_stage_entities.asm). Details and tables are in MM1_BOSSES.md, "Common boss engine". Summary:

1. **Room entry** (bank5): the new room descriptor (stage bank $8C71 + screen) has its top 3 bits clear. This triggers hit_flash_palette, palette_timer $48 = 72 frames, seq_step $3E = 1, seq_frames $3C = $70, `game_mode` = stage and **music $0D** ($0B in Wily rooms; R4). The player walks in on scripted input `demo_input` = $9380[stage] (Bomb $20 = Down, Elec $10 = Up, the others 0), with `demo_flag` $A6 set.
2. The palette timer runs out (palette_tick 7:D60A): seq_step 2.
3. **Phase 2:** seq_frames counts down to 0 and the door closes (boss_door_open_3). The boss spawns in slot 1 with:
   - anim $ED91[stage]
   - x $ED9A = 192, y $EDA3 = 180 (Guts 176)
   - yvel FF.C0 (velocity row $C4), flags $17, hp 0
   - $3F = 94
   - Cut Man queues sound $26.
4. **Phase 3:** the intro anim plays once (one-shot, flags bit3).
   - Bomb Man tosses a bomb up (record 12) at $0441 == $3C.
   - The hp fill starts once $3F < $3A. $3F decrements each frame.
   - When the anim wraps ($0441 == 0), the anim id is decremented to the idle anim and the controller goes to phase 4.
5. **Phase 4:** hp +1 every 2nd frame, up to 28 (56 frames), with sound $18 every 8 frames (boss_hp_fill_tick 7:F39B). When $3F reaches 0: phase 5.
6. **Phase 5:** `demo_flag` = 0 and the AI starts (seq_step 5).

**MM2 comparison:** MM2 drops the boss from y 40 at 8 px/f (boss_init 0B:A451, boss_entrance_ai 0B:80D3), holds the pose at a fixed anim frame and fills hp every 4th frame (112 frames). MM1 has no drop phase (the body spawns on the floor), its pose is a one-shot anim, and its fill takes 56 frames. MM6's own intro (3F:F946, fill 3F:EF29 every 4 frames) is closer to MM2.

## 3. What the MM6 intro screen needs (src/mm6_intro.c, tools/crossover/portraits/gen_intro_data.py)

- **Pose frames:** `bosses[i].sprite_types[init.intro.intro_anim].frames.sequence`, states 0..`pose_hold_anim_state`.
  - The keys are the same as in the MM3/MM4/MM5 files, so the existing gen_intro_data.py loop works.
  - Each frame lasts `duration` = rate + 1 frames.
  - The idle anim is `init.intro.idle_anim` (intro anim - 1), if a longer loop is wanted.

| stage | name | intro anim | pose states (frame ids) x frames | hold state | idle anim (frames x f) | unique tiles (intro + idle) | max sprites/frame | palettes used | SP2 / SP3 (room) |
|---|---|---|---|---|---|---|---|---|---|
| 0 | CUT MAN | $1C | 22 x 3 | 0 | $1B: 22 24 x 9 | 15 | 11 | 2 | 0F 30 15 0F / 0F 30 26 0F |
| 1 | ICE MAN | $20 | 37 37 38 x 9 | 2 | $1F: 39 x 16 | 27 | 10 | 1, 2 | 0F 20 21 0F / 0F 30 26 0F |
| 2 | BOMB MAN | $1E | 57 57 58 58 x 13 | **3** | $1D: 57 x 16 | 15 | 14 | 1, 2 | 0F 27 15 0F / 0F 30 26 0F |
| 3 | FIRE MAN | $22 | 3F 3E 3E x 9 | 2 | $21: same list | 14 | 12 | 1, 2, 3 | 0F 20 15 0F / 0F 27 15 0F |
| 4 | ELEC MAN | $24 | 47 47 48 x 9 | 2 | $23: 49 x 16 | 25 | 11 | 1, 2 | 0F 27 15 0F / 0F 30 26 0F |
| 5 | GUTS MAN | $26 | 4F x 3 | 0 | $25: 4F 50 x 15 | 27 | 16 | 1, 2 | 0F 27 15 0F / 0F 37 27 17 |

- **Notes on the poses:**
  - The intro anim pointer is 7:ED91[stage] (file 0x1EDA1); the frame lists are in the bank6 anim directory $8186.
  - Cut Man and Guts Man have a single-frame intro (3 frames long). It is the first idle frame, so MM6 should hold it.
  - Bomb Man's intro anim has 6 states. States 4-5 are frame $30, drawn without the bomb because the bomb has been tossed as a separate projectile. Hold state 3 (frame $58), as `pose_hold_anim_state` = 3 does.
- **Origin:** MM1 sprite offsets are relative to the entity origin, which is the body centre (the bosses stand at y 180, or 176 for Guts, with hh 12 or 16). MM6's intro object sits at ($80, $78) = (128, 120). Keep the offsets as they are; the figure is centred on (128, 120).
- **Tiles:** MM1 is CHR-RAM.
  - `tile` is the file offset of the 16 bytes in **PRG** (bank 0 or 2 for these frames, all < 0x20010), resolved for the boss room's sprite page map (`room.chr_pages`).
  - gen_intro_data.py's MM1 branch should assert `tile < 0x20010`, the inverse of the MM5 assert.
  - Remap by file offset, not by id.
  - At most 27 unique tiles per boss, well inside MM6's 96-tile budget.
- **Palettes:** `room.sprite_palettes` (4 x 4 colours).
  - SP0 = 0F 2C 11 0F and SP1 = 0F 20 38 0F are shared, from the stage block $8CB0.
  - SP2/SP3 come from the boss room's column record (bytes 5-10). They are listed in the table above.
  - Colour 0 is transparent; mask with & $3F as the generator does.
- **Name text:** CUT MAN, ICE MAN, BOMB MAN, FIRE MAN, ELEC MAN, GUTS MAN. Use CUTMAN etc. if the MM6 field style without the space is wanted; all fit easily.
- **Stats** (height, weight, energy, subtitle): MM1 has none, so write them for the mod.
- **Music:** MM1 has no intro jingle. $0D is the boss track at the fight start (see MM1_MUSIC.md, R4).
- **Hit flash** (if the intro needs it): it is not part of the intro.
- **Generator:** `k_intro_bosses[32]` becomes 38 (F, MM1_FRAMEWORK.md). Add an MM1 section reading `../mm1/mm1_bosses.json`, with the same loop as MM5 except the tile assert.

## Uncertainties

- The stage-start READY / teleport timings are summarised; R1/R2 own them.
- The scripted walk-in input for Bomb Man (Down) and Elec Man (Up) is read from $9380. How it matters depends on the entry direction of those rooms (R1/R2).
- The $FE sound queued every even frame after the fill is full: bank04 code reads it as "clear SFX channels, keep music"; R4 to confirm.
- Nothing was checked in an emulator. The sprites were rendered from the decoded data and look correct.
