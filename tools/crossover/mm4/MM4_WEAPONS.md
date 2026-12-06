# Mega Man 4 weapons (for the MM6 crossover)

MM4 stage order (stage id `$22`, used everywhere below): **0 Bright, 1 Toad, 2 Drill, 3 Pharaoh, 4 Ring, 5 Dust, 6 Dive, 7 Skull.**

These notes are for re-creating MM4's eight Robot Master weapons, Rush Coil / Jet / Marine and the Wire / Balloon adaptors in C, fired by MM6's Mega Man in MM6's engine, the same way the MM2 and MM3 weapons were done (`../mm3/MM3_WEAPONS.md`, `src/mm6_weapons.c`). The music driver is in `MM4_MUSIC.md`.

- **Machine-readable companion:** `mm4_weapons.json`. It uses the MM3 keys:
  - `weapons[].sprite_types[].frames.sequence[]` with `{x, y, tile, chr, palette, hflip, vflip, behind_bg}`;
  - `menu_icon`;
  - `megaman_palette_sprite0_colors_1_3`;
  - per-weapon damage by entity type, the contact damage, and an `enemies` list.

  A copy of `gen_weapon_data.py` can read it. Differences from MM3's file:
  - `chr_90_9F_page` replaces `chr_40_7F_bank`;
  - the damage map is `by_type` (entity type) instead of `by_enemy_id`;
  - sprite-type keys are MM4 sub-types (animation ids). `"62@37"` = sub $62 in anim bank $37.
- **Sources:**
  - the disassembly `mm4/src` (MM4 USA **Rev 0**), mainly `bank3C.asm` (weapon fire handlers, player states, pause menu), `bank3A.asm` (shot behaviours, damage engine), `bank39.asm` (weapon get), `bank3B.asm` (item pickups) and `fixed/*.asm`;
  - the numbers were read from the player's **Rev 1** ROM.
- **Rev 0 vs Rev 1:** a full compare of the disassembly against Rev 1 found 3 differing bytes. Every address in this file is the same in both. See "Rev 0 / Rev 1" at the end.
- **ROM data:** only offsets and decoded numbers are recorded here. Read graphics and tables from the player's ROM at runtime.
- **Not run:** nothing here was checked in an emulator. Doubtful points are marked **(unverified)**.
- **Disassembly comments that are wrong:** several were found and are corrected here. They are listed at the end.

## Conventions

- **File offsets** include the 16-byte iNES header.
  - MM4 is MMC3 with 64 PRG banks of 8 KB and **CHR-RAM** (no CHR-ROM).
  - Bank n, address a → `file = 0x10 + n*0x2000 + (a & $1FFF)`.
  - The fixed bank ($C000-$FFFF) is at `file = 0x7C010 + (a - $C000)`.
- **CHR uploads.** Graphics are copied into CHR-RAM by *visual sets*:
  - `stage_init_visuals` ($DA05) reads the bank $28 directory at `$B800/$B870`. Each entry is `[bank, pages, src hi, PPU hi]`. An 8-byte sprite palette 2-3 may precede the entries.
  - `stage_load_screen` ($DA8B) reads the bank $29 directory at `$B800/$B860`. Each entry is `[bank, tiles, src hi, PPU hi]`, streamed 3 tiles per frame.
  - The loader maps `bank` at $8000 and `bank+1` at $A000. So an entry (b, src) starts at `file = 0x10 + b*0x2000 + (src - $8000)`, and tile k of it is at `+ k*16`.
- **Speeds:** `whole.sub` hex (sub/256 px per frame).
  - **y velocity positive = UP.**
  - x speed is a magnitude applied along `ent_dir`. Bits of `ent_dir`: 0 = right, 1 = left, 2 = down, 3 = up.
- **Gravity:** `y_vel -= $00.40` per frame ($00.15 under water), clamped at `$F9.00`.
- **Timing:** 60 Hz frames. An animation frame shows for `ticks+1` frames.
- **Entities:** fields live at `$0300 + slot`, with a stride of $18 between fields and 24 slots.
  - Slots: 0 = player, 1-3 = shots, 4 = Rush or the wire hook, 5 = effect, 8 and up = enemies.
  - Fields used here (`mm4/include/constants.inc`; slot n of a field = base + n): `ent_type` $0300, `ent_x_px` $0330, `ent_y_px` $0378, `ent_xvel_sub/ent_xvel` $03A8/$03C0, `ent_yvel_sub/ent_yvel` $03D8/$03F0, `ent_shape` $0408, `ent_dir` $0420, `ent_hp` $0468 (a general parameter), `ent_var5` $0480, `ent_var6` $0498, `ent_flags` $0528 (7 renderable, 6 facing right, 5 behind BG, 4 camera-relative, 3 wide range), `ent_anim_phase` $0540, `ent_sub_type` $0558, `ent_stun` $05B8.
  - **Shots are camera-relative** (flags $90). They are deleted as soon as they leave the camera screen, unless flags bit 3 is set (the Ring sets it), which allows 48 px off-screen.
- **Frames (JSON):**
  - x, y = offset of the 8x8 sprite's top-left from the entity origin, **facing left**.
  - MM4 stores a second offset set for facing right (position set + 1). It is the mirror (`x' = -x-8`) for all weapon frames except the wire hook (sub $3C/$3D), which is always drawn with the left set.
  - The attribute is EORed with $40 when facing right.
  - `end: true` means the next animation id is 0, which makes the renderer delete the entity. `anim_seq.loops` = the animation wraps.

## Engine overview (shared by all weapons)

### RAM

| RAM | Use |
|---|---|
| `$A0` | `current_weapon`: 0 P (buster), 1 Rush Coil, 2 Rush Jet, 3 Rush Marine, 4 Rain Flush, 5 Wire, 6 Balloon, 7 Dive Missile, 8 Ring Boomerang, 9 Drill Bomb, $A Dust Crusher, $B Pharaoh Shot, $C Flash Stopper, $D Skull Barrier |
| `$B0 + id` | energy (`$B0` = player HP). `$80 \| units`, units 0-28. **$9C = owned + full**. Bit 7 = owned |
| `$35` | buster charge counter |
| `$32` / `$33` | shoot-pose timer / pose offset (1 = shooting, 2 = throwing). No new throw while `$33` ≠ 0 |
| `$013A` | Rain Flush timer (the disassembly calls it "screen shake") |
| `$013B` | rain sprite drift (+4 per frame) |
| `$0145` | slot that owns the rain (1 = the player's; ≥ $10 = an enemy's rain) |
| `$013C/$013D` | Flash Stopper timer (16-bit) |
| `$0510` | Rush Marine fuel timer |
| `$0064 + n` | adaptor-item collected flags (set to $9C) |

### Ownership and refills

- A weapon is owned when bit 7 of `$B0+id` is set.
- Rush Coil is owned from the start.
- The 8 Robot Master weapons come from the weapon-get screen, using grant table `$93B1`.
- Rush Jet and Rush Marine are bonuses on that same screen.
- Wire and Balloon are stage items (see "Weapon-get screen and items").
- The weapon-get screen refills every owned meter to $9C (39:`$8D2E`).
- Energy pickups are R1/R2's.

### Weapon menu

Pause menu, bank $3C.
- **Cursor order:** `$9B71[cursor]` → weapon id. The cursor runs down the left column (P, Flash, Rain, Drill, Pharaoh, Ring, Dust, E-tank), then the right column (Dive, Skull, Coil, Marine, Jet, Wire, Balloon, unused).
- **Big icon:** `$9C71[cursor]` → icon set n (0 = none). Set n is at `$9C70 + n*16`: 4 sprites (Y, tile, attr, X) written to OAM $022C.
  - Weapons with a set: P, Flash, Rain, Drill, Pharaoh, Ring, Dust, Dive, Skull, Wire, Balloon.
  - Rush Coil, Jet and Marine have **no** sprite icon (set 0). Their menu art is background tiles (not decoded, **unverified**).
  - JSON `menu_icon` has the four sprites with tile file offsets.
- **Sprite tiles:** from visual set $14: bank $04 src $9800, 8 pages → PPU $1000, i.e. tile t at file `0x09810 + t*16`.
- **Menu palette:** `$9AE3` (32 bytes).
- **Mega Man's colours per weapon:** `$9B04 + id*4`. Bytes 0-2 go to `$0631-$0633` (sprite palette 0, colours 1-3; bank $3C `$9823`).

  | id | colours 1-3 | id | colours 1-3 |
  |---|---|---|---|
  | 0 P | 0F 2C 11 | 7 Dive | 0F 20 11 |
  | 1-3 Rush | 0F 20 16 | 8 Ring | 0F 38 18 |
  | 4 Rain | 0F 20 29 | 9 Drill | 0F 10 16 |
  | 5 Wire | 0F 20 16 | A Dust | 0F 20 00 |
  | 6 Balloon | 0F 20 16 | B Pharaoh | 0F 36 26 |
  | | | C Flash | 0F 20 14 |
  | | | D Skull | 0F 3C 21 |

- **Closing the menu:**
  - loads visual set `$30 | weapon` (the weapon's 16-tile page at PPU $1900, sprite tiles $90-$9F; see Graphics);
  - clears slots 1-4;
  - plays sound $30.

### Firing

- **Dispatch:** the fire handler is chosen by `current_weapon` from the table at 3C:`$91EB` (lo) / `$91F9` (hi). It runs every frame in player states 0, 1 and 3 (standing, airborne, climbing).

  | id | handler | id | handler |
  |---|---|---|---|
  | 0 Buster | `$8CCC` | 7-A shared shot | `$8F98` |
  | 1-3 Rush | `$8DD5` | B Pharaoh | `$9045` |
  | 4 Rain | `$8E3B` | C Flash | `$914E` |
  | 5 Wire | `$8E9D` | D Skull | `$91C2` |
  | 6 Balloon | `$8F17` | | |

- **B press** (`joy1_press` bit 6) fires. If Left/Right is held, the player first turns that way.
- **Spawn positions** use `entity_spawn_offset` ($F49C): A = sub-type, $10 = index into `$F50B/$F573` (x px / screen) and `$F5DB/$F643` (y px / screen).

  | index | x | y | used by |
  |---|---|---|---|
  | 0 | -15 | -1 | shots facing left |
  | 1 | +16 | -1 | shots facing right |
  | 2 | 0 | -16 | Rain Flush |
  | $2B | -24 | 0 | Rush and Balloon, left |
  | $2C | +24 | 0 | Rush and Balloon, right |
  | $3F | +5 | -16 | wire hook (facing left) |
  | $40 | -5 | -16 | wire hook (facing right) |
  | $41 | 0 | -28 | Pharaoh ball (held) |

- **Throw pose:** throwing weapons set `$32` = 16 and `$33` = 1 or 2 (shoot / throw pose).

### Energy cost

- **Cost table:** fixed `$FD8E` (file 0x7DD9E), in units of 28.
- **`weapon_energy_sub`** (`$FD75`) subtracts the cost and clamps at 0. A weapon with 0 units cannot fire. There is no fractional counter (unlike MM3's `$B5`).

| id | weapon | units | when |
|---|---|---|---|
| 0 | Buster | 0 | |
| 1 | Rush Coil | 2 | per bounce |
| 2 | Rush Jet | 1 | per 60 frames while ridden |
| 3 | Rush Marine | 1 | per 60 frames while ridden |
| 4 | Rain Flush | 4 | per shot |
| 5 | Wire | 2 | per throw (**unverified**: on firing) |
| 6 | Balloon | 2 | per balloon |
| 7 | Dive Missile | 1 | per shot |
| 8 | Ring Boomerang | 1 | per shot |
| 9 | Drill Bomb | 1 | per shot |
| A | Dust Crusher | 1 | per shot |
| B | Pharaoh Shot | 1 | per shot, **2** for a full-charge ball |
| C | Flash Stopper | 4 | per use |
| D | Skull Barrier | 2 | per barrier |

### Hitting enemies

**Hit test** (`weapon_fire_check`, fixed `$FA34`, run for each enemy):
- **Which slots:** it tests shot slots N..1, with N = `$FABE[weapon]`:
  - P 3, Coil/Jet/Marine 3, Rain 0, Wire 4, Balloon 0, Dive/Ring/Drill 1, Dust 4, Pharaoh 3, Flash 3, Skull 1.
- **Skipped slots:** type 0, not renderable, or type 3 (a deflected shot).
- **Skipped targets:** not renderable, or inert.
- **The test:** a hit when `|dx| < enemyX[$FB1C + (shape&$3F)] + shotX` and `|dy| < enemyY[$FADC + ...] + shotY`.
  - Shot half-sizes (`$FACE`, by the shot's `ent_shape`), as (Y, X): 0 (0,0) point, 1 (2,6), 2 (6,6), 3 (14,14), 4 (2,2), 5 (10,10), 6 (22,22).
- **Rush, Rain and Balloon do no hit testing.** Rain damages through its own path, below. The Rush slots are only reached when the buster fires with Rush out (N = 3).

**Damage engine** (bank $3A `L_8097`, run for enemy slots ≥ 5). There are three paths.

1. **Rain Flush.** It runs while `$013A` > 0 and `$0145` < $10.
   - Every entity with stun 0 and a nonzero Rain value takes that damage once.
   - It is then stunned for the remaining `$013A` frames.
   - The Rain hits the whole screen; no hitbox is involved.
2. **Flash Stopper.** It runs while its timer is active.
   - Every entity that is not inert and has a nonzero value in the bank $2C table gets `ent_stun = $82` every frame (only if its stun is 0 or $81). Bit 7 of stun means frozen: behaviour and animation are skipped.
   - The freeze wears off about 2 frames after the timer ends.
   - Damage from shots fired meanwhile uses the **buster** table (bank $20).
3. **Normal hit.** It uses `damage = bank($20|weapon):$B700[ent_type]`.
   - **Passes through:** (enemy damageable bit | damage) == 0. The damageable bit is `ent_shape` bit 6; the disassembly says "invulnerable", which is inverted.
   - **Tink:** damage 0, or the enemy is not damageable.
     - Sound $2B.
     - The shot becomes type $03, moving at 4 px/f x and 4 px/f up with its direction reversed. A charged shot gets sub $22.
     - Exceptions:
       - Ring (weapon 8): tink sound, but no deflect and the shot is not consumed;
       - wire hook (type $0B) and type $3B: never deflected;
       - Skull Barrier: deleted instead.
   - **Special shots (`L_82A4`):**
     - Dust (sub $4A) latches one hit and bursts (see Dust Crusher).
     - Ring pierces.
     - Drill turns into the explosion at the enemy's position.
     - The wire hook is not consumed.
     - A stunned target takes no damage from piercing weapons.
     - **Buster subs $20/$23 (full charge) and Pharaoh sub $49 (full charge) deal 3 × the table value.** They pass through if the enemy's HP < 3 × damage, i.e. the hit kills it.
     - Every other shot is consumed.
   - **Applying the damage (`L_830F`):**
     - Sound $26. HP = max(0, HP - damage).
     - Normal enemies are stunned for 8 frames.
     - The boss slot (`$0146`) gets stun $30 and i-frames, and updates the meter `$BF`.
     - At 0 HP the enemy becomes `$84E3[type]` (an item or the next form), or explodes (type $9D sub $19, sound $27).
- **Contact damage** to the player: bank $3A `$8413[type]`.

### Damage tables

- **Location:** 14 tables of 256 bytes at `$B700` in banks $20-$2D (bank = `$20 | weapon`), indexed by **entity type**. The full maps are in the JSON (`weapons[].damage.by_type` and the `enemies` list).
- **Flash column:** bank $2C is a freeze flag, not damage. $FF = can be frozen.
- **Skull Barrier values ≥ $80** delete the enemy outright (projectiles).
- **The Rush columns** (banks $21-$23) are copies of the buster's. They are only consulted if something in Rush's slot hit, which never happens.
- **Balloon** is all 0. **Wire** is mostly 1.

**Robot Masters** (types from bank $3A; HP 28):

| Boss (type) | P | Rain | Wire | Dive | Ring | Drill | Dust | Pharaoh | Flash | Skull | contact |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Bright ($8B) | 1 | **4** | 1 | 1 | 1 | 1 | 1 | 1 | 0 | 2 | 8 |
| Toad ($8D) | 1 | 1 | 1 | 1 | 1 | **4** | 1 | 1 | 0 | 1 | 8 |
| Drill ($7E) | 1 | 1 | 1 | **3** | 1 | 1 | 1 | 1 | 0 | 1 | 8 |
| Pharaoh ($84) | 1 | 2 | 1 | 1 | 1 | 1 | 2 | 1 | **freeze** | 1 | 4 |
| Ring ($75) | 1 | 1 | 1 | 1 | 1 | 1 | 1 | **2** | 0 | 1 | 8 |
| Dust ($79) | 1 | 1 | 1 | 1 | **4** | 1 | 1 | 1 | 0 | 1 | 8 |
| Dive ($7C) | 1 | 1 | 1 | 1 | 1 | 1 | 3 | 1 | 0 | **4** | 8 |
| Skull ($71) | 1 | 2 | 1 | 1 | 1 | 1 | **4** | 0 | 0 | 1 | 8 |

- Rush columns = P. Balloon = 0 for all.
- A full-charge buster shot does 3 against a Robot Master (3 × 1).
- Pharaoh Man's contact value is from `$8413` and may be overridden by his AI (R3's file).

### Graphics

- **Sprite CHR in a Robot Master stage.**
  - Visual sets $00-$0C load bank $00 `$8000`, 10 pages → PPU `$1000-$19FF`: sprite tiles $00-$9F, **file `0x10 + t*16`**. This holds Mega Man, the teleport beam ($33-$37), the buster pellet $7D, the charge and explosion tiles $60-$66 / $6F, and so on.
  - Tiles **$90-$9F** are then overwritten by the current weapon's page (set `$30 + weapon`, 1 page → PPU `$1900`).

  | id | page file | id | page file |
  |---|---|---|---|
  | 0 P | 0x09310 | 7 Dive | 0x06E10 |
  | 1 Coil | 0x00910 | 8 Ring | 0x06C10 |
  | 2 Jet | 0x00A10 | 9 Drill | 0x06A10 |
  | 3 Marine | 0x00B10 | A Dust | 0x06D10 |
  | 4 Rain | 0x06910 | B Pharaoh | 0x06B10 |
  | 5 Wire | 0x07010 | C Flash | 0x09310 (= P) |
  | 6 Balloon | 0x07110 | D Skull | 0x06F10 |

  Tile $9X of weapon w = `page[w] + (X)*16`. Tiles ≥ $A0 are stage art; no weapon uses them.
- **Rush Marine while ridden:** `stage_load_screen($16)` streams bank $00 `$8C00`, 32 tiles → PPU `$1100` (tiles $10-$2F, file `0x00C10`). Dismounting streams set $4A (bank $00 `$8100` → `$1100`, file `0x00110`) back.
- **Animations:**
  - Types $01-$0F use the anim bank pair $0C/$0D (`$DFFA[type]` = $0D). Types $3B and $80 (explosions) use $36/$37.
  - Descriptor pointer: `$BE00/$BF00[sub]`. The descriptor is `[count (bit 7 = second record table), ticks, ids × (count+1)]`.
  - Record: `$B800/$BA00[id]` (or `$B900/$BB00` when bit 7 is set) → `[n-1, position set, (tile, attr) × n]`.
  - Positions: `$BC00/$BD00[set]` = (dy, dx) pairs, read from pointer - 2 (`$DDA9`).
- **Palettes:** sprite palette 0 is Mega Man's (the weapon colours above); palette 1 is the stage's second sprite palette.
  - Palette 0 only: Rain, Wire, Dive, Skull.
  - Palette 1 only: Ring.
  - Both: buster (the pellet $7D and the charge tiles are palette 1), Rush, Balloon (the pop), Drill (the explosion), Dust (the burst), Pharaoh (the held ball's first frames).
- **Tiles per weapon** (distinct tiles in all its frames, JSON `tiles_used`; MM6 has 15 slots at $71-$7F):

  | weapon | tiles | note |
  |---|---|---|
  | P | 7 | |
  | Coil | 20 | 15 Rush + 5 beam |
  | Jet | 15 | 10 Jet + 5 beam |
  | Marine | 45 | 13 Rush + 5 beam + 27 ridden pose |
  | Rain | 9 | + tile $99 for the drops |
  | Wire | 4 | |
  | Balloon | 21 | 13 + 8 pop |
  | Dive | 13 | |
  | Ring | 6 | |
  | Drill | 23 | 16 + 7 explosion |
  | Dust | 16 | 10 + 6 burst |
  | Pharaoh | 17 | |
  | Flash | 0 | |
  | Skull | 3 | |

## The weapons

### Mega Buster (id 0; only where it differs from MM6)

**Firing:**
- Handler 3C:`$8CCC`. The charge code is at `$804A`.
- **The shot:** type $02, sub $18 (pellet, tile $7D), x 04.33 px/f, shape 0 (point), sound $21.
  - Spawn index 0/1 (x -15 / +16, y -1). On Rush Marine the shot is 8 px lower.
  - Slot: the lowest free of 1-3 (3 on screen).
  - **No new shot while any slot holds sub $20 or $23** (a full charge on screen).

**Charge** (`$35`):
- **Counter:** set to 1 on the B press, which also fires a pellet. +1 per frame while B is held (player states < 4).
- **Sounds:** $22 (charge hum) at 50. The counter caps at 100 and loops back to $5C with sound $27.
- **Palette:** Mega Man's palette cycles `$926D` / `$927D` / `$928D`. The release flash is `$929E` (stride 4).
- **Release:**

  | counter | result |
  |---|---|
  | < $20 | nothing more |
  | $20-$5B | half charge: sub $21, 16x16 (tile $65 × 4), normal damage |
  | ≥ $5C | full charge: sub $20, sound $3D, shape 1, 3 × damage, pierces on kill |

- **Compared with MM6:** half at 32 frames and full at 92, against MM6's 36 / 90 (`$06AB` = $5A).

**Full shot** (type $02 behaviour, 3A:`$8825`):
- **Launch:** for 6 animation frames (2 frames each) the speed ramps from `$88BD/$88C3` by animation phase: 0, 0, 0, 12, 8, 5 px/f.
- **Cruise:** at phase 5 it becomes sub $23 and cruises at 5 px/f.
- **Blocks:** it breaks `$90` blocks (`L_884B`) and survives them; normal shots die on them.

**Sprites** (bank $0D):

| sub | frames |
|---|---|
| $18 | id $20 |
| $21 | id $32 |
| $20 | ids 31-36, 2 frames each |
| $23 | 36, 36, 37 (37 = palette-1 flicker) |
| $22 | deflect, id 33 |

### Rush (ids 1 Coil, 2 Jet, 3 Marine)

**Summon** (3C:`$8DD5`):
- **Input:** B, if the weapon has energy and slot 4 is free. Otherwise B fires the buster, so the buster still works while Rush is out.
- **No energy is paid to summon.**
- **The entity:**
  - type $04 in slot 4;
  - sub $13 (beam), dropping from the top of the screen, x -24/+24 from the player (index $2B/$2C);
  - per-weapon data from 3A tables at `$8B1D+`, indexed by weapon 1-3:

    | | Coil | Jet | Marine |
    |---|---|---|---|
    | arrival sub | $25 | $24 | $26 |
    | shape | $0E | $1D | $00 |
    | platform flag | 1 | 1 | 0 |
    | drop-in PC | `$88F3` | `$891A` | `$894B` |
    | ride PC | — | `$8A86` | `$8B42` |

**Behaviour** (type $04, 3A:`$88DE`):
- **Landing:**
  - Coil and Jet land on the ground nearest the player (probe $15).
  - Quicksand (tile $60 in Pharaoh's stage) makes Rush beam away.
  - Marine only stays on water (tile $60 under it in Dive's stage).
- **Leaving:**
  - After arriving Rush waits **300 frames** (`ent_hp` + var5), then beams out.
  - The beam-out is sub $32 at `$8973`: it rises accelerating by $40 sub per frame.

#### Rush Coil

- **Trigger:** a standing player (state 0) touching Rush in animation phase 0.
- **The bounce:**
  - The player gets y vel **06.EE** and the no-jump-cut flag (`ent_var6`).
  - Rush's animation phase advances (sub $25: ids 3A → 3B, 4 frames each).
  - 2 units are paid and the platform bit is cleared.
  - Rush is re-armed after 30 frames.
- **Shape and art:** Rush is a platform of shape $0E. Rush art is tiles $90-$9E from the Coil page, plus the beam tiles $33-$37 (sub $13/$32).

#### Rush Jet

- **Ride handler:** 3A:`$8A86`.
- **Speeds** (`$8B32`):

  | input | x | y |
  |---|---|---|
  | none (cruise) | 01.4C | 0 |
  | Up/Down held | 01.33 | 00.7F |
  | backward held (brake) | 01.00 | 0 |
  | backward + Up/Down | 00.B5 | 00.B5 |

- **Movement:**
  - Rush always flies forward in its direction.
  - Vertical movement only happens while ridden. y is clamped to $1C-$E8 and kept at least 14 px below the player.
  - `entity_check_ladder` (`$F32F`, a misnamed platform-carry routine) carries the player horizontally.
- **Ending:**
  - A wall (probe $24) makes it beam out.
  - Fuel drains **1 unit per 60 frames** while ridden; at 0 it beams out.
- **Art:** sub $24, ids 38/39, 4 frames each, 9 sprites (32x16).

#### Rush Marine

- **Mount** (3A:`$8B42`):
  - Player state $04, fuel timer `$0510` = 60.
  - The player pose goes $27 (mount, 5 frames × 9) and then $29.
  - The Marine entity despawns once the player is in pose $29: **the player sprite itself is the Marine** (18 sprites, tiles $10-$23 from the ride page plus $90-$9C from the Marine page).
  - On mounting, `stage_load_screen($16)` streams the ride tiles.
- **State $04** (3C:`$84AD`):
  - 8-way movement at 01.4C (diagonals 00.EB), from tables at `$854D`.
  - No gravity. y is clamped to $10-$E0.
  - Moving up aligns to the tile grid, unless the tile above is water ($60).
- **Weapon:** B fires the buster, 8 px lower.
- **Fuel:** drains **1 unit per 60 frames**. At 0 the player dismounts (`stage_load_screen($4A)`).
- **Hurt pose:** $2B.
- Leaving the water was not traced (**unverified**).

#### Compared with MM6's adaptors

The same as for MM3:
- Coil, Jet and Marine are each a summoned object (or, for Marine, a player state), not MM6's Jet/Power transformations.
- Each needs its own object and, for Jet and Marine, a ride or control state.
- Selecting an MM4 weapon should set MM6's `$9B` = 0 as the MM3 port does.

### Rain Flush (id 4, Toad Man)

**Firing** (3C:`$8E3B`):
- **Blocked** while `$013A` ≠ 0, i.e. while the rain is still falling.
- **The capsule:**
  - type $05, sub $36, slot 1, spawn index 2 (y -16);
  - rises 2 px/f, with the throw pose;
  - sound $21, cost 4.

**Behaviour** (3A:`$8BA3`):
1. At animation phase 6 it turns into sub $37 (burst) and rises 8 px/f.
2. Off the top of the screen it waits 11 frames.
3. Then it sets **`$013A` = 60** and `$0145` = 1, and is gone.

**The rain** (fixed `L_DF5F`, every frame while `$013A` > 0):
- 30 sprites of tile **$99** (Rain page), palette 0.
- Base positions: (y, x) pairs at `$DFBE` (file 0x7DFCE; listed in the JSON).
- Drawn at `y = base_y + $013B` and `x = base_x - $013B`, with `$013B` += 4 per frame, so the rain falls down-left at 4 px/f.
- Sound $18 every 8 frames.
- Pause is blocked while it runs.

**Damage:** the damage engine's Rain path (above) hits **every damageable entity on screen** with a nonzero Rain value, once, and stuns it for the rest of the 60 frames.

**Sprites:**

| sub | ids |
|---|---|
| $36 | 58 ×5, 59 ×2, 3 frames each |
| $37 | 58, 5A |

### Wire adaptor (id 5)

**Obtained:** item in **Dive Man's stage (6)**.
- Type $C2, code $7E, sub $51.
- Spawn index 71, screen $1D, x $88, y $B8.

**Firing** (3C:`$8E9D`):
- **Input:** **Up + B while standing** (player sub $01), with slot 4 free.
- **The hook:**
  - player pose $39, state $05;
  - type $0B, sub $3C, spawned at index $3F/$40 (x +5 / -5 by facing, y -16);
  - rises 4 px/f.

**Hook behaviour** (3A:`$8ED4`):
- The anchor line is player y - 14 (stored in `ent_hp`). The renderer hides any hook sprite at y ≥ that line, so the rope (tile $95, one sprite every 8 px down to +124) only shows above Mega Man.
- It climbs with probe $23, and plays sound $32 every 8 frames.
- **On a ceiling** it becomes sub $3D (hooked).
- **At the top of the screen** without a hit, it reverses down and despawns at the anchor line, which also releases the player.

**Player state $05** (3C:`$858D`):
- Once the hook is sub $3D, the player takes pose $3A and rises 4 px/f (probe $25).
- **A or Down** releases.

**Damage:** the hook damages enemies (bank $25 table, mostly 1) and is never consumed or deflected.

**Sprites:**

| sub | frames |
|---|---|
| $3C | ids 60/61, 7 frames each (hook tiles $90/$93 + rope) |
| $3D | id 5F (latched) |

### Balloon adaptor (id 6)

**Obtained:** item in **Pharaoh Man's stage (3)**.
- Type $C2, code $7D, sub $52.
- Spawn index 19, screen $0A, x $D0, y $A8.

**Firing** (3C:`$8F17`):
- **The balloon:**
  - type $06, sub $3E, in the lowest free slot of 1-3 (so 3 at once);
  - spawn index $2B/$2C (24 px ahead);
  - platform flag bit 0, shape $0D;
  - rises **00.33 px/f**.
- **Lifetime:** `ent_hp` = **200 frames**. It flickers when below 40.
- Throw pose, sound $21, cost 2.

**Behaviour** (3A:`$8BFB`):
- **Pop:** it pops on a ceiling (probe $0C) or when its lifetime ends, becoming type 1, sub $35 (5 frames of 3: ids 2C-30, then delete).
- **Landing on it:** when the player lands from above (dy ≥ 23 while falling), the player sinks 3 px and the balloon sags: 00.80 px/f down for 8 frames, shape $1E, sub $3F.

**No damage:** `$FABE` = 0 for this weapon.

**Sprites:**

| sub | frames |
|---|---|
| $3E | ids 62/63 |
| $3F | ids 64/65 |
| $35 | pop |

### Shared shot handler (ids 7-A)

3C:`$8F98`. **One shot at a time, in slot 1.**
- **Fires when:** B is pressed, energy > 0, slot 1 is free, and the player is not mid-throw.
- **Spawn:** index 0/1 by facing; shot type = weapon id.
- **Per-weapon values** (indexed by weapon id):

  | weapon | sub `$9207` | x vel `$920F/$920B` | `ent_hp` `$9213` | sound `$9227` |
  |---|---|---|---|---|
  | 7 Dive | $42 | 04.00 | 2 | $21 |
  | 8 Ring | $45 | 06.00 | 11 | $19 |
  | 9 Drill | $46 | 04.00 | 2 | $1A |
  | A Dust | $4A | 04.00 | 0 | $21 |

- **Other fields:**
  - shape is forced to **0** (the `$9223` values 4/2/2/2 are overwritten);
  - `ent_var5` = dir*4 | 4, `ent_var6` = $58, `ent_angle` = 2;
  - shoot pose 16 frames.
- **Ring** also sets flags bit 3 (allowed 48 px off-screen).

#### Dive Missile (id 7, Dive Man)

Type $07 (3A:`$8CA4`).
- **Homing:** it homes for `$0258` = **600 frames**, then flies straight.
- **Retarget:** every 2 frames it picks the enemy (slots $17 down to $08) nearest by |dx| that is renderable, damageable and has a nonzero Dive value.
- **Turning:** it turns one step of 16 directions at a time toward the target. Speed set 8 = **4.0 px/f** (`entity_set_dir_velocity`).
- **Sprite by heading** (`$8D8E`): subs $40-$44, each 2 ids × 3 frames.
- **Blocks:** it breaks `$90` blocks and is destroyed by them.

#### Ring Boomerang (id 8, Ring Man)

Type $08 (3A:`$8D9E`; the disassembly labels this type "Drill Bomb", which is wrong).
1. **Out:** flies straight at 6 px/f for `ent_hp` = 11 frames (66 px).
2. **Hover:** stops for 8 frames.
3. **Aim:** aims at the player (16-dir, speed set $10 = **6.0 px/f**) and flies for 22 frames. Each frame it may adjust one axis toward the player, but never reverses an axis.
4. **Repeat:** hovers 8 frames, then aims again.

- **Deleted** when it touches the player (`entity_same_screen` is an overlap test with the player), or when it is more than 48 px off-screen.
- **Pierces** enemies (tink without consume on immune ones) and passes through blocks (`L_884B` only breaks them).
- **Sprite:** sub $45, 6 frames (ids 70, 70, 71, 72, 72, 73; 3 frames each).

#### Drill Bomb (id 9, Drill Man)

Type $09 (3A:`$8E31`; the disassembly calls it "Ring Boomerang").
- **Flight:** straight at 4 px/f with wall probe $0E.
- **Detonation:**
  - B is ignored for the first 2 frames (`ent_hp` = 2). After that a **B press detonates** it, and so does hitting a wall that is not breakable.
  - Hitting an enemy detonates it at the enemy's position.
- **Explosion:**
  - type $3B, sub $62, shape 3 (14x14 half-size), not deflectable (3A:`$9F85`, shared with enemy explosions).
  - Sound $28.
  - It spawns 9 blast effects (type $80, sub $62, offsets from `$9FDF`) in 5 waves 2 frames apart, then is deleted.
- **Sprites:**
  - sub $46: ids 74/75/76, 3 frames each, 6-8 sprites;
  - explosion sub $62 (anim bank $37): ids 78, 79, 7A, 7B, 7C, 3 frames each, then delete (tiles $60-$66 from bank $00).

#### Dust Crusher (id A, Dust Man)

Type $0A (3A:`$8E6F`).
- **Flight:** straight at 4 px/f, with the animation held at phase 0 (id 82). A wall does not stop it; it has no terrain collision.
- **On an enemy hit:**
  - the shot latches (one hit) and its animation runs (ids 87, 88, 89, 89);
  - at phase 4 it bursts into **4 shards**: subs $4B-$4E in slots 1-4, directions $0A / $09 / $06 / $05 (the diagonals), **04.3E px/f on each axis**, shape 0.
- The shards can hit further enemies, since slots 1-4 are tested (`$FABE` = 4).

#### Pharaoh Shot (id B, Pharaoh Man)

Handler 3C:`$9045`.
- **Tap B:** throws sub $47 (small, shape 4).
- **Hold B:**
  - A ball forms 28 px above the head: type $0D, sub $4F, shape 5, spawn index $41, in a free slot 1-3 (`ent_var1` remembers the slot). It follows the player (3A:`$8F40`).
  - Animation: 15 frames × 6 ticks. At phase $0E it becomes the full ball, sub $49.
- **Release:**

  | ball when released | result |
  |---|---|
  | sub $49 | throws sub $49: 24x24, shape 5, **3 × damage**, sound $3E, **cost 2** |
  | animation phase ≥ $0B | throws sub $48 (16x16, shape 2) |
  | otherwise | the ball fizzles |

- **The thrown shot:** type $0C (3A:`$8F25`). Shape by sub from `$8FE3` (4 / 2 / 5).
- **Velocity** (`$9217-$9222`, indexed by (joy & $0C) >> 2):
  - no Up/Down: **5.0 px/f** straight;
  - Up or Down: **03.89 px/f x and 03.89 px/f y** (diagonal).
- Sound $1B (full charge $3E).

#### Flash Stopper (id C, Bright Man)

Handler 3C:`$914E`.
- **Use:** costs 4 and plays sound $17.
- **Timer:** `$013C/$013D` = **300 frames**.
- **Flash:**
  - `ent_var2` = 18 frames;
  - BG colour `$0610` = $30 on alternate 4-frame phases.
- **While active:**
  - every entity with a nonzero bank $2C value is frozen (stun $82, behaviour and animation skipped) but stays solid and harmful;
  - **B fires normal buster shots** with buster damage.
- **Which entities freeze:** among bosses, only Pharaoh Man ($FF). Most common enemies are $FF. Type $4A is no longer freezable in Rev 1 (see the end).
- **Timer quirk:** the timer only counts down inside the weapon handler, so it pauses in player states other than 0, 1 and 3 (**unverified** in play).
- **No sprites.**

#### Skull Barrier (id D, Skull Man)

Handler 3C:`$91C2`.
- **The barrier:** type $0F, sub $50, **shape 6 (22x22 half-size)**, in slot 1.
  - Cost 2. Fires only if slot 1 is empty.
  - It is pinned to the player's position every frame (3A:`$8FE7`).
  - Animation: 8 frames (ids 8A-91, 2 frames each): 4 skulls (tiles $90-$92) circling.
- **Ending:**
  - **It is destroyed by any hit**:
    - a contact enemy with (damageable | damage) = 0: the barrier breaks;
    - damage ≥ $80 (projectiles): the enemy is deleted and the barrier breaks;
    - otherwise the enemy takes the table damage and the barrier is consumed.
  - **No timeout** exists in its behaviour code.
- Whether the player can fire other shots while it is out: no, since slot 1 is busy and the weapon is still selected.

## Weapon-get screen and items

**The ceremony** (39:`$8CBC`). It runs after a first clear of a Robot Master stage; a rematch skips it, by `bosses_beaten` `$A9` & `$FCBF[stage]`.
1. **Screen setup:**
   - Fade out, clear OAM and entities.
   - Load **visual set $16**:
     - BG: bank $18 `$9000`, 16 pages → PPU $0000 (file 0x31010);
     - sprites: bank $04 `$8000`, 16 pages → PPU $1000 (file 0x08010).
   - Stream the screen of pseudo-stage $11.
2. **Palettes:** the 32-byte ceremony palette `$92DF` (file 0x732EF) is the fade target.
3. **Mega Man teleports in:** type 1, sub **$70** (ids C3, C2, C1, C0, BF, C7, C6, C5, C4; 9 ticks each) at (x $80, y $70).
4. **Refill:** every owned meter is refilled to $9C.
5. **Fanfare:** **$14** via `queue_sound_param`.
6. **Walk:** after landing (phase 8) and 30 frames, he walks left to x $48.
7. **Text:** typewriter text, sound $35 per letter.
   - Text blocks via `$94D9/$94F1[block]` → `[PPU hi, PPU lo, letters, $FF]`. Font: $80 = 'A' … $99 = 'Z', $9A = space.
   - Blocks:
     - 0 "YOU GOT" at $214F;
     - 1-8 = weapon names in stage order (FLASH STOPPER, RAIN FLUSH, DRILL BOMB, PHARAOH SHOT, RING BOOMERANG, DUST CRUSHER, DIVE MISSILE, SKULL BARRIER) at $218F;
     - 9 "RUSH JET";
     - $0A "RUSH MARINE";
     - $0B-$12 = boss names;
     - $13 "ADAPTOR" at $21D5.
8. **Grant:** `$B0[$93B1[stage]]` = $9C. Grant table `$93B1` (file 0x733C1): stage → weapon $C, 4, 9, $B, 8, $A, 7, $D.
9. **Suit flash:** 60 frames, alternating every 4 frames between the normal and new colours. The palettes are 16 bytes at `$92EF + (stage+1)*16` (row 0 = normal), written to `$0610` and `$0630`.
10. **Rush bonus:**
    - Stage 1 (Toad) also grants **Rush Marine** (`$B3`, text $0A); stage 2 (Drill) grants **Rush Jet** (`$B2`, text 9).
    - Rush walks in as type $81, sub $36, using palette `$937F`.
    - The text reads "YOU GOT" / item / "ADAPTOR". The disassembly comments have the Jet and Marine text blocks swapped.
11. **End:** go to the password screen.

**Adaptor items** (Wire, Balloon), collected in the stage:
- **The item:** type $C2. Collect handler 3B:`$BC44`.
- **On pickup:**
  - `$0064 + sub` = $9C;
  - `$B5` or `$B6` is owned;
  - jingle **$3A** (`queue_sound_param`);
  - `ceremony_timer` = $FF, player state $11.
- **Afterwards:** state $11 waits 255 frames, teleports out and sets checkpoint `$1F` = 1. The game loop restarts the stage at checkpoint 1, **without losing a life** (`L_C835`).
- **Locations:**
  - Balloon: Pharaoh stage, object index 19 (screen $0A, x $D0, y $A8).
  - Wire: Dive stage, object index 71 (screen $1D, x $88, y $B8).

## Sounds used by the weapons

| id | sound | id | sound |
|---|---|---|---|
| $17 | Flash Stopper | $28 | explosion (Drill) |
| $18 | rain patter (every 8 frames) | $2B | tink / deflect |
| $19 | Ring Boomerang | $30 | pause / unpause |
| $1A | Drill Bomb | $32 | wire reel |
| $1B | Pharaoh Shot | $35 | weapon-get letter |
| $21 | buster / throw | $3A | adaptor item jingle (music) |
| $22 | charge hum | $3D | full charge shot |
| $26 | enemy hit | $3E | full Pharaoh Shot |
| $27 | enemy death / charge full loop | $14 | weapon-get fanfare (music) |

## Porting notes for MM6

- **Piercing differs from MM3:**
  - the Ring always pierces;
  - full-charge buster and full Pharaoh pierce only on a kill;
  - Dust and Drill are consumed but leave an effect (shards / explosion);
  - the Wire hook is never consumed.
- **Box hitboxes:** MM4 shots have half-size boxes (`$FACE`), unlike MM3's point test. Skull Barrier is 44x44 and the Drill explosion 28x28.
- **Screen-wide effects:**
  - **Rain Flush** is a 60-frame screen effect: one hit on every enemy with a nonzero value, plus a stun.
  - **Flash Stopper** freezes for 300 frames, but bosses other than Pharaoh are not affected.
  - MM6 enemies need a "frozen" flag that skips the AI and animation but keeps contact damage.
- **Dive Missile** needs MM6's enemy list to find targets: nearest by |dx| among damageable enemies with a nonzero Dive value.
- **Ring** returns to the player and is caught by touching him.
- **Wire and Balloon** are traversal tools:
  - Wire needs ceiling probes and a "pulled up" player state;
  - Balloon is a rising one-way platform with a sag.
  - Each would need an MM6 object class like Rush's.
- **Tiles:** most weapons fit MM6's 15 slots. Over the limit:
  - Coil (20): drop the beam and use MM6's beam;
  - Balloon (21): drop or merge the pop frames;
  - Drill (23): the explosion's 7 tiles $60-$66 are generic; reuse MM6's explosion;
  - Dust (16): drop one burst frame;
  - Pharaoh (17): merge the small charge frames 78-7F;
  - Marine (45): the ridden pose needs its own tile set, like MM3's Marine.
- **Energy:** MM4 uses 0-28 units like MM2 and MM3; map them to MM6's 0-27 as before. There is no fractional counter.
- **Damage tables** are indexed by MM4 entity type. MM6 enemies need new columns; use the MM4 values only for relative strength.

## Uncertainties

1. **Wire:** when the 2 units are paid (on firing or on hooking), and what happens on a ceiling that is too high (the hook reverses at the screen top).
2. **Rush Marine:** behaviour when leaving the water was not traced.
3. **Rush icons in the pause menu:** they are not sprites. The BG tiles were not decoded.
4. **Flash Stopper:** whether the timer really pauses in other player states (ladder top, hurt), and the exact moment the freeze ends.
5. **Skull Barrier:** no timeout and no removal on screen transition was found in its behaviour or handler.
6. **Robot Master contact damage:** it may be overridden by the AIs (R3).
7. **Pharaoh Shot:** with Up and Down held together, the index is 3, beyond the 3-entry velocity table. It reads the next table's bytes (**unverified**).

## Rev 0 / Rev 1

The disassembly (Rev 0) was compared opcode by opcode and `.byte` by `.byte` against the Rev 1 ROM.

| where | Rev 0 | Rev 1 | meaning |
|---|---|---|---|
| bank $2C `$B74A` (file 0x5974A) | $FF | **$00** | Flash Stopper table, entity type $4A (the boss handoff / defeat handler): no longer freezable in Rev 1 |
| fixed `$FFF0/$FFF1` | $8B, $66 | $8A, $67 | probably a checksum; no code reads it |

Everything else matches, so every bank:address in the disassembly is valid for Rev 1. No table moved.

## Disassembly comments corrected here

- **Entity types $08 and $09 are swapped:** $08 is the Ring Boomerang ($8D9E) and $09 the Drill Bomb ($8E31). The grant table, the weaknesses and the text table all agree on this.
- **`ent_shape` bit 6 means "can be damaged by shots"**, not "invulnerable". Bit 7 = deals contact damage.
- **`entity_same_screen` ($F95D)** is a player-overlap test (carry clear = overlapping).
- **`entity_check_ladder` ($F32F)** carries the player on a moving platform.
- **"Screen shake" `$013A`** is the Rain Flush timer, and its drawer draws the rain.
- **Descriptor count bit 7** selects the second record table; it is not a flip.
- **`player_death_freeze` ($FD9C)** starts the **boss music $11** and the boss-intro freeze (see `MM4_MUSIC.md`).
- **Weapon-get:** text block 9 is RUSH JET (stage 2) and $0A is RUSH MARINE (stage 1).
