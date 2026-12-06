# Mega Man 2 enemies and gimmicks: Quick, Flash, Metal, Crash (stages 4-7)

Generated from the USA ROM and the `mm2/` disassembly, checked in fceux. Machine-readable data is in `mm2_stage4-7.json` (same schema as `mm2_stage0-3.json`). This file holds only positions, numbers, file offsets, palette colour numbers and prose.

Conventions: velocities are `whole.sub` hex (1/256 px per frame) and px/frame decimals. y_vel > 0 means up. Durations are frames. Sprite offsets assume the enemy faces left; to face right, use x' = -x-8 and toggle hflip. `tile` in the JSON is the file offset (with the 16-byte iNES header) of the CHR tile, valid for the section in `chr_context`.

## Engine rules that every enemy relies on

- **coordinates**: x = screen*256 + pixel (+ 1/256 sub-pixel byte); y pixel 0-239 (+ sub). Sprite offsets in frames are relative to (x, y) with the entity facing LEFT; facing right: hflip toggled and x' = -x-8.
- **physics**: apply_entity_physics: x += x_vel in the facing direction (flags bit 6 = right), y -= y_vel (positive y_vel = UP). If gravity flag (bit 2): y_vel -= 0x00.41 per frame after moving. Despawn when y >= 240 or the on-screen x leaves 8..247 (moving entities); stationary entities using apply_entity_physics_alt despawn when their screen number differs from the camera screen. Despawned primary placements get guard $FF and respawn when scrolled back in.
- **gravity_px_per_frame2**: 0.2539
- **landing**: check_vert_tile_collision when y_vel < 0 probes the feet; on a solid tile y snaps to the tile top and y_vel is set to -0x00.40 (FF.C0) when gravity is on (so it keeps pressing into the floor).
- **tile_types**: 0 = empty; 1 = solid; 2 = ladder (non-solid); 3 = spike (solid for enemies, instant death for player) / Quick Man stage remaps; 4 = water; 5 = conveyor left (solid); 6 = conveyor right (solid); 7 = ice (solid); 8 = solid
- **contact**: Enemy hits player when |dx| < range_x and |dy| < range_y (contact_range per type; player half-size 6x8 already included) -> effective enemy hitbox = 2*(range_x-6) x 2*(range_y-8), centred on (x,y). Weapon tests use a separate range group (buster half-size 4x4).
- **hp_and_damage**: Every enemy starts with 20 HP (ent_hp). Weapon damage tables give damage per hit on Difficult; Normal difficulty doubles it. Contact damage is from contact_damage_to_player_tbl.
- **hit_flash**: On a non-lethal hit the entity's draw uses palette 1 for a few frames (override byte $0100+slot).
- **death**: On HP <= 0 the entity becomes type $06 (explosion) and item_drop_rng runs. Normal: 28% nothing, 10% small weapon ($79), 10% small health ($77), 30% large weapon ($78), 20% large health ($76), 1% 1-up (remainder nothing); Difficult: 50% drop chance overall. Dropped items: flags $84 (gravity), y_vel +2.00 (pop up), vanish after 250 frames. Large refills 10, small 2.
- **placed_items**: Items in the secondary list ($BA00-$BAFF) persist (HP saved, never respawn once collected) until the stage restarts.
- **spawning**: entity_spawn_scan (bank0F:3160): primary placements (stage bank $B600 screen, $B700 x, $B800 y, $B900 type) are activated when their (screen,x) enters the 256-px camera window from the scroll direction; a per-placement guard prevents duplicates; despawn/kill writes $FF so they respawn on scroll-back. A room (section) transition resets all entity slots and re-spawns. 16 enemy slots ($10-$1F).
- **calc_entity_velocity**: bank0F:6128. Given base speed v and |dx|,|dy| to the player: the larger axis gets v, the smaller gets v*minor/major via divide_16bit. divide_16bit has a bug (stores the remainder high byte to the wrong zero-page byte, stx $09 instead of $0B) so whenever the divisor's low byte is non-zero the quotient is wrong (usually ~0, sometimes larger than v). Affects Telly ($22, v=0x00.42) and Copipi ($3C, v=0x01.47).
- **conveyor**: Metal Man stage tile types 5/6: when the player (or a gravity enemy) stands on them, 1.00 px/frame is added in the belt direction (5 = left, 6 = right). After Metal Man's boss room the direction flips are boss-only (not in this catalogue).
- **ice**: Flash Man stage tile type 7: player keeps momentum; acceleration/deceleration use max_speed with decel_rate_table (values 0x80, 0x02, 0x04 per state). Exact ice slide length not measured (unverified).
- **darkness**: Quick Man stage screens 8-11: Blackout triggers ($25), Changkey Makers ($23) and lights-on ($27); see stages[quick].mechanics.darkness_palette_rows.

## Stage 4: Quick Man (screens 0-22)

- **collision_remap**: metatile class 2 -> empty, 3 -> spike (no class 2/3 tiles occur on Quick screens 0-22)
- **force_beams**: Screens 3-5 and 12-18 each have one invisible $14 spawner (x128,y128) that launches beam heads ($15) on room entry; touching a beam row on the beam's side = instant death (Flash Stopper freezes them). Beam list per screen below (y = head y; the BG bar occupies the 16-px row y&$F0..+7). Beams travel 4.25 px/frame.
- **darkness**: Screens 8-11: entering screen 8 ($25 at x0) fades BG palettes 0-2 to black over 4 steps x 8 frames. Each Changkey Maker ($23) lights the room with the red 'fire glow' rows while alive; when the last one dies/leaves it fades back to black. $27 on screen 11 restores the normal palette (rows 3->0). Sprites are unaffected.

Force beams (screen: direction y stop_x delay):

- screen 3: right y71 to x255 after 1 f; left y119 to x0 after 31 f
- screen 4: right y87 to x255 after 1 f; left y135 to x0 after 31 f; left y199 to x0 after 62 f
- screen 5: right y71 to x255 after 1 f; left y103 to x160 after 31 f; right y135 to x96 after 62 f; left y199 to x96 after 93 f
- screen 12: right y23 to x128 after 1 f; left y23 to x128 after 1 f; right y55 to x128 after 31 f; left y55 to x128 after 31 f; right y87 to x128 after 62 f; left y87 to x128 after 62 f; right y119 to x128 after 93 f; left y119 to x128 after 93 f; right y167 to x128 after 124 f; left y167 to x128 after 124 f; right y183 to x128 after 157 f; left y183 to x128 after 157 f
- screen 13: right y55 to x128 after 1 f; left y55 to x128 after 1 f; right y87 to x128 after 31 f; left y87 to x128 after 31 f; right y119 to x96 after 62 f; left y119 to x160 after 62 f; right y151 to x128 after 93 f; left y151 to x128 after 93 f; right y183 to x128 after 124 f; left y183 to x128 after 124 f
- screen 14: right y23 to x128 after 1 f; left y23 to x128 after 1 f; right y39 to x128 after 31 f; left y39 to x128 after 31 f; left y167 to x0 after 62 f
- screen 15: left y23 to x0 after 1 f; left y55 to x0 after 31 f; right y103 to x255 after 62 f; right y135 to x255 after 93 f; left y167 to x0 after 124 f
- screen 16: left y103 to x0 after 1 f; left y183 to x0 after 31 f
- screen 17: left y39 to x0 after 1 f; left y71 to x0 after 31 f; left y103 to x128 after 62 f; left y119 to x0 after 93 f; right y167 to x112 after 124 f
- screen 18: left y23 to x0 after 1 f; left y39 to x0 after 31 f; right y103 to x255 after 62 f; left y167 to x32 after 93 f

Darkness palette rows (BG palettes 0-2, colour numbers): blackout_palette_data rows (BG palettes 0-2, 12 colour numbers each). $25 fades rows 0->3 (lights out), $26 rows 3->6 (fire glow), $27 rows 3->0, $28 rows 6->3; 8 frames per step.

- row 0: 0F 2C 10 1C 0F 37 27 07 0F 28 16 07
- row 1: 0F 1C 00 0C 0F 37 27 08 0F 17 06 08
- row 2: 0F 0C 0C 0F 0F 37 27 08 0F 07 07 08
- row 3: 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F 0F
- row 4: 0F 16 07 08 0F 37 27 08 0F 07 07 08
- row 5: 0F 26 16 06 0F 37 27 08 0F 17 06 08
- row 6: 0F 36 26 16 0F 37 27 07 0F 27 16 07

Placements (list order; primary entries respawn when scrolled back in, secondary entries are persistent):

| list | # | screen | x | y | type | name |
|---|---|---|---|---|---|---|
| primary | 0 | 1 | 80 | 188 | 50 | Scworm nest (pipe) |
| primary | 1 | 1 | 144 | 156 | 50 | Scworm nest (pipe) |
| primary | 2 | 3 | 104 | 184 | 46 | Springer |
| primary | 3 | 3 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 4 | 4 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 5 | 5 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 6 | 5 | 152 | 168 | 46 | Springer |
| primary | 7 | 8 | 0 | 8 | 25 | Blackout trigger |
| primary | 8 | 8 | 96 | 112 | 23 | Changkey Maker |
| primary | 9 | 9 | 16 | 144 | 23 | Changkey Maker |
| primary | 10 | 10 | 16 | 144 | 23 | Changkey Maker |
| primary | 11 | 10 | 96 | 8 | 25 | Blackout trigger |
| primary | 12 | 11 | 128 | 8 | 27 | Blackout end (lights on) |
| primary | 13 | 12 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 14 | 13 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 15 | 14 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 16 | 15 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 17 | 16 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 18 | 17 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 19 | 18 | 128 | 128 | 14 | Force beam spawner (Quick Man laser) |
| primary | 20 | 19 | 248 | 164 | 4E | Sniper Armor |
| primary | 21 | 20 | 232 | 164 | 4E | Sniper Armor |
| secondary | 0 | 0 | 48 | 88 | 7B | 1-Up |
| secondary | 1 | 6 | 112 | 152 | 7A | E-Tank |
| secondary | 2 | 6 | 144 | 88 | 7B | 1-Up |
| secondary | 3 | 6 | 192 | 154 | 78 | Large weapon energy |
| secondary | 4 | 14 | 184 | 184 | 78 | Large weapon energy |
| secondary | 5 | 16 | 112 | 104 | 76 | Large health energy |
| secondary | 6 | 16 | 112 | 184 | 7B | 1-Up |
| secondary | 7 | 18 | 104 | 120 | 78 | Large weapon energy |
| secondary | 8 | 21 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 9 | 21 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 10 | 22 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 11 | 22 | 248 | 111 | 2F | Boss shutter (door) |

## Stage 5: Flash Man (screens 0-19)

- **collision_remap**: metatile class 2 -> ladder, 3 -> ice (type 7, solid, slippery). Almost every floor on screens 0-21 is ice; screen 17 has ordinary solid tiles.
- **ice**: Player-only effect: walking on type 7 keeps horizontal momentum (see engine.ice). Enemies are unaffected.
- **walls**: Secondary-list Crash Bomber walls $57 (16x32) and $2D (16x64) block passages; only Crash Bomber destroys them (persistent).

Placements (list order; primary entries respawn when scrolled back in, secondary entries are persistent):

| list | # | screen | x | y | type | name |
|---|---|---|---|---|---|---|
| primary | 0 | 2 | 132 | 196 | 4B | Shotman (facing left) |
| primary | 1 | 3 | 156 | 148 | 4B | Shotman (facing left) |
| primary | 2 | 3 | 236 | 148 | 4C | Shotman (facing right) |
| primary | 3 | 4 | 36 | 52 | 4B | Shotman (facing left) |
| primary | 4 | 4 | 204 | 148 | 4B | Shotman (facing left) |
| primary | 5 | 6 | 68 | 148 | 4C | Shotman (facing right) |
| primary | 6 | 7 | 64 | 132 | 4E | Sniper Armor |
| primary | 7 | 8 | 104 | 132 | 4B | Shotman (facing left) |
| primary | 8 | 10 | 168 | 156 | 50 | Scworm nest (pipe) |
| primary | 9 | 10 | 216 | 108 | 50 | Scworm nest (pipe) |
| primary | 10 | 11 | 136 | 176 | 31 | Blocky (head / walking stack) |
| primary | 11 | 12 | 104 | 180 | 4E | Sniper Armor |
| primary | 12 | 13 | 248 | 180 | 4E | Sniper Armor |
| primary | 13 | 15 | 56 | 180 | 4E | Sniper Armor |
| primary | 14 | 17 | 8 | 132 | 4E | Sniper Armor |
| secondary | 0 | 2 | 200 | 152 | 76 | Large health energy |
| secondary | 1 | 4 | 88 | 143 | 57 | Crash Bomber wall (16x32) |
| secondary | 2 | 5 | 88 | 56 | 7B | 1-Up |
| secondary | 3 | 6 | 104 | 47 | 2D | Crash Bomber wall (16x64) |
| secondary | 4 | 6 | 152 | 47 | 2D | Crash Bomber wall (16x64) |
| secondary | 5 | 6 | 200 | 47 | 2D | Crash Bomber wall (16x64) |
| secondary | 6 | 9 | 112 | 120 | 76 | Large health energy |
| secondary | 7 | 9 | 152 | 111 | 2D | Crash Bomber wall (16x64) |
| secondary | 8 | 10 | 88 | 58 | 78 | Large weapon energy |
| secondary | 9 | 12 | 232 | 216 | 76 | Large health energy |
| secondary | 10 | 16 | 200 | 56 | 7A | E-Tank |
| secondary | 11 | 17 | 152 | 47 | 2D | Crash Bomber wall (16x64) |
| secondary | 12 | 17 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 13 | 17 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 14 | 18 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 15 | 18 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 16 | 19 | 8 | 79 | 2F | Boss shutter (door) |
| secondary | 17 | 19 | 8 | 111 | 2F | Boss shutter (door) |

## Stage 6: Metal Man (screens 0-21)

- **collision_remap**: metatile class 2 -> conveyor moving left (type 5), 3 -> conveyor moving right (type 6); both solid.
- **conveyor**: Standing on a belt adds 1.00 px/frame in the belt direction to the player (and to gravity enemies that use the conveyor-aware collision). Runs are 16-px rows: y = top of the belt tile row, x0..x1 inclusive pixels in that screen.
- **presses**: Press ($30) placements on screens 2-3 drop from the ceiling when the player is below; their invisible $52 hitbox is lethal-ish (8 damage).
- **moles**: Mole area screens 3-7: $4A (screen 3 x208, screen 7 x0) kills active Mole controllers; $47 (screens 4,5) spawn drill moles $48 (rising) / $49 (falling) through the terrain.

Conveyor runs (screen: y x0-x1 direction):

- screen 0: y176 x0-255 left
- screen 1: y128 x160-255 right; y176 x0-31 left; y176 x64-255 right
- screen 2: y128 x0-95 right; y128 x128-191 left; y128 x224-255 right
- screen 3: y128 x0-31 right; y128 x192-255 left
- screen 6: y128 x0-255 left
- screen 7: y176 x0-255 right
- screen 8: y112 x144-207 right; y144 x64-127 left; y176 x0-63 right
- screen 9: y80 x32-223 left; y160 x0-191 right
- screen 10: y144 x64-223 right
- screen 11: y176 x32-255 right
- screen 12: y112 x224-255 left; y144 x160-223 right; y176 x0-159 right
- screen 13: y80 x32-95 right; y112 x0-31 left; y176 x144-255 right
- screen 14: y176 x0-127 right
- screen 21: y192 x16-239 right

Placements (list order; primary entries respawn when scrolled back in, secondary entries are persistent):

| list | # | screen | x | y | type | name |
|---|---|---|---|---|---|---|
| primary | 0 | 2 | 112 | 56 | 30 | Press (ceiling crusher) |
| primary | 1 | 2 | 208 | 56 | 30 | Press (ceiling crusher) |
| primary | 2 | 3 | 48 | 40 | 30 | Press (ceiling crusher) |
| primary | 3 | 3 | 112 | 40 | 30 | Press (ceiling crusher) |
| primary | 4 | 3 | 176 | 56 | 30 | Press (ceiling crusher) |
| primary | 5 | 3 | 208 | 8 | 4A | Mole despawner |
| primary | 6 | 4 | 224 | 8 | 47 | Mole controller (drill-mole spawner) |
| primary | 7 | 5 | 240 | 8 | 47 | Mole controller (drill-mole spawner) |
| primary | 8 | 7 | 0 | 8 | 4A | Mole despawner |
| primary | 9 | 12 | 96 | 64 | 29 | Gear (Pierobot's wheel) |
| primary | 10 | 12 | 200 | 72 | 29 | Gear (Pierobot's wheel) |
| primary | 11 | 13 | 224 | 88 | 29 | Gear (Pierobot's wheel) |
| primary | 12 | 14 | 96 | 72 | 29 | Gear (Pierobot's wheel) |
| primary | 13 | 15 | 16 | 56 | 29 | Gear (Pierobot's wheel) |
| primary | 14 | 15 | 88 | 120 | 31 | Blocky (head / walking stack) |
| primary | 15 | 16 | 24 | 72 | 31 | Blocky (head / walking stack) |
| primary | 16 | 16 | 248 | 24 | 31 | Blocky (head / walking stack) |
| primary | 17 | 17 | 184 | 184 | 46 | Springer |
| primary | 18 | 18 | 56 | 152 | 46 | Springer |
| primary | 19 | 18 | 168 | 152 | 46 | Springer |
| primary | 20 | 19 | 56 | 136 | 46 | Springer |
| primary | 21 | 19 | 152 | 136 | 46 | Springer |
| secondary | 0 | 1 | 248 | 168 | 7A | E-Tank |
| secondary | 1 | 9 | 216 | 72 | 7B | 1-Up |
| secondary | 2 | 16 | 152 | 184 | 7A | E-Tank |
| secondary | 3 | 19 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 4 | 19 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 5 | 20 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 6 | 20 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 7 | 21 | 8 | 79 | 2F | Boss shutter (door) |
| secondary | 8 | 21 | 8 | 111 | 2F | Boss shutter (door) |

## Stage 7: Crash Man (screens 0-20)

- **collision_remap**: metatile class 2 -> ladder, 3 -> spike (no spikes occur on screens 0-20).
- **rail_lifts**: Screens 4-6: one Rail lift ($12) each, starting at (216,72), following a looping waypoint path at 0.895 px/frame (see rail_paths_by_screen: move in 'dir' until the axis coordinate equals 'target', then take the next pair).
- **sky_palette**: Screens 10-12: Palette changer ($56) rewrites BG palettes 2-3 on entry: screen 10 -> [0F,39,18,12],[0F,39,18,01]; 11 -> [0F,39,18,01],[0F,39,18,01]; 12 -> [0F,39,18,01],[0F,39,18,0F] (colour numbers).

Rail lift paths (move in dir until coordinate = target, loop):

- screen 4: down to y=160 -> left to x=40 -> up to y=64 -> right to x=216
- screen 5: down to y=160 -> left to x=104 -> up to y=128 -> right to x=152 -> up to y=96 -> right to x=184 -> up to y=64 -> left to x=136 -> down to y=96 -> left to x=40 -> up to y=64 -> right to x=104 -> up to y=32 -> right to x=216
- screen 6: down to y=160 -> left to x=40 -> up to y=144 -> right to x=200 -> up to y=48 -> left to x=168 -> down to y=64 -> right to x=184 -> down to y=80 -> left to x=168 -> down to y=96 -> right to x=184 -> down to y=112 -> left to x=168 -> down to y=128 -> left to x=136 -> up to y=112 -> right to x=152 -> up to y=96 -> left to x=136 -> up to y=80 -> right to x=152 -> up to y=64 -> left to x=136 -> up to y=48 -> left to x=120 -> down to y=128 -> left to x=56 -> up to y=112 -> right to x=104 -> up to y=96 -> left to x=56 -> up to y=80 -> right to x=104 -> up to y=64 -> left to x=40 -> down to y=112 -> left to x=24 -> up to y=48 -> right to x=104 -> up to y=32 -> right to x=216

Placements (list order; primary entries respawn when scrolled back in, secondary entries are persistent):

| list | # | screen | x | y | type | name |
|---|---|---|---|---|---|---|
| primary | 0 | 0 | 72 | 120 | 21 | Telly spawner |
| primary | 1 | 0 | 136 | 40 | 21 | Telly spawner |
| primary | 2 | 0 | 184 | 72 | 21 | Telly spawner |
| primary | 3 | 1 | 56 | 104 | 21 | Telly spawner |
| primary | 4 | 1 | 168 | 88 | 21 | Telly spawner |
| primary | 5 | 1 | 184 | 184 | 21 | Telly spawner |
| primary | 6 | 2 | 200 | 152 | 34 | Neo Metall (Met) |
| primary | 7 | 3 | 72 | 136 | 34 | Neo Metall (Met) |
| primary | 8 | 3 | 136 | 120 | 34 | Neo Metall (Met) |
| primary | 9 | 4 | 16 | 56 | 21 | Telly spawner |
| primary | 10 | 4 | 16 | 104 | 21 | Telly spawner |
| primary | 11 | 4 | 216 | 72 | 12 | Rail lift (moving platform) |
| primary | 12 | 4 | 240 | 104 | 21 | Telly spawner |
| primary | 13 | 5 | 16 | 120 | 21 | Telly spawner |
| primary | 14 | 5 | 216 | 72 | 12 | Rail lift (moving platform) |
| primary | 15 | 5 | 240 | 72 | 21 | Telly spawner |
| primary | 16 | 5 | 240 | 112 | 21 | Telly spawner |
| primary | 17 | 6 | 16 | 104 | 21 | Telly spawner |
| primary | 18 | 6 | 216 | 72 | 12 | Rail lift (moving platform) |
| primary | 19 | 6 | 240 | 56 | 21 | Telly spawner |
| primary | 20 | 6 | 240 | 104 | 21 | Telly spawner |
| primary | 21 | 8 | 24 | 144 | 31 | Blocky (head / walking stack) |
| primary | 22 | 10 | 32 | 32 | 56 | Palette changer (Crash Man sky) |
| primary | 23 | 10 | 72 | 88 | 34 | Neo Metall (Met) |
| primary | 24 | 11 | 32 | 32 | 56 | Palette changer (Crash Man sky) |
| primary | 25 | 11 | 168 | 184 | 34 | Neo Metall (Met) |
| primary | 26 | 12 | 32 | 32 | 56 | Palette changer (Crash Man sky) |
| primary | 27 | 12 | 128 | 48 | 37 | Pipi spawner |
| primary | 28 | 13 | 128 | 48 | 37 | Pipi spawner |
| primary | 29 | 14 | 64 | 48 | 37 | Pipi spawner |
| primary | 30 | 14 | 108 | 100 | 4B | Shotman (facing left) |
| primary | 31 | 16 | 224 | 16 | 2B | Fly Boy spawner |
| primary | 32 | 17 | 64 | 16 | 2B | Fly Boy spawner |
| primary | 33 | 17 | 168 | 16 | 2B | Fly Boy spawner |
| secondary | 0 | 14 | 136 | 168 | 76 | Large health energy |
| secondary | 1 | 15 | 112 | 200 | 7A | E-Tank |
| secondary | 2 | 16 | 72 | 56 | 7B | 1-Up |
| secondary | 3 | 17 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 4 | 17 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 5 | 18 | 248 | 79 | 2F | Boss shutter (door) |
| secondary | 6 | 18 | 248 | 111 | 2F | Boss shutter (door) |
| secondary | 7 | 19 | 8 | 79 | 2F | Boss shutter (door) |
| secondary | 8 | 19 | 8 | 111 | 2F | Boss shutter (door) |

## Types

### $06 Death explosion

- Stages: 4, 5, 6, 7. HP 20. Contact damage 4. Flags 80 (active). Hitbox 24x24 (contact range [18, 20]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 20, leaf 20, bubble 20, quick 20, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y FF.5D. Routine: death_explode_ai bank0E:2982.
- Animations: explode: 4 frames x 3 f, 4/4/4/1 sprites

What any enemy becomes when killed (apply_collision_physics: type $06, flags $80, anim reset). Plays 4 frames x 3 ticks then the def's 0 frame deactivates it. Harmless.

### $12 Rail lift (moving platform)

- Stages: 7. HP 20. Contact damage 0. Flags 80 (active). Hitbox 24x24 (contact range [18, 20]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: rail_platform_ai bank0E:3462.
- Animations: lift: 2 frames x 7 f, 4/4 sprites

Rideable platform following a waypoint loop; never collides with weapons/player damage (flags $80). Every frame: platform half-width $0150+slot = 20 (40 px wide), standing surface y-4 ($0160+slot): the player lands when |x-dx| < 20 and is placed with player_y = top-12 and carried with the lift's x velocity (as a conveyor). Path index = screen-4 (0,1,2 for screens 4,5,6). Waypoints (target, dir) pairs from rail_platform_path_data at offset rail_platform_path_offset_table[idx], length rail_platform_path_len_table[idx] bytes, looping. dir: 0 = down, 1 = left, 2 = up, 3 = right, all at 0x00.E5 (0.895 px/f). dir 0/2 compare y_px, 1/3 compare x_px, with the target (exact equality); on arrival sub-pixels are zeroed and the next pair is used. Waypoint lists are in 'rail_paths'. Despawns (and stops being a platform) when it leaves the screen.

### $14 Force beam spawner (Quick Man laser)

- Stages: 4. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: laser_beam_ai bank0E:3623.
- Spawns: $15

Invisible (flags $A0). One per laser screen (spawn x=128, y=128). On its first frame it spawns all beam heads ($15) for its screen from laser_beam_blade_* tables (index = screen-3: count laser_beam_blade_count_table, first entry laser_beam_blade_src_table), then deactivates itself (writes 0, not $FF, to its spawn-index guard). Per beam: flags from laser_beam_blade_flags ($E1 = moving right, starting at x=4; $A1 = moving left, starting at x=252), y from laser_beam_blade_y_table, stop x (target) from laser_beam_blade_range (stored in the head's phase byte $0110+slot), start delay (frames) from laser_beam_blade_timer_table (stored in S). The per-screen beam lists are given in 'force_beams' of each Quick Man screen.

### $15 Force beam head

- Stages: 4. HP 20. Contact damage 28. Flags A0 (active, hidden). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 04.40, y 00.00. Routine: laser_seg_ai bank0E:3697.
- Animations: head: 1 frames x 1 f, 4 sprites

Starts hidden (flags bit 5) with delay S. While S>0: S-- and nothing else (no collision). When S reaches 0: un-hide, play SFX $27. Moving: each frame, while (moving right and x < target) or (moving left and x >= target): write one 8x8 BG tile into the nametable at column x>>3, row (y & $F0)>>3 (tile $74 on even columns, $76 on odd columns: a 1-tile-high horizontal bar), then move with apply_entity_physics at x_vel 0x04.40 (4.25 px/f) (it also has contact flag bit 0 with contact damage 28 = lethal). When it reaches/passes the target: x=target, set hidden -> the sprite head disappears and the BG bar remains. Beams that run to the screen edge (target 0 or 255) end up hidden but still ACTIVE: observed in fceux flags $A0 (left-mover, stopped at x=5) and $E0 (right-mover, stopped at x=250) -- the slot stays occupied and the kill check keeps running, so every finished beam stays lethal for the rest of the room. Kill check every frame after the delay (also after stopping), unless the player is invincible: if |beam_y - player_y| < 16 and the player is on the beam side of the head (moving right: player_x <= head_x; moving left: player_x > head_x) -> instant death (game_substate=0, player_death_sequence). Only pixel X bytes are compared (single-screen rooms). Indestructible. The bar tiles stay until the room is redrawn.

### $21 Telly spawner

- Stages: 7. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: telly_spawn_ai bank0E:4469.
- Spawns: $22

Invisible pipe point (flags $A0, apply_entity_physics_alt so it despawns when its screen leaves the camera). Every 219 frames (S=218 then counts down; first attempt on its first frame): if fewer than 3 Tellys ($22) are active, spawn one at its position.

### $22 Telly

- Stages: 7. HP 20. Contact damage 2. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 20, leaf 20, bubble 0, quick 20, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y 00.00. Routine: telly_ai bank0E:4488 (calc_entity_velocity bank0F:6128).
- Animations: spin: 6 frames x 7 f, 4/4/4/4/4/4 sprites

Flying cylinder (flags $83, no gravity, passes through terrain). Every 16 frames (first on spawn): calc_entity_velocity with base speed 0x00.42 (0.258 px/f): faces the player horizontally; the axis with the larger distance gets 0.258 px/f, the other axis gets 0.258*minor/major computed with MM2's divide_16bit, whose remainder bug makes that division saturate whenever the divisor's low byte is non-zero -> the minor-axis speed is garbage rather than proportional (see 'engine.calc_entity_velocity'); y is negated so it moves toward the player. Observed in fceux (Crash Man runs, 13k frames): major axis always 0x00.42; minor axis usually 0x00.00/00.01 (or -0x00.0F..-0x00.3F), but sometimes larger than the major (x 0x00.55 while y -0x00.41). A faithful port should reproduce divide_16bit including the bug; a simpler approximation is axis-aligned movement along the larger-distance axis, re-aimed every 16 frames. Movement by apply_entity_physics; despawns off-screen. HP 20, buster 20 (1 hit). Contact 2.

### $23 Changkey Maker

- Stages: 4. HP 20. Contact damage 8. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 32x32 (contact range [22, 24]).
- Weapon damage (Difficult; Normal x2): buster 2, atomic 0, air 20, leaf 7, bubble 7, quick 2, crash 0, metal 4. Buster hits to kill: Normal 5, Difficult 10.
- Initial velocity: x 00.00, y 00.00. Routine: changkey_ai bank0E:4503.
- Spawns: $24, $26, $28
- Animations: idle: 2 frames x 7 f, 21/20 sprites; throw: 4 frames x 7 f, 21/20/24/24 sprites

Big 40x40 fire-throwing robot in the dark section (flags $83, no movement, apply_entity_physics_alt). First frame (x_vel_sub==0 used as init flag): S=110; if it is the only Changkey Maker alive, spawn a Light Restore ($26) which fades the room from dark to a red 'fire-lit' palette. While S>0: S--, animation clamped to anim ids 0-1 (idle flicker: when anim_id reaches 2 it is reset to 0). When S==0 the animation runs on; on the first frame of anim id 4 (anim_frame==0): face the player and spawn a Changkey fireball ($24) at its own position with x_vel = (|dx| - r)/32 px/f where r = rng & 31 (the AND result is also written back to the RNG seed; no clamp, a negative difference wraps to a large unsigned value), y_vel = +4.00 (from the $24 init table) and gravity -> a lob that lands near the player. Then S = {18, 31, 31, 61}[rng & 3] and the idle clamp resumes when the animation wraps. When it dies or scrolls off and no other Changkey Maker is active it spawns a Blackout Restore ($28) that fades the room back to dark. HP 20, buster 2 (5 hits Normal / 10 Difficult). Contact 8.

### $24 Changkey (fireball)

- Stages: 4. HP 20. Contact damage 3. Flags 85 (active, gravity, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 04.00. Routine: null AI kerog_physics_rts bank0E:3199 (apply_entity_physics).
- Animations: fly: 2 frames x 5 f, 4/4 sprites

Flags $85: contact + gravity, not shootable. Moves only by physics: y_vel starts +4.00 (init table), x_vel set by the Changkey Maker, gravity 0.254 px/f^2, passes through terrain, despawns when y >= 240 or off the screen edge. Contact damage 3.

### $25 Blackout trigger

- Stages: 4. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: blackout_trigger_ai bank0E:4574.

Invisible stage gimmick. If BG colour palette_ram+1 is already $0F (dark) it deletes itself (respawnable, guard $FF). While a Changkey Maker ($23) or Light Restore ($26) is active it just waits (S=8). Otherwise every 8 frames it copies the next 12-byte step of blackout_palette_data into BG palettes 0-2 (palette_ram+0..11): steps 0,1,2,3 = lit -> dim -> dimmer -> black (see stage gimmick 'darkness' for colours), and deletes itself after step 3 (4 steps, first one immediately).

### $26 Light restore (fire glow)

- Stages: 4. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: light_restore_ai bank0E:4620.

Spawned by the first Changkey Maker. 4 palette steps 8 frames apart using rows 3,4,5,6 of blackout_palette_data (black -> red fire glow), then deletes itself.

### $27 Blackout end (lights on)

- Stages: 4. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: blackout_end_ai bank0E:4628.

Placed at the exit of the dark section (screen $0B). 4 palette steps 8 frames apart using rows 3,2,1,0 (black -> normal lit palette), then deletes itself.

### $28 Blackout restore (fire out)

- Stages: 4. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: blackout_restore_ai bank0E:4635.

Spawned when the last Changkey Maker dies/despawns. 4 palette steps 8 frames apart using rows 6,5,4,3 (fire glow -> black), then deletes itself.

### $29 Gear (Pierobot's wheel)

- Stages: 6. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 32x32 (contact range [22, 24]).
- Weapon damage (Difficult; Normal x2): buster 6, atomic 20, air 0, leaf 7, bubble 0, quick 7, crash 20, metal 0. Buster hits to kill: Normal 2, Difficult 4.
- Initial velocity: x 00.00, y 00.00. Routine: gear_ai bank0E:4656.
- Spawns: $2A
- Animations: spin: 2 frames x 7 f, 16/16 sprites

Spawns hovering (flags $83, no gravity). P=0: S increments each frame; at S==62: spawn Pierobot $2A at (x, y=8) whose phase byte = gear slot; gear P = Pierobot's slot index (0-15), S=0. P=slot, S<4: wait until (gear_y - pierobot_y) < 32 (the falling Pierobot reached the gear): set Pierobot y_vel=+0x02.D4, S++ (this repeats on consecutive frames, so after 4 frames S=4) -> gear flags $87 (gravity on). S>=4: every frame put the Pierobot on top: pierobot (x, y-32), y_vel 0. check_horiz_tile_collision(dx=15, dy=14): while S==4 and the gear lands on the floor: face the player, x_vel=0x01.47 (1.28 px/f), S=5 (rolls toward the player). If the horizontal probe hits a wall the facing flips. If the gear is destroyed or scrolls off: the Pierobot is released (its phase byte $FF, y_vel +0x02.D4). If the Pierobot dies first the gear's P=$FF and its x_vel becomes 0x00.A3 (0.64 px/f) (it keeps rolling, slower). HP 20, buster 6 (2/4 hits). Contact 4.

### $2A Pierobot (clown)

- Stages: 6. HP 20. Contact damage 4. Flags 87 (active, gravity, weapon_collidable, contact_damage). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 20, leaf 20, bubble 0, quick 7, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y 00.00. Routine: pierrobot_ai bank0E:4752.
- Animations: ride: 2 frames x 9 f, 11/11 sprites

Flags $87 (gravity, contact+weapon). Moved only by physics (falls from y=8 onto its gear; while riding the gear rewrites its position every frame). When it dies/despawns and is still attached, it tells the gear (gear x_vel=0x00.A3, gear P=$FF). After release it hops (y_vel +2.83) and falls straight down with no terrain collision (despawns at y>=240). HP 20, buster 20 (1 hit). Contact 4.

### $2B Fly Boy spawner

- Stages: 7. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: fly_boy_spawn_ai bank0E:4768.
- Spawns: $2C

Invisible point near the ceiling. Every 126 frames (S=125, first attempt on spawn): if fewer than 2 Fly Boys ($2C) are active, spawn one at its position.

### $2C Fly Boy (propeller)

- Stages: 7. HP 20. Contact damage 4. Flags 87 (active, gravity, weapon_collidable, contact_damage). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 20, leaf 7, bubble 0, quick 4, crash 20, metal 20. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y FF.5D. Routine: fly_boy_ai bank0E:4787.
- Animations: still: 1 frames x 5 f, 16 sprites; spin_up: 9 frames x 5 f, 16/16/18/16/16/18/16/16/18 sprites; hover: 2 frames x 5 f, 18/18 sprites

Flags $87, init y_vel -0x00.A3 (0xFF.5D: falling). P=0 -> P=1 on the first frame. P=1 (falling / jumping): anim frozen on anim id 0; check_horiz_tile_collision(dx=8, dy=20); when falling onto a solid tile: SFX $39, stop, gravity off, P=2. P=2: the propeller spins up (anim ids 0-8, 5 frames each); on reaching anim id 9: y_vel=+0x00.E5 (0.895 px/f up), S=71, P=3. P=3: rises slowly for 71 frames (anim ids 9-10 loop); then flags $87, face the player, x_vel = |dx|/32 px/f, y_vel=+0x03.76 (3.46 up), P=1: it leaps toward the player and lands again. HP 20, buster 4 (3/5 hits). Contact 4.

### $2D Crash Bomber wall (16x64)

- Stages: 5. HP 20. Contact damage 0. Flags 92 (active, solid_tile_entity, weapon_collidable). Hitbox 8x32 (contact range [10, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 10, metal 0. Immune to buster.
- Initial velocity: x F0.C0, y 00.00. Routine: entity_init_timer_short bank0E:4864.
- Animations: wall: 1 frames x 1 f, 8 sprites

Same as $57 but the solid cell is 16x64 ((py & $C0) == (y & $C0)): the sprite shows 16x32 at its position, the solid area spans the whole 64-px band.

### $2F Boss shutter (door)

- Stages: 4, 5, 6, 7. HP 20. Contact damage 0. Flags B0 (active, hidden, solid_tile_entity). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x F0.E0, y 00.00. Routine: entity_init_timer_long bank0E:4861.

Persistent hidden solid cell (flags $B0) with collision value 8 (solid + door trigger for the player's room transition). Not an enemy; listed for completeness.

### $30 Press (ceiling crusher)

- Stages: 6. HP 20. Contact damage 8. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 32x16 (contact range [22, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: press_ai bank0E:4878.
- Spawns: $52
- Animations: press: 1 frames x 1 f, 21 sprites

Hangs from the ceiling, flags $83 (indestructible: all weapon damages 0). P=0: face the player; if |dx| < 40: flags $87 (gravity), y_vel = -0x00.40 (FF.C0: starts falling), P=1. P=1: check_vert_tile_collision(dx=8, dy=8); falls with gravity until the probe hits a solid tile: SFX $21, S=43, P=2, spawn the shaft collider $52 at (x, y-40) with S=43. P=2: S counts 43 frames resting on the floor; then y_vel=+0x00.62 (0.383 px/f up), flags $83 (no gravity): rises; when the upward probe (y-8) hits a solid tile: y_vel=0, P=0 (ready to drop again). Contact 8.

### $31 Blocky (head / walking stack)

- Stages: 5, 6, 7. HP 20. Contact damage 8. Flags 87 (active, gravity, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 10, atomic 20, air 0, leaf 0, bubble 0, quick 10, crash 20, metal 10. Buster hits to kill: Normal 1, Difficult 2.
- Initial velocity: x 00.41, y 00.00. Routine: blocky_ai bank0E:4994 (collapsed state: blocky_fire bank0E:4943).
- Spawns: $32, $33
- Animations: walk: 12 frames x 7 f, 16/16/16/16/16/16/16/16/16/16/16/16 sprites; collapse: 1 frames x 7 f, 4 sprites; collapsed: 2 frames x 7 f, 4/4 sprites

A 4-block stack that walks left. The entity is the TOP block (head); y is 40 px above its feet. Flags $87 (gravity), x_vel 0x00.41 (0.254 px/f, facing from spawn = left; it never turns while walking). Phase P ($0110+slot). P==0 on any frame: spawn the stack collider $32 (child state = this slot), P=1. Walking (shield bit clear): probe the tile at (x-7, y+32); if solid push x right to the tile's right edge (only a left-wall check); check_vert_tile_collision(dx=7, dy=40) keeps the feet on the floor; animation anim ids 0-11 looping (at 12 -> 0); apply_entity_physics. If it was hit this frame without dying (weapon hit-guard byte $0100+slot non-zero; the same byte makes the renderer draw it in palette 1 as a hit flash): COLLAPSE: anim id 13, stop, S=126, face the player, spawn 3 falling blocks $33 at y-16, y+16, y+32 with x_vel 3.00, 2.25, 1.00 px/f (toward the player), y_vel +4.00 and their phase byte=$FF (debris mode); set flags $8F (shield on -> buster deflected; also kills the $32 collider). Collapsed (shield bit set): check_horiz_tile_collision(dx=7, dy=8) -> the head falls to the floor with gravity; anim ids 14-15 loop. S counts 126 frames; when it reaches 0 it spawns 3 reassembly blocks $33 (flags $A8, hidden) at the head's x, y=224, with delays 11, 6, 1 frames and phase byte = head slot. Each block that arrives increments the head's P; when P reaches 4 (3 arrivals): y -= 32, flags $87, x_vel 0x00.41, anim 0, P=0 (it stands up again and a new collider is spawned next frame). HP 20, buster 10: Normal kills in 1 hit; Difficult: the first hit collapses it, then it is shield-protected until reassembled. Contact 8.

### $32 Blocky stack collider

- Stages: 5, 6, 7. HP 20. Contact damage 8. Flags AB (active, hidden, shield, weapon_collidable, contact_damage). Hitbox 6x64 (contact range [9, 40]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: guts_tank_child_ai bank0E:5091.

Invisible (flags $AB: hidden, shield, contact+weapon) 6x64 hitbox covering the stack. Each frame: copy the head's x and y+8; deactivate if the head is inactive or has its shield bit set (collapsed). Deflects buster shots (shield), deals contact 8, takes no damage.

### $33 Blocky block

- Stages: 5, 6, 7. HP 20. Contact damage 4. Flags 87 (active, gravity, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: blocky_phase2_ai bank0E:5111.
- Animations: block: 1 frames x 1 f, 4 sprites

Debris mode (phase byte negative, from a collapse): flags $87; check_horiz_tile_collision(dx=7, dy=8); on the first floor contact: stop, y_vel=+2.00 (small hop), S=1; on the second floor contact: turns into a death explosion (apply_collision_physics). Reassembly mode (phase byte = head slot): hidden while S counts down (11/6/1 frames); then flags $8B (visible, shield, no gravity) and y_vel=+4.00: rises from y=224 at 4 px/f; when its y < head y it increments the head's P and deactivates. Takes no damage (all weapon tables 0); contact 4.

### $34 Neo Metall (Met)

- Stages: 7. HP 20. Contact damage 4. Flags 8F (active, shield, gravity, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 0, leaf 20, bubble 20, quick 20, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y 00.00. Routine: mecha_fire_ai bank0E:5160 (label misnamed).
- Spawns: $35
- Animations: hide: 1 frames x 7 f, 5 sprites; rise: 2 frames x 7 f, 5/5 sprites; walk: 2 frames x 7 f, 7/7 sprites

Flags $8F (gravity, shield bit = deflects buster while hiding). Every frame check_horiz_tile_collision(dx=7, dy=8 while anim id < 3, 16 when standing) (snaps feet to the floor; dy grows by 8 when it stands so the body grows upward). P=0 (hiding): face the player; if |dx| >= 64: animation frozen at anim id 0, timer not decremented. Else: if S>0: S--, animation frozen at 0. When S==0: anim id 1, P=1, clear shield, S=62. P=1: when the animation reaches anim id 2 (helmet up): SFX $25, fire 3 bullets $35 at its position, in its facing: (x 0x01.A3, y -0x01.25) down-diagonal, (x 2.00, y 0) straight, (x 0x01.A3, y +0x01.25) up-diagonal (all ~2 px/f); then anim id 3 and y -= 8. S decrements; at 0: face the player, x_vel=2.00 px/f, S=20, P=2. P=2: walks 20 frames at 2 px/f (animation anim ids 3-4 looping: 5 -> 3); then x_vel=0, anim 0, P=0, S = {31, 62, 155, 31}[rng & 3], shield on. HP 20, buster 20 (1 hit when exposed). Contact 4.

### $35 Enemy bullet

- Stages: 4, 5, 7. HP 20. Contact damage 2. Flags 81 (active, contact_damage). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 20, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: null AI kerog_physics_rts bank0E:3199.
- Animations: bullet: 1 frames x 1 f, 1 sprites

Flags $81 (contact only, no gravity). Straight line at the velocity given by its spawner, in the spawner's facing. Passes through walls; despawns off-screen. Contact damage 2.

### $37 Pipi spawner

- Stages: 7. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pipi_spawn_ai bank0E:5316.
- Spawns: $38

Invisible; only one runs (same first-frame duplicate check as the Mole controller). Follows the player's x. Every 188 frames (S=187, first on its first frame): if no Pipi ($38) and fewer than 2 Copipis ($3C) are active: spawn a Pipi at the spawner y (48) entering from the screen edge the PLAYER FACES: player facing right -> x = scroll_x+248 moving left (flags $83); facing left -> x = scroll_x+8 moving right (flags $C3).

### $38 Pipi (bird)

- Stages: 7. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 20, leaf 20, bubble 0, quick 20, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 02.0C, y 00.00. Routine: pipi_ai bank0E:5374.
- Spawns: $3A
- Animations: carry: 2 frames x 5 f, 5/5 sprites; drop: 1 frames x 5 f, 5 sprites; fly_empty: 1 frames x 5 f, 5 sprites

Flies straight at x_vel 0x02.0C (2.05 px/f), no gravity. First frame: spawns its egg $3A (egg phase byte = bird slot). While carrying: the egg is placed at (x, y+16) each frame; when |dx| to the player < 48: egg flags $87 (released with gravity), S=1, anim id 2 (anim_frame 2). Anim ids 0-1 loop while carrying; after the drop anim id 3 is held. If the bird is killed or leaves the screen it deletes its egg slot (flags 0), even if the egg was already dropped. HP 20, buster 20 (1 hit). Contact 4.

### $3A Pipi egg

- Stages: 7. HP 20. Contact damage 4. Flags 80 (active). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 7, leaf 20, bubble 0, quick 0, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y 01.00. Routine: pipi_egg_ai bank0E:5438.
- Spawns: $3B, $3C
- Animations: egg: 1 frames x 1 f, 4 sprites

Carried (flags $80: no collision) until released with flags $87 and its init y_vel +1.00 (a small hop) then gravity. check_vert_tile_collision(dx=7, dy=7); hatches when it touches a floor OR touches the player: spawns two shell halves $3B (second one flags $C4 = moving right) and 8 Copipis $3C (velocity fan below), then deactivates. HP 20, buster 20 (can be shot, no hatch then). Contact 4.

### $3B Egg shell half

- Stages: 7. HP 20. Contact damage 0. Flags 84 (active, gravity). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 20, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 01.00, y 04.00. Routine: null AI kerog_physics_rts bank0E:3199.
- Animations: shell: 1 frames x 1 f, 2 sprites

Flags $84 (gravity, harmless). Init velocity x 1.00, y +4.00: one half flies up-left (parent facing), the other up-right, then falls off-screen.

### $3C Copipi (chick)

- Stages: 7. HP 20. Contact damage 2. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 20, atomic 20, air 20, leaf 20, bubble 20, quick 20, crash 20, metal 20. Buster hits to kill: Normal 1, Difficult 1.
- Initial velocity: x 00.00, y 00.00. Routine: copipi_ai bank0E:5498.
- Animations: flap: 2 frames x 5 f, 1/1 sprites

8 spawned per egg with (flags, y_vel, x_vel, delay): C3 -1.41 1.41 11; C3 +0.48 1.94 33; C3 +1.12 1.66 28; C3 +1.41 1.41 11; C3 +1.94 0.48 33; 83 +2.00 0.00 16; 83 +1.90 0.62 25; 83 +0.62 1.90 25 ($C3 = moving right, $83 = left; +y = up). No gravity. After its delay S counts down to 0: calc_entity_velocity toward the player with base speed 0x01.47 (1.28 px/f) ONCE (same divide quirk as Telly: effectively along the dominant axis only), then flies straight. HP 20, buster 20. Contact 2.

### $46 Springer

- Stages: 4, 6. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 20, air 0, leaf 20, bubble 7, quick 7, crash 7, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: springer_ai bank0E:5832.
- Animations: walk: 1 frames x 5 f, 4 sprites; boing: 4 frames x 5 f, 6/9/6/9 sprites

Walks along its spawn height with no gravity (flags $83). Phase P=0 (walking) each frame: probe tile at (x+8 if facing right else x-8, y+9): if empty -> reverse facing (ledge); else probe (x+-8, y): if not empty -> reverse (wall). Any non-zero collision class counts (spikes, ladders...). Speed x_vel=0x00.41 (0.254 px/f). If the player is vertically aligned (|player_y - y| < 5): speed becomes 2.00 px/f in its CURRENT facing (it does not turn toward the player); if additionally |dx| < 17: spring: anim_id=1, y -= 8, S=112, P=1 (stops moving). While walking: anim_id forced to 0 every frame, hitbox index 7 (16x16), moved by apply_entity_physics. P=1 (boing): no movement, hitbox index 9 (32x32), animation loops anim ids 1-4 (when anim_id reaches 5 it is set back to 1); S decrements; at 0: P=0, anim_id=0, y += 8. Immune to the buster (damage 0). Contact 4.

### $47 Mole controller (drill-mole spawner)

- Stages: 6. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: mole_ai bank0E:5935.
- Spawns: $48, $49

Invisible (flags $A0). Only one may run: on its first frame it looks for another active $47 already initialised (x_vel_sub != 0); if found it deletes itself, else it marks itself (x_vel_sub=1). Every frame it copies the PLAYER's x (screen+pixel). Every 62 frames (S=62 then counts down): if fewer than 6 moles ($48+$49 together) are active, spawn a pair from pattern k = 0,1,2 (cycling): k=0: down-mole $49 at (player_x+24, y=16) and up-mole $48 at (player_x+88, y=208); k=1: $49 at +80, $48 at +32; k=2: $49 at +40, $48 at +96. It is removed by the Mole despawner ($4A) that bounds the mole area.

### $48 Mole (drilling up)

- Stages: 6. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 8x24 (contact range [10, 20]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 7, leaf 20, bubble 0, quick 4, crash 4, metal 7. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y 08.00. Routine: mole_shot_up_ai bank0E:6001.
- Animations: drill: 3 frames x 11 f, 3/3/3 sprites

Starts inside the floor at y=208, flags $83, init y_vel +8.00 (fast while inside terrain). Each frame probe the tile at (x, y-12). P=0: while the probe is solid keep the fast speed; when it is empty (emerged into air): y_vel=+0x00.41 (0.254 px/f up), S=75, P=1. P=1: S counts down; when 0 (and every frame after): y_vel=+0x00.E5 (0.895 px/f up); whenever the probe is solid again (drilling into the ceiling): y_vel=+0x00.41. No x movement. Despawns when y wraps past the top (y >= 240). HP 20, buster 4 (3/5 hits). Contact 4.

### $49 Mole (drilling down)

- Stages: 6. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 8x24 (contact range [10, 20]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 7, leaf 20, bubble 0, quick 4, crash 4, metal 7. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y F8.00. Routine: mole_shot_dn_ai bank0E:6009.
- Animations: drill: 3 frames x 11 f, 3/3/3 sprites

Mirror of $48: starts in the ceiling at y=16, init y_vel -8.00, probe at (x, y+12), slow -0x00.41 (0.254 px/f down) after emerging, -0x00.E5 (0.895 px/f down) after 75 frames, slow again inside the floor; despawns at y >= 240.

### $4A Mole despawner

- Stages: 6. HP 20. Contact damage 0. Flags A0 (active, hidden). Hitbox 16x32 (contact range [14, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: mole_4a_ai bank0E:6060 -> enemy_destroy_scan bank0E:2959.

Invisible. On its first frame deactivates every active Mole controller ($47) (their spawn guards set to $FF) and itself. Placed at both ends of the mole area.

### $4B Shotman (facing left)

- Stages: 5, 7. HP 20. Contact damage 4. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 24x24 (contact range [18, 20]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 7, leaf 20, bubble 2, quick 4, crash 4, metal 4. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y 00.00. Routine: crazy_cannon_ai bank0E:6065 (+ cannon_fire_shot bank0E:6115).
- Spawns: $4D
- Animations: low: 1 frames x 5 f, 13 sprites; raise: 6 frames x 5 f, 13/13/13/13/14/14 sprites; high: 1 frames x 5 f, 14 sprites; lower: 5 frames x 5 f, 14/13/13/13/13 sprites

Stationary cannon (never turns; $4B faces left, $4C faces right), flags $83, apply_entity_physics_alt. Counter C = x_vel_sub byte. Phase P=0 (barrel low): if anim id != 0 let the animation run (it wraps to 0); at anim id 0 the animation is frozen; when S==0: fire a LOW shot, C++; if C==6 -> P=1 (no wait), else S=31 (one shot every 32 frames). The very first shot happens on the spawn frame. P=1 (barrel high): the animation runs (barrel raises through anim ids 0-5) until anim id 5, then is frozen there; when S==0: fire a HIGH shot, C--; if C==0 -> P=0 (the animation resumes: barrel lowers through anim ids 6-10 and wraps to 0) else S=31. LOW shot: SFX $25, spawn $4D at (x+8 facing right / x-8 facing left, y), x_vel = ((rng & $1F) + $60)/24 px/f = 4.00..5.29, y_vel=+0x02.D4 (2.83 up). HIGH shot: spawn at (x+-12, y-12), x_vel = ((rng & $23) + $18)/48 px/f (0.50, 0.52, 0.54, 0.56, 1.17, 1.19, 1.21 or 1.23), y_vel=+0x04.E6 (4.90 up). Both shots use gravity. So: 6 flat fast lobs, raise barrel, 6 high slow lobs, lower, repeat. HP 20, buster 4 (3/5 hits). Contact 4.

### $4C Shotman (facing right)

- Stages: 5. HP 20. Contact damage 4. Flags C3 (active, facing_right, weapon_collidable, contact_damage). Hitbox 24x24 (contact range [18, 20]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 7, leaf 20, bubble 2, quick 4, crash 4, metal 4. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y 00.00. Routine: crazy_cannon_ai bank0E:6065.
- Spawns: $4D
- Animations: low: 1 frames x 5 f, 13 sprites; raise: 6 frames x 5 f, 13/13/13/13/14/14 sprites; high: 1 frames x 5 f, 14 sprites; lower: 5 frames x 5 f, 14/13/13/13/13 sprites

Identical to $4B but its spawn flags are $C3 (facing right), so its sprite is h-flipped and it fires to the right.

### $4D Shotman shell

- Stages: 5, 7. HP 20. Contact damage 2. Flags 85 (active, gravity, contact_damage). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: null AI kerog_physics_rts bank0E:3199.
- Animations: shell: 1 frames x 1 f, 1 sprites

Flags $85 (contact + gravity, not shootable). Ballistic: velocity from the Shotman, gravity 0.254 px/f^2, no terrain collision, despawns off-screen. Contact damage: contact_damage_to_player_tbl[$4D] (see field).

### $4E Sniper Armor

- Stages: 4, 5. HP 20. Contact damage 8. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 32x56 (contact range [22, 36]).
- Weapon damage (Difficult; Normal x2): buster 1, atomic 20, air 7, leaf 7, bubble 0, quick 4, crash 4, metal 0. Buster hits to kill: Normal 10, Difficult 20.
- Initial velocity: x 00.00, y 00.00. Routine: sniper_armor_ai bank0E:6171.
- Spawns: $35, $4F
- Animations: stand: 1 frames x 9 f, 31 sprites; crouch_jump: 3 frames x 9 f, 31/31/34 sprites; air: 1 frames x 9 f, 34 sprites; land: 1 frames x 9 f, 31 sprites

Walking mech with Sniper Joe inside; 32x56 hitbox, flags $83 (no gravity while idle). Phase P ($0110+slot), timer S. P=0, S=0: stands; the animation runs (9 frames per anim id) and when it reaches anim id 2 it jumps: flags=$87 (gravity), face player, y_vel=+0x04.78 (4.47 px/f up), x_vel=0x01.C9 (1.79 px/f) toward the player, P=1. P=0, S>0: S--; the animation is frozen on anim id 0 once it wraps there. P=1 (airborne): anim id held at 2; check_horiz_tile_collision(dx=15, dy=28); when falling and the feet hit a solid tile: SFX $21, anim id 3, velocity 0, gravity off, S=62, P=0 (wait 62 frames then jump again). EXCEPTION: if player_y - armor_y == 16 exactly (player standing on the same floor) it instead sets S=18, P=2 and starts shooting. P=2..6 (shooting, anim frozen on anim id 0): when S==0: SFX $25, face player, spawn a bullet $35 at its own position with velocity table[P]: P=2 y=-0x04.96 x=0x06.8C; P=3 y=-0x03.60 x=0x07.4E; P=4 y=-0x02.78 x=0x07.9A; P=5 y=-0x01.EE x=0x07.C2; P=6 y=-0x00.A8 x=0x07.D2 (negative y = downward; all about 8 px/f, a fan sweeping from 35 deg down to almost level); then S=18 and P++; after the P=6 shot: P=0, S=63. On death (killed by a weapon; not when merely scrolled off) it spawns a Sniper Joe ($4F) at its position with S=126. HP 20, buster 1 (10 hits Normal / 20 Difficult). Contact 8.

### $4F Sniper Joe (ejected pilot)

- Stages: 4, 5. HP 20. Contact damage 4. Flags 8F (active, shield, gravity, weapon_collidable, contact_damage). Hitbox 24x24 (contact range [18, 20]).
- Weapon damage (Difficult; Normal x2): buster 2, atomic 20, air 4, leaf 7, bubble 4, quick 4, crash 2, metal 2. Buster hits to kill: Normal 5, Difficult 10.
- Initial velocity: x 00.00, y 02.D4. Routine: sniper_joe_ai bank0E:6304.
- Spawns: $35
- Animations: shield: 1 frames x 5 f, 9 sprites; shoot: 1 frames x 5 f, 9 sprites

Spawned from a destroyed Sniper Armor with flags $8F (gravity, shield bit 3 = deflects buster) and init y_vel +0x02.D4 (2.83 px/f up): it pops up and falls back. Every frame: face the player, anim_frame=0 (animation is AI-driven only), check_horiz_tile_collision(dx=11, dy=12) (no x velocity: it never walks). anim id 0 (shield up): S counts down (starts 126); at 0: anim id 1, S=31, clear shield bit. anim id 1 (shooting): every time S reaches 0: SFX $25, spawn bullet $35 with x_vel 2.00 px/f horizontal in its facing, then S=31; after the 3rd shot: anim id 0, S=126, shield on again. HP 20, buster 2 (5/10 hits), deflects buster while shielded. Contact 4.

### $50 Scworm nest (pipe)

- Stages: 4, 5. HP 20. Contact damage 2. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 16x8 (contact range [14, 12]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 20, leaf 20, bubble 7, quick 4, crash 4, metal 20. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y 00.00. Routine: scworm_nest_ai bank0E:6359.
- Spawns: $51
- Animations: idle: 1 frames x 1 f, 2 sprites

Stationary 16x8 pipe mouth; never moves (apply_entity_physics_alt). Timer S starts 0. Each frame: if S==0 -> S=32 and try to spawn: only if fewer than 3 Scworms ($51) are active AND |dx| to the player < 72 px (entity_face_player, which also turns the nest toward the player). The worm spawns at the nest position with y-12 and its timer S=31. Then S is decremented (period: one spawn attempt every 32 frames). Killable (HP 20, buster 4 -> 3 hits Normal / 5 Difficult); killing it stops the worms.

### $51 Scworm (worm)

- Stages: 4, 5. HP 20. Contact damage 2. Flags 83 (active, weapon_collidable, contact_damage). Hitbox 12x16 (contact range [12, 16]).
- Weapon damage (Difficult; Normal x2): buster 4, atomic 20, air 20, leaf 20, bubble 7, quick 4, crash 4, metal 20. Buster hits to kill: Normal 3, Difficult 5.
- Initial velocity: x 00.00, y 00.00. Routine: scworm_worm_ai bank0E:6387.
- Animations: emerge: 6 frames x 3 f, 1/1/1/1/1/1 sprites; wriggle: 4 frames x 3 f, 3/3/3/3 sprites; vanish: 5 frames x 3 f, 3/4/4/4/1 sprites

Spawned by the nest at nest(x, y-12), S=31, phase P=0, flags $83 (no gravity), velocity 0. P=0: sits in the nest; S decrements; when S hits 0: flags=$87 (gravity on), face the player, d = max(0, |dx| - (rng & 31)); x_vel = d/32 px/f (16-bit: d<<3 as 8.8), y_vel = +4.00 (up). P=1. This is a ballistic lob (gravity 0.254 px/f^2, airtime about 31.5 f) that lands about d px away, i.e. at or a bit short of the player. P=1: check_horiz_tile_collision(dx=5, dy=8) every frame (lands on floors, stops at walls); once it is falling (y_vel<0) and the floor probe hits a solid tile: S=93, P=2. P>=2: no movement (apply_entity_physics_alt); S counts 93 frames while the wriggle animation loops; afterwards the animation is no longer clamped, runs through anim ids 10-14 (puff) and the def's terminating frame 0 deactivates it. Animation clamp in P<=1 and while S>0: whenever anim_id reaches 10 it is reset to 6 (loop anim ids 6-9). Contact 2 damage; HP 20, buster 4.

### $52 Press shaft collider

- Stages: 6. HP 20. Contact damage 8. Flags A1 (active, hidden, contact_damage). Hitbox 6x64 (contact range [9, 40]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: press_retract_ai bank0E:6457.

Invisible (flags $A1, contact only) 6x64 hitbox at press (x, y-40) for 43 frames while the press rests on the floor; S counts down and it deactivates at 0. Contact 8.

### $56 Palette changer (Crash Man sky)

- Stages: 7. HP 20. Contact damage 10. Flags A0 (active, hidden). Hitbox 64x96 (contact range [38, 56]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: neo_metall_flip_ai bank0E:6523 (label misnamed).

Invisible stage gimmick. On its first frame (non-Wily stage) deletes itself (guard $FF, so it re-fires when re-entered) and writes 8 bytes into BG palettes 2-3 (palette_ram+8..15) from stage_palette_entries[(screen-$0A)*8]: screen $0A: 0F 39 18 12 / 0F 39 18 01; $0B: 0F 39 18 01 / 0F 39 18 01; $0C: 0F 39 18 01 / 0F 39 18 0F (the background darkens step by step as you climb).

### $57 Crash Bomber wall (16x32)

- Stages: 5. HP 20. Contact damage 0. Flags 92 (active, solid_tile_entity, weapon_collidable). Hitbox 8x32 (contact range [10, 24]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 10, metal 0. Immune to buster.
- Initial velocity: x F0.E0, y 00.00. Routine: entity_init_timer_short bank0E:4864.
- Animations: wall: 1 frames x 1 f, 8 sprites

Persistent (secondary list) breakable wall. Flags $92: bit 4 = acts as a solid tile for the player's tile collision (lookup_cached_tile: solid where (px & $F0) == (x & $F0) and (py & $E0) == (y & $E0), i.e. a 16x32 cell), bit 1 = weapon collidable. Collision value S=1 (solid). Only Crash Bomber hurts it (crash table 10, x2 on Normal = 20 = one bomb on Normal, two on Difficult). Once destroyed it stays destroyed until the stage is restarted (its HP is saved in ent_child_hp).

### $76 Large health energy

- Stages: 4, 5, 7. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_large bank0E -> pickup_check_state.
- Animations: item: 2 frames x 5 f, 4/4 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

### $77 Small health energy

- Stages: 4, 5, 6, 7. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 0, atomic 0, air 0, leaf 0, bubble 0, quick 0, crash 0, metal 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_small bank0E -> pickup_check_state.
- Animations: item: 2 frames x 5 f, 1/1 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

### $78 Large weapon energy

- Stages: 4, 5. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_large bank0E -> pickup_check_state.
- Animations: item: 2 frames x 5 f, 4/4 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

### $79 Small weapon energy

- Stages: 4, 5, 6, 7. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 8x8 (contact range [10, 12]).
- Weapon damage (Difficult; Normal x2): buster 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_small bank0E -> pickup_check_state.
- Animations: item: 2 frames x 5 f, 1/1 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

### $7A E-Tank

- Stages: 4, 5, 6, 7. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_large bank0E -> pickup_check_state.
- Animations: item: 2 frames x 5 f, 4/4 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

### $7B 1-Up

- Stages: 4, 5, 6, 7. HP 20. Contact damage 0. Flags 81 (active, contact_damage). Hitbox 16x16 (contact range [14, 16]).
- Weapon damage (Difficult; Normal x2): buster 0. Immune to buster.
- Initial velocity: x 00.00, y 00.00. Routine: pickup_setup_large bank0E -> pickup_check_state.
- Animations: item: 1 frames x 1 f, 4 sprites

Placed (secondary list): flags $81, S=0 -> stays put (apply_simple_physics) until collected; once collected it never respawns until the stage is restarted (ent_child_hp cleared). Dropped by a killed enemy (item_drop_rng): flags $84, y_vel +2.00, S=1; falls with gravity, lands via check_horiz_tile_collision (large dx=7 dy=8, small dx=3 dy=4), then flags $81 and it vanishes after 250 frames. Collected on player contact (types >= $76 skip damage). Large health +10, small +2, large weapon +10, small +2 (MM2 values), E-Tank, 1-Up.

