# MM5 weapons, Rush, Beat, items and the weapon-get screen

Source: `Mega Man 5 (USA).nes` (SHA1 1748e9b6..., MMC3, 256 KB PRG + 256 KB CHR-ROM), read directly with a
disassembler; the lsmmega disassembly gave names where it has them. Machine-readable data:
`mm5_weapons.json` (same keys as `mm4/mm4_weapons.json`; generator kept in the R4 scratch dir as
`gen_mm5_json.py`). Not checked in an emulator.

**Stage order** (= stage id `$26`, confirmed by the stage-music table F:$D4D2 and the weapon-get grants):
0 Gravity, 1 Wave, 2 Stone, 3 Gyro, 4 Star, 5 Charge, 6 Napalm, 7 Crystal.

**Engine rules** (coordinates, terrain probes, hit tables, damage lookup, tink, death, RNG) are R1's
section in `MM5_ENEMIES_0-3.md`. This file repeats only what the weapons need.

## 0. Conventions

- **Addresses** are `bank:$addr`, bank = 8 KB PRG bank in hex. `F:` = the fixed bank ($C000-$FFFF, banks
  $1E/$1F). The game maps banks in pairs: `bankswitch` F:$FF3D puts A at $8000 and A+1 at $A000
  (`$F5`/`$F6` shadows, applied at F:$FF43). The disassembly's folder names are decimal (`27` = bank $1B).
- **File offsets INCLUDE the 16-byte iNES header** (as in the MM4 files):
  PRG bank n: `0x10 + n*0x2000 + (addr & $1FFF)`; fixed: `0x3C010 + (addr - $C000)`;
  CHR 1 KB bank b: `0x40010 + b*0x400`; tile t of a 1 KB bank: `+ (t & $3F)*16`.
- **Speeds** `whole.sub` hex px/frame. **y velocity positive = UP** (MM4 sign; MM6 is + = down).
  x speed is a magnitude along `$0420` (1 right, 2 left, 4 down, 8 up).
- **MM6 match column**: "same bytes" = byte-identical code; "same layout" = same format, different
  address; "different" = re-implement. I searched MM6's PRG for every MM5 routine named below (6- and
  10-byte signatures): **only the sound driver is shared byte-for-byte**. MM5's object engine is the MM4
  engine (several fixed-bank routines are byte-identical to MM4's), not MM6's.

## 1. Engine overview

### 1.1 RAM

| RAM | meaning | MM6 equivalent |
|---|---|---|
| `$32` | current weapon id (table below) | `$0699` = menu position (different numbering) |
| `$B0+id` | energy: `$80` \| units 0-28, `$9C` = owned + full; `$B0` = player HP; `$BC` = Beat | `$0688+i`, 0-$1B, `$80` = not owned |
| `$38` | buster charge counter | `$9E` |
| `$5B` | shot size / damage index of the last shot (0 small, $0D half, $0E full, $0F crystal shard, 1 water) | none (`$0583` per shot) |
| `$6D` | Beat letters, one bit per letter | `$0692-$0695` bit 2 |
| `$BD` / `$BE` / `$BF` | E-tanks (max 9, stored `$80`\|n) / M-tank / lives | `$06A1` / - / `$A9` |
| `$33` / `$34` | shoot pose timer (16) / pose offset (1) | `$97` / `$98` |
| `$35` | slide timer | |
| `$73` | slot of the platform the player stands on (Super Arrow, Rush Jet) | |
| `$04C8` | (player slot 0 var) slot of the Rush Jet being ridden | |
| `$ED` | MMC3 R3 shadow = sprite CHR page $40-$7F (the weapon page) | none (CHR-RAM uploads) |

Objects use the **MM4 layout**: field base + slot, 24 slots, stride $18 (`$0300` type, `$0318/$0330/$0348`
x sub/px/screen, `$0360/$0378/$0390` y, `$03A8/$03C0` x vel, `$03D8/$03F0` y vel, `$0408` shape, `$0420` dir,
`$0450` hp, `$0468-$04E0` vars, `$0528` flags, `$0540` anim phase, `$0558` sub/anim id, `$0570` anim timer,
`$0588/$05A0` AI continuation). Slots: 0 player, 1-3 shots, 4 Rush, 5 effect, 8-$17 enemies.
MM6 is **different** (23 slots, stride $17, base `$03A0`). Details: R1.

### 1.2 Weapon ids, menu, palettes, CHR page

| `$32` | weapon | menu cursor | fire handler 1B: | cost | `$ED` page (01:$85F1) | colours 1-3 (01:$854B) |
|---|---|---|---|---|---|---|
| 0 | Mega Buster (P) | 0 | $90E3 | - | $06 | 0F 2C 11 |
| 1 | Water Wave | 1 | $92AF | 2 | $48 | 0F 20 11 |
| 2 | Gyro Attack | 2 | $923B | 1 | $44 | 0F 20 1A |
| 3 | Crystal Eye | 3 | $923B | 1 | $45 | 0F 20 2C |
| 4 | Napalm Bomb | 4 | $9394 | 1 | $47 | 0F 27 12 |
| 5 | Super Arrow | 5 | $933F | 2 (+1/5 f ridden) | $04 | 0F 2C 11 |
| 6 | Power Stone | 8 | $9416 | 1 | $46 | 0F 20 07 |
| 7 | Gravity Hold | 9 | $947B | 4 | $07 | 0F 20 14 |
| 8 | Charge Kick | 10 | $9553 (RTS; the slide does it) | 1 per kick | $07 | 0F 20 26 |
| 9 | Star Crash | 11 | $93E7 | 2 (+3 on absorb) | $47 | 0F 28 17 |
| A | Rush Coil | 12 | $9087 | 4 per bounce | $46 | 0F 20 16 |
| B | Rush Jet | 13 | $9087 | 1 per 50 f ridden | $46 | 0F 20 16 |
| C | Beat | 6 and 14 | $94D0 | 2 per hit | $49 | 0F 2C 11 |

- Weapon **names**: id 1 is **Water Wave** (MM5's name; the brief's "Wave Burner" is MM6's). Ids 5 and 9 are
  deduced from their AI (5 = the rideable arrow, type $76; 9 = the orbiting star shield, type $77) and from the
  weapon-get text "STAR CRASH AND SUPER ARROW" granting ids 05 and 09. Not verified in play.
- Cursor → weapon: 01:$85E1 (16 entries; cursor 7 and 15 = P, unused).
- **Palette**: on selection the menu copies 01:$854B + cursor*4, bytes 1-3, to `$0611-$0613`, `$0631-$0633` and
  `$07C1` (MM6: palette set id `$AE` through loader 3E:C9EF: **different**, MM6 uses set ids, MM5 raw colours).
- **CHR page**: `$ED` (MMC3 R3, sprite tiles $40-$7F at PPU $1400) = 01:$85F1[cursor]. Also set at stage
  load (F:$D402) and when the menu closes (01:$8209). The Rush AIs change it while Rush is out (Coil $05,
  Jet $04, beam $46). Tiles $40-$64, $6E-$6F and $7A-$7F are identical in every weapon page (pages
  $04-$07, $44-$49): shared buster/explosion/arrow/gravity tiles; $65-$6D and $70-$79 differ per page.
- **Menu** (bank 1, run by the main loop at F:$DE70 with `$F5`=1/`$F6`=8, sound $29): CHR at open
  `$EA-$EF` = 01:$8524 (R0 $CC, R1 $CE, R2 $00, R3 $06, R4 $00, R5 $00); palette 01:$852A (32 bytes);
  screen = pseudo-stage $10, screen 01:$8522[`$2C`]. Weapon icons and names are BG tiles of that screen
  (not decoded). The portrait in the bottom-right is OAM from 01:$8621 + 01:$8611[cursor]
  (`[count-1, $ED page, (y, tile, attr, x)...]`): Mega Man for weapons, Rush Coil / Rush Jet / Beat for
  cursors 12/13/6+14 (decoded as `menu_icon` in the JSON for those three). 16 static OAM bytes from 01:$8601.
  MM6's menu (38:924D) is **different**.

### 1.3 Firing (bank $1B, run from the player code at 1B:$8000)

Dispatch **1B:$906B**: B pressed (`$14` bit 6) → refused if the player's y screen ≠ 0 or energy `$B0+id`
equals 1B:$95C5[id] (00 for P/8/A-C, $80 for the others = owned but empty); else jump via
lo 1B:$9571 / hi 1B:$9581 [id]. Common: pose `$33`=16, `$34`=1 (shooting pose = pose+1); 1B:$9554 sets the
shot dir from held Left/Right or the facing; 1B:$951C probes offset $22/$23 and, if solid, puts the shot at
the player's x (no shots spawned inside walls). Cost: **1B:$953D** (A = units; subtracts, clamps at 0, keeps
bit 7). Bank $1D has a copy at 1D:$B5E8 for per-frame costs.
MM6: dispatch 38:856A, energy 38:9E8E, **different** (MM6 tests B per routine every frame, adds a negative cost).

### 1.4 Spawning helpers (fixed bank; MM4 equivalents)

| MM5 | does | MM4 | MM6 |
|---|---|---|---|
| F:$EAF5 | spawn sub A in slot Y from slot X at offset index `$10` (dx F:$EB62[i], dy F:$EBBC[i]) | (offset table F:$F50B) | different |
| F:$EAA4 | spawn at the source position (copies flags & $60) | F:$F452 same bytes | different |
| F:$EA98 | set sub (anim reset) | | |
| F:$F470 | velocity from angle: Y = angle (dir from F:$ED4B[Y]), A = speed row*8; x from $F49E/$F4EE[A\|(Y&7)], y from index EOR 4 | | different |
| F:$ED5B/$ED5D | angle toward target | | |
| F:$E8E6/$E90C | move right/left | F:$F22D/$F24B (same bytes) | |
| F:$E9B7 / F:$E9E1 | gravity (y vel -= `$A1`, clamp F9.00) / inverted (clamp 07.00) | | ECA4 (different sign) |
| F:$E7B7 | gravity + move + floor (carry = landed; player rides platforms, Rush Jet sets `$04C8`) | | |
| F:$EA3F / F:$EA52 | horizontal / vertical move with collision (carry = hit) | | |
| F:$C4A1 | tile probe (`$10` bit 4 = solid) | | |
| F:$F2FE | delete shot | | |

Offset indices used by weapons: 00/01 = (+16 right / -15 left, -1); $36/$37 = (±20, -1); $3E/$3F = (+16/-15, +8);
$20-$23 = wall probes.

F:$F470 speed rows used: **$40** = 2.50 px/frame (row 8: 0, 0.953, 1.766, 2.309, 2.500 ...), **$48** = 8.00
(row 9: 0, 3.059, 5.656, 7.391, 8.000 ...). Angle is 0-7 within a quadrant set (y component = index EOR 4).

### 1.5 Hitting enemies

The object loop (1C:$8000; AI PC 1C:$88C3/$8993[type], AI bank 1C:$86C3[type] at $A000) tests each enemy
slot ≥ 5:
- **Shot test F:$EFF8**: shots in slots 3..1 with type ≥ $70, renderable, y screen 0. Overlap = enemy extents
  Y F:$F0B1 / X F:$F0F1 [shape & $3F] minus a per-shot reduction F:$F131 (y) / F:$F145 (x) indexed by `$5B`
  (weapon 1 uses F:$F159[phase]; type $C2 explosion uses index $13). Reductions (y, x), signed:
  0 (10,5) 1 (8,6) 2 (8,-4) 3 (4,5) 4 (8,0) 5 (10,-4) 6 (4,0) **7 (-108,-120) = Gravity Hold, whole screen**
  8 (10,5) 9 (-8,-12) A (10,5) B (10,5) C (8,4) D (6,2) E (0,0) F (8,4) 10 (4,6) 11 (0,6) 12 (-4,6) 13 (0,-4).
  Water phases F:$F159 = 01 10 11 12 11 10 (the wave grows and shrinks).
- **Charge Kick**: while the player pose is $B0, the player-contact test F:$EF87 replaces the shot test.
- **Damage engine 1C:$809D**: maps PRG bank `$32` at $A000 and reads **`$A800 + type`** (256-byte table per
  weapon; file `0x10 + w*0x2000 + 0x800 + type`). Beat uses bank $0C only when the hit came from slot 1,
  else bank 0.
  - P: the table is only tested for zero; damage = 1, or 3 when `$5B` ≥ $0E (full charge).
  - Others: damage = value & $7F.
  - Water (1) and Star (9): value bit 7 → the target is deleted (it is an enemy projectile). Star Crash
    then pays 3 units if it was still held (x vel 0) and the shield dies.
  - Charge Kick (8): bit 7 clear → contact damage to Mega Man is skipped during the kick (1C:$83FC).
  - value & $7F = 0 and shape bit 6 (damageable) clear → passes through; = 0 otherwise → **tink**:
    sound $1E, the shot becomes type $46, dir EOR 3 | 8 (back and up), 04.00/04.00; the full charge sub
    $A9 → $A8. Exceptions: Water is consumed, Gravity/Charge have no effect, Napalm is consumed only
    against type $72, Beat returns.
  - Hit: stun `$05B8` = 8 ($30 for the boss slot `$56`), sound $2A, hp `$0450` -= damage.
  - 0 hp: next form 1C:$87C3[type] if any; Gravity Hold kills → type $C6 + (anim bank - $12)/2 with
    `$0468`=$14 (falls up, 1D:$B119); otherwise sound $2B, type $B8 sub $42, y vel FF.00.
  - After the hit: Gravity and Charge are never consumed; Beat pays 2 units (1C:$8288) and returns;
    the full charge (`$5B`=$0E) **pierces** if the enemy had < 4 hp before the hit; everything else is
    consumed (Napalm turns into its $C2 explosion).
- Player contact damage: 1C:$82D6 with 1C:$85C3[type].

MM6: shot-side hit loop 38:8FDF / ECC4 with an "inbox" byte and class tables (MM6_WEAPON_NOTES §3):
**different**. MM5's per-weapon, per-type byte tables are the MM3/MM4 model, so `enemies[].damage` in the
JSON plugs into the existing MM3/MM4 crossover damage code.

### 1.6 Sprites

Anim bank per object type F:$E33B[type] (weapons, Rush, Beat, explosions: $12, pair $12/$13). Frameset
pointer `$8600+sub` lo / `$8700+sub` hi → `[count-1 | $80 = upper record table, ticks]` + frame ids;
each id shows ticks+1 frames; id 0 deletes the entity (F:$E057). Record pointer `$8000/$8200` (or
`$8100/$8300` upper) → `[CHR 1 KB bank, n-1, coord id, (tile, attr) * n]`; coords `$8400/$8500` → (dy, dx)
pairs, drawn facing left; facing right x = $F8 - dx, vflip y = $F8 - dy. CHR: the first tile's region
(tile >> 6) picks R2-R5 (`$EC+region`); every frame F:$DF5E resets `$EC/$EE/$EF` = $FF and the first object
to claim a region sets it (a conflict = not drawn); region 1 (`$ED`) is never claimed (the weapon page).
None of the weapon records mixes regions.
MM6: the same table addresses ($8000-$8300, $8400/$8500, $8600/$8700 in the anim bank) = **same layout**,
but MM6's record has no CHR byte (CHR-RAM) and different frameset handling (MM6_OBJECT_NOTES §6).

## 2. Mega Buster (only where MM5 differs from MM6)

Handlers 1B:$90E3 / $918B; AI 1D:$AF66; type $70.
- At most 3 shots (slots 3..1). No new shot while any slot holds sub $A8/$A9 or slot 1 is type $45.
- Charge `$38`: +1 per frame while B is held (not while riding, player state 4); sound $22 at $20; past $56 it
  wraps to $50. Mega Man's palette cycles from 1B:$8F47/$8F4F/$8F57 by level.
- Release thresholds 1B:$9591: **$28 (40 frames) half, $50 (80) full**. MM6: $24 half, `$06AB`=$5A (90) full.
- Level table: sub 1B:$9594 = $18/$A8/$A9; offset 0/$36/$36; x vel 04.33 / 05.00 / 05.00 (on the Rush Jet:
  07.33 and y + 6); `$5B` 1B:$95A0 = 00/0D/0E; sound 1B:$95A3 = $1A/$20/$21. `$0468` = charge.
- Damage: 1 (small/half), 3 (full); the full shot passes through enemies left with < 4 hp before the hit.
- The buster AI breaks tile-type $30 blocks in stages with 1D:$B0E1[stage] ≠ 0 (stage 2 Stone, $0B, $0C), sound $2B.
- Frames: $18 → frame $21 (tile $40, palette 1, shared page); $A8 → $71, $72; $A9 → $6E, $6F, $70, $71 (page $06).

## 3. Robot Master weapons

### 3.1 Water Wave (id 1, Wave Man, stage 1)
1B:$92AF; AI 1D:$B481; type $75, sub $B2.
- Needs slots 1-3 all empty, no wall ahead (probe $20/$21) and the player grounded (tests `$49`, `$46`,
  1B:$95E8[stage]). Cost 2, sound $40.
- 3 waves in slots 3..1, offset $3E/$3F (+16/-15, +8), x vel 03.00, y vel FF.C0, `$0468` = $13. Start delays
  1B:$95E1 = 0, 3, 6 frames; waves 2-3 are hidden (flags bit 2) until then.
- AI: on anim timer 2, y += 1D:$B4D6[phase] (-4,-4,-4,+4,+4,+4) and the probe is 1D:$B4DC[phase]; `$5B` = 1
  (hit size via F:$F159[phase]). Falls with gravity, wall probe $1A; dies at a wall at phase 5.
- Removes enemy projectiles (table bit 7). Never tinks (consumed instead).
- Frames $B2: $89 $8A $8B $8C $8B $8A (page $48).
- "Under water" behaviour: no special case found in the handler beyond the grounded test.

### 3.2 Gyro Attack (id 2, Gyro Man, stage 3)
1B:$923B (shared with Crystal, Y = slot 1); AI 1D:$B44B; type $74, sub $AA.
- One shot (slot 1). Speed 03.00, sound $41 (repeats every 36 frames in flight). Cost 1.
- Steering: Up or Down held → dir becomes vertical, once.
- No terrain collision; deleted when its y screen ≠ 0 (offscreen).
- Frames $AA: $5E-$61 (page $44).

### 3.3 Crystal Eye (id 3, Crystal Man, stage 7)
1B:$923B; AI 1D:$B3B4; type $73, sub $AC.
- One shot, 04.00, sound $1A, cost 1.
- At a wall (probe $1A) it splits into 3 shards in slots 3..1 (sub $AD, `$5B` = $0F): back 04.00; back-up
  02.D4/02.D4; back-down 02.D4/02.D4. Shards bounce off walls and floors (probes $1A/$13) and live 120
  frames, then become harmless type 1 sub $42.
- Frames $AC: $7C x4, $7D, $7E, $7F, $7F, $80; $AD: $81 x4, $82, $83, $84, $84, $85 (page $45).

### 3.4 Napalm Bomb (id 4, Napalm Man, stage 6)
1B:$9394; AI 1D:$B35F; type $72, sub $B1.
- Up to 3 (slots 3..1). x vel 01.00, y vel FF.C0, gravity, floor probe $13. Bounce 01.80, or 02.80 if it fell
  faster than -3. Reverses at walls (probe $1A). Cost 1, sound $1A.
- Fuse 120 frames → explosion type $C2 sub $42 (AI 1D:$9066, hit index $13). Also explodes on a hit.
- Frames $B1: $8F-$92 (page $47); explosion $42: $22-$26 then end (shared tiles $59-$5F).

### 3.5 Power Stone (id 6, Stone Man, stage 2)
1B:$9416; AI 1D:$B679; type $78, sub $AF. Sound $43, cost 1.
- 3 stones in slots 3..1 at (+20, +16), (-20, +16), (0, -24) from the player (dy + = up); start angles
  `$0468` = 2/6/$C, `$0498` = 1.
- Spiral: each period the stone re-aims via F:$F470 with speed row $48 and the angle stepping by -1; the
  period grows every 4 frames, so the circle widens. Deleted once ≥ 8 periods and offscreen. No terrain.
- Frames $AF: $62-$65 (page $46).

### 3.6 Gravity Hold (id 7, Gravity Man, stage 0)
1B:$947B; AI 1D:$B0F7; slot 1 type $C5 sub $62 at the screen centre (y $80), `$0469` = 6 frames.
Sound $44, cost 4. BG flash: `$0610` = $20.
- Its hit index 7 covers the whole screen: every damageable enemy is hit once.
- Kills become type $C6-$C8 (by anim bank), AI 1D:$B119: after 20 frames they vflip and fall upward off
  the screen.
- Frames $62: $27 (one tile, $7F, shared).

### 3.7 Charge Kick (id 8, Charge Man, stage 5)
No shot: the slide (1B:$80F0) does it. Slide timer `$35` = $1A (26 frames), x vel 02.80.
With weapon 8 and `$B8` ≠ $80: cost 1 per slide, sound $23, player pose $B0.
- Hits by contact (F:$EF87) during the pose; never consumed; table bit 7 clear → the enemy cannot hurt Mega
  Man during the kick.
- Frames $B0 (player sprite): $86-$88, CHR bank $03 in region 0 (the player's page), 12-14 sprites.

### 3.8 Star Crash (id 9, Star Man, stage 4)
1B:$93E7; AI 1D:$B60E; slot 1, type $77, sub $B3 (forming) → $AB from phase 2; pinned to the player.
- B again launches it forward at 03.00 (continuation 1D:$B66D), cost 2 on creation.
- While held it absorbs enemy projectiles (table bit 7): costs 3 units and the shield is destroyed.
- Frames $B3: $42, $43, $43; $AB: $66, $67, $76, $77 (page $47).

### 3.9 Super Arrow (id 5, from Star Man's weapon-get, see 5.3)
1B:$933F; AI 1D:$B4E8; type $76, sub $20, offset $36/$37, shape $1A, platform flag.
- Hovers 30 frames, then accelerates by 00.33 per frame up to 04.00 (wall probe $1E).
- At a wall: next phase, stuck in the wall for 120 frames, then harmless type 1 sub $42.
- Rideable: while `$73` = its slot it costs 1 unit every 5 frames.
- Deleted below 1D:$B5FE[stage] (C0 for stages 3/$B, D0 for $C, else F0) when the stage scrolls
  vertically; stage $0E special-cased.
- Firing cost 2, sound $1A. Frames $20: $52, $53 (page $04, tiles $66-$6D).

## 4. Rush and Beat

### 4.1 Rush Coil (id A, from the start) and Rush Jet (id B)
Both: handler 1B:$9087. B pressed, slot 4 free and energy ≠ $80 (else the buster fires). Shape 1B:$95A8.
- Arrival: sub $4E beam at offset $36/$37, y = 0, y vel 08.00 downward accelerating by 00.40 (`$ED` = $46).
  Lands near the player (within $28 px for Coil, $10 for Jet) unless vertical scroll `$46` or gravity
  flipped `$AF`.
- **Coil** (type $02, AI 1D:$B13F): landed → sub $99, `$ED` = $05. Bounce when the player state < 2,
  |dx| < 7 and the player is ≥ 12 px above: Rush y vel 05.A9, shape $11, cost 4; the player gets y vel
  04.A9 (uncertain). Then sub $9A and it beams out at 08.00 after landing.
- **Jet** (type $45, AI 1D:$B239): landed with y < $D0 → sub $98, `$ED` = $04, platform. Ridden: speeds
  1D:$B34F = cruise 01.4C, held forward 01.33 + 00.7F, held back 01.00, up/down 00.B5/00.B5 (**the same
  values as MM4's Rush Jet**); y clamped $1C-$E8. Cost 1 per 50 frames ridden. Beams out at a wall or empty.
- Frames: beam $4E: $73 $74 $73 $75 $75 $73 $74 $73 (page $46); Coil $99: $4B, $9A: $4C $4D (page $05); Jet $98:
  $49 $4A (page $04).

### 4.2 Beat (id C)
1B:$94D0; AI 1D:$B6C8; slot 1, type $79. Needs `$BC` ≠ $80 and slot 1 free, else the buster fires. Sound $3E.
- Arrives from y = 0 moving down at 02.80 (sub $9B), then hovers at the player's x ±16, y -24 (sub $9C) using
  F:$F470 speed row $40 (2.50 px/frame).
- Every 10 frames it picks the nearest damageable enemy in slots $17..$08 (smallest of |dx|, |dy|) and homes
  at the same speed. Damage from bank $0C's table; it pays 2 units per hit and returns to Mega Man.
- Empty → flies away (type $46, 01.C6).
- Frames $9B: $93-$95; $9C: a 12-step loop of $93-$96 (page $49).
- MM6's Beat (type $0D, 38:9EB8) is **different**.

## 5. Items, letters and the weapon-get screen

### 5.1 Items
Pickup 1D:$AE05; by item sub: amount 1D:$AEB8, sound 1D:$AEC7, handler lo/hi 1D:$AED6/$AEE5.

| sub | item |
|---|---|
| $72 / $73 | E-tank (`$BD`) / M-tank (`$BE`) |
| $74 / $75 | health 10 / 2 |
| $76 / $77 | weapon energy 10 / 2 |
| $78 | 1-up |
| $79-$80 | Beat letters: sets bit F:$F239+sub (bit table F:$F2B2) in `$6D`; all 8 → `$BC` = $9C (Beat owned, full). Sound $24 |

Placed items are type $B6 with stage object ids $81-$8F (object id tables 1B:$9A42 flags / $9AD2 type /
$9B62 shape / $9BF2 sub / $9C82 hp; killed bits at `$0100`).

### 5.2 Beat letters (M-E-G-A-M-A-N-V, one per Robot Master stage)
Stage object list (stage bank at $A000: screen $AA00, x $AA80, y $AB00, object id $AB80):

| stage | list index | screen | x | y | sub |
|---|---|---|---|---|---|
| 0 Gravity | 39 | $0F | $B0 | $3F | $79 |
| 1 Wave | 64 | $38 | $B0 | $58 | $7A |
| 2 Stone | 11 | $06 | $B0 | $C8 | $7B |
| 3 Gyro | 44 | $11 | $D8 | $D7 | $7C |
| 4 Star | 18 | $09 | $70 | $2F | $7D |
| 5 Charge | 35 | $12 | $30 | $4E | $7E |
| 6 Napalm | 36 | $12 | $B8 | $B8 | $7F |
| 7 Crystal | 46 | $16 | $50 | $80 | $80 |

Rule: each letter sets one bit of `$6D`; when all 8 are set, Beat is owned and full. Which letter (M, E, ...)
each sub draws is not verified (likely $79 = M ... $80 = V in order).

### 5.3 Weapon-get screen (bank $17, 17:$8860; `$6C` = stage)
- Screen = pseudo-stage $10; music $14 (17:$88F9); Mega Man type 1, anim $1B at x $80, y $6C.
- Text: 17:$8EFF[stage] → string at 17:$8F07.. ended by $2E, followed by 2 grant ids; each grant sets `$B0+id`
  = $9C. Sound $3C at 17:$899C; letters print at 17:$89C4.
- Grants: 0 Gravity → 7; 1 Wave → 1; 2 Stone → 6; 3 Gyro → 2 + **B (Rush Jet)**; 4 Star → 9 + **5 (Super
  Arrow)**; 5 Charge → 8; 6 Napalm → 4; 7 Crystal → 3. Rush Coil is owned from the start.
- Stage start (F:$E4F6) refills `$B0-$BC` to $9C (assumed: only owned entries; uncertain).
- Password decode 17:$8761, boss bits via 17:$9111 pairs.
- MM6's weapon-get (3B:BD1B) is **different**.

## 6. Sounds used by weapons
$1A buster / generic shot, $20 half, $21 full, $22 charging, $23 charge kick, $1E tink, $2A enemy hit,
$2B destroyed, $3E Beat, $40 Water Wave, $41 Gyro Attack, $43 Power Stone, $44 Gravity Hold, $24 1-up/letter,
$29 menu open, $4B weapon energy. Ids are MM5 driver ids (see `MM5_MUSIC.md`).

## 7. Porting notes
- **Data you can take as-is**: the per-weapon damage tables (`enemies[].damage` + `beat`), sprite frames
  (sprite_types, tiles as CHR-ROM file offsets), palettes, speeds and timers above. Tiles must be copied
  from CHR-ROM (MM6 is CHR-RAM).
- **Tile budget** (MM6 weapon page $71-$7F = 15 tiles): Buster 20 tiles (shared buster tile + charge
  frames), Gyro 18, Crystal 17, Charge Kick 28 (player tiles, probably not needed as weapon tiles),
  Rush Coil 24 (incl. beam) exceed 15; the rest fit. The charged shots and the Rush beam need a different
  page or MM6's own graphics.
- **Nothing of the weapon engine is byte-shared with MM6.** Reuse MM4-port code where MM5 matches MM4:
  Rush Jet speeds, the gravity/move helpers, the shot-hit/damage-table model.
- Behaviours MM6 has no equivalent for: Gravity Hold's screen-wide hit + upward fall, Charge Kick
  (contact attack in a slide), Super Arrow as a platform, Star Crash absorbing projectiles, Beat homing.

## 8. Uncertain / not found
- Ids 5 / 9 naming (deduced, see 1.2). Letter sub → letter mapping. Coil's player bounce velocity.
- Stage-start refill condition (owned only?).
- Sound $3C on the weapon-get screen (the disassembly calls it `metall_cannon`).
- Menu weapon icons are BG tiles; not decoded.
- Water Wave under water: no special case found.
- Not run in an emulator.
