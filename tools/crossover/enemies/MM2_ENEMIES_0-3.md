# MM2 enemies and stage gimmicks: Heat, Air, Wood, Bubble (MM2 stages 0-3)

Data: `mm2_stage0-3.json` (same folder). Source: Mega Man 2 (USA) ROM + the labelled disassembly in `mm2/` (AI in bank0E, engine in bank0F; file offset of a bank0E/0F address = addr + 0x30010). Behaviour text was written from the disassembly; every sprite frame was checked in fceux (see Verification).

## Engine rules shared by all objects

- **Spawn lists.** Each stage bank has a primary list (`$B600/$B700/$B800/$B900` = screen/x/y/type, sorted by screen then x, $FF-terminated, shared with the paired Wily stage) and a secondary "persistent" list (`$BA00/$BA40/$BA80/$BAC0`) for doors, walls and placed items. The JSON keeps only the Robot Master part of each list (primary entries before checkpoint slot 3's scan index, `$BB0C+3`).
- **When objects spawn.** `entity_spawn_scan` ($D658) runs every frame. Scrolling right, an entry spawns the moment its (screen, x) is at or left of the camera's right edge (scroll+255). Scrolling left, it spawns when it is at or right of the left edge. Each entry spawns once per crossing. A guard byte holds its list index while the object lives. On death or despawn the guard is set to $FF, so a killed enemy returns the next time its spawn point scrolls out of view and back in. It does not return while the spawn point stays on screen. A room change (vertical scroll or door) clears everything and fills the new view. There are 16 enemy slots; when they are full, spawning fails silently. Secondary entries keep their HP in RAM (`$0140+index`): a collected item or destroyed wall stays gone until you lose a life.
- **Despawn.** An object that moves with physics dies when its screen-relative x is below 8 or at least 248, or when y is $F0 or more. A static object dies when it is on a different 256-px screen from the camera.
- **HP and damage.** Every enemy has 20 HP. Weapon damage comes from per-weapon tables (`weapon_damage_base`), doubled on Normal. Contact damage comes from `contact_damage_to_player_tbl` and is the same on both difficulties. After a hit, Mega Man gets 111 i-frames.
- **Collision.** A hit happens when |dx| < range_x and |dy| < range_y, measured between the player and object positions. The ranges are indexed by the type's behaviour index. `hitbox` in the JSON is the object box this implies, assuming MM2's player hurt box is 12x16 and the buster shot is 8x8.
- **Physics.** Speeds are whole.sub px per frame. Y velocity positive means up. With gravity on, each frame does y_vel -= 0x41/256 (0.254). Gravity is global: it is 0x1F/256 whenever Mega Man is in water (Bubble Man stage), even for an enemy that is not in the water.
- **Drops.** A kill turns the object into explosion $06 and rolls `item_drop_rng`. On Normal: 28% nothing, 10% small weapon, 10% small health, 30% large weapon, 20% large health, 1% 1-up. A dropped item pops up at 2 px/f, falls, can be collected once it lands, and disappears 250 frames later.
- **Sprites.** Each type has one sprite definition: anim ids, each shown for `ticks+1` frames. AIs hold or force anim ids; see `anim_usage`. Frames are drawn facing left. When facing right, every sprite gets hflip toggled and x' = -x-8. Tiles $A0-$FF (CHR $0A00-$0FFF) and sprite palettes 2-3 are reloaded per room (`$B42C[room]`). `rooms[]` in the JSON lists each room's pages and palettes, and each object carries its room.
- **Air Man stage only.** The renderer sets the behind-BG priority bit on every enemy sprite (`render_priority_fix` $CCE5), so clouds hide enemies.

## Stage 0: Heat Man

Rooms (screen ranges): 0: 0-7, 1: 8-8, 2: 9-19, 3: 20-20, 4: 21-21, 5: 22-22, 6: 23-23. Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-20-38 / 0F-0F-11-30 / 0F-0F-29-37 (palettes 2-3 change per room; see the JSON).

**Objects** (list order; P = primary, S = secondary; screen:x,y type):

`P0 1:112,16 2B` `P1 1:240,16 2B` `P2 2:144,16 2B` `P3 2:168,88 21` `P4 2:232,120 21` `P5 3:72,72 21` `P6 3:136,104 21` `P7 3:216,152 21` `P8 4:40,88 21` `P9 4:136,88 21` `P10 4:232,56 21` `P11 5:72,88 21` `P12 5:200,88 21` `P13 7:120,152 46` `P14 7:152,88 46` `P15 8:72,200 46` `P16 8:104,55 53` `P17 8:120,87 55` `P18 8:168,71 54` `P19 8:168,119 53` `P20 9:184,88 21` `P21 9:232,120 21` `P22 A:56,167 53` `P23 A:88,72 21` `P24 A:168,103 54` `P25 A:168,151 53` `P26 B:8,136 21` `P27 B:56,120 21` `P28 B:104,72 21` `P29 B:168,167 53` `P30 B:216,72 21` `P31 C:72,119 55` `P32 C:72,167 53` `P33 C:152,72 21` `P34 C:216,183 53` `P35 E:104,184 46` `P36 E:232,119 53` `P37 F:24,119 53` `P38 F:72,71 54` `P39 F:72,119 53` `P40 F:120,71 53` `P41 F:168,119 53` `P42 F:216,71 54` `P43 F:216,119 53` `P44 10:8,71 53` `P45 10:56,71 53` `P46 10:104,103 53` `P47 10:152,103 53` `P48 10:200,103 53` `P49 10:248,103 53` `P50 11:40,103 53` `P51 11:88,119 53` `P52 11:136,103 53` `P53 11:184,87 53` `P54 11:232,71 53` `P55 12:24,151 53` `P56 12:72,151 53` `P57 12:120,103 54` `P58 12:120,151 53` `P59 12:168,119 53` `P60 12:216,103 53` `P61 14:80,148 4E` `S0 B:184,175 2D` `S1 C:88,143 2D` `S2 C:232,175 2D` `S3 11:184,168 7B` `S4 15:248,111 2F` `S5 15:248,143 2F` `S6 16:248,111 2F` `S7 16:248,143 2F` `S8 17:8,111 2F` `S9 17:8,143 2F`

| id | name | buster hits N/D | contact | hitbox | routine |
|---|---|---|---|---|---|
| 21 | Telly spawner (invisible) | - | - | 16x32 | telly_spawn_ai $A485 |
| 22 | Telly (homing canister) | 1/1 | 2 | 16x16 | telly_ai $A4A6 |
| 2B | Fly Boy spawner (invisible) | - | - | 16x32 | fly_boy_spawn_ai $A70D |
| 2C | Fly Boy (propeller robot) | 3/5 | 4 | 16x32 | fly_boy_ai $A72E |
| 2D | Destructible pillar (Crash-Bomber wall, 16x64 collision block) | immune | - | 8x32 | entity_init_timer_short $A7D7 |
| 2F | Boss shutter door (collision part) | - | - | 16x32 | entity_init_timer_long $A7D3 |
| 35 | Generic enemy shot (Sniper Joe / Sniper Armor pellet) | - | 2 | 8x8 | kerog_physics_rts $982B |
| 46 | Springer | immune | 4 | 16x16 | springer_ai $B01B |
| 4E | Sniper Armor (Sniper Joe in walker mech) | 10/20 | 8 | 32x56 | sniper_armor_ai $B2F0 |
| 4F | Sniper Joe (unarmored, from the Sniper Armor) | 5/10 | 4 | 24x24 | sniper_joe_ai $B421 |
| 53 | Appearing block A (Yoku block), first-appear delay 126 frames | - | - | 16x32 | appear_block_a_ai $B569 |
| 54 | Appearing block B (Yoku block), first-appear delay 188 frames | - | - | 16x32 | appear_block_b_ai $B56D |
| 55 | Appearing block C (Yoku block), first-appear delay 251 frames | - | - | 16x32 | appear_block_c_ai $B571 |
| 7B | 1-up | - | - | 16x16 | ickup $BCA9 |

**Gimmicks and notes:**

- **Appearing blocks $53/$54/$55** (Yoku blocks, screens 8 and $0A-$12): each is a 16x16 sprite block. While visible, it is solid like a map tile at (x&$F0, y&$F0) through the cached-tile collision path, so the player stands on it and is blocked by it. It writes no BG tiles. A, B and C differ only in the first-appear delay: 126, 188 or 251 frames after the block spawns. After that, every block is visible for 125 frames and hidden for 125 (period 250). It plays sound $3C on appearing, and anim ids 0-4 play once to materialise it before id 5 holds. When it vanishes, a player standing on it falls. Each block times itself from its own spawn moment, so the sequence the player sees comes from the A/B/C mix and where the blocks are placed.
- **$2D pillar** (secondary list, screens $0B/$0C): only Crash Bomber hurts it, and its HP persists. It is drawn as a 16x32 sprite block and its solid region is 16x64. It is reachable only with Crash Bomber, so it is mostly irrelevant to a port.
- Spawners: **$2B** keeps Fly Boys coming (at most 2 alive, one attempt every 125 frames). **$21** keeps Tellys coming (at most 3, one attempt every 218 frames). The cap of 3 was seen in fceux at checkpoint screen 9.

## Stage 1: Air Man

Rooms (screen ranges): 0: 0-9, 1: 10-10, 2: 11-19, 3: 20-20, 4: 21-21. Sprite palettes for room 0: 21-0F-2C-11 / 0F-0F-20-38 / 0F-0F-27-30 / 0F-0F-16-27 (palettes 2-3 change per room; see the JSON).

**Objects** (list order; P = primary, S = secondary; screen:x,y type):

`P0 1:72,155 40` `P1 1:248,171 41` `P2 2:152,107 40` `P3 3:72,139 41` `P4 3:232,139 40` `P5 4:192,32 3E` `P6 5:96,96 3E` `P7 6:0,56 3E` `P8 6:64,64 3E` `P9 6:128,8 39` `P10 6:208,64 3E` `P11 7:144,48 37` `P12 A:56,92 50` `P13 A:184,156 50` `P14 C:72,155 40` `P15 C:184,123 41` `P16 E:0,8 39` `P17 E:128,80 36` `P18 F:16,48 37` `P19 10:240,80 36` `P20 11:96,48 36` `P21 12:176,48 37` `P22 13:192,8 39` `S0 2:110,8 42` `S1 3:30,8 43` `S2 3:190,8 42` `S3 A:128,8 42` `S4 A:128,8 43` `S5 13:248,79 2F` `S6 13:248,111 2F` `S7 14:248,79 2F` `S8 14:248,111 2F` `S9 15:8,79 2F` `S10 15:8,111 2F`

| id | name | buster hits N/D | contact | hitbox | routine |
|---|---|---|---|---|---|
| 2F | Boss shutter door (collision part) | - | - | 16x32 | entity_init_timer_long $A7D3 |
| 36 | Matasaburo (fan fiend) | 3/5 | 6 | 32x32 | matasaburo_wind_push $AB89 |
| 37 | Pipi spawner (invisible) | - | - | 16x32 | pipi_spawn_ai $ABA4 |
| 38 | Pipi (bird carrying an egg) | 1/1 | 4 | 16x16 | pipi_ai $AC12 |
| 39 | Pipi despawner (invisible trigger) | - | - | 16x32 | pipi_despawn_ai $AC8F |
| 3A | Pipi egg | - | - | 16x16 | pipi_egg_ai $AC96 |
| 3B | Egg shell half (cosmetic) | - | - | 8x8 | kerog_physics_rts $982B |
| 3C | Copipi (chick) | 1/1 | 2 | 8x8 | copipi_ai $AD30 |
| 3D | Kaminari Goro (lightning robot riding the cloud) | 2/3 | 4 | 24x24 | kaminari_cloud_ai $AD4C |
| 3E | Kaminari Goro cloud (rideable platform) - the disassembly calls it 'Kaminari Goro' | - | - | 24x8 | kaminari_goro_ai $ADA3 |
| 3F | Kaminari bolt (lightning) | - | 2 | 16x16 | kerog_physics_rts $982B |
| 40 | Goblin / Air Tikki (palette group A) | - | - | 80x80 | goblin_ai_init $AE49 |
| 41 | Goblin / Air Tikki (palette group B) | - | - | 80x80 | goblin_ai_init $AE49 |
| 42 | Goblin palette cleanup A (secondary spawn) | - | - | 16x32 | goblin_cleanup_ai $AF81 |
| 43 | Goblin palette cleanup B (secondary spawn) | - | - | 16x32 | goblin_cleanup_ai $AF81 |
| 44 | Goblin Horn | immune | 2 | 16x16 | goblin_horn_ai $AFA1 |
| 45 | Petit Goblin | 1/1 | 2 | 16x16 | petit_goblin_ai $AFE0 |
| 50 | Scworm nest (pipe) | 3/5 | 2 | 16x8 | scworm_nest_ai $B496 |
| 51 | Scworm (worm) | 3/5 | 2 | 12x16 | scworm_worm_ai $B4D0 |

**Gimmicks and notes:**

- **Air Tikki / Goblin $40/$41**: the head is BG map tiles. The player stands on it as normal ground, and it is solid even before it shows. It starts invisible because its BG palette (2 for $40, 3 for $41) is all sky colour. When the player comes within 96 px, it fades in over 4 steps, one every 4 frames. It then puts out horns ($44, contact damage 2): they rise 0.125 px/f for 120 frames, hold 62, then drop 1.25 px/f for 11, repeating every 329 frames. It also releases Petit Goblins ($45) every 64 frames while the player is within 40 px, at most 3 alive. The secondary-list helpers **$42/$43** reset the palette so the next goblin can fade in.
- **Kaminari Goro cloud $3E** (the disassembly swaps the names; $3E is the cloud): a rideable platform 48 px wide whose top is 8 px above its centre. It moves in a 16-step circle at 0.543 px/f, 42 frames per step, period 672 frames, radius about 58 px, counter-clockwise. The player is snapped on top and carried by its X speed. The robot **$3D** rides 20 px above it and throws a bolt **$3F** every 157 frames.
- **Matasaburo $36**: while the player is anywhere to its left, it pushes the player left at 0.637 px/f, using the same code as conveyor belts.
- **Pipi $37->$38->$3A->$3C**: the invisible spawner follows the player. Every 187 frames it sends a Pipi from the screen edge, but only if no Pipi and fewer than 2 Copipi are alive. The egg drops when the player is within 48 px horizontally and bursts into 8 Copipi, each of which aims at the player once. **$39** ends the zone.
- **$50/$51 Scworm** (screen $0A): a nest that launches worms toward the player.

## Stage 2: Wood Man

Rooms (screen ranges): 0: 0-4, 1: 5-5, 2: 6-6, 3: 7-7, 4: 8-8, 5: 9-9, 6: 10-10, 7: 11-15, 8: 16-16, 9: 17-17, 10: 18-18, 11: 19-21, 12: 22-22, 13: 23-23. Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-20-38 / 0F-0F-15-30 / 0F-0F-14-34 (palettes 2-3 change per room; see the JSON).

**Objects** (list order; P = primary, S = secondary; screen:x,y type):

`P0 1:8,72 16` `P1 1:72,104 16` `P2 1:136,72 16` `P3 1:240,144 17` `P4 1:248,24 16` `P5 2:56,24 16` `P6 2:136,40 16` `P7 2:240,160 17` `P8 3:72,104 16` `P9 3:184,72 16` `P10 4:24,72 16` `P11 4:128,176 17` `P12 4:152,72 16` `P13 5:56,120 16` `P14 5:96,136 16` `P15 5:128,104 16` `P16 6:172,8 1C` `P17 7:172,8 1C` `P18 8:204,8 1C` `P19 A:80,72 16` `P20 A:120,104 16` `P21 C:48,8 39` `P22 C:112,224 1D` `P23 C:240,224 1D` `P24 D:64,48 37` `P25 D:176,48 37` `P26 D:224,224 1D` `P27 E:112,224 1D` `P28 E:240,8 39` `P29 10:72,176 17` `P30 11:192,176 17` `P31 12:56,176 17` `P32 13:0,8 20` `P33 14:16,8 1E` `P34 14:176,8 1E` `P35 15:192,8 20` `S0 6:184,111 2E` `S1 6:184,143 2E` `S2 7:184,79 2E` `S3 7:184,111 2E` `S4 8:216,47 2E` `S5 8:216,79 2E` `S6 15:248,79 2F` `S7 15:248,111 2F` `S8 16:248,79 2F` `S9 16:248,111 2F` `S10 17:8,79 2F` `S11 17:8,111 2F`

| id | name | buster hits N/D | contact | hitbox | routine |
|---|---|---|---|---|---|
| 16 | Batton (bat) | 1/2 | 4 | 24x16 | batton_ai $9E81 |
| 17 | Robbit (rabbit) | 5/10 | 4 | 24x24 | robbit_ai $9F22 |
| 18 | Robbit carrot shot | - | 2 | 8x8 | kerog_physics_rts $982B |
| 19 | Friender flame head / hitbox (child of $1C; FIRE_PROJ_A) | 10/20 | 8 | 24x44 | friender_flame_ai $9FD1 |
| 1A | Friender tail/ember sprite (child of $1C; FIRE_PROJ_B) | - | - | 24x16 | friender_flame2_ai $A136 |
| 1B | Friender fireball | - | 4 | 8x8 | fireball_ai $A154 |
| 1C | Friender (Hot Dog) - controller / body drawn into the background | - | - | 24x44 | friender_ai $A169 |
| 1D | Monking (monkey) | 2/3 | 4 | 32x32 | monking_ai $A2F4 |
| 1E | Kukku spawner (invisible) | - | - | 16x32 | kukku_spawner_ai $A3ED |
| 1F | Kukku (Cook, running/hopping chicken) | 5/10 | 4 | 16x32 | kukku_body_ai $A446 |
| 20 | Kukku despawner | - | - | 16x32 | kukku_despawn_ai $A47E |
| 2E | Friender solid body block (invisible collision entity, secondary spawn list) | - | - | 16x32 | entity_init_timer_short $A7D7 |
| 2F | Boss shutter door (collision part) | - | - | 16x32 | entity_init_timer_long $A7D3 |
| 37 | Pipi spawner (invisible) | - | - | 16x32 | pipi_spawn_ai $ABA4 |
| 38 | Pipi (bird carrying an egg) | 1/1 | 4 | 16x16 | pipi_ai $AC12 |
| 39 | Pipi despawner (invisible trigger) | - | - | 16x32 | pipi_despawn_ai $AC8F |
| 3A | Pipi egg | - | - | 16x16 | pipi_egg_ai $AC96 |
| 3B | Egg shell half (cosmetic) | - | - | 8x8 | kerog_physics_rts $982B |
| 3C | Copipi (chick) | 1/1 | 2 | 8x8 | copipi_ai $AD30 |

**Gimmicks and notes:**

- **Friender $1C** (screens 6-8, one per room): falls in at 8 px/f, then draws a 64x64 dog into the BG, one 32x32 block per frame. The head/hitbox child **$19** holds the HP (10/20 buster hits), breathes bursts of 3, 6 or 9 fireballs **$1B**, and flashes BG palette 3 when hit. **$1A** is a cosmetic sprite. On death it fires 6-8 rounds of 5 explosions, then erases the BG tiles. **$2E** (secondary list) are invisible solid 16x32 blocks that make the dog's body solid. They are removed for good when the Friender dies.
- **Batton $16** hangs (shield up, deflects the buster) and swoops, re-aiming every 15 frames at 0.512 px/f. **Monking $1D** rises from y=224 to a branch and leaps at the player. **Kukku $1E/$1F/$20**: only one spawner runs at a time; it spawns a bird 120 px right of the player every 31 frames, and $20 ends the zone. **Robbit $17** hops and shoots carrots $18.
- Pipi spawner and terminator pairs also appear here (screens $0C-$0E).

## Stage 3: Bubble Man

Rooms (screen ranges): 0: 0-4, 1: 5-5, 2: 6-6, 3: 7-7, 4: 8-14, 5: 15-19, 6: 20-20, 7: 21-21. Sprite palettes for room 0: 11-0F-2C-11 / 0F-0F-20-38 / 0F-0F-29-30 / 0F-0F-15-30 (palettes 2-3 change per room; see the JSON).

**Objects** (list order; P = primary, S = secondary; screen:x,y type):

`P0 1:80,112 0C` `P1 1:208,80 0C` `P2 2:176,80 0C` `P3 2:240,136 13` `P4 3:32,120 13` `P5 3:96,104 13` `P6 3:160,120 13` `P7 3:208,88 13` `P8 5:92,52 0A` `P9 5:108,148 0A` `P10 5:180,100 0A` `P11 7:68,52 0A` `P12 7:124,116 0A` `P13 7:140,164 0A` `P14 9:8,88 00` `P15 9:24,112 00` `P16 9:40,72 00` `P17 9:56,152 00` `P18 9:208,8 05` `P19 A:208,8 03` `P20 C:112,8 03` `P21 D:128,8 05` `P22 E:0,104 00` `P23 E:16,136 00` `P24 F:144,144 0C` `P25 10:48,112 0C` `P26 10:160,8 09` `P27 11:160,8 07` `P28 12:144,8 07` `P29 13:160,8 09` `S0 9:16,8 11` `S1 9:112,176 02` `S2 9:120,120 0F` `S3 9:136,160 10` `S4 9:192,8 11` `S5 E:47,8 11` `S6 E:80,176 02` `S7 E:88,120 0F` `S8 E:104,160 10` `S9 E:224,8 11` `S10 13:248,79 2F` `S11 13:248,111 2F` `S12 14:248,79 2F` `S13 14:248,111 2F` `S14 15:8,79 2F` `S15 15:8,111 2F`

| id | name | buster hits N/D | contact | hitbox | routine |
|---|---|---|---|---|---|
| 00 | Shrink (shrimp, stage-placed) | 2/3 | 2 | 16x32 | shrink_ai_preamble $948D |
| 01 | Shrink (spawned by Anko) | 2/3 | 2 | 16x32 | shrink_ai_preamble $948D |
| 02 | Anko mouth (Shrink spawner) | - | - | 16x32 | anko_spawner_ai_entry $9523 |
| 03 | M-445 spawner (jellyfish generator) | - | - | 24x24 | anko_seg_entry $9555 |
| 04 | M-445 (jellyfish) | 1/1 | 2 | 24x24 | m445_ai_entry $95D7 |
| 05 | M-445 spawner terminator | - | - | 24x24 | enemy_destroy_setup $964E |
| 07 | Claw spawner (crab generator) | - | - | 24x24 | claw_ai_entry $9675 |
| 08 | Claw (crab, falls from the ceiling) | 1/1 | 4 | 24x16 | claw_var_ai_entry $96E5 |
| 09 | Claw spawner terminator | - | - | 24x16 | stage_trans_ai $976F |
| 0A | Tanishi (shelled snail) | 1/2 | 4 | 24x24 | tanishi_ai_main $9776 |
| 0B | Tanishi bare snail (ejected) | 1/2 | 4 | 24x24 | kerog_physics_rts $982B |
| 0C | Kerog (big frog) | 5/10 | 4 | 24x24 | kerog_ai_entry $982F |
| 0D | Petit Kerog (froglet) | 1/1 | 1 | 8x8 | kerog_child_collision_check $988F |
| 0F | Anko head / lantern (damageable part of the BG-drawn anglerfish) | 5/10 | 12 | 32x16 | boss_ai_init_entry $98E3 |
| 10 | Anko animated part (eye/teeth sprite) | immune | 12 | 80x64 | anko_10_ai $9A43 |
| 11 | Anko palette restore trigger | - | - | 24x24 | anko_11_ai $9A65 |
| 13 | Crumble / drop block (rideable) | - | - | 24x24 | crumble_block_ai $9C5B |
| 2F | Boss shutter door (collision part) | - | - | 16x32 | entity_init_timer_long $A7D3 |

**Gimmicks and notes:**

- **Drop block $13** (screens 2-3): rideable, 48 px wide, top 8 px above y. After the player has stood on it for 6 frames in total (the count never resets), it falls with gravity and passes through terrain.
- **Anko lantern fish** (screens 9 and $0E, secondary list): $11 (palette trigger), $02 (Shrink spawner at the mouth, hidden), $0F (damageable lantern/core, 5/10 hits, contact 12), $10 (animated part, contact 12, 80x64 box), $11. The body is BG tiles in BG palette 2. Killing it fades that palette to water blue with 5 bursts of explosions. The Shrinks it spawns are type $01.
- Generator zones: **$03** spawns M-445 jellyfish **$04** (one every 75 frames, at most 3) and **$05** ends it. **$07** spawns Claw crabs **$08** (one every 93 frames, at most 2) and **$09** ends it. Both generators follow the player's x and spawn at y=8.
- **Kerog $0C** spits 3 Petit Kerogs **$0D** at 1.633, 2.551 and 4.082 px/f whenever none are alive. **Tanishi $0A** walks, turns at walls and ledges, and sheds its shell (spawning **$0B**) when it survives a hit.
- Gravity drops to 0x1F/256 for every object whenever Mega Man is underwater.

## Shared pickups

$76 large health (+10), $77 small health (+2), $78 large weapon, $79 small weapon, $7A E-Tank, $7B 1-up. Heat Man's only placed item is a 1-up at screen $11 (secondary list). The other three stages place no items in their Robot Master part.

## Verification

- All 67 types' sprite definitions were checked in fceux 2.6.6, 285 anim frames in 377 OAM checks: every frame of each type, a facing-right copy of anim 0, and the Pipi types in both Air and Wood. In each test the object was injected into enemy slot $1F, and its anim id was forced at `render_weapon_normal` ($CEF9). To get the right enemy CHR set and palettes, the room-0 CHR set index `$B42C` was patched in fceux's loaded ROM image.
- Every OAM entry matched the JSON (y, tile, attribute, x, including the facing-right mirroring). Every tile file offset matched CHR-RAM byte for byte. The sprite palettes matched palette RAM for every room tested.
- In natural play, the Heat Man start (Fly Boy spawner $2B at screen 1, x112, y16) and checkpoint screen 9 (two Telly spawners, at most 3 Tellys) matched the placements.

## Unverified / caveats

- Behaviour (speeds, timers, state machines) comes from reading the disassembly, cross-checked only by the observations above. Timings such as the Anko death sequence (about 123 frames) and Friender explosion offsets are worked out from the code, not measured.
- $2D Crash pillar: the 16x64 solid region versus its 16x32 sprite was not seen in play.
- Air Man: not checked in play that the invisible goblin heads are solid, or that the Matasaburo wind also pushes mid-air.
- The hitbox size assumes MM2's player hurt box is 12x16, derived from the range tables. `contact_range`/`buster_range` in the JSON are the exact MM2 values.
