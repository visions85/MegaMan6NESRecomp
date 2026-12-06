# Mega Man 2 weapons (for the MM6 crossover)

These notes are for re-creating MM2's eight Robot Master weapons and Items 1-3 in C. The plan is a second page of MM6's weapon menu, with the weapons fired by MM6's Mega Man in MM6's engine.

- Machine-readable companion: `mm2_weapons.json`. It has the same numbers, plus every weapon sprite frame in the `../bosses/mm2_bosses.json` frame format, with tiles resolved to file offsets.
- Sources: the labelled disassembly `mm2/src`, mainly `bank0F_fixed.asm`. Labels and addresses below are from that source. It rebuilds byte-identical to `Mega Man 2 (USA).nes`; only the iNES header byte 6 differs.
- Sprite, CHR, palette and table data were read from the ROM. Only offsets and small numbers are recorded here, so read graphics and tables from the player's ROM at runtime.
- Nothing here was checked in an emulator. Statements are from code reading, and doubtful points are marked **(unverified)**.

## Conventions

The same conventions as `../bosses/MM2_BOSSES.md`:

- **file offsets**: offsets INCLUDE the 16-byte iNES header. The headerless PRG offset is `file - 0x10`.
  - Fixed bank $0F ($C000-$FFFF): `file = addr + 0x30010`.
  - Bank n ($8000-$BFFF): `file = 0x10 + n*0x4000 + (addr - $8000)`.
- **speeds**: written as `whole.sub` hex (sub/256 px per frame).
  - **MM2 y velocity positive = UP**, because physics does `y -= y_vel`.
  - x velocity is a magnitude applied in the facing direction (entity flags bit 6 set = moving right).
- **gravity**: entities with flags bit 2 do `y_vel -= $00.41` per frame after moving. That is `gravity_sub_lo` = $40 plus the borrow from `clc; sbc`, about 0.254 px/f². Underwater (`gravity_hi_table` bank0E $8A6D) it is $00.1F.
- **timing**: frames at 60 Hz.
- **positions**: the entity position (x, y) is the object's origin/centre. Shots spawn at **Mega Man's y exactly**, and at his x ± `x_offset` toward his facing.
- **frames**: frame data in JSON uses the boss-JSON format:
  - x and y are the offset of the 8x8 sprite's top-left from the origin, drawn facing LEFT.
  - Facing right toggles hflip and uses `x' = -x-8`.
  - `duration = ticks+1`.
  - A sequence entry with `end:true` (frame id 0) makes the renderer delete the object.

## Engine overview (shared by all weapons)

### RAM

| What | Where |
|---|---|
| current weapon id | `current_weapon` $A9 |
| weapon energy (0-28, `MAX_HP` $1C) | `weapon_ammo` $9C + (id-1): $9C H, $9D A, $9E W, $9F B, $A0 Q, $A1 F, $A2 M, $A3 C, $A4 Item-1, $A5 Item-2, $A6 Item-3. Mega Buster has none. |
| fractional cost / charge counter | `weapon_counter_2` $AC. Bubble counts to 2, Quick to 8, Metal to 4; it is also the Atomic Fire charge timer. Cleared to 0 when leaving the weapon menu. **The counter is shared**: switching weapons drops the fraction. |
| Quick Boomerang autofire counter | `weapon_counter_1` $AB. Cleared every frame B is not held. |
| owned weapons | `beaten_bosses` $9A, bit n = stage n beaten = weapon n+1. Stage order is 0 Heat, 1 Air, 2 Wood, 3 Bubble, 4 Quick, 5 Flash, 6 Metal, 7 Crash. |
| owned items | `beaten_bosses_hi` $9B: bit0 Item-1 (Heat Man), bit1 Item-2 (Air Man), bit2 Item-3 (Flash Man). The table is `boss_beaten_mask_hi` $C281 (file 0x3C291) = 01,02,00,00,00,04,00,00 per stage. |
| full refill | All 11 energies are set to 28 at stage start (`game_init_refill` bank0E). The current weapon resets to Buster on (re)spawn. |
| pickups | Small weapon energy +2, large +10, one tick per 8 frames. The game freezes (game_mode 7) while it fills. Only the current weapon is filled (`weapon_refill_*` bank0E). |

### Weapon ids and menu

| id | wpn | from | menu page/cursor | energy | fire handler |
|---|---|---|---|---|---|
| 0 | P Mega Buster | - | 1/1 | - | `fire_weapon_buster` $DA6C |
| 1 | H Atomic Fire | Heat Man | 1/2 | $9C | `fire_weapon_atomic` $DA9F |
| 2 | A Air Shooter | Air Man | 1/3 | $9D | `fire_weapon_air` $DAB3 |
| 3 | W Leaf Shield | Wood Man | 1/4 | $9E | `fire_weapon_leaf` $DAE6 |
| 4 | B Bubble Lead | Bubble Man | 1/5 | $9F | `fire_weapon_bubble` $DB0A |
| 5 | Q Quick Boomerang | Quick Man | 1/6 | $A0 | `fire_weapon_quick` $DB3B |
| 6 | F Time Stopper | Flash Man | 2/1 | $A1 | `fire_weapon_time_stopper` $DC31 |
| 7 | M Metal Blade | Metal Man | 2/2 | $A2 | `fire_weapon_metal` $DB9F |
| 8 | C Crash Bomber | Crash Man | 2/3 | $A3 | `fire_weapon_crash` $DB7A |
| 9 | 1 Item-1 | Heat Man | 2/4 | $A4 | `fire_weapon_item1` $DC58 |
| 10 | 2 Item-2 | Air Man | 2/5 | $A5 | `fire_weapon_item2` $DC7D |
| 11 | 3 Item-3 | Flash Man | 2/6 | $A6 | `fire_weapon_item3` $DC9D |

How the menu works:

- The menu is bank0D `weapon_menu_screen`. It has two pages of six slots each.
  - Cursor 0 is unused. Cursor 7 is the E-tank.
  - On page 1, cursor c is weapon c-1. On page 2, cursor c is weapon c+5.
  - The availability mask is built in `wselect_input_loop` (bank0D $91EF).
- The fire dispatch tables are `weapon_dispatch_lo/hi` $DCB8/$DCC4 (12 entries).
- **The menu will not open while any of entity slots 2-15 is active** (`weapon_menu_wait_clear` $C575). For example, you cannot switch while a Leaf Shield, Time Stopper, item or shot is out.

### Firing

`player_check_fire_weapon` (bank0E $879B) runs in every player state, including the ladder (`player_ladder_fire_weapon`):

- It calls `fire_weapon_dispatch` $DA51 on **every frame that B is held**, not only on the frame it is pressed.
- The dispatch refuses if `player_y_screen` ≠ 0, or if the weapon's energy is 0. Otherwise it jumps to the handler.
- Most handlers test `p1_new_presses & $02`, so they fire on a fresh press only. Exceptions: Atomic Fire (charge), Quick Boomerang (autofire), and the Leaf Shield's later throw, which reads the d-pad.

The spawn routine is `weapon_spawn_projectile` $D3E0 (X = slot, Y = projectile index). It reads 18-entry tables:

- `projectile_type_tbl` $D44F
- `projectile_flags_tbl` $D461
- `projectile_x_offset_tbl` $D473
- x_vel sub/whole $D485/$D497
- y_vel sub/whole $D4A9/$D4BB
- `projectile_damage_type_tbl` $D4CD (stored in `ent_weapon_type`, which selects the hit-box row)

What it does:

- Flags are the table value ORed with Mega Man's facing (bit 6).
- x = player x ± x_offset, with a carry into the screen byte. y = player y.
- `anim_id`, `anim_frame`, `state` and `hp` are cleared.

The shooting pose: `weapon_fire_dir` = 1 (shoot) or 3 (throw) is added to the player's base sprite type for `general_timer` = $0F, which shows the pose for about 16 frames.

| idx | weapon | type | flags | x_off | x_vel | y_vel (up+) | wtype | slots / max |
|---|---|---|---|---|---|---|---|---|
| 0 | Buster | $23 | $81 | 16 | 04.00 | 0 | 1 | 4,3,2 / 3 |
| 1 | Atomic (charge & shot) | $30 | $83 (charge entity forced to $82) | 0 | 0 (shot set to 04.00) | 0 | 1 (shot: = level 1-3) | charge 2, shots 4,3 / 2 |
| 2 | Air Shooter | $31 | $83 | 16 | 0 (set by AI) | 00.40 | 2 | 4,3,2 together / 3 |
| 3 | Leaf Shield | $32 | $82 | 0 | 0 | 0 | 4 | 5,4,3,2 then 2 / 1 |
| 4 | Bubble Lead | $33 | $87 | 16 | 01.00 | 02.00 | 2 | 3,2 / 2 |
| 5 | Quick Boomerang | $34 | $83 | 16 | 04.71 (4.44) | 02.AA (2.66) | 1 | 5,4,3,2 / 4 |
| 6 | Crash Bomber | $35 | $83 | 16 | 04.00 | 0 | 2 | 2 / 1 |
| 7 | Metal Blade | $36 | $81 | 0 | (aim table) | (aim table) | 2 | 4,3,2 / 3 |
| 8 | Time Stopper | $37 | $82 | 0 | 00.0F (used as a timer) | 0 | 0 | 2 / 1 |
| 9 | Item-1 | $38 | $82 | 32 | 0 | 00.41 | 0 | 4,3,2 / 3 |
| 10 | Item-2 | $39 | $82 | 32 | 0 | 0 | 0 | 2 / 1 |
| 11 | Item-3 | $3A | $86 | 0 | 01.27 (1.15) | 03.76 (3.46) | 0 | 2 / 1 |
| 12 | Crash explosion | $2F | $81 | (spawned at bomb + scatter) | 0 | 0 | 2 | 6,5,4,3 |

Flag bits: 7 = active, 6 = facing right, 2 = gravity, 1 = run the weapon's special AI, 0 = can hit enemies. The remaining entries (13-17: types $3E, $3F, $74, $79, $7C) are not player weapons.

### Per-frame update

`update_entity_positions` $DCD0 runs over slots $0F..2. It does one of two things:

- If flags bit 1 is clear, it runs plain `entity_physics_core` $EEEF.
- If bit 1 is set, it runs the special AI from `entity_special_dispatch_lo/hi` $DD14/$DD24, indexed by type-$2F. Entries $2F..$3E: atomic, atomic, air, leaf, bubble, quick, crash, time, time, item1, item2, item3, $3B deflected leaf, $3C/$3D off-screen check, rts.

What `entity_physics_core` does:

- `y -= y_vel`. If the new y ≥ $F0, the shot is deleted. This happens when it leaves through the bottom or wraps through the top.
- If the gravity bit is set, it applies gravity.
- It moves x by the facing direction and deletes the object when its screen-relative x leaves 8..$F7 or it is on another screen.

**No player weapon checks terrain except where stated** (Bubble Lead, Crash Bomber, the items). Everything else flies through walls until it leaves the screen.

### Hitting enemies

`check_weapon_collision` $E5EC is called from each enemy's physics (`apply_entity_physics_alt`).

- It tests weapon slots 9,7,5,3 on odd frames and 8,6,4,2 on even frames. Only slots with flags bit 7 and bit 0 set are tested.
- **Hit test**: `|enemy_x - shot_x| < hit_range_x[row*32 + class]` and the same for y.
  - The x table is $D4E4 and the y table is $D584.
  - `row = ent_weapon_type`, via `weapon_range_offset_tbl` $D4DF = 0,$20,$40,$60,$80.
  - `class` is the enemy's hit-box index ($06E0+slot).
- Compared with row 0 (the player), each row adds a fixed amount to both ranges (except enemy classes $0A, $10 and $15). In effect the shot's hit box is:

  | wtype | hit box | used by |
  |---|---|---|
  | 1 | 8x8 | Buster, Atomic L1, Quick |
  | 2 | 16x16 | Air, Bubble, Metal, Crash bomb and explosion, Atomic L2 |
  | 3 | 24x24 | Atomic L3 |
  | 4 | 32x32 | Leaf Shield |
  | 0 | never hits | Time Stopper, items |

The weapon-specific handler is chosen by **`current_weapon`**, not by the shot's type, through `weapon_handler_ptr_lo/hi` $E986/$E98F:

| handler | address |
|---|---|
| buster | $E652 |
| atomic | $E6AA |
| air | $E716 |
| leaf | $E772 |
| bubble | $E7DB |
| quick | $E837 |
| (Time Stopper: `apply_difficulty_modifier`, a no-op) | $E97F |
| metal | $E915 |
| crash | $E8AE |

What every handler does:

1. **Deflect** if the enemy has the shield flag (flags bit 3) or the table damage is 0. Sound $2D. The deflect behaviour differs per weapon (see each weapon below).
2. Otherwise, damage = `weapon_dmg_<w>_tbl[enemy ent_type]`, doubled on **Normal** (`apply_difficulty_modifier` $E97F: `difficulty`=$CB 0 → `asl`). Sound $2B.
   - If the enemy's `ent_hit_count` ($0100+slot) is already set, nothing happens: one hit per overlap, and the guard clears on a frame where nothing overlaps.
   - Otherwise HP -= damage.
3. **Enemy survives → the shot is deleted.** **Enemy dies → the shot keeps going** (passes through) for every weapon **except the Buster**, which is always deleted on a hit.
4. A kill turns the enemy into an explosion and rolls an item drop.

Bosses use the same scheme in bank0B: `weapon_boss_collision_check` $A59D, with handlers `weapon_handler_ptr_lo/hi` bank0B $A930/$A939. The per-boss damage tables are below. `$FF` = the boss heals to 28, and `boss_hit_flag` allows one hit per overlap. The boss-specific numbers are in `../bosses/MM2_BOSSES.md`.

Special cases:

- Heat Man is healed by Atomic Fire at any charge.
- The Wily Machine (boss 12) sets its shield bit against Air/Quick in phases <4 and against Atomic in phases ≥4 (bank0B $9A10).

### Damage tables

**Per enemy type** (fixed bank): one byte per enemy `ent_type`, indexed directly by type. The tables are packed back to back. The Buster table has 124 entries ($00-$7B); the others have 120 ($00-$77). Type names are in `../enemies/MM2_ENEMIES_*.md`. Normal doubles the value; 0 = deflect.

| table | addr | file |
|---|---|---|
| `weapon_dmg_buster_tbl` (Buster; Atomic L1; Atomic L2 = 3×) | $E998 | 0x3E9A8 |
| `weapon_dmg_atomic_tbl` (Atomic L3) | $EA14 | 0x3EA24 |
| `weapon_dmg_air_tbl` | $EA8C | 0x3EA9C |
| `weapon_dmg_leaf_tbl` | $EB04 | 0x3EB14 |
| `weapon_dmg_bubble_tbl` | $EB7C | 0x3EB8C |
| `weapon_dmg_quick_tbl` | $EBF4 | 0x3EC04 |
| `weapon_dmg_crash_tbl` | $EC6C | 0x3EC7C |
| `weapon_dmg_metal_tbl` | $ECE4 | 0x3ECF4 |
| (contact damage to player, same layout) | $ED5C | 0x3ED6C |

**Per boss** (bank0B): 14 entries, indexed by boss_id 0-13 (8 Robot Masters, then the Wily bosses). The Time Stopper has no table.

| table | addr | file |
|---|---|---|
| buster `weapon_base_damage_table` | $A942 | 0x2E952 |
| atomic (full) | $A950 | 0x2E960 |
| air | $A95E | 0x2E96E |
| leaf | $A96C | 0x2E97C |
| bubble | $A97A | 0x2E98A |
| quick | $A988 | 0x2E998 |
| crash | $A996 | 0x2E9A6 |
| metal | $A9A4 | 0x2E9B4 |

Atomic Fire against a boss:

- The full-charge entry is checked first: 0 → deflect, `$FF` → heal.
- Then the damage depends on the charge: L1 = buster entry, L2 = 3 × buster entry, L3 = atomic entry.
- On Normal the result is doubled (`weapon_difficulty_scale` bank0B $A929).

### Graphics

Where the tiles come from:

- **CHR**: MM2 uses CHR-RAM, with sprite tiles at PPU $0000-$0FFF.
  - At stage load, PPU $0000-$08FF (tiles $00-$8F: Mega Man, the buster pellet $69, the explosion/poof tiles $83-$86 and the blank tile $8F) come from bank00 $9000 (file 0x01010, 9 pages).
  - PPU $0900-$09FF (tiles $90-$9F) start as bank09 $8400 (file 0x24410).
- **Per-weapon tiles: yes, MM2 swaps them.** Tiles $90-$9F are the weapon's own art, and the same tile numbers mean different pictures for different weapons.
  - When a weapon is chosen in the menu (`wselect_weapon_selected` bank0D $92B6), `metatile_render_column` $C760 streams one 256-byte page to PPU $0900. It sends 8 chunks of $20 bytes, one per frame.
  - Source page = `wselect_weapon_pal_idx[id]` (bank0D $9664, file 0x35674) << 8, from **bank 05 for ids 0-8** and **bank 00 for ids 9-11**:

| page (tiles $90-$9F) | file | used by |
|---|---|---|
| bank05 $9800 | 0x15810 | P, Bubble ($90-$99), Quick ($9A-$9B), Metal ($9C-$9F) |
| bank05 $9900 | 0x15910 | Air ($90-$9B tornado, $9C-$9F deflect puff) |
| bank05 $9A00 | 0x15A10 | Atomic ($90-$9B), Time Stopper ($9C-$9E) |
| bank05 $9B00 | 0x15B10 | Crash ($90-$9F) |
| bank05 $9C00 | 0x15C10 | Leaf ($90 leaf, $91-$94 falling-leaf deflect) |
| bank00 $9B00 | 0x01B10 | Item-1 ($95-$97), Item-2 ($90-$94), Item-3 ($98-$9D) |

  For tile t ≥ $90, the tile's file offset = page file + (t-$90)*16. For t < $90 it is 0x01010 + t*16.

- **Sprite definitions**: `sprite_def_ptr_lo/hi` $F900/$FA00, indexed by type. These are the tables for slots 0-$0F, so weapons use them, not the `_wpn` tables used by enemy slots. Each definition is `[max_anim_id, ticks, frame_id × (max+1)]`.
  - The frame (bank0A `spr_frame_ptr_lo/hi` $8000/$8200) is `[count, offset_set, (tile, attr)×count]`.
  - The offset set (bank0A $8400/$8500) is `(dy, dx)` pairs.
  - All frames are in the JSON.
- **Palettes**:
  - Mega Man's colours 1-3 (sprite palette 0) per weapon come from `weapon_palette_data` $D302 (file 0x3D312, 4 bytes per id, bytes 1-3), copied by `weapon_palette_copy` $D2ED:

    P 0F 2C 11 · H 0F 28 15 · A 0F 30 11 · W 0F 30 19 · B 0F 30 00 · Q 0F 34 25 · F 0F 34 14 · M 0F 37 18 · C 0F 30 26 · Item-1/2/3 0F 30 16

  - Shots drawn in **palette 0** take the weapon colours: Atomic, Air, Leaf, Bubble, Crash bomb, the items.
  - Shots drawn in **palette 1** use $0F,$20,$38 (white/pale yellow; the same in every stage, it is also Mega Man's face): the Buster pellet, Quick Boomerang, Metal Blade, the Time Stopper sparkles, the Crash explosions and the item "poof" ($83-$86).

## The weapons

### Mega Buster (id 0)

This is the reference for the shared behaviour.

- Fires on a new B press. Max 3 shots (slots 4,3,2). Costs nothing. Sound $24.
- Speed 04.00 forward, spawned at x+16. Type $23: a single 8x8 sprite, tile $69, palette 1.
- Deflect: facing flipped, can no longer hit, x_vel = y_vel = 05.00. It flies diagonally back and up at 5 px/f.

### Atomic Fire (id 1)

Code: `fire_weapon_atomic` $DA9F and `atomic_fire_ai` $DD34.

**Pressing and charging**

- A new B press spawns a **charge entity** in slot 2: type $30, flags forced to $82, so it cannot hit and is invisible (frame $2F = blank tile $8F). It is placed on Mega Man every frame, and screen transitions keep it on him.
- While B is held, `weapon_counter_2` counts up by 1 per frame, stopping at $FF:

  | level | charge counter | cost | shot |
  |---|---|---|---|
  | 1 | < $7D (125 frames) | 1 | anim 1-3 (frames $4D/$4E, one 8x8 tile $9A/$9B), wtype 1 |
  | 2 | $7D-$BA (125-186) | 6 | anim 4-6 (frames $4F/$50, 16x16 from a mirrored tile $98/$99), wtype 2 |
  | 3 | ≥ $BB (187 frames, about 3.1 s) | 10 (cost table $DE44: [0]=7 unused, 1, 6, 10) | anim 7-9 (frames $51/$52, 24x24 from 9 sprites, tiles $90-$97), wtype 3 |

- **Charge flash**:
  - Every 4 frames (`frame_counter` bit 2), palette_sprite+1 (outline) and +3 (dark) switch between normal ($0F/$15) and the level colours: L1 $31/$15, L2 $35/$2C, L3 $30/$30. The tables are $DE39/$DE3A, indexed 0/2/4/6.
  - Every 8 frames it plays sound $35/$36/$37 for L1/L2/L3.
- If the cost of the level just reached is more than the current energy, the charge is cancelled: the entity is deleted, nothing is fired and nothing is paid **(as coded, unverified)**. For example, with 5 units, holding past 125 frames loses the shot.

**Release**

- The palette is restored and slot 2 is freed.
- The shot spawns in the first free slot of 4,3. If both are busy, nothing fires and nothing is paid.
  - Position: Mega Man's x and y (no offset). x_vel 04.00, flags $83.
  - `ent_state` and `ent_weapon_type` = level.
- Energy -= cost. Sound $38. Shooting pose (not set when game_substate = 0).

**Flight and damage**

- In flight: straight line, plain physics, through walls.
- Damage: L1 = buster table, L2 = 3 × buster table, L3 = atomic table. A shot passes through enemies it kills.
- Deflect: the shot is deleted.

### Air Shooter (id 2)

Code: `fire_weapon_air` $DAB3 and `air_shooter_ai` $DE48.

- A new press needs **all of slots 4,3,2 free**. It spawns 3 tornadoes (type $31, flags $83) at x+16 and y.
- Energy -= 2 per volley, with no check (energy stays even in practice: 28, pickups +2/+10). Sound $3F. 14 volleys from full.
- Every frame the AI sets x_vel from the slot:

  | slot | x_vel |
  |---|---|
  | 2 | 01.19 (1.10) |
  | 3 | 01.99 (1.60) |
  | 4 | 02.33 (2.20) |

  (tables $DE6E/$DE71)
- y_vel starts at 00.40 up and gains +00.10 per frame (rises faster and faster). The three tornadoes fan out and leave through the top of the screen. y rise after n frames ≈ (0.25n + 0.0625·n(n+1)/2) px: 18 px at 20 frames, 37 px at 30 frames, 129 px at 60 frames.
- No terrain check.
- Animation: frames $3D/$3E/$3F, 2 frames each, tiles $90-$9B, palette 0.
- Deflect: the shot becomes type $3D, stops moving and can no longer hit. It plays a 4-frame puff (tiles $9C-$9F, 4 ticks each, 16 frames) and is then deleted.

### Leaf Shield (id 3)

Code: `fire_weapon_leaf` $DAE6, `leaf_shield_orbit_ai` $DE74 and `leaf_shield_launch_ai` $DEED.

**Deploying**

- A new press needs slot 2 free and **energy ≥ 3**, but deploying itself costs nothing.
- It spawns 4 leaves (type $32, flags $82, so they cannot hit yet) in slots 5,4,3,2 at Mega Man.

**Forming (state 0)**

- Each leaf sits at radius r around Mega Man: even slots left, odd slots right; slots 2-3 above, 4-5 below, at (±r, ±r). Sprite frame $53, one leaf tile $90.
- r grows 0,2,…,12, one step per frame.
- When r = 12, slots 3-5 are deleted and slot 2 becomes the formed shield: flags $83 (now hits), state 1, anim 1.

**Formed (state 1)**

- The shield stays exactly on Mega Man's x and y. Sound $31 every 8 frames.
- The ring animation cycles anim 1-4: frames $56,$58,$57,$59, 4 frames each, four leaf tiles at about 16-24 px from the centre.
- Hit box 32x32 (wtype 4).
- **Any d-pad direction throws it**, so walking throws it in the walking direction:
  - Left/right: flags $83 plus the pressed direction, x_vel 04.00.
  - Otherwise up → y_vel 04.00, down → FC.00 (-4). The vertical table is $DF6D.
  - Energy -= 3 (9 throws from full). State 2 = plain physics, flies off-screen.
- If Mega Man goes off the screen vertically (`player_y_screen` ≠ 0) while holding it, the shield is deleted.

**Hits**

- An enemy that dies: the shield passes through, held or thrown.
- An enemy that survives: the shield is deleted.
- Deflect: becomes type $3B, a "falling leaf" (`type3B_bounce_ai` $E471, frames $57/$54/$55, tiles $90-$94). No gravity and it can no longer hit. Every 16 frames it flips facing and restarts at x 01.00, y FE.00 (-2), with x speeding up by 00.40 per frame. It zig-zags down off the screen.

### Bubble Lead (id 4)

Code: `fire_weapon_bubble` $DB0A and `bubble_lead_ai` $DF6F.

- New press. Max 2 (slots 3,2). Energy -1 per 2 shots (`weapon_counter_2`), so 56 shots. Sound $24.
- Spawn at x+16 and y: x 01.00, y 02.00 up, gravity (flags $87). It arcs up and falls.
- **Terrain**: `check_horiz_tile_collision` with probes at 7 px. It snaps out of walls and floors, and returns temp_00 (floor/ceiling hit) and temp_03 (wall ahead).
  - **State 0** (airborne): on a floor (or ceiling) hit → state 1. Gravity off, y_vel FF.C0 (presses down onto the floor at 0.25), x_vel 02.00.
  - **State 1** (rolling at 2 px/f): wall ahead → deleted. No floor under it → x_vel 0, y_vel FE.00 (drops straight down at 2 px/f), state 2.
  - **State 2** (falling): on landing → back to state 1, rolling at 2 px/f again.
- Animation: frames $48/$49/$4A, 6 frames each, 16x16, tiles $90-$99, palette 0.
- Deflect: x 0, y 04.00, flags $80 (cannot hit, no special AI). It floats straight up off the screen.

### Quick Boomerang (id 5)

Code: `fire_weapon_quick` $DB3B and `quick_boomerang_ai` $DFCE.

**Firing**

- A new press fires at once. While B is held, `weapon_counter_1` counts to $0B and then fires: **autofire, one shot every 12 frames**. If all slots are busy, it fires as soon as one frees.
- Max 4 (slots 5-2). Energy -1 per 8 shots, so 224 shots. Sound $24.

**Flight**

- Spawn at x+16 and y: x_vel 04.71 (4.44 px/f), y_vel 02.AA (2.66 up). `ent_state` is the frame counter.
  - States 0-$11: y_vel -= 00.4B per frame.
  - At state $12 it **reverses facing**.
  - From then on: y_vel += 00.4B per frame.
  - Deleted when the state reaches $23 (35 frames of flight).
- The result is a loop:
  - Outbound it rises to about 10.8 px above the spawn line and returns to it at the far point, x ≈ +80 px.
  - On the way back it dips to about 12.5 px below and ends about 4 px in front of the spawn point.
  - Simulated (dx, up): f8 (40, 10.8), f17 (80, -2.1), f25 (44, -12.5), f34 (4.4, -1.7).
- No terrain check.
- Sprite: one 8x8 tile, $9A/$9B, palette 1, rotating through h/v flips (frames $44-$47, 4 frames each).

**Deflect**

- The boomerang becomes type $3C: a static tile $9A sprite, facing flipped, gravity on, cannot hit, plain physics.
- x 00.C0, y 04.00 up. It pops up and back, then falls.

### Time Stopper (id 6)

Code: `fire_weapon_time_stopper` $DC31 and `time_stopper_ai` $E158.

**Starting it**

- A new press needs slot 2 free.
- It spawns type $37 (flags $82) in slot 2 and sets `ent_x_vel_sub` = $0F (used as a timer). `boss_spawn_timer` = 1. Sound $21. Throw pose.

**Each frame while active**

- `x_vel_sub` -1. On reaching 0 it reloads $0F and Time Stopper energy -1.
- **It drains 1 unit per 15 frames until the energy is 0.** It cannot be cancelled, so a full bar lasts 28 × 15 = 420 frames (7 s).
- While energy > 0:
  - `game_mode` = 1: the world is frozen.
  - `scroll_lock_lo/hi` = 0: the screen will not scroll.
  - The entity sits at the screen centre (x = scroll+$80, y = $80).
- When the energy reaches 0: the entity is deleted, `game_mode` = 0 and scrolling is allowed again.

**What freezes**

- With game_mode = 1, `entity_ai_dispatch` (bank0E) uses `entity_ai_bank_table` (bank0E $93F0, file 0x39400, 128 entries) instead of each enemy's AI:
  - 1 or 2 → `apply_entity_physics_alt` / `apply_simple_physics`: frozen in place, but still touch-damaging and still hittable.
  - 3-5 → platforms keep working.
  - 6-8 → special handlers.
  - 0 → the normal AI keeps running (those types are not frozen).
- The player is not frozen.
- Palette cycling stops (`palette_anim_update` skips while game_mode ≠ 0).
- The sprite renderer goes through its special path.

**Effect on bosses** (bank0B `boss_ai_frame` $8003 → `boss_spawn_check` $8063)

- While the Time Stopper entity is alive and `boss_phase` ≥ 2, the boss AI is skipped (frozen) and only contact damage runs.
- Flash Man (5) and the Alien (13): HP forced to 28 (immune).
- Other bosses: every `period[boss_id]` frames, HP -= `damage[boss_id]`.
  - Period table bank0B $802B (file 0x2C03B, 14 entries): 15 frames, Quick Man 30.
  - Damage table bank0B $8039 (file 0x2C049, 14 entries): only Quick Man = 1, everyone else 0.
  - So **Quick Man loses 1 HP per 30 frames** (14 HP from a full bar). This is not doubled on Normal. At 0 HP the time stop ends.

**Visual**

- Type $37 draws 9 sparkles at fixed screen offsets: three patterns (frames $30-$38, offset sets $5B/$5C/$5D, up to ±112 px). Tiles $9C-$9E, palette 1, 7 frames per step (ticks 6), looping.

### Metal Blade (id 7)

Code: `fire_weapon_metal` $DB9F. There is no special AI (flags $81, plain physics).

- New press. Max 3 (slots 4,3,2). Energy -1 per 4 shots, so 112 shots. Sound $23. Throw pose.
- Spawned **at Mega Man's centre** (x offset 0).
- The velocity is then taken from the d-pad held at the moment of firing: index = `(controller_1 & $F0) >> 4`, with bit0 Up, bit1 Down, bit2 Left, bit3 Right. Tables: yvel sub/whole $DBF1/$DC01, xvel sub/whole $DC11/$DC21.

  | input | x_vel | y_vel (up+) |
  |---|---|---|
  | none / left / right | 04.00 | 0 |
  | up | 0 | 04.00 |
  | down | 0 | FC.00 (-4) |
  | up+left / up+right | 02.D4 (2.83) | 02.D4 |
  | down+left / down+right | 02.D4 | FD.2C (-2.83) |
  | impossible combos (U+D…) | 0 | 0 |

- Horizontal direction = Mega Man's facing at the spawn. The player state code turns him toward the pressed side, and the order relative to the fire call is **(unverified)**.
- Flies through walls.
- Sprite: frames $4B/$4C, 5 frames each, 16x16 spinning blade from tiles $9C-$9F, palette 1.
- Deflect: flags & $F0 (keeps facing, cannot hit), x 01.87, y 03.B2. It glances off forward and up.

### Crash Bomber (id 8)

Code: `fire_weapon_crash` $DB7A and `crash_bomber_ai` $E016.

**Firing**

- A new press needs slot 2 free and **energy ≥ 4**. Energy -= 4 (7 bombs). Sound $24.
- Bomb: type $35, flags $83, at x+16 and y, x_vel 04.00, straight line.

**Flying (state 0)**

- Each frame it probes the tile at (x ± 6 in the facing direction, y-8) and (same x, y+8). Solid collision types are 1, 5, 6, 7, 8 (`tile_solid_flag_tbl` $E14F).
- When either probe is solid it sticks:
  - Sound $2E.
  - Flags bit 0 cleared, so no damage while it is stuck.
  - Anim 1, state 1, fuse `ent_hp` = $7E (126 frames).

**Stuck (state 1)**

- The bomb stays put and blinks (anim 2-4, frames $2C/$2D). The fuse counts down.
- When the fuse reaches 0: anim 5 (blank), hp = $38, state 2.

**Exploding (state 2)**

- While hp counts 56→0, every frame where `hp & 7 == 0` (8 bursts at hp 56,48,…,0, every 8 frames), it plays sound $2B. It then spawns 4 explosions (projectile index 12: type $2F, flags $81) into **slots 6,5,4,3**, overwriting them.
- Each explosion is placed at bomb + scatter offset[(hp>>1 & $0C) + i]. The tables are $E11F (y), $E12F/$E13F (x lo/hi):

  | group | 4 offsets (dx, dy) |
  |---|---|
  | 0 | (-8,-8) (8,-16) (0,8) (16,0) |
  | 4 | (-8,-8) (16,-8) (-16,8) (8,0) |
  | 8 | (0,-16) (0,0) (-8,16) (16,16) |
  | 12 | (-16,-16) (16,-8) (-16,8) (8,8) |

- An explosion does not move. It animates frames $39-$3C (tiles $83-$86, palette 1, 3 frames each) and is deleted after 12 frames. It hits enemies with the crash table and wtype 2 (16x16).
- The bomb is deleted when hp goes below 0, or at any time if it leaves the screen.

**Hits**

- A direct hit that kills → the bomb keeps flying.
- A direct hit on an enemy that survives → the bomb is simply deleted. **No explosion.**
- Shielded or zero damage → the bomb "attaches": anim 5, hp $38, state +1, sound $2D. It stops (states 1+ don't move).
  - From state 0 this gives state 1 with a 56-frame fuse.
  - Further overlaps can advance the state again, which may make it explode almost at once **(unverified)**.
- Explosions are never re-armed by this (type $2F is skipped).

### Item-1 (id 9)

Code: `fire_weapon_item1` $DC58 and `item1_platform_ai` $E190. Item-1 is a rising platform from Heat Man.

**Deploying**

- New press. Max 3 (slots 4,3,2). Energy -= 2 per platform (14 platforms). Throw pose. No sound.
- Spawn at x+32 and y: y_vel 00.41 (0.25 up), x 0, flags $82 (cannot hit).

**Lifetime**

- **State 0**: rises for $BB (187) frames (`ent_hp` counts up), flashing propeller (frames $5A/$5B).
- **State 1**: keeps rising for $3E (62) frames, flickering as a warning (anim 3-6).
- **End**: anim 8 = poof (frames $39-$3C), then deleted. Total life ≈ 249 frames.
- A **ceiling** check (`check_wall_collision`: 29 px above when rising) ends it early with a poof.
- Tiles $95-$97 (item page), palette 0.

**As a platform**

- Platform half-width $14, top = y-4. The values are written to `ent_hitbox_width` $059E+slot and $05A1+slot.
- `check_platform_collision` (bank0E $8CF4) scans weapon slots 2-4 only while current_weapon ≥ 9.
- Mega Man lands with y = top - 12 and inherits the platform's x velocity (`scroll_lock_lo/hi`, conveyor style).

### Item-2 (id 10)

Code: `fire_weapon_item2` $DC7D and `item2_jet_ai` $E210. Item-2 is a jet sled from Air Man.

**Deploying**

- A new press needs slot 2 free.
- Spawn at x+32 and y: flags $82, `ent_state` = $3E (62-frame start delay), `ent_hp` = $13 (19-frame drain period). Throw pose.

**Flight**

- During the delay it neither moves nor drains. Only the stop checks run.
- After the delay:
  - Energy -1 per 19 frames.
  - x_vel += 00.08 per frame up to 02.00 (reached after 64 frames).
  - Level flight (no gravity).
  - It starts on its own; there is no "player is riding" check.
- Platform: half-width $18, top y-4.
- Animation: anim 0-3 = $5C,$5C,$5D,$5D at 3 frames each, so each flame image shows for 6 frames. Tiles $90-$94.

**Stops (poof, anim 5)**

- A wall ahead (probe 15 px).
- A solid tile 32 px above at x-16 or x+16 (head room).
- Energy reaching 0.

Maximum ride: 62 + 19 × energy frames.

### Item-3 (id 11)

Code: `fire_weapon_item3` $DC9D and `item3_climber_ai` $E2DD. Item-3 is a wall-climbing platform from Flash Man.

**Deploying**

- A new press needs slot 2 free.
- Spawn at Mega Man's x and y (offset 0): flags $86 (gravity), x 01.27 (1.15), y 03.76 (3.46 up), `ent_hp` = $1F. Throw pose.

**Energy**

- 1 unit per 31 frames from the moment it is deployed.
- At 0 the platform poofs (anim $0A).

**State machine** (from code reading, **unverified**)

- **State 0**: hops along. Each landing re-launches it at y 03.76.
  - Touching a wall (probe 10 px ahead): gravity off, x 0, y_vel 00.62 (climbs at 0.38 px/f), state 1.
- **State 1+** (platform: half-width $14, top = y-8):
  - It moves vertically only while a wall is ahead. When the wall ends it stops (y_vel 0) and counts `ent_weapon_type` up; at 62 frames it poofs.
  - A vertical block (ceiling when rising, floor when descending) → poof.
  - When Mega Man stands on it, `check_platform_collision` sets state bit 7 → state 2. From then on:
    - While ridden it climbs at 00.62.
    - While not ridden it descends at FF.9E (-0.38) and poofs on reaching a floor.
- Animation: frames $5E/$5F (24x16, tiles $98-$9D).

## Weapon get screen

This is in bank0D `weapon_get_screen_init` $BAE0 (file 0x37AF0), only located, not studied.

- Text data comes just before $BF30 ("ITEM-1/2/3" etc.).
- The per-weapon blink colours are `weapon_get_pal_lo/hi` $BF5A/$BF5B. They are the same pairs as `weapon_palette_data`.
- Stages whose `boss_beaten_mask_hi` is nonzero (Heat, Air, Flash) also award the item.

## Porting notes for MM6

- MM6 y velocity sign and gravity differ. Convert MM2 "up-positive" y_vel and the $00.41 gravity to MM6's convention.
- Spawn offsets are relative to MM2 Mega Man's origin, and MM2 shots spawn at the same y in all poses. Use MM6's own per-pose muzzle offset if it has one.
- The tiles $90-$9F all collide in MM2, so each weapon needs its own 256-byte page. Copy them into whatever CHR slot MM6 frees for weapon art, and remap the palette-0/palette-1 attribute bits to MM6's sprite palettes:
  - palette 0 = weapon colour set
  - palette 1 = white/pale yellow $20/$38
- MM2 damage indices are MM2 enemy types. MM6 enemies need a new damage column per MM2 weapon. The MM2 enemy tables are only a reference for relative strength.
- The fractional counters (Bubble 2, Metal 4, Quick 8 shots per unit) share one byte in MM2 and are cleared on weapon change.

## Uncertainties

1. Atomic Fire cancelling the whole charge when the next level is unaffordable (as coded; not checked in an emulator).
2. Crash bomb repeatedly overlapping a shielded or zero-damage enemy: the state may advance on each overlap and detonate quickly.
3. Item-3's state machine is from code reading only.
4. Bubble Lead treats a ceiling hit in its first frames like a floor landing (temp_00 covers both).
5. Metal Blade: whether Mega Man's facing is updated before the shot spawns when left/right is pressed.
6. Hit-box sizes are derived from the range tables. A few enemy classes ($0A, $10, $15) don't follow the uniform +4 px per row.
