# MM1 weapons, Magnet Beam, items and stage clear

Source: `Mega Man (USA).nes` (CRC32 5DED683E, SHA-1 2f883815...; UNROM, 8 x 16 KB PRG, CHR-RAM), read directly;
the plasticsmoke disassembly (`mm1-plasticsmoke/src`) and lsmmega gave names, several of which are corrected
below. Machine-readable data: `mm1_weapons.json` (same keys as `mm2`/`mm5` weapon JSON where they apply,
consumed shape of `weapons/gen_weapon_data.py`; generator kept in the R4 scratch dir as
`gen_mm1_weapons_json.py`). Not checked in an emulator.

**Stage order** (`current_stage` $31, = boss mode for the damage table): 0 Cut, 1 Ice, 2 Bomb, 3 Fire, 4 Elec,
5 Guts; 6-9 Wily 1-4 (boss modes 6-10 are the Wily bosses).

**Mod weapon numbers** (MM1_FRAMEWORK.md section 1): mod weapon = `{-, 43, 45, 46, 47, 48, 44, 49}[MM1 id]`.
The JSON gives both (`mod_weapon`, `mm1_id`) and a top-level `mod_weapon_map`.

| mod | MM1 id (`$5F`) | weapon | from | energy | owned bit (`$5D`) |
|---|---|---|---|---|---|
| - | 0 | Mega Buster (P) | - | - | - |
| 43 | 1 | Rolling Cutter (C) | Cut Man, stage 0 | `$6B` | `$20` |
| 45 | 2 | Ice Slasher (I) | Ice Man, stage 1 | `$6C` | `$10` |
| 46 | 3 | Hyper Bomb (B) | Bomb Man, stage 2 | `$6D` | `$02` |
| 47 | 4 | Fire Storm (F) | Fire Man, stage 3 | `$6E` | `$40` |
| 48 | 5 | Thunder Beam (E) | Elec Man, stage 4 | `$6F` | `$04` |
| 44 | 6 | Super Arm (G) | Guts Man, stage 5 | `$70` | `$08` |
| 49 | 7 | Magnet Beam (M) | item in Elec Man's stage | `$71` | `$80` |

**Engine rules** (coordinates, terrain probes, entity pass, death, RNG) are R1's; this file repeats what the
weapons need.

## 0. Conventions

- **Addresses** `bank:$addr` with **16 KB banks** ($8000-$BFFF); `F:` = fixed bank 7 ($C000-$FFFF). The weapon
  code is in bank 05; the menu in bank 06.
- **File offsets include the 16-byte header**: bank n `0x10 + n*0x4000 + (addr - $8000)`;
  fixed `0x1C010 + (addr - $C000)`. CHR-RAM: tile files are PRG offsets of the 16-byte tile.
- **Speeds** `whole.sub` hex px/frame. **y positive = UP** (`y -= y_vel`, like MM2-MM5; MM6 is + = down).
  x speed is a magnitude along the facing (flags bit 6 = right).
- **MM2 comparison**: every routine gives the MM2 counterpart (`MM2_WEAPONS.md` names/addresses, bank0E/fixed).
  "same idea" = same design, different code. Nothing in the MM1 weapon code is byte-shared with MM2 or MM6;
  only the **sound driver** is (MM1_MUSIC.md).

## 1. Engine overview

### 1.1 RAM

| RAM | meaning | MM2 |
|---|---|---|
| `$5F` | current weapon 0-7 | `$A9` 0-11 |
| `$5D` | weapons owned, one bit per weapon (table above) | `$9A`/`$9B` = beaten bosses |
| `$6A` / `$6B-$71` | player HP / weapon 1-7 energy, 0-28 | `$06C0` / `$9C-$A6` |
| `$9F-$A5` | per-weapon cost counters (shots per cost step; all 1, so unused in practice) | `$AC` shared |
| `$60` | shot state: bit 7 = a shot is out, bit 6 = serviced this frame, low bits = weapon; `$C7` = Magnet Beam out | none (slot scan) |
| `$61` | weapon timer (Cutter phase, Bomb fuse, Fire shield, Thunder scatter) | per entity |
| `$62` | Hyper Bomb bounces left | |
| `$63/$64`, `$65/$66` | Cutter return kick (2.80) / return speed | |
| `$52` | Super Arm: override record of the liftable block in front (`$FF` none) | |
| `$56` | boss invulnerability timer | `boss_hit_flash` |
| `$AD` | refill request (bit 7 = weapon, low = units) | `weapon_refill_*` |
| `$AE` | bonus pearls collected (max 99) | none |

Entities: 32 slots, stride $20 (field base + slot): `$0400` anim, `$0420` flags, `$0440` anim frame (high
nibble = frame, low = tick), `$0460/$0480/$04A0` x screen/px/sub, `$04C0/$04E0` x vel px/sub, `$0600/$0620`
y px/sub, `$0640` anim ctrl (high nibble = variant added to the anim id, low = countdown), `$0660/$0680` y vel
sub/px, `$06A0` timer, `$06C0` hp, `$06E0` AI type. Slot 0 player, 1 boss, 2-15 shots and items, $10-$1F
enemies. Flags: bit 0 tile collision, bit 2 **shot pierces** (on enemies: can be hit), bit 4 gravity, bit 5 no
collision, bit 6 facing right. Gravity: `y_vel -= 00.40` per frame, terminal F4.00 (MM2: `$00.41`).

### 1.2 Firing, dispatch, cost (bank 05)

Main loop order: player update (fires on a **new** B press, on the ground, in the air and on ladders) →
`shot_flight_service` 05:$A35C → boss → `player_contact_service` 05:$A18B → `shot_collision_service` 05:$A261
→ entity pass 05:$98EA (from slot 2) → spawner → render → `dec_entity_timers` F:$D46A.

| table | addr (file) | entries (id 0-7) |
|---|---|---|
| fire | 05:$A737 (0x16747) | A747 P, A76D C, A784 I, A7A1 B, A7CD F, A7FA E, A827 G, A893 M |
| flight | 05:$A383 (0x16393) | A709 P, A393 C, A709 I, A465 B, A4C7 F, A512 E, A5C1 G, A620 M |
| collision | 05:$A288 (0x16298) | A298 P, A2AB C, A2B1 I, A2C7 B, A2D4 F, A2DA E, A318 G, A35A M |

- `$A709` = `shots_gone_check` (clears `$60` when the shot slots are empty). `single_shot_gate` 05:$A7AF
  refuses a weapon shot while `$60` bit 7 is set (one weapon shot at a time; the Buster has its own 3-slot test).
- Firing needs energy ≠ 0 (05:$A71E). No y-screen test.
- **Cost** `consume_weapon_energy` 05:$A8C0: units 05:$A8DF[id-1] = **C 1, I 1, B 2, F 1, E 1, G 2, M 2**; shots per
  step 05:$A8D8 all 1 (counters `$9F-$A5`). Plain subtraction, no clamp; with energy starting even, cost-2
  weapons stay even, so it cannot underflow from 1. Super Arm pays when **throwing**, not lifting.
- Spawn `spawn_player_shot` 05:$A913 from 9-byte records 05:$A999 (`anim, start frame, flags, y vel sub, px,
  x vel sub, px, dy, dx`; dx toward the facing). 16 records, listed per weapon below.
- Pose `firing_pose` 05:$A8E6: anim ctrl `$1F` (shoot variant, ~16 frames); Cutter: throw state 4.
- MM2: `player_check_fire_weapon` bank0E $879B (fires every frame B is held, handlers test new press),
  `fire_weapon_dispatch` $DA51, `weapon_spawn_projectile` $D3E0 with 18-entry column tables. Same idea,
  different format; MM2 clamps cost at 0.
- **Menu blocked while `$60` ≠ 0** (MM2: blocked while any slot 2-15 is active, $C575).
- Energy: refilled to full **only at stage entry** (05:$905A). Respawn resets `$5F` to 0 but keeps energy
  (MM2: full refill at stage start too, `game_init_refill`).

### 1.3 Hitting enemies and bosses

- Hit test `shot_vs_enemy` F:$C8B2 / overlap F:$C9C2: **AABB of half-extents by anim**: shot half-width
  F:$FAB5[anim], half-height F:$FB83[anim], against the target's. (The plasticsmoke comment "height*3" is wrong;
  it is plain top/bottom.) MM2: range table by shot row x enemy class ($D4E4/$D584).
- **Enemies**: the scan puts a pending-damage flag (bit 7) on the enemy on alternate (parity) slots; the
  enemy's `motion_tick` 05:$BE49 → `apply_weapon_damage` 05:$BEC2 does `hp -= table[ai_type]`, once per
  continuous overlap (`$0580,X` guard), sound `$1B`. Death 05:$BEE9 (explosion, drop roll).
  Tables: pointers 05:$BF44 → F:$FC51 P, $FC8C C, $FCC7 I, $FD02 B, $FD3D F, $FD78 E, $FDB3 G (59 entries each,
  ai_type $00-$3A, in the JSON `enemies[].damage`). The Magnet Beam has no table (its pointer slot runs into
  code); it never collides. **Default enemy hp 20; the Buster does 20 to most types.** **The Ice Slasher's
  table is all zeros**: it only freezes.
  MM2: `check_weapon_collision` $E5EC, per-type tables $E998..$ECE4 (doubled on Normal). MM1 has no difficulty.
- **Damage 0** = no effect and the shot is still consumed unless it pierces. There is **no generic clank**:
  `deflect_clank` (sound `$1D`) is called only by specific AIs (plasticsmoke bank05.asm `guarded_hit_clank` in
  `ai_interval_turret` and the closed pose of `ai_hop_shooter`). MM2: generic deflect on 0 or shield bit, sound $2D.
- **Piercing** is explicit: shot flags bit 2 → not consumed (Cutter, Ice, Fire wave, Thunder, Super Arm
  quarters). MM2: "enemy dies → shot passes", otherwise deleted.
- **Bosses**: damage F:$FDEE[mode*8 + weapon] subtracted directly, then iframes `$56` = F:$C994[mode]
  (63, 30, 30, 30, 63, 30, 9, 63, 30, 9, 9). MM2: per-weapon tables by boss id, bank0B $A942.

| mode | P | C | I | B | F | E | G | M |
|---|---|---|---|---|---|---|---|---|
| 0 Cut | 3 | 1 | 0 | 2 | 3 | 1 | **14** | 0 |
| 1 Ice | 1 | 2 | 0 | 4 | 1 | **10** | 0 | 0 |
| 2 Bomb | 2 | 2 | 0 | 1 | **4** | 2 | 0 | 0 |
| 3 Fire | 2 | 2 | **4** | 1 | 1 | 1 | 0 | 0 |
| 4 Elec | 1 | **10** | 0 | 2 | 1 | 1 | 4 | 0 |
| 5 Guts | 2 | 1 | 0 | **10** | 2 | 1 | 1 | 0 |
| 6-10 | (Wily bosses, in the JSON) |

  Weaknesses (R3 to confirm for the weak chart): Cut ← Arm, Ice ← Thunder, Bomb ← Fire, Fire ← Ice,
  Elec ← Cutter, Guts ← Bomb.

### 1.4 Reaction table (why a shot dies)

Bank 05 $99BB, keyed by anim: reason 0 = one-shot anim wrapped, 1 = left the camera screen, 3 = side wall
(`$2A`), 4 = floor/ceiling or vertical screen exit (`$2B` = 1/$FF), 5 = hit. The disassembly's "bubbles $5D" is
the **Hyper Bomb** (`react_bubble`), and "floaters $6C" is the **thrown Super Arm block** (slot 5).

### 1.5 Sprites, CHR page, palettes, menu

- Every Robot Master stage loads sprite pages b0:$9000 x 8 → PPU $0000-$07FF, b2:$B800 → $0D00, b0:$B600 → $0E00,
  b2:$9700 → $0F00; $0800-$0CFF are streamed per area.
- **Weapon page**: closing the menu (6:$B2D9-$B2F9) copies the 16 tiles $E0-$EF of bank 2 page
  6:$B39F[weapon] = `91 91 91 92 90 94 95 91` (page high byte in bank 2, e.g. `$91` = b2:$9100) to PPU $0E00, one tile per frame. The Super Arm page
  comes from 6:$B2E1/$B2EC[stage] instead (block art of the current stage: Cut stage b1:$9600, Elec stage b1:$B600,
  stage 6 b3:$9E00, others as in the table). MM2: 16 tiles $90-$9F
  per weapon streamed at menu select (bank0D $92B6). Same idea.
- **Tiles per weapon**: Buster `$69` (1); Cutter `$EC-$EF` (4); Ice `$E0-$E7` (8); Bomb `$EA-$EC` + `$D6-$D9` (7);
  Fire wave `$E0,$E1,$E4,$E5,$E8,$E9` + shield `$EC-$EE` (9); **Thunder `$E0-$EF` (16)**; **Super Arm block 16 +
  quarter `$FF` (17; the Guts stage uses `$C0-$CF`)**; Magnet `$E8` (1). Thunder and Super Arm exceed MM6's 15-tile
  weapon window: they need two cells or trimmed art.
- **Suit colours** F:$D485 (light, dark): P 2C 11, C 30 00, I 30 12, B 30 19, F 28 16, E 38 00, G 30 17, M 2C 11.
- **Palette order differs**: MM1 sprite palette 0 = `0F light dark 0F`, palette 1 = `0F 20 38 0F`. MM2/MM6 use
  `0F 0F light dark`. **MM1 sprite pixel values 1/2/3 must be remapped to 2/3/1** when converting tiles for MM6
  (applies to Mega Man and every weapon tile). The JSON gives colours already in MM2/MM6 order
  (`megaman_palette_sprite0_colors_1_3`) and MM1's raw order (`mm1_sprite_palette0`).
- **Menu** (6:$B0CB): rows top-down **B E G I C F M**, then P. Letter tiles `$E0-$E7` loaded from b2:$AC00 while
  open. Row ↔ weapon 6:$B51F / $B50D, owned bit by row 6:$B515. JSON `menu_label` (8 chars): M.BUSTER, R.CUTTER,
  I.SLASHR, H.BOMB, F.STORM, T.BEAM, S.ARM, M.BEAM.

## 2. Mega Buster (id 0)

Fire 05:$A747: first free of slots 2-4 (max 3), record 4: anim `$1A`, flags 0, x 4.00, dx 16; sound `$14`; pose
`$1F`. No terrain collision, consumed by a hit, despawns off screen. Hit box half 4x4. **No charge**, no slide in
MM1. MM2: `fire_weapon_buster` $DA6C, same speed and max 3.

## 3. Robot Master weapons

### 3.1 Rolling Cutter (mod 43, id 1, Cut Man)

Fire 05:$A76D, flight 05:$A393, collision 05:$A2AB; record 14: anim `$5B`, flags `$04` (pierces), y 2.00 up,
x 2.00, dy -4, dx 12; slot 5, one at a time; sound `$25`; cost 1.
- Outbound 42 frames (`$61` → `$2A`): y vel -= 00.1A per frame.
- Then it **homes on the player**: speed 2.80 rising 0.08 per frame, aimed with `proportional_velocity`
  F:$F8C6; the kick `$63/$64` (2.80) decays 0.20 per frame and is subtracted from y vel during the return.
- Caught within 12 px on both axes. No terrain collision; lost if it leaves the screen. Hit box half 8x8.
- Pose: standing = player state 4 (anim `$6E`, ~18 frames); air/ladder anim `$6F` while `$61` < 15.
- Quirk (05:$A1E5 area, R3's area): touching anims `$4C-$53` with weapon 1 selected → `scatter_pickups` and 10
  damage (lsmmega `_recoil_elecman_thunder_beam`). Uncertain.
- MM2 analogue: Quick Boomerang (`fire_weapon_quick` $DB3B) returns on a fixed arc; MM1's homing return is new.

### 3.2 Ice Slasher (mod 45, id 2, Ice Man)

Fire 05:$A784, flight `$A709` (plain), collision **05:$A2B1**; record 5: anim `$5C`, flags `$04`, x 4.00, dx 16;
slot 5; sound `$2A`; cost 1. Pierces, passes walls.
- **Freeze**: on any hit (when `seq_step` = 0) the target's `$06A0` timer = `$FF` (255 frames). Motion is skipped
  while it runs and the renderer freezes the anim. Only 4 AIs skip their whole logic via `frozen_check` (shield
  shooter, rise volley, interval turret, popup shooter 2); the **flame column (type `$0F`) becomes solid ground**.
  Damage table all zeros; bosses: Fire Man 4, others 0.
- MM2: none (closest: Time Stopper freezes everything, `fire_weapon_time_stopper` $DC31).

### 3.3 Hyper Bomb (mod 46, id 3, Bomb Man)

Fire 05:$A7A1, flight 05:$A465, collision 05:$A2C7; record 13: anim `$5D`, flags `$11` (tiles + gravity), y 3.00
up, x 1.80, dy -4, dx 12; slot 5; **no throw sound**; cost 2.
- 3 bounces (`$62`): landing sets y vel 3.03, 2.02, 1.01, then 0, and halves x vel. Side wall stops x. Off screen = gone.
- **Burst** at `$61` = `$92` (146 frames): 12 flames anim `$5F` from `spread_shot_spawn` F:$F841 into slots 2-13,
  sound `$12`. Flame rows (F:$F88A-$F8BA, JSON `bomb_burst_rows`): 2.0 orthogonal, 1.375 diagonal, 0.75 (row 11
  0.875). Flames do **not** pierce. Hit window `$61` = $92-$9F; cleanup at `$A0`.
- MM2 analogue: Crash Bomber explosion (`fire_weapon_crash` $DB7A, explosion type $2F scatter).

### 3.4 Fire Storm (mod 47, id 4, Fire Man)

Fire 05:$A7CD, flight 05:$A4C7, collision 05:$A2D4 (slots 5-6); sound `$2E`; cost 1.
- Wave: record 0, anim `$60`, flags `$04`, x 4.00, dx 16, slot 5.
- Shield: record 1, anim `$61`, slot 6: orbits the player in 8 steps, one per 8 frames, radius 20 (offsets
  05:$A4FA / $A502 / $A50A), for 32 frames; then `$60` = 0 while the wave may still fly.
- MM2 analogue: Leaf Shield orbit (`fire_weapon_leaf` $DAE6; port `mm6_wpn_wood.c`).

### 3.5 Thunder Beam (mod 48, id 5, Elec Man)

Fire 05:$A7FA (needs `$60` = 0), flight 05:$A512, collision 05:$A2DA; sound `$1E`; cost 1. Seven pieces, slots 5-11:
- Records 6-A: anims `$62-$66`, flags `$04`, x 1.50, dy -4/8/-4/-20/-20, dx 16/20/24/32/40, start frames
  `$40/$30/$20/$10/$01`. Each jumps forward when its anim wraps (rate 1, 5 frames = every 10 frames) by tables
  05:$A5A9 dx / $A5B1 dy / $A5B9 next anim: $62→$67 (+28,-4), $63→$68 (+32,-24), $64→$69 (+32,0), $65→$63
  (+28,+28), $66→$64 (+24,+16), $67→$65 (+28,-12), $68→$66 (+28,-4), $69→$67 (+28,-4).
- Records B/C: vertical beams anim `$6A` up / `$6B` down, 6.00, dy ∓16.
- Hitting an enemy with anim `$3F-$47` or AI `$11/$1C` → `scatter_pickups_alt`: slots 5-9 get scatter velocities
  F:$C824/$C829/$C82E (rows 04.54/2.80, 02.80/4.50, 00.00/5.00, **BD.80**/4.50, FB.AC/2.80; row 3's y is
  suspicious) and `$61` = `$FE`.
- **Guts blocks**: a piece over a liftable-block override (class `$82`) → `guts_block_pickup` F:$F78F: the block
  breaks into 4 piercing quarters in slots 5-8, sound `$17`, `$61` = `$FF`, collision then checks slots 5-7.
- MM2: none (three-way shot like this does not exist in MM2).

### 3.6 Super Arm (mod 44, id 6, Guts Man)

Fire 05:$A827, flight 05:$A5C1, collision 05:$A318.
- **Detect** F:$F6FD: weapon 6 and `$60` = 0; probe x+8 (right) or x-9 (left) at the player's y for an override
  record of class `$82` (cached in `$52`). A blinking block sprite (frame_counter bit 2) shows it: slot 5, anim
  `$6C`, at record x+16, y+15.
- **B lifts**: record → type 4, metatile redrawn, held block = record 2 (flags `$24`) at player y-26, carrying
  pose ctrl `$2F`. **No cost.**
- **B again throws**: record 3, anim `$6C`, flags `$15` (tiles, pierces, gravity), y 3.00 up, x 3.A0; cost 2.
- It shatters into 4 quarters (offsets F:$F826/$F82A/$F82E/$F832; anim F:$F836[stage] = `$6D`, `$56` on stage 5) on a
  wall or floor (`react_floater`), or on an enemy hit with a matching anim (05:$A888[stage]: `$6C`, `$32` on stage
  5; stages 1-3 = 0). Quarters pierce.
- Blocks exist only where the stage's override records place them (Guts, Cut, Wily stages). Porting to MM6
  stages needs a "liftable block" marker in the converted stage data (R1/R2).
- MM2: none. Damage: Cut Man 14.

### 3.7 Magnet Beam (mod 49, id 7, item)

Fire 05:$A893, flight 05:$A620, collision 05:$A35A (none). Obtained as item `$42` (section 5.1).
- Free segment among slots 5-9 (record 15, anim `$5E`), timer `$9C` (156 frames, counting after release); sound
  `$13`; cost 2. Up to 5 beams.
- While B is held the length grows +1 per frame to `$41`; centre = player x ± (2·len + 16, +8 if len divisible by
  8), y = player y. Stops at a solid tile (`segment_edge_tile` F:$F6BC).
- Drawn by one 16x8 sprite (tile `$E8` twice) walking the span in 16 px steps, so it flickers.
- **Platform**: 05:$9634 runs while `$60` = `$C7`: half-width 2·(len & $7C) + 16, top = beam y; the player
  lands at y = beam y - 16.
- MM2 analogue: Item-1/2/3 platforms (port `mm6_wpn_items.c`).

## 4. Pause trick (quirk; note only)

`$56` boss iframes are decremented in `draw_entity` (render). `render_only_frame` keeps rendering while the game
is paused, so the boss's invulnerability runs out while a piercing shot stays frozen inside it; unpausing hits
again. Do not reproduce.

## 5. Items, score and stage clear

### 5.1 Items (pickup dispatch F:$C833)

| type | item | effect |
|---|---|---|
| `$3C` | bonus pearl (ball) | `$AE` +1 (max 99); +1000 points each at the tally |
| `$3D` / `$3F` | weapon energy small / big | +2 / +10, **current weapon only**; discarded with the Buster |
| `$3E` / `$40` | life energy small / big | +2 / +10 |
| `$41` | 1UP | lives +1 (max 99), sound `$32` |
| `$42` | **Magnet Beam** | `$5D` \|= `$80`, `$71` = 28, sound `$1A` |
| `$43` | invisible teleporter trigger (Wily 4; `$26` = 1, `$B0` = 1) | |
| `$44` | boss orb | → `stage_clear_tally` |
| `$45` | **Yashichi**: HP and all 7 energies = 28 | Wily 4 only (stage 9, screen `$1C`, x `$B8`) |

- DATA_REFERENCE labels `$43` as the Yashichi and `$45` as unused: wrong (corrected from the dispatch).
- Refill 05:$9453: 1 unit per 4 frames, sound `$18` every 8 frames, world paused. MM2: 1 per 8 frames.
- Drops: rng mod 100 against 05:$BF3E (99, 97, 95, 80, 65, 12): 0-11 none, 12-64 pearl, 65-79 weapon small, 80-94
  life small, 95-96 weapon big, 97-98 life big, 99 1UP. Dropped items flags `$13`, live 240 frames; placed items
  do not expire. MM2: own drop table, no pearls.
- **No E-tanks** in MM1. **Score**: kills give points F:$FE4E[ai_type]; the tally adds 1000 per clear-point tick
  and 1000 per pearl (`tally_digit_inc`). The MM6 port has no score; pearls could map to bolts/screws (decision for F).
- Magnet Beam item: stage 4, object record 30 at 6:$A7CC: screen `$0C`, x `$D0`, y `$78`; tiles `$AE/$AF` from
  page `$0A00` = b2:$A500 (JSON `items.magnet_beam_record`).

### 5.2 Stage clear (no weapon-get screen)

Boss orb → `stage_clear_tally` F:$C05A: `$FE` then `$04` victory jingle (track `$00` in mode `$0A`), counts clear
points and pearls, ORs the stage bit F:$C148[stage] into `$5D` (Cut `$20`, Ice `$10`, Bomb `$02`, Fire `$40`,
Elec `$04`, Guts `$08`), returns to stage select. **MM1 has no weapon-get screen**: the mod's own weapon-get
screen should be used with the 8-letter names above. MM2: weapon-get screen bank0D.

## 6. Sounds used by weapons

`$14` buster, `$25` cutter, `$2A` ice, `$2E` fire, `$1E` thunder, `$13` magnet, `$12` bomb burst, `$17` block lift /
break, `$1B` enemy hit, `$1D` clank, `$1A` item get, `$18` refill tick, `$32` 1UP, `$22` pause, `$1F` menu cursor,
`$21` tally tick. Driver: MM1_MUSIC.md (same family as MM2's).

## 7. Porting notes

- Nearest port modules: `mm6_wpn_items.c` (platforms → Magnet Beam), `mm6_wpn_wood.c` (Leaf Shield orbit →
  Fire Storm shield); Crash Bomber explosion code → Hyper Bomb burst; framework `mm6_weapons_ai.h`.
- **Damage keys**: enemy damage is per **MM1 ai_type `$00-$3A`** (JSON `enemies[]`). R2/R3 must give the MM6-side
  object a way back to its MM1 ai_type, or translate to the mod's weapon-x-enemy model. For MM6/MM2-MM5 enemies hit
  by MM1 weapons, F needs a default (e.g. buster-equivalent, Ice = freeze only).
- **Ice Slasher** needs a "freeze for 255 frames" hook on MM6 enemies (MM6 has none; the MM2 Time Stopper hook is
  global, not per target).
- **Super Arm** needs liftable-block markers in converted stages; on non-MM1 stages it does nothing.
- **Thunder Beam** (16 tiles) and **Super Arm** (17) overflow MM6's 15-tile weapon window.
- **Palette remap** 1/2/3 → 2/3/1 for every MM1 sprite tile.
- Speeds in MM6's sign: negate y velocities.

## 8. Uncertain / not found

- Scatter row 3 y velocity BD.80 (F:$C829+3) looks like data from a neighbouring table; not checked in play.
- Whether column streaming overwrites the Guts-stage block page `$0C00` while a block is held.
- The anim `$4C-$53` + Cutter contact quirk at 05:$A1E5 (R3).
- The meaning of the stage-start page b0:$B600 at PPU $0E00 before the first menu close (probably the Buster page).
- Item `$43`/`$45` names come from the dispatch code; the Yashichi position was read from the stage 9 object list.
- The `$0A` game mode that plays track `$00` at the tally.
- Not run in an emulator.
