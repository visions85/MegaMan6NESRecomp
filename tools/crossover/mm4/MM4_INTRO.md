# Mega Man 4: boss intro and stage-start presentation (R3)

**Stage order (MM4 stage id):** 0 Bright Man, 1 Toad Man, 2 Drill Man, 3 Pharaoh Man, 4 Ring Man, 5 Dust Man, 6 Dive Man, 7 Skull Man.

All offsets are byte offsets into the **Rev 1** .nes including the 16-byte header (bank n, addr a -> 0x10 + n*0x2000 + (a & 0x1FFF)). Rev 0 and Rev 1 are identical in everything below (the only differences are bank $2C $B74A and the checksum, see MM4_BOSSES.md).

MM4 has two presentations: the **stage-select intro** (the Robot Master poses on a backdrop and his name is typed) and the **in-stage intro** (the boss drops into his room, poses, and the meter fills). Both use the same pose anim: sub $44+stage, held at anim phase 5. MM4 has no stats screen (no height/weight/energy text), so MM6's intro text must be written for the mod, as for MM2/MM3.

## 1. Stage-select intro: bank39 L_8F93 ($8F93, file 0x72FA3)

Source: `mm4/src/bank39.asm:1562-1720`. Runs after a Robot Master stage is chosen.

1. palette_fade_out, OAM cleared (cursor 4), all entities cleared, rendering off.
2. **CHR**: stage_init_visuals with X = $18+stage (bank $28 visual-set directory $B800/$B870). These sets have no palette block (first byte $FF) and only upload sprite pages (table below). BG pattern tiles are left as the stage-select screen had them.
3. **Backdrop**: rendering on; stage_id is temporarily $10 and $2A = 2, then 32 nametable columns are streamed with nametable_write_setup (pseudo-stage $10, screen 2 = the shared intro backdrop; the stage layout format is R1's). stage_id restored.
4. **BG palette target**: 16 bytes $9596 + stage*16 -> $0620 (fade target); sprite targets ($0630) all $0F.
5. **Palette programs**: pal_anim_prog slots 1-3 = stage*3 + $92, +$93, +$94 (frame/delay cleared). These animate the backdrop (the 'cascade'); slot 0 untouched. All four are cleared at the end. (Program format: R1's palette-animation notes.)
6. **Figure**: entity slot 0 = type $81 (generic actor), sub $44+stage, flags $90, x $80 (128), y $74 (116), screen 0. Ring Man only (stage 4): slot 1 = type $81 sub $0F at x $7F (127), y $63 (99): an 8x8 glint (27 frames blank tile $6F, then sprites $22-$25 = tiles $F6-$F9 palette 1, 3 frames each; deleted after 48 frames).
7. One entity frame, rendering on, **music $0F** (boss intro jingle, queue_sound_param), palette_fade_in (BG).
8. **Sprite fade-in**: offset o = $30, $20, $10, $00 (4 steps, 10 frames each): every sprite colour = max(colour - o, $0F as floor when the subtraction borrows). SP0/SP1 from $9616 (file 0x73626): 0F 0F 2C 11 / 0F 0F 30 37 (Mega Man's palettes); SP2/SP3 from $961E + stage*8 (file 0x7362E). Written to both $0610.. and $0630..
9. entity_tick_frame until the figure's anim_phase == 5 (phases 0-4 last 9 frames each: 45 frames).
10. **Name**: teletype text block $0B + stage (pointer lo/hi $94D9/$94F1, files 0x734E9/0x73501): [PPU hi, PPU lo, letters..., $FF]; one letter every 10 frames (blocks $0B-$12 print without the $35 blip; other blocks blip). Font: $80 + (letter - 'A'), $9A = space (BG tiles of the stage-select CHR).
11. Hold 240 frames, clear the four palette programs, return (the stage then loads).

The figure is drawn through the normal entity renderer (anim pair $0E/$0F, same records as in the fight). After step 9 no more entity frames run, so the pose stays on its phase-5 frame (uncertain only in that frame_wait_x was not traced; the effect is the same).

### Per boss

| stage | name (block) | text file / PPU | intro sub | sprite ids by phase (9 frames each) | tiles | intro SP2 / SP3 ($961E) | room SP2 / SP3 | BG palette ($9596) | pal programs |
|---|---|---|---|---|---|---|---|---|---|
| 0 | BRIGHT MAN ($0B) | 0x73480 / $224B (row 18, col 11) | $44 | 5B 5A 5A 5D 5D 5D | 45 (below $A0: $87) | 0F 0F 20 26 / 0F 0F 20 29 | 0F 0F 20 26 / 0F 0F 20 29 | 0F 30 2C 11 0F 36 26 16 0F 16 26 36 0F 16 16 16 | $92-$94 |
| 1 | TOAD MAN ($0C) | 0x7348D / $224C (row 18, col 12) | $45 | 88 89 89 8F 8F 8F | 49 (below $A0: $85 $86 $87 $8A $8B $8C $8D $8E $8F) | 0F 0F 38 29 / 0F 0F 27 2C | 0F 0F 38 29 / 0F 0F 27 2C | 0F 30 2C 11 0F 30 38 29 0F 29 38 30 0F 29 29 29 | $95-$97 |
| 2 | DRILL MAN ($0D) | 0x73498 / $224B (row 18, col 11) | $46 | 64 65 65 70 70 70 | 32 (all >= $A0) | 0F 0F 20 16 / 0F 0F 20 10 | 0F 0F 20 16 / 0F 0F 20 10 | 0F 30 2C 11 0F 20 10 16 0F 16 10 20 0F 16 16 16 | $98-$9A |
| 3 | PHARAOH MAN ($0E) | 0x734A4 / $224A (row 18, col 10) | $47 | 49 7C 7C 85 85 85 | 37 (below $A0: $5A $5B $5E $5F) | 0F 0F 20 27 / 0F 20 2C 11 | 0F 0F 20 27 / 0F 20 2C 11 | 0F 30 2C 11 0F 30 37 27 0F 27 37 30 0F 27 27 27 | $9B-$9D |
| 4 | RING MAN ($0F) | 0x734B2 / $224C (row 18, col 12) | $48 | 15 20 20 21 21 21 | 30 (all >= $A0) | 0F 0F 28 16 / 0F 0F 20 29 | 0F 0F 28 16 / 0F 0F 0F 0F | 0F 30 2C 11 0F 36 27 16 0F 16 27 36 0F 16 16 16 | $9E-$A0 |
| 5 | DUST MAN ($10) | 0x734BD / $224C (row 18, col 12) | $49 | 2D 34 34 39 39 39 | 36 (all >= $A0) | 0F 0F 20 10 / 0F 0F 20 21 | 0F 0F 20 10 / 0F 0F 20 21 | 0F 30 2C 11 0F 20 21 11 0F 11 21 20 0F 11 11 11 | $A1-$A3 |
| 6 | DIVE MAN ($11) | 0x734C8 / $224C (row 18, col 12) | $4A | 3F 40 40 90 90 90 | 40 (all >= $A0) | 0F 0F 20 1C / 0F 0F 20 16 | 0F 0F 20 1C / 0F 0F 20 16 | 0F 30 2C 11 0F 3C 2C 11 0F 1C 2C 3C 0F 1C 1C 1C | $A4-$A6 |
| 7 | SKULL MAN ($12) | 0x734D3 / $224B (row 18, col 11) | $4B | 01 07 07 0B 0B 0B | 35 (all >= $A0) | 0F 0F 20 16 / 0F 0F 20 10 | 0F 0F 20 16 / 0F 0F 20 10 | 0F 30 2C 11 0F 20 10 00 0F 00 10 20 0F 00 00 00 | $A7-$A9 |

Only Ring Man's palettes differ: his boss room streams SP3 = all $0F (unused by his body, which uses palettes 1-2); the intro uses 0F 0F 20 29. For MM6, take SP2/SP3 from $961E (or `room.sprite_palettes`, identical for the colours actually used).

### Intro sprite CHR (visual sets $18-$1F)

Directory bank $28 $B800/$B870 + set. Each entry: [bank N (at $8000, N+1 at $A000), pages of 256 bytes, src hi, PPU hi]. These upload exactly the same PRG data as the boss-room streams, so **the tile file offsets in `mm4_bosses.json` are valid for the intro too** (checked for every sprite of every intro frame). Tiles below $A0 come from: $80-$8F page $18 (sets $18, $19, $1A, $1E), $5A-$5F page $15 (set $1B), and for Toad $85-$8F page $18.

| set | uploads (file offset -> sprite tiles) |
|---|---|
| $18 (Bright Man) | 0x1010-0x160F -> $A0-$FF; 0x7410-0x750F -> $80-$8F |
| $19 (Toad Man) | 0x1610-0x1C0F -> $A0-$FF; 0x7710-0x780F -> $80-$8F |
| $1A (Drill Man) | 0x1C10-0x200F -> $A0-$DF; 0x2010-0x220F -> $E0-$FF; 0x7310-0x740F -> $80-$8F |
| $1B (Pharaoh Man) | 0x2210-0x280F -> $A0-$FF; 0x7510-0x760F -> $80-$8F; 0x7610-0x770F -> $50-$5F |
| $1C (Ring Man) | 0x610-0x70F -> $60-$6F; 0x2810-0x2E0F -> $A0-$FF |
| $1D (Dust Man) | 0x2E10-0x300F -> $A0-$BF; 0x3010-0x340F -> $C0-$FF |
| $1E (Dive Man) | 0x7210-0x730F -> $80-$8F; 0x3410-0x3A0F -> $A0-$FF |
| $1F (Skull Man) | 0x3A10-0x400F -> $A0-$FF |

## 2. In-stage intro (the fight start)

Source: `bank35.asm:860-1000` (type $B8, $A7F9). Details and tables in MM4_BOSSES.md 'Common boss engine'. Summary:

1. The intro shell (type $B8) is in the stage object list on the boss screen at (216, 0). If the boss is already beaten the player teleports out.
2. Every frame until the player is frozen it calls $FD9C: sound $11 (boss music), player state $09, $0146 = boss slot.
3. Sub $44+boss; it falls without collision to y $80, then with gravity and the per-boss floor probe ($A8B4: 13 0A 0A 0A 0C 0C 0A 08) until it lands.
4. The pose anim runs to phase 5 and is held. $0132 = $8F (meter shown), meter $BF fills +1 every 8 frames with sound $29 to 28 (224 frames).
5. It becomes the boss (type/sub/shape/xvel from $A8BC/$A8C4/$A8CC/$A8DE/$A8E6, hp 28), the player is released (state 0).

## 3. What the MM6 intro screen needs (src/mm6_intro.c, tools/crossover/portraits/gen_intro_data.py)

- **Pose frames**: `bosses[i].sprite_types[init.intro.intro_anim].frames.sequence`, states 0..`pose_hold_anim_state` (= 5 for all eight). Each state lasts 9 frames (ticks 8). Sprite x/y are offsets from the figure origin; MM4 draws the figure at (128, 116), MM6's intro object is at ($80, $78) = (128, 120): keep the offsets as they are (the figure sits 4 px lower in MM6) or subtract 4 from y to match MM4's screen position.
- **Tiles**: `tile` = Rev 1 file offset of each 16-byte tile. Unique tiles per pose: Bright 45, Toad 49, Drill 32, Pharaoh 37, Ring 30, Dust 36, Dive 40, Skull 35, all under MM6's 96-tile budget ($A0-$FF). Some ids are below $A0 (see table); the generator should remap by file offset, not by id.
- **Palettes**: palettes 1-3 are used (palette 1 = SP1 = 0F 0F 30 37, Mega Man's white/skin, shared by every MM4 boss). SP2/SP3 per boss from the table above.
- **Name text**: BRIGHT MAN, TOAD MAN, DRILL MAN, PHARAOH MAN, RING MAN, DUST MAN, DIVE MAN, SKULL MAN (MM6's 12-character name field holds all of them; MM6 style drops the space, e.g. BRIGHTMAN).
- **Stats** (height, weight, energy, location, subtitle): none in MM4; write them for the mod.
- **Music**: track $0F for the stage-select intro (bank39 $9050) and $11 (boss fight) queued by $FD9C at the in-stage intro; see MM4_MUSIC.md.
- **Extra**: Ring Man's glint prop (sub $0F, tiles $F6-$F9) is optional decoration.
- **Stage-select portraits**: already in `tools/crossover/portraits/mm4.json` (not part of R3).

## Uncertainties

- The backdrop layout (pseudo-stage $10, screen 2) and the palette programs $92-$A9 were not decoded (stage/palette-animation formats are R1's).
- Type $81's own behaviour (bank3B $8823) was not traced; the figure is assumed to only animate.
