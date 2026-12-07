# Mega Man 1: stages 0-2 (Cut, Ice, Bomb), the stage format, and the shared engine rules

**Stage order (MM1 stage id = `current_stage` $31 = stage bank number):** 0 Cut Man, 1 Ice Man, 2 Bomb Man,
3 Fire Man, 4 Elec Man, 5 Guts Man (checked: music table 05:$9394, stage banks 0-5, spawn lists 06:$A452[stage]).
Planned crossover ids: 32 Cut, 33 Ice, 34 Bomb (35-37 are R2's stages).

Machine-readable companion: `mm1_stage0-2.json` (same keys as `mm5/mm5_stage0-3.json` / `enemies/mm2_stage0-3.json`,
with `mm1_id`; weapon keys `buster, rolling_cutter, ice_slasher, hyper_bomb, fire_storm, thunder_beam, super_arm`).
R2 (`MM1_ENEMIES_3-5.md`), R3, R4 and F refer to section 1 here for the engine rules.

ROM: Mega Man (USA), CRC32 5DED683E, SHA-1 2f88381557339a14c20428455f6991c1eb902c99 (checked; matches the plasticsmoke
disassembly). UNROM, 8 x 16 KB PRG, CHR-RAM.

**Offset convention.** `bank:$addr` = PRG bank 00-07 and CPU address (banks 0-6 at $8000, bank 7 fixed at $C000; "fixed
$XXXX" = 07:$XXXX). PRG offset = bank*$4000 + (addr - $8000). Every `file` / `tile` value in the JSON is a FILE offset
including the 16-byte iNES header (MM2 JSON convention). No raw ROM bytes are copied here.

Sources: plasticsmoke disassembly (`mm1-plasticsmoke/src`, labels used below), cross-checked with lsmmega
(`stages/*`, `constants/objects.asm`, `home/weapons_damage.asm`, `home/score_table.asm`) and the ROM itself.
MM2 references are to `mm2/src/bank0F_fixed.asm` / `bank0E_game_engine.asm` and `mm2/ENGINE.md`.

## 0. Summary for implementers

- **MM1 is MM2's engine ancestor and the stage format is nearly MM2's.** Metatiles (32x32, 4 quad bytes TL,BL,TR,BR,
  top 2 bits = collision class, low 6 bits = 2x2 tile group), column-major 8x8 screen grids, one NES attribute byte per
  metatile, room descriptor bits ($20 right / $40 down / $80 up / 0 boss) are the same as MM2. Differences: screens map
  to grids through an index table ($8C00 -> pointer $8C30) instead of MM2's direct `$8500+screen*64`; collision classes
  2-3 are remapped through a 4-byte-per-stage table (fixed $CD46) instead of MM2's 2-byte `stage_collision_table`;
  sprite CHR per room is a 5-page column record ($8D40/$8D80) instead of MM2's $B42C/$B460 six pages. The MM2 converter
  in `src/mm6_crossover.c` can be reused with an MM1 data source (see 2.9).
- **Spawning / despawn / respawn are the MM2 rule** (spawn when the point crosses either screen edge, live-index guard,
  offscreen despawn frees it). Plus MM1 extras: CHR-stream records, `$FE` activator records, Pepe/Killer Bomb/Mambu
  re-spawners.
- **Damage is plain subtraction from 20 hp** (no Normal x2 like MM2); 20 = one-hit kill. Ice Slasher does no damage to
  normal enemies: it freezes them (timer $FF).
- **Every enemy death gives points and rolls a drop** (bonus ball most of the time). Contact damage per type.
- None of the stage 0-2 enemies exists in MM2/MM6 with the same code (MM2's Sniper Joe is a different AI). Generic
  pieces carry over: bullets (motion only), explosion, item pickups/drops, wall-turret and flea-jumper patterns.
- Child / projectile types are real MM1 AI types (2-digit hex). **No pseudo ids are needed** for stages 0-2; if a later
  worker needs some, I propose `mm1_id` values `80`-`9F` for invented ones (MM1 types stop at $4A).

## 1. Engine rules (shared; R2-R4 refer to this)

### 1.1 Entity RAM and slots
32 slots, stride $20 per array: slot 0 player, 1 boss, 2-$0F weapon shots and effects, $10-$1F enemies/items.
Arrays: anim_id $0400 (enemies use $FF = sprite chosen by AI type), flags $0420, anim_frame $0440 (high nibble = frame
slot, low = tick), x_screen $0460, x_px $0480, x_sub $04A0, xvel_px $04C0, xvel_sub $04E0, y_px $0600 ($F8 = free /
hidden), y_sub $0620, anim_ctrl $0640 (the AI clock), yvel_sub $0660, yvel_px $0680, timer $06A0 (freeze/stun),
hp $06C0, ai_type $06E0. Per-enemy extras: $0580+slot (one-hit guard / AI scratch), live-record index at $7B+slot-$10.
MM2: same 32-slot idea, other array addresses.

Flags $0420: bit7 damage pending, bit6 facing right (sprite h-flip), bit5 invisible (not drawn and excluded from hit
tests), bit4 gravity, bit3 "activated" (by a $FE record), bit2 hit by weapons, bit1 hurts on contact, bit0 tile
collision. MM2 assigns bits differently (bit0 contact, bit1 weapon, bit2 gravity), so convert flags, do not copy them.

### 1.2 Coordinates, velocities, gravity
- Position = screen (x_screen) + pixel + subpixel; y is a pixel in the 240-line screen (no y screen; vertical rooms are
  separate screens). Entity origin = sprite centre.
- **y sign: positive yvel = up** (motion does y -= yvel), as MM2.
- Velocities are 8.8 (px.sub). Rows of 4 bytes (yvel sub, yvel px, xvel sub, xvel px) at fixed $F54C, loaded by
  load_velocity_row fixed $F533 with Y = row offset (multiple of 4). The JSON gives decoded rows.
- Gravity (05 vertical_collision, used when flags bit4 or for the player): yvel -= 0.25 per frame ($40/256), terminal
  -12.0 ($F4.00); resting yvel is FF.40. MM2: $41/256 effective, terminal $F4: same within one subpixel.
- x movement: motion_tick adds xvel when facing right (bit6), subtracts when left. Frozen entities (timer != 0) do not
  move. MM2 apply_entity_physics $EEBA has the same shape.

### 1.3 motion_tick (05:$BE49) and despawn
Order per frame: apply pending weapon damage (05:$BEC2), horizontal move (skipped while timer != 0), vertical: if
flags & $11 == 0 the entity is a floater (y -= yvel, despawn when it leaves the screen vertically), else
vertical_collision (gravity if bit4, tile probes), then the offscreen check: when the entity's x screen differs from
the camera's screen (relative screen != 0) or it leaves vertically, entity_despawn (05:$BEB6) sets y=$F8 and frees its
spawn record ($7B entry = $FF). MM2: apply_entity_physics / entity_physics_core (despawn at relative x < 8 or >= 248).
**Difference:** MM1 despawns on the 256-px screen relation, not an 8-px margin.

### 1.4 Terrain probes and collision classes
sample_tile (fixed, around $CD00): pixel -> grid -> metatile -> quad (x bit4 -> +2, y bit4 -> +1) -> quad byte bits 7-6
= raw class -> remap fixed $CD46[stage*4 + raw]. Engine classes:

| class | meaning | MM6 type |
|---|---|---|
| 0 | air | T_AIR |
| 1 | solid | T_WALL |
| 2 | ladder (player snaps $2E to the column) | T_LADDER; top of a ladder column (air above) -> T_LTOP |
| 3 | spikes: instant death for the player (both probes) | T_SPIKE |
| 4 | solid; floor probe records it in $96 (Ice floor top) | T_ICE |
| 5 | passable; wall probe stores it in $94 (Ice sea area) | T_AIR (UNCERTAIN meaning) |
| 6 | Fire-stage special (R2) | - |

Per-stage remap: Cut 0,1,2,3; Ice 0,1,4,5; Bomb 0,1,2,3; Fire 0,1,2,6; Elec 0,1,2,0; Guts 0,1,3,0.
Counts of raw classes over the 24 screens: Cut {0:3714,1:2280,2:140,3:10}, Ice {0:3598,1:1936,2:262,3:348},
Bomb {0:4405,1:1601,2:113,3:25}.

Collision override records (stage $8E00 = count, 6-byte records from $8E01 copied to RAM $0721: type, screen, x1, y1,
x2, y2; x2/y2 = 0 means up to the screen edge; terminator screen $FF) sit on top of tiles: type 0 inactive (appearing
block slot), 1 solid, 2 Guts block (Super Arm), 3 boss-door trigger, 4 passable door. For the player a hit returns
type|$80; for other entities any record except type 4 is solid. MM2 has no override list (MM2 doors are tiles).

Player probes: wall line at x+-7 sampling y-12, -4, +11 (fixed $CB96; spikes kill, override 3 requests a right scroll,
class 5 -> $94); floor/ceiling probe at x-7 and x+7 (class 1/4/overrides block, class 4 -> $96, spikes kill, ladder
flags into $30). Entities: one vertical probe at y +- half-height ($FC06[type], or $FB83[anim]) and one horizontal at
x +- half-width ($FB38[type] / $FAB5[anim]); results $2A (vertical hit) and $2B (horizontal hit); landing zeroes yvel
(FF.40). MM2: check_vert_tile_collision $F02C / check_horiz_tile_collision $F0CF with the same half-extent idea.

### 1.5 Contact damage
hitbox_overlap_test fixed $C9BE (flags bit1) / $C9C2 (bit2): the caller's box vs the entity's half-extents (per AI
type $FB38/$FC06 when anim is $FF, else per anim $FAB5/$FB83); the entity must be visible (y != $F8, bit5 clear) and on
the camera screen. Player box: x +- 7, y +- 11. On overlap the player takes contact_damage fixed $FE89[type] (boss:
4 or $FEBB[mode]), gets 111 ($6F) i-frames ($55 timer) and knockback (player state 3). Pickups $3C-$47 are collected
instead (fixed $C833). MM2 check_player_collision $E55A: same rule and the same 111 frames, but its box is
|dx| < range_x, |dy| < range_y from per-behaviour tables.

### 1.6 Weapon hits, damage lookup, tink, freeze
fixed $C8B2 (per weapon shot, slot $2F): shot box from the shot's anim ($FAB5 / $FB83). Boss check first (slot 1), then
enemies $10-$1F with **odd/even slots on alternate frames** (MM2 alternates weapon slots instead). A hit sets the
target's flags bit7, queues sound $1B and removes the shot unless the shot's flags bit2 is set (piercing). The damage
is applied in the target's motion_tick (05:$BEC2): hp -= table[current_weapon][type], pointer table 05:$BF44 ->
fixed $FC51 buster, $FC8C Rolling Cutter, $FCC7 Ice Slasher, $FD02 Hyper Bomb, $FD3D Fire Storm, $FD78 Thunder Beam,
$FDB3 Super Arm (59 entries each, types 0-$3A). The $0580 guard makes one shot apply once. hp <= 0 -> enemy_death.
- **Tink:** a 0 entry just does nothing (the hit sound still plays). The metallic clank (deflect_clank 05:$BF5x,
  sound $1D, not queued if $1B is pending) is only called by AI guards: Blasters and Mambu while closed, Sniper Joe in
  the shield pose. MM2 deflects via flags bit3 in weapon_hit_buster.
- **Ice Slasher:** shotcoll_ice sets the target timer = $FF instead of damage (not on bosses). While timer != 0,
  frozen_check (in each freezable AI) skips the AI and motion_tick skips movement; the renderer does not advance the
  anim. The Ice column of the damage table is 0 for every normal enemy.
- **Super Arm** damage applies to thrown blocks/debris; Magnet Beam has no enemy collision (R4).
- No difficulty modifier (MM2 doubles on Normal). Bosses: $FDEE[mode*8+weapon], i-frames $C994[mode] (R3).

### 1.7 Death, score, drops
enemy_death 05:$BEE9: the slot becomes type $1B explosion (flags 0, velocities 0, anim 0), its record is freed,
score fixed $FE4E[type] is added (BCD byte: x100 points, e.g. $90 = 9000) by add_score. Then (except type $3A):
r = rng mod 100 (random_mod fixed $C5A0) against 05:$BF3E thresholds:

| r | drop | effective chance (rng is 0-127) |
|---|---|---|
| 0-11 | nothing | 24/128 |
| 12-64 | $3C bonus ball | 69/128 |
| 65-79 | $3D small weapon energy | 15/128 |
| 80-94 | $3E small life energy | 15/128 |
| 95-96 | $3F large weapon energy | 2/128 |
| 97-98 | $40 large life energy | 2/128 |
| 99 | $41 1UP | 1/128 |

The drop spawns at the enemy (spawn_entity_of_type fixed $F663) with flags $13 (gravity, contact, tile), row $1C
(yvel 4.0 up) and expires after $F0 ticks (ai_timed_pickup). Killer Bomb additionally bursts (type 8 -> 12 x type $28).
MM2 item_drop_rng $F25A: same mod-100 scheme, different bands, no bonus ball, no score.

**Score and bonus ball:** points per type are in the type table. The bonus ball ($3C) adds 1 to bonus_pearls $AE
(max 99) and is paid at the stage-clear tally (R3/R4). Placed items in the lists use the same types.
**Items:** $3D +2 weapon, $3E +2 life, $3F +10 weapon, $40 +10 life (refill request $AD: bit7 = weapon), $41 1UP
(lives max 99, sound $32), $42 Magnet Beam, $43 warp item (plasticsmoke "yashichi": sets $26=1/$B0=1 -> teleport out),
$44 boss orb (stage clear), $45 full refill. Pickup sound $1A. **No E-tanks in MM1.**

### 1.8 RNG
NMI: rng = ((temp_0D xor rng) + frame_counter + carry) >> 1, so 0-127 (fixed nmi). random_mod fixed $C5A0 = repeated
subtraction; divide_16 fixed $C5AC (X:Y / A -> jump_ptr) for aim speeds. MM2: seed = (ent_x_sub[0] xor seed +
frame_counter) >> 1: same shape.

### 1.9 Spawning, despawn, respawn
spawner_service fixed $D896, spawn_from_record $D9AD. List 06:$A452[stage] -> 4-byte records (screen, x, y, type)
sorted by (screen, x). Cursor $8C (right) and $8B (left). Moving right, a record spawns when (screen,x) <= camera+255;
moving left when it is >= the camera's left edge. A record is skipped while its index is in $7B-$8A (alive). Init:
anim $FF, flags 06:$A380[type], velocity row 06:$A3C6[type], anim_ctrl 06:$A40C[type], hp 20, counters 0.
Special records: type $FF = CHR stream (16 tiles, one per frame, fixed $C666, table $C6B0[y] = dest page + packed
source); y = $FE = activate (flags |= 8 on live entities of that type; type $1F also gets yvel 4.0, type 9 anim_ctrl
$40 + yvel 4); y = $FF = multi-part spawner (05 $DB02 lists $DB53/$DB57) or the Guts lift ($2C) records.
Despawn offscreen frees the record -> the enemy comes back the next time its point crosses an edge; kills free it
too. Collected items do NOT free their record: the index stays in $7B-$8A until that slot is reused by another spawn,
so a collected item does not reappear until then. Room transitions and respawn clear $7B-$8A and all entities.
Re-spawners: Pepe, Killer Bomb and Mambu leave a hidden respawner on death or despawn (see types). MM2
entity_spawn_scan $D658: identical edge rule and guard. **Reusable as is.**

### 1.10 Renderer and sprite data
Anim-$FF entities: frame list 06:$8770[type*2] -> byte0 = (last slot << 4) | ticks-1, then frame numbers; frame f ->
record 06:$8650[f*2] (f < $80) or 06:$8750[(f-$80)*2]; record = count, layout id, then (tile, attr) pairs; layout
06:$82AA[id] -> one position code per sprite; dy 06:$833A[code], dx 06:$843A[code] (06:$853A when facing right; attr
^= $40). Render order alternates ascending/descending each frame. MM2 uses the same record idea (count, offset idx,
(tile, attr)) with per-frame offset tables: a decoder can be shared.

### 1.11 Screen transitions and rooms
Room descriptor stage $8C71+room: low 5 bits = extra screens, $20 exit right, $40 exit down, $80 exit up, 0 = boss
room (identical bits to MM2 $B400). Request $26: 1 up (ladder only), 2 right, 3 down, 4 left. At the right boundary
the room's descriptor & 05:$938F[$26] (up $80, right $20, down $40) allows it; at the left boundary the previous room's
descriptor & 05:$938B[$26] (back up needs $40, back down $80, back left $20). A down request ($26=3, falling off the
bottom y >= $E8) without permission = pit death. Horizontal scroll: $3F (right) / $40 (left) steps of 4 px, player
moves 1.0 px/f (0.6875 when already near the edge) and is placed at x=$18 after; vertical: 60 steps of 4 px, player
3.75 px/f. During the scroll the new screen's sprite CHR + palettes stream in (chr_stream_column_step, 2 tiles per
step). Entities are cleared (room_reset). Boss room (descriptor 0): flash palette, music $0D, scripted walk-in
(05:$9380[stage] input). Screens are numbered consecutively, also vertically (a "down" exit goes to screen+1).

### 1.12 Pause
START pauses (05:pause_start, sound $22, music muted); the loop only renders. SELECT from pause opens the weapon menu.
Pause trick (note only, do not reproduce): the renderer is what decrements boss_iframes (fixed draw_entity, slot 1),
and the pause loop keeps rendering, so pausing runs out the boss's invulnerability while a piercing shot (Thunder Beam)
still overlaps it; it hits again on resume.

## 2. Stage format

### 2.1 Layout
Stage bank = stage number. Metatiles 00:$8000 (192 x 4 quad bytes, order TL, BL, TR, BR; bits 7-6 raw collision,
bits 5-0 tile group: BG tile = (q & $3F)*4 + {0 TL, 1 BL, 2 TR, 3 BR}, BG pattern table $1000). Attributes $8300 (one
NES attribute byte per metatile). Screen s -> grid index $8C00[s] -> pointer $8C30[idx*2] -> 64 bytes column-major
(index = col*8 + row). 24 screens per stage. Verified by rendering. MM2: same metatile/quad/attribute layout; grids are
at $8500+screen*64 without the index table.

### 2.2 Rooms, palettes, CHR
- Rooms $8C71 (2.1 bits). Start room per checkpoint 05:$93A0.
- Palette $8CA0: 16 BG, 16 sprite, 16 boss-flash BG. Boss BG palette 05:$9F0D+stage*16 is loaded when the player
  scrolls right past the door-1 screen. Sprite palettes 2-3 colours 1-3 are replaced per room by the column record.
- CHR: stage $8D00 list = count, then (packed ref, pages) written from PPU $0000 (ref bits 7-2 = page, $8000 +
  page*$100; bits 1-0 = bank). Uploaded at stage start and after every death (load_stage_chr fixed $C75B). Common CHR
  (fixed $D81E/$D832) once at boot. Sprite tiles $80-$CF per room: $8D40[screen] = byte offset of an 11-byte record
  at $8D80 = 5 page refs (CHR $0800-$0CFF) + 6 palette bytes (sprite pal 2 colours 1-3, pal 3 colours 1-3), streamed
  during every room transition and after a checkpoint respawn. MM2: $BC00 upload list + $B42C/$B460 room records
  (6 pages $0A00-$0FFF + 6 palette bytes) - same idea.
- Palette animation: none in stages 0-2 (the type-$32 animator is used elsewhere).

### 2.3 Checkpoints and start
Death at screen >= fixed $C2D4[stage] -> checkpoint 1, >= $C2E0[stage] -> checkpoint 2 (cp offsets 0/$0C/$18). Restart
screen fixed $C2EB[cp+stage], room 05:$93A0, spawn window 05:$93C3, bounds 05:$93EE/$9406. Player appears at x=$80,
y=4 after READY ($C0 frames) and teleports down. Full hp. Weapon reset to buster.

### 2.4 Boss doors
05:$9F02[stage] door-1 screen, 05:$9EF7 door-2 screen ($FF none). Door trigger = override type 3 at x >= 224 of the
door screen, a type-1 override at x 0-16 of the next screen is the closed shutter behind. boss_door_open_1/2/3 fixed
$D066/$D074/$D092 redraw the door columns from stage $8F80 lists with $8F40 strips and $8F70 attributes, 6 frames
apart, sound $24.

### 2.5 MM6 converter notes (src/mm6_crossover.c)
The MM2 path (mm2_rooms from $B400 flags, k_class23 per-stage class map, quads TL,BL,TR,BR, CHR from $BC00, palette
$BE02) fits MM1 with: grid lookup via $8C00/$8C30; class map from $CD46 (4 entries); room CHR from $8D40/$8D80;
overrides as extra solid/door blocks; Guts blocks as breakable/liftable objects. `convert_stage` expects "room with
door A, one-page corridor (door B), one-page boss room": Cut and Ice have door A at 19, a 3-screen corridor 20-22 and
door B at 22 (adapt the corridor length); Bomb has door A only, then three one-screen DOWN rooms 20-22 and the boss
room 23 entered from above (needs a vertical boss entry).

## 3. Stages

### 3.0 Cut Man (stage 0, bank 0, music $05)
Rooms go up: 0-3 h-scroll, 4/5/6 single, 7-9, 10/11/12 single, then 13-15, 16, 17 going down, 18-19 right (door 1 at
19), 20-22 corridor (door 2 at 22), boss 23. Gimmick: Guts blocks (override type 2). Enemies: Bunby Heli, Blasters,
Super Cutter launchers, Kamadoma, Suzy, Screw Bombers, Mambu, Big Eye.

| room | screens | descriptor | exit | column rec | sprite CHR pages $0800-$0CFF | sprite pal 2 / 3 |
|---|---|---|---|---|---|---|
| 0 | 0-3 | 0x83 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 1 | 4-4 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 2 | 5-5 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 3 | 6-6 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 4 | 7-9 | 0x82 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 5 | 10-10 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 6 | 11-11 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 7 | 12-12 | 0x80 | up | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 8 | 13-15 | 0x42 | down | 0 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 11 0F / 0F 30 15 0F |
| 9 | 16-16 | 0x40 | down | 33 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 26 0F / 0F 30 26 0F |
| 10 | 17-17 | 0x40 | down | 33 | 02:$9B00, 02:$9F00, 02:$AF00, 02:$9800, 02:$9C00 | 0F 30 26 0F / 0F 30 26 0F |
| 11 | 18-19 | 0x21 | right | 44 | 02:$A500, 02:$B000, 02:$B100, 02:$9E00, 02:$9F00 | 0F 30 15 0F / 0F 30 26 0F |
| 12 | 20-22 | 0x22 | right | 55 | 02:$A500, 02:$A600, 02:$A700, 02:$9E00, 02:$9F00 | 0F 30 11 0F / 0F 30 26 0F |
| 13 | 23-23 | 0x00 | none (boss room) | 66 | 00:$9800, 00:$9900, 00:$9A00, 00:$9B00, 02:$9100 | 0F 30 15 0F / 0F 30 26 0F |

Objects (06:$A468 (pointer 06:$A452+stage*2), 4-byte records screen,x,y,type; terminator screen=$FF):

| # | screen | x | y | type | what |
|---|---|---|---|---|---|
| 0 | 1 | 16 | 76 | 00 | bunby_heli |
| 1 | 1 | 64 | 140 | 00 | bunby_heli |
| 2 | 1 | 80 | 92 | 00 | bunby_heli |
| 3 | 2 | 56 | 76 | 00 | bunby_heli |
| 4 | 2 | 112 | 140 | 00 | bunby_heli |
| 5 | 2 | 128 | 92 | 00 | bunby_heli |
| 6 | 3 | 56 | 72 | 0B | blaster_l_delayed |
| 7 | 3 | 184 | 120 | 0B | blaster_l_delayed |
| 8 | 4 | 120 | 88 | 0B | blaster_l_delayed |
| 9 | 4 | 152 | 56 | 22 | blaster_l |
| 10 | 4 | 216 | 152 | 0B | blaster_l_delayed |
| 11 | 5 | 72 | 184 | 17 | blaster_r_delayed |
| 12 | 5 | 120 | 120 | 0B | blaster_l_delayed |
| 13 | 5 | 184 | 56 | 22 | blaster_l |
| 14 | 6 | 120 | 216 | 17 | blaster_r_delayed |
| 15 | 6 | 152 | 40 | 0B | blaster_l_delayed |
| 16 | 6 | 184 | 88 | 22 | blaster_l |
| 17 | 7 | 144 | 180 | 1C | super_cutter_standby |
| 18 | 8 | 56 | 184 | 02 | kamadoma |
| 19 | 8 | 88 | 152 | 02 | kamadoma |
| 20 | 8 | 120 | 120 | 02 | kamadoma |
| 21 | 9 | 72 | 168 | 04 | suzy_v |
| 22 | 9 | 104 | 104 | 04 | suzy_v |
| 23 | 9 | 184 | 136 | 21 | suzy_h |
| 24 | 10 | 72 | 72 | 21 | suzy_h |
| 25 | 10 | 88 | 136 | 04 | suzy_v |
| 26 | 10 | 120 | 104 | 21 | suzy_h |
| 27 | 10 | 216 | 136 | 21 | suzy_h |
| 28 | 11 | 120 | 168 | 21 | suzy_h |
| 29 | 11 | 136 | 184 | 04 | suzy_v |
| 30 | 11 | 184 | 104 | 21 | suzy_h |
| 31 | 11 | 216 | 72 | 21 | suzy_h |
| 32 | 12 | 40 | 72 | 21 | suzy_h |
| 33 | 12 | 56 | 120 | 04 | suzy_v |
| 34 | 12 | 56 | 168 | 21 | suzy_h |
| 35 | 12 | 136 | 136 | 21 | suzy_h |
| 36 | 12 | 200 | 40 | 04 | suzy_v |
| 37 | 13 | 144 | 180 | 1C | super_cutter_standby |
| 38 | 15 | 40 | 184 | 40 | large_life |
| 39 | 15 | 96 | 76 | 00 | bunby_heli |
| 40 | 15 | 144 | 140 | 00 | bunby_heli |
| 41 | 15 | 160 | 92 | 00 | bunby_heli |
| 42 | 16 | 248 | 128 | 0A | mambu |
| 43 | 17 | 248 | 128 | 0A | mambu |
| 44 | 18 | 224 | 172 | 09 | big_eye |
| 45 | 20 | 216 | 160 | 05 | screw_ground |
| 46 | 21 | 200 | 96 | 16 | screw_ceiling |
| 47 | 22 | 80 | 160 | 05 | screw_ground |

Collision overrides:

| type | meaning | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 2 | Guts block | 0 | 128-160 | 64-96 |
| 2 | Guts block | 0 | 128-160 | 160-192 |
| 2 | Guts block | 0 | 160-192 | 128-160 |
| 2 | Guts block | 0 | 160-192 | 160-192 |
| 2 | Guts block | 1 | 128-160 | 64-96 |
| 2 | Guts block | 1 | 128-160 | 160-192 |
| 2 | Guts block | 1 | 160-192 | 128-160 |
| 2 | Guts block | 1 | 160-192 | 160-192 |
| 2 | Guts block | 2 | 128-160 | 96-128 |
| 2 | Guts block | 8 | 128-160 | 96-128 |
| 2 | Guts block | 10 | 96-128 | 160-192 |
| 2 | Guts block | 11 | 32-64 | 128-160 |
| 2 | Guts block | 12 | 96-128 | 128-160 |
| 2 | Guts block | 18 | 32-64 | 128-160 |
| 2 | Guts block | 18 | 64-96 | 128-160 |
| 2 | Guts block | 18 | 64-96 | 160-192 |
| 2 | Guts block | 18 | 96-128 | 160-192 |
| 3 | boss-door trigger | 19 | 224-edge | 96-160 |
| 1 | solid | 20 | 0-16 | 96-160 |
| 3 | boss-door trigger | 22 | 240-edge | 96-160 |
| 2 | Guts block | 23 | 32-64 | 160-192 |
| 2 | Guts block | 23 | 64-96 | 160-192 |
| 1 | solid | 23 | 0-16 | 96-160 |

Checkpoints:

| cp | died at screen >= | restart screen | room | spawn window $8B | bounds L/R |
|---|---|---|---|---|---|
| 0 | - | 0 | 0 | 255 | 0/room end |
| 1 | 10 | 10 | 5 | 27 | 10/10 |
| 2 | 20 | 20 | 12 | 45 | 20/22 |

Initial CHR (stage-bank $8D00 list, uploaded at stage start and on every death):

| PPU | source | file | pages |
|---|---|---|---|
| $0000 | 00:$9000 | 0x01010 | 8 |
| $0800 | 02:$9B00 | 0x09B10 | 1 |
| $0900 | 02:$9F00 | 0x09F10 | 1 |
| $0A00 | 02:$AF00 | 0x0AF10 | 1 |
| $0B00 | 02:$9800 | 0x09810 | 1 |
| $0C00 | 02:$9C00 | 0x09C10 | 1 |
| $0D00 | 02:$B800 | 0x0B810 | 1 |
| $0E00 | 00:$B600 | 0x03610 | 1 |
| $0F00 | 02:$9700 | 0x09710 | 1 |
| $1000 | 00:$B000 | 0x03010 | 8 |
| $1800 | 01:$9000 | 0x05010 | 8 |

### 3.1 Ice Man (stage 1, bank 1, music $0F)
Rooms: 0-9 h-scroll then down, 10 down (appearing blocks), 11-16 h-scroll down (appearing blocks on 11, Foot Holders
13-15), 17 down, 18-19 right (door 1), 20-22 corridor (door 2), boss 23. Gimmicks: ice floor tops (class 4), the sea
background (class 5), appearing blocks, Foot Holders. CHR streams at screens 4 and 8 swap sprite page $0800.

| room | screens | descriptor | exit | column rec | sprite CHR pages $0800-$0CFF | sprite pal 2 / 3 |
|---|---|---|---|---|---|---|
| 0 | 0-9 | 0x49 | down | 0 | 02:$A800, 02:$A900, 02:$AA00, 02:$9D00, 02:$9C00 | 0F 30 2A 0F / 0F 30 26 0F |
| 1 | 10-10 | 0x40 | down | 22 | 02:$B500, 02:$AD00, 02:$AE00, 02:$9D00, 02:$9C00 | 0F 2C 11 0F / 0F 30 26 0F |
| 2 | 11-16 | 0x45 | down | 22 | 02:$B500, 02:$AD00, 02:$AE00, 02:$9D00, 02:$9C00 | 0F 2C 11 0F / 0F 30 26 0F |
| 3 | 17-17 | 0x40 | down | 11 | 02:$9B00, 02:$B000, 02:$B100, 02:$9D00, 02:$9C00 | 0F 30 15 0F / 0F 30 26 0F |
| 4 | 18-19 | 0x21 | right | 11 | 02:$9B00, 02:$B000, 02:$B100, 02:$9D00, 02:$9C00 | 0F 30 15 0F / 0F 30 26 0F |
| 5 | 20-22 | 0x22 | right | 11 | 02:$9B00, 02:$B000, 02:$B100, 02:$9D00, 02:$9C00 | 0F 30 15 0F / 0F 30 26 0F |
| 6 | 23-23 | 0x00 | none (boss room) | 33 | 00:$A800, 00:$A900, 00:$AA00, 00:$AB00, 02:$9100 | 0F 20 21 0F / 0F 30 26 0F |

Objects (06:$A529 (pointer 06:$A452+stage*2), 4-byte records screen,x,y,type; terminator screen=$FF):

| # | screen | x | y | type | what |
|---|---|---|---|---|---|
| 0 | 1 | 0 | 180 | 14 | crazy_razy |
| 1 | 2 | 48 | 148 | 14 | crazy_razy |
| 2 | 2 | 176 | 116 | 14 | crazy_razy |
| 3 | 3 | 48 | 84 | 14 | crazy_razy |
| 4 | 4 | 128 | 2 | FF | CHR stream: 02:$A800 (file 0x0A810) to PPU $0800 (sprite tiles $80-$8F) |
| 5 | 4 | 130 | 254 | 1F | activate live type $1F |
| 6 | 4 | 152 | 188 | 03 | gabyoall |
| 7 | 4 | 240 | 144 | 07 | pepe |
| 8 | 5 | 152 | 188 | 03 | gabyoall |
| 9 | 6 | 152 | 188 | 03 | gabyoall |
| 10 | 7 | 120 | 156 | 03 | gabyoall |
| 11 | 8 | 0 | 0 | FF | CHR stream: 02:$9B00 (file 0x09B10) to PPU $0800 (sprite tiles $80-$8F) |
| 12 | 8 | 128 | 254 | 07 | activate live type $07 |
| 13 | 9 | 8 | 200 | 40 | large_life |
| 14 | 9 | 40 | 200 | 04 | suzy_v |
| 15 | 9 | 72 | 168 | 04 | suzy_v |
| 16 | 10 | 184 | 220 | 03 | gabyoall |
| 17 | 10 | 224 | 128 | 10 | appearing_block_gen |
| 18 | 11 | 152 | 220 | 03 | gabyoall |
| 19 | 11 | 224 | 128 | 10 | appearing_block_gen |
| 20 | 13 | 76 | 84 | 13 | foot_holder |
| 21 | 13 | 164 | 156 | 13 | foot_holder |
| 22 | 13 | 244 | 156 | 13 | foot_holder |
| 23 | 14 | 100 | 180 | 13 | foot_holder |
| 24 | 14 | 144 | 152 | 3F | large_wpn |
| 25 | 14 | 236 | 156 | 13 | foot_holder |
| 26 | 15 | 76 | 172 | 13 | foot_holder |
| 27 | 15 | 112 | 112 | 07 | pepe |
| 28 | 15 | 164 | 132 | 13 | foot_holder |
| 29 | 15 | 244 | 156 | 13 | foot_holder |
| 30 | 16 | 1 | 254 | 07 | activate live type $07 |
| 31 | 16 | 72 | 200 | 41 | 1up |
| 32 | 17 | 48 | 124 | 3D | small_wpn |
| 33 | 17 | 72 | 124 | 3D | small_wpn |
| 34 | 17 | 96 | 124 | 3D | small_wpn |
| 35 | 17 | 120 | 121 | 3E | small_life |
| 36 | 17 | 144 | 121 | 3E | small_life |
| 37 | 17 | 168 | 121 | 3E | small_life |
| 38 | 18 | 224 | 172 | 09 | big_eye |
| 39 | 20 | 240 | 160 | 07 | pepe |
| 40 | 22 | 224 | 254 | 07 | activate live type $07 |

Collision overrides:

| type | meaning | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 0 | inactive slot | 10 | 96-112 | 144-160 |
| 0 | inactive slot | 10 | 128-144 | 48-64 |
| 0 | inactive slot | 10 | 128-144 | 128-144 |
| 0 | inactive slot | 10 | 128-144 | 176-192 |
| 0 | inactive slot | 10 | 160-176 | 96-112 |
| 0 | inactive slot | 10 | 176-192 | 160-176 |
| 0 | inactive slot | 10 | 208-224 | 128-144 |
| 0 | inactive slot | 11 | 32-48 | 80-96 |
| 0 | inactive slot | 11 | 48-64 | 144-160 |
| 0 | inactive slot | 11 | 80-96 | 112-128 |
| 0 | inactive slot | 11 | 96-112 | 160-176 |
| 0 | inactive slot | 11 | 112-128 | 48-64 |
| 0 | inactive slot | 11 | 112-128 | 96-112 |
| 0 | inactive slot | 11 | 144-160 | 112-128 |
| 0 | inactive slot | 11 | 144-160 | 176-192 |
| 0 | inactive slot | 11 | 160-176 | 144-160 |
| 0 | inactive slot | 11 | 176-192 | 48-64 |
| 0 | inactive slot | 11 | 192-208 | 176-192 |
| 3 | boss-door trigger | 19 | 224-edge | 96-160 |
| 1 | solid | 20 | 0-16 | 96-160 |
| 3 | boss-door trigger | 22 | 240-edge | 96-160 |
| 1 | solid | 23 | 0-16 | 96-160 |

Checkpoints:

| cp | died at screen >= | restart screen | room | spawn window $8B | bounds L/R |
|---|---|---|---|---|---|
| 0 | - | 0 | 0 | 255 | 0/room end |
| 1 | 10 | 10 | 1 | 17 | 10/10 |
| 2 | 20 | 20 | 5 | 39 | 20/22 |

Initial CHR (stage-bank $8D00 list, uploaded at stage start and on every death):

| PPU | source | file | pages |
|---|---|---|---|
| $0000 | 00:$9000 | 0x01010 | 8 |
| $0800 | 02:$A800 | 0x0A810 | 3 |
| $0B00 | 02:$9D00 | 0x09D10 | 1 |
| $0C00 | 02:$9C00 | 0x09C10 | 1 |
| $0D00 | 02:$B800 | 0x0B810 | 1 |
| $0E00 | 00:$B600 | 0x03610 | 1 |
| $0F00 | 02:$9700 | 0x09710 | 1 |
| $1000 | 00:$B000 | 0x03010 | 8 |
| $1800 | 01:$9800 | 0x05810 | 8 |

### 3.2 Bomb Man (stage 2, bank 2, music $08)
Rooms: 0-6 up, 7 up, 8-13 up, 14 up, 15-19 right (door 1 at 19), 20, 21, 22 down, boss 23 entered from above
(ceiling override on 23, walk-in input $20). Enemies: Kamadoma, Bombombomb, Screw Bombers, Blasters, Sniper Joe,
Killer Bomb, Gabyoall, Mambu, Suzy. Bomb's bulk CHR page $0A00 (2:$A000) differs from room 0's record (2:$AB00); no
room-0 enemy uses tiles $A0-$AF.

| room | screens | descriptor | exit | column rec | sprite CHR pages $0800-$0CFF | sprite pal 2 / 3 |
|---|---|---|---|---|---|---|
| 0 | 0-6 | 0x86 | up | 0 | 02:$AE00, 02:$9F00, 02:$AB00, 02:$9E00, 02:$9F00 | 0F 30 15 0F / 0F 30 11 0F |
| 1 | 7-7 | 0x80 | up | 11 | 02:$A500, 02:$A600, 02:$A700, 02:$9800, 02:$9C00 | 0F 30 2A 0F / 0F 30 26 0F |
| 2 | 8-13 | 0x85 | up | 11 | 02:$A500, 02:$A600, 02:$A700, 02:$9800, 02:$9C00 | 0F 30 2A 0F / 0F 30 26 0F |
| 3 | 14-14 | 0x80 | up | 11 | 02:$A500, 02:$A600, 02:$A700, 02:$9800, 02:$9C00 | 0F 30 2A 0F / 0F 30 26 0F |
| 4 | 15-19 | 0x24 | right | 22 | 02:$A500, 02:$A600, 02:$A700, 02:$9E00, 02:$9C00 | 0F 30 2A 0F / 0F 30 26 0F |
| 5 | 20-20 | 0x40 | down | 66 | 02:$9B00, 02:$B200, 02:$9D00, 02:$9D00, 02:$9F00 | 0F 30 15 0F / 0F 30 15 0F |
| 6 | 21-21 | 0x40 | down | 66 | 02:$9B00, 02:$B200, 02:$9D00, 02:$9D00, 02:$9F00 | 0F 30 15 0F / 0F 30 15 0F |
| 7 | 22-22 | 0x40 | down | 66 | 02:$9B00, 02:$B200, 02:$9D00, 02:$9D00, 02:$9F00 | 0F 30 15 0F / 0F 30 15 0F |
| 8 | 23-23 | 0x00 | none (boss room) | 44 | 00:$A000, 00:$A100, 00:$A200, 00:$A300, 02:$9200 | 0F 27 15 0F / 0F 30 26 0F |

Objects (06:$A5CE (pointer 06:$A452+stage*2), 4-byte records screen,x,y,type; terminator screen=$FF):

| # | screen | x | y | type | what |
|---|---|---|---|---|---|
| 0 | 1 | 48 | 152 | 02 | kamadoma |
| 1 | 1 | 104 | 120 | 02 | kamadoma |
| 2 | 1 | 160 | 88 | 02 | kamadoma |
| 3 | 1 | 208 | 120 | 02 | kamadoma |
| 4 | 1 | 240 | 152 | 02 | kamadoma |
| 5 | 3 | 80 | 224 | 0D | bombombomb |
| 6 | 3 | 208 | 224 | 0D | bombombomb |
| 7 | 4 | 80 | 224 | 0D | bombombomb |
| 8 | 4 | 208 | 224 | 0D | bombombomb |
| 9 | 5 | 160 | 192 | 05 | screw_ground |
| 10 | 6 | 8 | 192 | 05 | screw_ground |
| 11 | 6 | 40 | 72 | 3E | small_life |
| 12 | 6 | 56 | 72 | 3E | small_life |
| 13 | 6 | 104 | 192 | 05 | screw_ground |
| 14 | 6 | 200 | 168 | 3F | large_wpn |
| 15 | 7 | 104 | 88 | 17 | blaster_r_delayed |
| 16 | 7 | 104 | 120 | 23 | blaster_r |
| 17 | 7 | 104 | 152 | 17 | blaster_r_delayed |
| 18 | 7 | 104 | 184 | 23 | blaster_r |
| 19 | 7 | 200 | 184 | 40 | large_life |
| 20 | 9 | 0 | 132 | 12 | sniper_joe |
| 21 | 10 | 128 | 164 | 08 | killer_bomb |
| 22 | 10 | 152 | 152 | 0B | blaster_l_delayed |
| 23 | 11 | 24 | 152 | 0B | blaster_l_delayed |
| 24 | 11 | 152 | 152 | 0B | blaster_l_delayed |
| 25 | 12 | 200 | 124 | 03 | gabyoall |
| 26 | 13 | 40 | 76 | 03 | gabyoall |
| 27 | 13 | 168 | 188 | 03 | gabyoall |
| 28 | 14 | 240 | 128 | 08 | killer_bomb |
| 29 | 15 | 240 | 128 | 0A | mambu |
| 30 | 17 | 176 | 254 | 0A | activate live type $0A |
| 31 | 17 | 208 | 68 | 12 | sniper_joe |
| 32 | 17 | 248 | 120 | 41 | 1up |
| 33 | 19 | 208 | 132 | 12 | sniper_joe |
| 34 | 21 | 104 | 72 | 21 | suzy_h |
| 35 | 21 | 152 | 136 | 21 | suzy_h |
| 36 | 21 | 104 | 184 | 21 | suzy_h |
| 37 | 21 | 152 | 216 | 21 | suzy_h |
| 38 | 22 | 104 | 72 | 21 | suzy_h |
| 39 | 22 | 152 | 136 | 21 | suzy_h |
| 40 | 22 | 104 | 184 | 21 | suzy_h |
| 41 | 22 | 152 | 216 | 21 | suzy_h |

Collision overrides:

| type | meaning | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 3 | boss-door trigger | 19 | 224-edge | 96-160 |
| 1 | solid | 20 | 0-16 | 96-160 |
| 1 | solid | 23 | 96-160 | 0-48 |

Checkpoints:

| cp | died at screen >= | restart screen | room | spawn window $8B | bounds L/R |
|---|---|---|---|---|---|
| 0 | - | 0 | 0 | 255 | 0/room end |
| 1 | 14 | 14 | 3 | 28 | 14/14 |
| 2 | 20 | 20 | 5 | 33 | 20/20 |

Initial CHR (stage-bank $8D00 list, uploaded at stage start and on every death):

| PPU | source | file | pages |
|---|---|---|---|
| $0000 | 00:$9000 | 0x01010 | 8 |
| $0800 | 02:$AE00 | 0x0AE10 | 1 |
| $0900 | 02:$9F00 | 0x09F10 | 2 |
| $0B00 | 02:$9E00 | 0x09E10 | 2 |
| $0D00 | 02:$B800 | 0x0B810 | 1 |
| $0E00 | 00:$B600 | 0x03610 | 1 |
| $0F00 | 02:$9700 | 0x09710 | 1 |
| $1000 | 00:$B000 | 0x03010 | 8 |
| $1800 | 01:$A000 | 0x06010 | 8 |

## 4. Enemy types (stages 0-2)

Table values from fixed $FE89 (contact), $FB38/$FC06 (half-extents x2), $FE4E (score), 06:$A380 (flags); damage
tables in 1.6. hp is always 20.

| type | name | stages | hp | buster/cut/ice/bomb/fire/elec/guts | contact | hitbox | score | flags | routine |
|---|---|---|---|---|---|---|---|---|---|
| 00 | Bunby Heli | 0 | 20 | 20/20/0/20/20/20/20 | 3 | 16x16 | 500 | 0x06 | 05:$AAD1 |
| 02 | Kamadoma | 0,2 | 20 | 20/20/0/20/20/20/20 | 2 | 16x16 | 300 | 0x17 | 05:$ABF6 |
| 03 | Gabyoall | 1,2 | 20 | 0/20/0/20/20/20/20 | 3 | 16x8 | 200 | 0x17 | 05:$AC5E |
| 04 | Adhering Suzy (vertical) | 0,1 | 20 | 4/20/0/20/20/20/20 | 4 | 14x14 | 300 | 0x07 | 05:$ACCA |
| 05 | Screw Bomber (floor) | 0,2 | 20 | 7/20/0/20/20/20/20 | 1 | 16x16 | 500 | 0x06 | 05:$B2CA |
| 07 | Pepe (penguin) | 1 | 20 | 20/20/0/20/20/20/20 | 4 | 20x16 | 500 | 0x06 | 05:$AD77 |
| 08 | Killer Bomb | 2 | 20 | 20/20/0/20/20/20/20 | 3 | 12x16 | 800 | 0x06 | 05:$AD77 |
| 09 | Big Eye | 0,1 | 20 | 1/1/0/4/1/4/7 | 10 | 24x40 | 9000 | 0x17 | 05:$ABF2 |
| 0A | Mambu | 0,2 | 20 | 20/20/0/20/20/20/20 | 1 | 16x18 | 800 | 0x06 | 05:$AE11 |
| 0B | Blaster (wall turret, facing left, delayed) | 0,2 | 20 | 20/20/0/20/20/20/20 | 1 | 4x16 | 200 | 0x06 | 05:$AF26 |
| 0D | Bombombomb (launcher) | 2 | 20 | 0/0/0/0/0/0/0 | 1 | 16x16 | 0 | 0x22 | 05:$AFB5 |
| 10 | Appearing-block generator (Ice) | 1 | 20 | 20/20/0/20/20/20/20 | 4 | 16x16 | 800 | 0x20 | 05:$B3F9 |
| 11 | Super Cutter | 0 | 20 | 4/4/0/20/4/2/20 | 4 | 16x16 | 1500 | 0x20 | 05:$B6C3 |
| 12 | Sniper Joe | 2 | 20 | 2/4/0/20/4/7/20 | 4 | 16x24 | 5000 | 0x17 | 05:$B054 |
| 13 | Foot Holder | 1 | 20 | 0/0/0/0/0/0/0 | 3 | 16x16 | 0 | 0x42 | 05:$B117 |
| 14 | Crazy Razy (spawn record) | 1 | 20 | 7/7/0/20/20/20/20 | 1 | 16x32 | 500 | 0x17 | 05:$B1DA |
| 16 | Screw Bomber (ceiling) | 0 | 20 | 7/20/0/20/20/20/20 | 2 | 16x16 | 500 | 0x06 | 05:$B2D6 |
| 17 | Blaster (facing right, delayed) | 0,2 | 20 | 20/20/0/20/20/20/20 | 1 | 4x16 | 200 | 0x46 | 05:$AF26 |
| 1A | Enemy bullet (palette 2) | 0,1,2 | 20 | 0/0/0/0/0/0/0 | 2 | 2x4 | 0 | 0x02 | 05:$B6C3 |
| 1B | Explosion | 0,1,2 | 20 | 0/0/0/0/0/0/0 | 1 | 16x16 | 0 | 0x00 | 05:$B6C7 |
| 1C | Super Cutter launcher | 0 | 20 | 2/2/0/20/2/1/20 | 4 | 4x4 | 1500 | 0x20 | 05:$B6CF |
| 1D | Crazy Razy upper body | 1 | 20 | 20/20/0/20/20/20/20 | 3 | 24x8 | 500 | 0x20 | 05:$B70F |
| 1E | Crazy Razy legs | 1 | 20 | 7/7/0/20/20/20/20 | 3 | 14x16 | 500 | 0x17 | 05:$B756 |
| 1F | Crazy Razy head (flying) | 1 | 20 | 20/20/0/20/20/20/20 | 3 | 24x14 | 500 | 0x06 | 05:$B80A |
| 20 | Crazy Razy shot | 1 | 20 | 0/0/0/0/0/0/0 | 3 | 8x8 | 0 | 0x06 | 05:$B868 |
| 21 | Adhering Suzy (horizontal) | 0,2 | 20 | 4/20/0/20/20/20/20 | 4 | 14x14 | 300 | 0x07 | 05:$ACCA |
| 22 | Blaster (facing left) | 0 | 20 | 20/20/0/20/20/20/20 | 1 | 4x16 | 200 | 0x06 | 05:$AF26 |
| 23 | Blaster (facing right) | 2 | 20 | 20/20/0/20/20/20/20 | 1 | 4x16 | 200 | 0x46 | 05:$AF26 |
| 26 | Bombombomb fragment | 2 | 20 | 0/0/0/0/0/0/0 | 1 | 8x8 | 0 | 0x00 | 05:$B876 |
| 27 | Appearing block | 1 | 20 | 0/0/0/0/0/0/0 | 4 | 16x16 | 800 | 0x00 | 05:$B4C2 |
| 28 | Killer Bomb shrapnel | 2 | 20 | 0/0/0/0/0/0/0 | 3 | 16x16 | 0 | 0x00 | 05:$B898 |
| 29 | Crazy Razy legs (dying) | 1 | 20 | 4/4/0/20/20/20/20 | 3 | 16x16 | 500 | 0x00 | 05:$B8A8 |
| 2D | Enemy bullet (palette 3) | 0,1,2 | 20 | 0/0/0/0/0/0/0 | 2 | 2x2 | 0 | 0x00 | 05:$B6C3 |
| 3C | Bonus ball (pearl) |  | - | - | - | 8x8 | - | 0x00 | 05:$B6AF |
| 3D | Weapon energy (small) | 1 | - | - | - | 12x12 | - | 0x02 | 05:$B6AF |
| 3E | Life energy (small) | 1,2 | - | - | - | 12x12 | - | 0x02 | 05:$B6AF |
| 3F | Weapon energy (large) | 1,2 | - | - | - | 8x16 | - | 0x02 | 05:$B6AF |
| 40 | Life energy (large) | 0,1,2 | - | - | - | 8x16 | - | 0x02 | 05:$B6AF |
| 41 | 1UP | 1,2 | - | - | - | 8x16 | - | 0x02 | 05:$B6AF |

Notes on the damage table: Gabyoall takes 0 from the buster (stun only, 126 frames); Big Eye 1/1/0/4/1/4/7 (20 buster
hits); Sniper Joe buster 2 (10 hits); Super Cutter 4; Screw Bombers 7 (3 hits); Suzy 4 (5 hits); Crazy Razy 7;
Bombombomb, Foot Holder, fragments and bullets take nothing.

### 4.1 Behaviour (state machines; speeds in px/frame, + = up)
- **00 Bunby Heli** (ai_swooper 05:$AAD1; spawn row 0xB0: yv 0.0, xv 1.125; anim_ctrl 0x00). Glides toward its facing at 1.125 px/f (row B0). While anim_ctrl==0 and |dx|<40: aims a dive: yvel = |dy|/24 toward the player (divide_16), anim_ctrl=$33, xvel=0. During the dive (anim_ctrl counts down): ticks >= $1B yvel += $18/256 per frame; at tick $1A yvel is negated; below that yvel += 4/256 per frame (curves back up). When anim_ctrl reaches 0: xvel 1.125, yvel 0, glides on. Floater (flags $06: no gravity, no tile collision).
- **02 Kamadoma** (ai_jumper (shared with Big Eye entry $ABF2) 05:$ABF6; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x01). Flea jumper with gravity. Airborne: motion only on frames where frame_counter&3 != 0 (3 of 4 frames). On landing: 15-frame pause (anim_ctrl). Then faces the player and leaps with velocity row 0 or 4 chosen by rng&1: row 00 = yv 4.875 xv 1.1875 (low long), row 04 = yv 4.0 xv 3.0. Initial anim_ctrl 1 (jumps almost at once).
- **03 Gabyoall** (ai_tracking_flyer 05:$AC5E; spawn row 0xB4: yv -0.25, xv 0.375; anim_ctrl 0x00). Floor crawler (gravity, tile collide). Hit by the buster (damage 0 = invulnerable): timer=$7E -> stunned 126 frames (no motion, no AI). x speed: fast 1.875 px/f (05:$ACC6/$ACC8 index1) when ent_y-8 == player_y (player standing on the same floor level), else slow 0.379 (index0). Turns when blocked by a wall ($2A) and at ledges (probes 16 px ahead at y+6, turns if no ground).
- **04 Adhering Suzy (vertical)** (ai_patroller 05:$ACCA; spawn row 0xB8: yv 2.0, xv 0.0; anim_ctrl 0x00). Moves at its spawn row (yvel +2.0, up first) until a tile blocks it (tile collide, no gravity: flags $07). Blocked: anim slot $10 (eye closed), random pause $3F or $7E frames (05:$AD26, rng&1), then slot $30 (eye opening), flips facing and negates yvel; resumes.
- **05 Screw Bomber (floor)** (ai_popup_shooter 05:$B2CA; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Hidden (anim slot 0, still collidable) until |dx| < 80 ($50); faces the player. Rise: y -= 8, anim slot $10, anim_ctrl $60. Opens (slots $20-$40) while anim_ctrl counts down; whenever anim_ctrl&$1F == 0 (at $40 and $20) fires a volley of 5 type-$2D shots (spawn at its position, y-4), table index 8,6,4,2,0 into rows 05:$B391 / flags 05:$B39B: row $60 left (xv 3.0), $5C up-left (2.17/2.17), $58 straight up (yv 3.0), $5C up-right, $60 right (flags $02 = left, $42 = right). At anim_ctrl 0: rest time random {$20,$3F,$7D} (05:$B38E, rng mod 3), sink pose slot $50; on reaching slot $60 y += 8 back to hidden. frozen_check: while Ice-Slasher-frozen only motion_tick runs.
- **07 Pepe (penguin)** (ai_sine_flyer 05:$AD77; spawn row 0xC0: yv -2.0, xv 1.125; anim_ctrl 0x00). Flies toward its facing at 1.125 px/f with a sine-like vertical: yvel changes by 1/16 px/f per frame, direction reversing every $40 frames (period 128 frames, amplitude about +-32 px). On death (not activated): death_convert_check (05:$AEA6) leaves a hidden re-spawner whose anim_ctrl $48 (72 frames) counts down; it then reappears at camera_x+$F8 (right edge) at y = player_y-16, flags 6, row $40 (yv -2.0, xv 1.125), facing left. Offscreen despawn also turns it into the re-spawner (anim_ctrl 1, i.e. next frame). Activated by a $FE record (flags bit3): dies/despawns plainly (no respawn).
- **08 Killer Bomb** (ai_sine_flyer 05:$AD77; spawn row 0xC0: yv -2.0, xv 1.125; anim_ctrl 0x00; spawns 28). Same flight and respawn rule as Pepe (type 07), respawn y = player_y-22. On death it bursts into a 12-way ring of type $28 shrapnel (ring_burst_12way 05:$4682 code, spread velocity tables fixed $F88A/$F896/$F8A2/$F8AE, flags $F8BA), sound $12.
- **09 Big Eye** (ai_big_jumper ($ABF2) -> ai_jumper 05:$ABF2; spawn row 0xC4: yv -0.25, xv 0.0; anim_ctrl 0x0F). Same jumper as Kamadoma but rows $6C (yv 3.3164 xv 1.2031, low hop) / $70 (yv 4.8984 xv 0.8164, high hop) by rng&1, initial anim_ctrl $0F (15-frame wait), landing sound $29. Moves only 3 of 4 frames while airborne.
- **0A Mambu** (ai_rise_volley 05:$AE11; spawn row 0xB0: yv 0.0, xv 1.125; anim_ctrl 0x00; spawns 2D). Glides left at 1.125 px/f (closed shell, clanks: guarded_hit_clank, sound $1D). Clock in anim_ctrl: at $38 stops and opens (anim slot $10); at $48 fires an 8-way ring of type $2D (rows $1C..$38 step 4 = 4.0 px/f, flipped for rows $30-$38); at $58 closes and resumes gliding. Respawns like Pepe (y $80, xv 1.125) unless activated. frozen_check.
- **0B Blaster (wall turret, facing left, delayed)** (ai_interval_turret 05:$AF26; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; spawns 2D). Static wall cannon. anim_ctrl clock: closed (clanks on hit) until $4D; open band fires type $2D every $20 ticks from x+-7, rows $0C (2.17/2.17 up-diagonal), $10 (0.41 up, 3.06), $14 (0.41 down, 3.06), three shots at ctrl 0, $20, $40; closes at $60. Types 22/23 start with anim_ctrl $26 (fire sooner) vs 0 for 0B/17. Facing from spawn flags bit6. frozen_check.
- **0D Bombombomb (launcher)** (ai_splitter 05:$AFB5; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x01; spawns 26). Invisible shell sitting at y 224 (screen bottom). Waits (anim_ctrl 1); leaps with flags $13 and yvel 8.F1 (8.94 px/f, gravity) unless a visible sibling of its type exists (then holds). At the apex (yvel turns negative) spawns explosion $1B and 4 type-$26 fragments (rows $48,$48,$44,$44: yv 3.25 xv 1.0 / yv 3.5 xv 1.75, flags $53/$13 alternating = left/right). Then parks invisible at y $D8 for $BB frames and repeats. Not damageable (all weapon damage 0, no shot flag).
- **10 Appearing-block generator (Ice)** (ai_scripted_program ($B3F9) 05:$B3F9; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0xBB; spawns 27). Invisible controller (flags $20). Program by camera screen: screen $0A -> list 05:$B48E (override record numbers 3,0,5,6,2,4,1, delay $3F each), else list 05:$B49C (8,10,12,11,14,16,17,15,13,9 with delays alternating $3F/$01). Each step sets that override record type to 1 (solid) and spawns type $27 at (x1|8, y1|$0B) with anim_ctrl $70, sound $2C.
- **11 Super Cutter** (ai_motion_only 05:$B6C3; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 1C). Ballistic arc: gravity 0.25, xvel set by the launcher. Despawns offscreen.
- **12 Sniper Joe** (ai_hop_shooter 05:$B054; spawn row 0xC8: yv -0.25, xv 1.5625; anim_ctrl 0x20; spawns 1A). Gravity + tile collide. Pose = anim slot (frame&$F0); the AI clears the tick nibble each frame so slots only change by code. Slot $30 (frame 38, shield): hits clank (deflect_clank, sound $1D, anim_ctrl reset to $20). lunge_check (every non-airborne frame): if the player is to its right (facing right) it leaps: slot 0, yvel 5.52 (05.85), xvel = (|dx|+56)/42. Slot $20: when anim_ctrl==$10 fires type $1A (row $24, 4.0 px/f). anim_ctrl counts down; at 0 a new pose from rng mod 6 (05:$B0DA/$B0DD): odd -> slot $30 shield for $20; 0 or 4 -> slot $10 for $20; 2 -> slot 0 with a 4.80 (04.CC) jump. Landing zeroes xvel and picks a new pose. UNCERTAIN: slot $10 does not decrement anim_ctrl in this code path (only $20 and $30 do); verify the shoot cycle in an emulator.
- **13 Foot Holder** (ai_bobber 05:$B117; spawn row 0xCC: yv 0.0, xv 0.5; anim_ctrl 0x00; spawns 2D). Flying platform (flags $42: contact only, not shootable; damage all 0). xvel 0.5 toward facing. Every $40 ticks a random yvel from {0, +0.375, -0.375} biased: forced down when y < $58, up when y >= $C0. When anim_ctrl reaches 0: anim_ctrl $80, turns around, fires 2 type $2D shots row $D0 (xv 2.0) from x+12 (left-facing) / x-12 (right-facing). register_platform (05:$B1AE) each frame: top = y-8, carries the player by its xvel.
- **14 Crazy Razy (spawn record)** (ai_bomber_convert 05:$B1DA; spawn row 0xB0: yv 0.0, xv 1.125; anim_ctrl 0x00). Converter: becomes legs type 1E (y+4) and spawns the upper body 1D 16 px above, the two linked by record. If it spawns facing right (player already to its right): legs become 29 (anim_ctrl $1F: explode after 31 frames) and the upper body is released at once (see 1D).
- **16 Screw Bomber (ceiling)** (ai_popup_shooter2 05:$B2D6; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Same as type 05 but hanging from the ceiling: rise offset -8 (moves down 8 px), shot y offset +4, odd table indices 9,7,5,3,1: row $60 left, $64 down-left, $68 straight down (yv -3.0), $64 down-right, $60 right.
- **17 Blaster (facing right, delayed)** (ai_interval_turret 05:$AF26; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; spawns 2D). Static wall cannon. anim_ctrl clock: closed (clanks on hit) until $4D; open band fires type $2D every $20 ticks from x+-7, rows $0C (2.17/2.17 up-diagonal), $10 (0.41 up, 3.06), $14 (0.41 down, 3.06), three shots at ctrl 0, $20, $40; closes at $60. Types 22/23 start with anim_ctrl $26 (fire sooner) vs 0 for 0B/17. Facing from spawn flags bit6. frozen_check.
- **1A Enemy bullet (palette 2)** (ai_motion_only 05:$B6C3; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Straight shot; motion only; despawns offscreen.
- **1B Explosion** (ai_explosion 05:$B6C7; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). 4-frame burst (frames 52-55, 4 frames each); despawns when the anim wraps to slot 0. Every enemy death becomes this type.
- **1C Super Cutter launcher** (ai_range_shooter 05:$B6CF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; spawns 11). Invisible (flags $20). If cooldown 0 and |dx| < 80: spawns type $11 with flags |= $14 (gravity + shootable), row $70 (yv 4.8984) and xvel = |dx|/51 (divide_16), facing the player; cooldown $20.
- **1D Crazy Razy upper body** (ai_bomber_bomb 05:$B70F; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 14). Rides on the legs. When released (legs turned to 29 or legs passed by the player): anim_ctrl 9, yvel 4.0 up; after 9 frames becomes type 1F. Killing it kills the legs. Shares the ice-freeze timer with the legs.
- **1E Crazy Razy legs** (ai_bomber_carrier 05:$B756; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 14). Walks toward the player. Every $3F ticks drops type $1A (row $24) from y-12. When the player passes to its right: becomes 29 (explodes after 31 frames) and releases the upper body.
- **1F Crazy Razy head (flying)** (ai_turret_diver 05:$B80A; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 1D). Swooper AI (like Bunby, xv 1.125). At anim_ctrl $32 opens (slot $10); at slot $20 spawns type 20 16 px below at x-+11 (velocity not set by this code: inherits stale slot velocity - UNCERTAIN). Activated by a $FE record (Ice screen 4): plain glide upward at 4.0.
- **20 Crazy Razy shot** (ai_oneshot_hide 05:$B868; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 1F). Moves with motion_tick; hides itself (y=$F8) as soon as its anim_frame becomes nonzero (frame list has 1 slot, rate 9). UNCERTAIN lifetime: by the code it lives only until the renderer first advances its tick.
- **21 Adhering Suzy (horizontal)** (ai_patroller 05:$ACCA; spawn row 0xD0: yv 0.0, xv 2.0; anim_ctrl 0x00). Moves at its spawn row (xvel 2.0) until a tile blocks it (tile collide, no gravity: flags $07). Blocked: anim slot $10 (eye closed), random pause $3F or $7E frames (05:$AD26, rng&1), then slot $30 (eye opening), flips facing and negates yvel; resumes.
- **22 Blaster (facing left)** (ai_interval_turret 05:$AF26; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x26; spawns 2D). Static wall cannon. anim_ctrl clock: closed (clanks on hit) until $4D; open band fires type $2D every $20 ticks from x+-7, rows $0C (2.17/2.17 up-diagonal), $10 (0.41 up, 3.06), $14 (0.41 down, 3.06), three shots at ctrl 0, $20, $40; closes at $60. Types 22/23 start with anim_ctrl $26 (fire sooner) vs 0 for 0B/17. Facing from spawn flags bit6. frozen_check.
- **23 Blaster (facing right)** (ai_interval_turret 05:$AF26; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x26; spawns 2D). Static wall cannon. anim_ctrl clock: closed (clanks on hit) until $4D; open band fires type $2D every $20 ticks from x+-7, rows $0C (2.17/2.17 up-diagonal), $10 (0.41 up, 3.06), $14 (0.41 down, 3.06), three shots at ctrl 0, $20, $40; closes at $60. Types 22/23 start with anim_ctrl $26 (fire sooner) vs 0 for 0B/17. Facing from spawn flags bit6. frozen_check.
- **26 Bombombomb fragment** (ai_falling_breaker 05:$B876; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 0D). Falls with gravity; on landing or hitting a wall becomes explosion $1B (flags 2), sound $12.
- **27 Appearing block** (ai_timed_hazard 05:$B4C2; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 10). Animates frames 0B,10,11,12,13 then holds slot $50; anim_ctrl $70 (112 frames) counts down, then clears its override record (type 0, passable) and despawns. Solid while alive via the override record, not via the sprite.
- **28 Killer Bomb shrapnel** (ai_brief_flash 05:$B898; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 08). Explosion graphic moving outward with its ring velocity; lives 14 ($0E) ticks then hides. Contact damage 3.
- **29 Crazy Razy legs (dying)** (ai_icicle_former 05:$B8A8; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00; parent 1E). anim_ctrl counts down from $1F; at 0 becomes explosion $1B with sound $12 (breaker_explode).
- **2D Enemy bullet (palette 3)** (ai_motion_only 05:$B6C3; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Straight shot; motion only; despawns offscreen.
- **3C Bonus ball (pearl)** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: bonus_pearls $AE += 1 (max 99), sound $1A; tallied at stage clear.
- **3D Weapon energy (small)** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: refill_request $AD = $82 (weapon +2).
- **3E Life energy (small)** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: $AD = $02 (hp +2).
- **3F Weapon energy (large)** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: $AD = $8A (weapon +10).
- **40 Life energy (large)** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: $AD = $0A (hp +10).
- **41 1UP** (ai_timed_pickup 05:$B6AF; spawn row 0x08: yv 0.0, xv 0.0; anim_ctrl 0x00). Placed items: static (no gravity unless flags bit4). Dropped items (flags $13, velocity row $1C = yv 4.0 up) fall with gravity and expire after $F0 ticks (anim_ctrl counter). Collected on player contact (any overlap with the player box), never by shots. Effect: lives += 1 (max 99), sound $32.

### 4.2 Frames (decoded; full sprite lists with tile offsets in the JSON)
- **00** list 06:$A281, 2 slots x 3 frames: slot 0 = frame 0x0C (06:$9622, 6 spr, chr 8A 8B 8C 8D 8E 8F); slot 1 = frame 0x0D (06:$9630, 6 spr, chr 8B 8A 8C 8D 8E 8F)
- **02** list 06:$A287, 2 slots x 5 frames: slot 0 = frame 0x1D (06:$9788, 4 spr, chr 95 95 96 96); slot 1 = frame 0x1F (06:$9794, 5 spr, chr 97 98 9B 9C 9D)
- **03** list 06:$A28A, 2 slots x 5 frames: slot 0 = frame 0x2C (06:$9824, 2 spr, chr CA CB); slot 1 = frame 0x2D (06:$982A, 2 spr, chr CC CF)
- **04** list 06:$A28D, 4 slots x 9 frames: slot 0 = frame 0x20 (06:$97A0, 4 spr, chr 80 80 80 80); slot 1 = frame 0x21 (06:$97AA, 4 spr, chr 81 81 82 82); slot 2 = frame 0x22 (06:$97B4, 4 spr, chr 83 83 84 84); slot 3 = frame 0x21 (06:$97AA, 4 spr, chr 81 81 82 82)
- **05** list 06:$A292, 7 slots x 5 frames: slot 0 = frame 0x14 (06:$96D2, 2 spr, chr CF BC); slot 1 = frame 0x15 (06:$96D8, 4 spr, chr C1 C2 C3 C4); slot 2 = frame 0x16 (06:$96E2, 3 spr, chr BF C0 CE); slot 3 = frame 0x17 (06:$96EA, 3 spr, chr BD BE CE); slot 4 = frame 0x18 (06:$96F2, 3 spr, chr CF BC CE); slot 5 = frame 0x15 (06:$96D8, 4 spr, chr C1 C2 C3 C4); slot 6 = frame 0x14 (06:$96D2, 2 spr, chr CF BC)
- **07** list 06:$A29F, 2 slots x 3 frames: slot 0 = frame 0x2A (06:$9808, 6 spr, chr B9 BB B7 B8 BA BC); slot 1 = frame 0x2B (06:$9816, 6 spr, chr B9 BB BD BE BA BC)
- **08** list 06:$A2A2, 1 slots x 1 frames: slot 0 = frame 0x29 (06:$97FE, 4 spr, chr BB BC BD BE)
- **09** list 06:$A2A4, 2 slots x 5 frames: slot 0 = frame 0x0F (06:$966C, 22 spr, chr 98 99 9A 94 95 96 9D 9E 9F A1 A0 A2 90 91 92 A3 A3 A3 A3 93 97 9B); slot 1 = frame 0x0E (06:$963E, 22 spr, chr A3 9C A3 98 99 9A 9D 9E 9F A1 A0 A2 94 95 96 90 91 92 93 97 9B A3)
- **0A** list 06:$A2A7, 2 slots x 16 frames: slot 0 = frame 0x25 (06:$97CC, 4 spr, chr C0 C1 C2 C3); slot 1 = frame 0x26 (06:$97D6, 6 spr, chr C6 C7 C4 C5 C2 C3)
- **0B** list 06:$A2B0, 7 slots x 7 frames: slot 0 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0); slot 1 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 2 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 3 = frame 0x03 (06:$95A4, 3 spr, chr B9 BA B8); slot 4 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 5 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 6 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0)
- **0D** list 06:$A2BB, 1 slots x 1 frames: slot 0 = frame 0x23 (06:$97BE, 4 spr, chr 8B 8C 8D 8E)
- **10** list 06:$A2C9, 6 slots x 5 frames: slot 0 = frame 0x0B (06:$9614, 6 spr, chr 80 81 82 83 84 84); slot 1 = frame 0x10 (06:$969A, 6 spr, chr 85 86 87 88 89 89); slot 2 = frame 0x11 (06:$96A8, 6 spr, chr 85 86 87 8A 89 89); slot 3 = frame 0x12 (06:$96B6, 6 spr, chr 8C 8D 8E 8F 89 89); slot 4 = frame 0x13 (06:$96C4, 6 spr, chr 8B 86 87 88 89 89); slot 5 = frame 0x10 (06:$969A, 6 spr, chr 85 86 87 88 89 89)
- **11** list 06:$A2D0, 2 slots x 10 frames: slot 0 = frame 0x4D (06:$9A1C, 4 spr, chr AB AC AD AE); slot 1 = frame 0x4C (06:$9A0A, 8 spr, chr A5 A6 A5 A6 A3 A4 A3 A4)
- **12** list 06:$A2D3, 4 slots x 7 frames: slot 0 = frame 0x3B (06:$98D4, 11 spr, chr A2 A3 A4 A6 A7 A8 A9 AA AB AC A5); slot 1 = frame 0x39 (06:$98AC, 9 spr, chr 90 91 92 93 94 95 96 97 98); slot 2 = frame 0x3A (06:$98C0, 9 spr, chr 99 9A 9B 9C 9D 9E 9F A0 A1); slot 3 = frame 0x38 (06:$9894, 11 spr, chr 80 81 82 83 84 85 87 AD AE AF 86)
- **13** list 06:$A2D8, 12 slots x 5 frames: slot 0 = frame 0x60 (06:$9AB0, 9 spr, chr A8 9E 9F A0 A4 A5 A6 A7 A9); slot 1 = frame 0x61 (06:$9AC4, 9 spr, chr A8 A1 A2 A3 A4 A5 A6 A7 A9); slot 2 = frame 0x60 (06:$9AB0, 9 spr, chr A8 9E 9F A0 A4 A5 A6 A7 A9); slot 3 = frame 0x61 (06:$9AC4, 9 spr, chr A8 A1 A2 A3 A4 A5 A6 A7 A9); slot 4 = frame 0x60 (06:$9AB0, 9 spr, chr A8 9E 9F A0 A4 A5 A6 A7 A9); slot 5 = frame 0x61 (06:$9AC4, 9 spr, chr A8 A1 A2 A3 A4 A5 A6 A7 A9); slot 6 = frame 0x62 (06:$9AD8, 9 spr, chr 9C 9E 9F A0 A4 A5 A6 9B 9D); slot 7 = frame 0x63 (06:$9AEC, 9 spr, chr 9C A1 A2 A3 A4 A5 A6 9B 9D); slot 8 = frame 0x62 (06:$9AD8, 9 spr, chr 9C 9E 9F A0 A4 A5 A6 9B 9D); slot 9 = frame 0x63 (06:$9AEC, 9 spr, chr 9C A1 A2 A3 A4 A5 A6 9B 9D); slot 10 = frame 0x62 (06:$9AD8, 9 spr, chr 9C 9E 9F A0 A4 A5 A6 9B 9D); slot 11 = frame 0x63 (06:$9AEC, 9 spr, chr 9C A1 A2 A3 A4 A5 A6 9B 9D)
- **14** list 06:$A2E5, 1 slots x 1 frames: slot 0 = frame 0x5D (06:$9A86, 14 spr, chr 82 83 84 86 87 88 8A 8B 8C 85 89 8D 80 81)
- **16** list 06:$A2EC, 7 slots x 5 frames: slot 0 = frame 0x56 (06:$9A56, 2 spr, chr BC CF); slot 1 = frame 0x57 (06:$9A5C, 4 spr, chr C4 C3 C2 C1); slot 2 = frame 0x58 (06:$9A66, 3 spr, chr C0 BF CE); slot 3 = frame 0x59 (06:$9A6E, 3 spr, chr BE BD CE); slot 4 = frame 0x5A (06:$9A76, 3 spr, chr BC CF CE); slot 5 = frame 0x57 (06:$9A5C, 4 spr, chr C4 C3 C2 C1); slot 6 = frame 0x56 (06:$9A56, 2 spr, chr BC CF)
- **17** list 06:$A2B0, 7 slots x 7 frames: slot 0 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0); slot 1 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 2 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 3 = frame 0x03 (06:$95A4, 3 spr, chr B9 BA B8); slot 4 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 5 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 6 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0)
- **1A** list 06:$A2F4, 1 slots x 1 frames: slot 0 = frame 0x51 (06:$9A30, 1 spr, chr 6A)
- **1B** list 06:$A2F6, 4 slots x 3 frames: slot 0 = frame 0x52 (06:$9A34, 1 spr, chr D6); slot 1 = frame 0x53 (06:$9A38, 4 spr, chr D7 D7 D7 D7); slot 2 = frame 0x54 (06:$9A42, 4 spr, chr D8 D8 D8 D8); slot 3 = frame 0x55 (06:$9A4C, 4 spr, chr D9 D9 D9 D9)
- **1C** list 06:$A2FB, 1 slots x 1 frames: slot 0 = frame 0x50 (06:$9A26, 4 spr, chr 8D 8E 8E 8D)
- **1D** list 06:$A2FD, 4 slots x 7 frames: slot 0 = frame 0x3C (06:$98EC, 8 spr, chr 80 81 83 84 82 85 86 89); slot 1 = frame 0x3D (06:$98FE, 10 spr, chr 8F 90 93 94 92 95 96 99 8E 91); slot 2 = frame 0x3C (06:$98EC, 8 spr, chr 80 81 83 84 82 85 86 89); slot 3 = frame 0x3D (06:$98FE, 10 spr, chr 8F 90 93 94 92 95 96 99 8E 91)
- **1E** list 06:$A302, 4 slots x 7 frames: slot 0 = frame 0x41 (06:$994C, 6 spr, chr 87 88 8B 8C 8A 8D); slot 1 = frame 0x42 (06:$995A, 4 spr, chr 97 98 9A 9B); slot 2 = frame 0x43 (06:$9964, 4 spr, chr 9C 9D 9E 9F); slot 3 = frame 0x42 (06:$995A, 4 spr, chr 97 98 9A 9B)
- **1F** list 06:$A307, 3 slots x 16 frames: slot 0 = frame 0x3E (06:$9914, 8 spr, chr 80 81 A0 A1 82 85 86 89); slot 1 = frame 0x3F (06:$9926, 9 spr, chr A6 81 A0 A1 A7 85 A8 89 A5); slot 2 = frame 0x40 (06:$993A, 8 spr, chr 80 81 A0 A1 A2 85 A3 89)
- **20** list 06:$A30B, 1 slots x 9 frames: slot 0 = frame 0x5E (06:$9AA4, 1 spr, chr A4)
- **21** list 06:$A28D, 4 slots x 9 frames: slot 0 = frame 0x20 (06:$97A0, 4 spr, chr 80 80 80 80); slot 1 = frame 0x21 (06:$97AA, 4 spr, chr 81 81 82 82); slot 2 = frame 0x22 (06:$97B4, 4 spr, chr 83 83 84 84); slot 3 = frame 0x21 (06:$97AA, 4 spr, chr 81 81 82 82)
- **22** list 06:$A2B0, 7 slots x 7 frames: slot 0 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0); slot 1 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 2 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 3 = frame 0x03 (06:$95A4, 3 spr, chr B9 BA B8); slot 4 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 5 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 6 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0)
- **23** list 06:$A2B0, 7 slots x 7 frames: slot 0 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0); slot 1 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 2 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 3 = frame 0x03 (06:$95A4, 3 spr, chr B9 BA B8); slot 4 = frame 0x02 (06:$959C, 3 spr, chr B6 B7 B5); slot 5 = frame 0x01 (06:$9596, 2 spr, chr B3 B4); slot 6 = frame 0x00 (06:$958E, 3 spr, chr B1 B2 B0)
- **26** list 06:$A30D, 1 slots x 4 frames: slot 0 = frame 0x24 (06:$97C8, 1 spr, chr 8A)
- **27** list 06:$A2C9, 6 slots x 5 frames: slot 0 = frame 0x0B (06:$9614, 6 spr, chr 80 81 82 83 84 84); slot 1 = frame 0x10 (06:$969A, 6 spr, chr 85 86 87 88 89 89); slot 2 = frame 0x11 (06:$96A8, 6 spr, chr 85 86 87 8A 89 89); slot 3 = frame 0x12 (06:$96B6, 6 spr, chr 8C 8D 8E 8F 89 89); slot 4 = frame 0x13 (06:$96C4, 6 spr, chr 8B 86 87 88 89 89); slot 5 = frame 0x10 (06:$969A, 6 spr, chr 85 86 87 88 89 89)
- **28** list 06:$A2F6, 4 slots x 3 frames: slot 0 = frame 0x52 (06:$9A34, 1 spr, chr D6); slot 1 = frame 0x53 (06:$9A38, 4 spr, chr D7 D7 D7 D7); slot 2 = frame 0x54 (06:$9A42, 4 spr, chr D8 D8 D8 D8); slot 3 = frame 0x55 (06:$9A4C, 4 spr, chr D9 D9 D9 D9)
- **29** list 06:$A302, 4 slots x 7 frames: slot 0 = frame 0x41 (06:$994C, 6 spr, chr 87 88 8B 8C 8A 8D); slot 1 = frame 0x42 (06:$995A, 4 spr, chr 97 98 9A 9B); slot 2 = frame 0x43 (06:$9964, 4 spr, chr 9C 9D 9E 9F); slot 3 = frame 0x42 (06:$995A, 4 spr, chr 97 98 9A 9B)
- **2D** list 06:$A319, 1 slots x 1 frames: slot 0 = frame 0x0A (06:$9610, 1 spr, chr 6A)
- **3C** list 06:$A34A, 1 slots x 1 frames: slot 0 = frame 0x7E (06:$9CB8, 1 spr, chr D3)
- **3D** list 06:$A34C, 1 slots x 1 frames: slot 0 = frame 0x7F (06:$9CBC, 2 spr, chr D2 D2)
- **3E** list 06:$A34E, 1 slots x 1 frames: slot 0 = frame 0x80 (06:$9CC2, 4 spr, chr 67 67 67 67)
- **3F** list 06:$A350, 2 slots x 9 frames: slot 0 = frame 0x81 (06:$9CCC, 4 spr, chr 68 68 68 68); slot 1 = frame 0x82 (06:$9CD6, 4 spr, chr 6B 6B 6B 6B)
- **40** list 06:$A353, 2 slots x 9 frames: slot 0 = frame 0x83 (06:$9CE0, 4 spr, chr 65 65 65 65); slot 1 = frame 0x84 (06:$9CEA, 4 spr, chr 66 66 66 66)
- **41** list 06:$A356, 1 slots x 1 frames: slot 0 = frame 0x85 (06:$9CF4, 4 spr, chr D0 D0 D1 D1)

### 4.3 Sounds used
$1B shot hit, $1D clank, $12 burst (Killer Bomb, fragments, Razy legs), $29 Big Eye landing, $2C appearing block,
$15 bullet spawn (spawn_entity_of_type for types $1A/$2D), $1A item pickup, $32 1UP, $24 boss door, $22 pause.

### 4.4 MM2 / MM6 equivalents
No stage 0-2 enemy has the same code in MM2: MM2's Sniper Joe (mod: `src/mm6_enemies_heat.c`) shields then fires 3,
MM1's hops and fires one; Telly (MM2) is not Bunby Heli. Reusable patterns: bullets $1A/$2D = the mod's straight shot,
$1B = death explosion, items = MM2 item objects (no bonus ball in MM2/MM6: add one), Blaster ~ MM6 wall turret,
Kamadoma/Big Eye ~ flea jumper (MM2 Kerog/Kaminari-goro do not match exactly), Foot Holder ~ moving platform with
shots. All AIs are short; write them fresh from section 4.1.

## 5. Uncertain / not found
- Class 4/5 effects in Ice: $96 and $94 are written by the probes but no reader was found in the disassembly; I map
  class 4 -> ice floor and class 5 -> air. Verify the slippery physics against the player code (R4/F).
- Sniper Joe pose $10 does not decrement its clock in the code path read (only $20/$30 do): check its shoot cycle in an
  emulator.
- Crazy Razy shot type $20: spawn velocity not set by the code (stale), and it hides when its anim tick first
  advances; lifetime unclear.
- Activated Pepes (screens 8, 16, 22 of Ice) and Mambu (Bomb 17) just die without respawning; activated Razy heads
  glide up at 4.0. Exact flag-bit3 checks in the Pepe/Mambu respawn path were taken from the code summary, not re-read.
- Override x2/y2 = 0 is read as "to the screen edge".
