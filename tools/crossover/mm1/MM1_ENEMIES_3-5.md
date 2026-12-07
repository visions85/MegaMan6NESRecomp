# MM1 enemies and stages 3-5 (Fire, Elec, Guts)

**Stage order = MM1 stage id order ($31): 3 Fire Man, 4 Elec Man, 5 Guts Man. The stage data bank equals the stage id (mapped at $8000; fixed bank 7 at $C000).**

Machine-readable data: `mm1_stage3-5.json` (keys copy `mm5_stage4-7.json`; differences in section 1). ROM: Mega Man (USA).nes, CRC32 5DED683E, SHA-1 2f88381557339a14c20428455f6991c1eb902c99 (UNROM, 8 x 16 KB PRG, CHR-RAM). **All file offsets include the 16-byte iNES header**: bank n, CPU a in $8000-$BFFF -> 0x10 + n*0x4000 + (a-$8000); fixed bank 7 -> 0x1C010 + (a-$C000). References are `bb:$addr` (16 KB bank) or `F:$addr` (fixed bank). No ROM bytes are copied here: tables give offsets and decoded values only.

Engine rules (coordinates, y sign, gravity, despawn, contact and weapon tests, death, drops, RNG) are R1's (`MM1_ENEMIES_0-2.md`, `mm1_stage0-2.json` engine{}). This file adds what stages 3-5 need (section 2) and compares each MM1 routine or format with MM2 (MM2 addresses from `../enemies/mm2_stage*.json` and the mm2 disassembly) and with the mod (`src/`). Framework agreements followed (MM1_FRAMEWORK.md section 11): `mm1_anim` in frames.sequence, MM5-style keys, damage rows in MM1 weapon id `$5F` order (P C I B F E G; Magnet Beam never collides). Item names follow R4 (`mm1_weapons.json` items). Sources: mm1-plasticsmoke disassembly (fixed/*, bank05 AI, ENGINE.md, DATA_REFERENCE.md), lsmmega object names, and my own reads of the ROM. Not run in an emulator.

## 1. Format notes

- **rooms**: room descriptor stage $8C71+r: low 5 bits extra screens, $20 right link, $80 up link, $40 down link; a descriptor with bits 7-5 clear = boss room (end). screens = [first, last]; scroll inside a room is always horizontal; exit = how the next room is entered. sprite_palettes = SP0-SP3 (SP2/SP3 colours 1-3 from the room column record). collision_types = 16x16 cells x4 (8x8 tiles) by MM1 class after the F:$CD46 remap.
- **objects**: bank 6 lists (pointer 6:$A452 + 2*stage): 4-byte records screen, x, y, type; screen $FF ends. y $FF = multi-spawner, y $FE = activate, type $FF = CHR stream. index = record index (live list $7B-$8A).
- **types**: keyed by MM1 AI type ($06E0) hex. weapon_damage keys follow R4 (MM1 weapon id order P C I B F E G); weapon_damage_raw is the same 7 values in $5F order (the dmg1 order of MM1_FRAMEWORK section 11, Magnet Beam omitted: it never hits). hitbox = 2 x the half extents.
- **frames**: frames.sequence[]: mm1_anim (= type, anim id $FF path) + state (= frame slot), also anim_id/frame_index for the MM2 reader; duration = rate+1; sprites x/y = top-left offset from the object origin drawn facing LEFT (6:$843A / 6:$833A); facing right = x -> -x-8 with hflip toggled (6:$853A); tile = file offset of the 16-byte tile; chr = sprite tile id (PPU $0000 + chr*16); behind = attr bit5.
- **Keys that differ from MM5**: `mm1_anim` replaces `mm5_anim` (gen_enemy_data.py `mm3_anims` must accept it; `anim_id`/`frame_index` are also present so the MM2 reader path works unchanged). `mm1_id` replaces `mm5_id`. weapon_damage keys are R4 names: buster, rolling_cutter, ice_slasher, hyper_bomb, fire_storm, thunder_beam, super_arm. New per-type keys: `initial_ctrl` (the per-type counter seed 6:$A40C), `hitbox_half`, `score`, `mm2_match`, `sprite_chr_pages`, `frames_chr_area`. New per-stage keys: `overrides` (collision override records), `kinds` (kind count vs the framework cap of 30), `bulk_chr`, `boss_palette`, `flash_palette`, `demo_walk_input`. Rooms carry `column_record` (sprite CHR pages + SP2/SP3) instead of MM5 `palette_record`/`bg_chr`.
- **No pseudo ids.** Every child (bullets $2D, sparks $2B, pickaxe $2E, shrapnel $28, open Watcher $2A, block sprite $27, explosion $1B) is a real MM1 AI type and is listed under types with `parent`. R1 and I need no shared pseudo-id range.

## 2. Engine facts used by stages 3-5 (read from code)

- **spawner**: F:$D896 spawns records whose (screen, x) crosses the leading camera edge; the live-record list $7B-$8A blocks duplicates. A despawned or killed enemy frees its record, so it respawns when the record re-enters (no killed flags).
- **despawn**: 5:$BE49 motion_tick: despawn as soon as the entity leaves the camera 256-px window horizontally; entities without gravity/collide also despawn when they leave vertically.
- **room_reset**: 5:$A105 on every room change: all entities and the live list cleared. Elec: override records 0-7 back to type 0. Fire: records 0-14 restored and the palette cycler $32 respawned in slot $10 while camera_screen < $0F.
- **ice_freeze**: Ice Slasher deals 0 to every enemy type, but outside boss fights a hit sets ent_timer = $FF (255-frame freeze: no motion, no animation).
- **no_tink**: damage 0 = no hp loss, shot consumed, hit sound $1B; no generic tink. guarded_hit_clank 5:$AFA3 (Met, Pickelman) sound $1D.
- **death**: 5:$BEE9: becomes type $1B, frees its record, score = F:$FE4E[type] BCD x100, drop roll vs 5:$BF3E.
- **iframes**: contact damage F:$FE89[type]; the player then gets 111 i-frames ($55 = $6F).
- **sprites_behind_bg**: F:$D328: Fire screens 8-9, y $4C-$68: sprites drawn behind the BG (lava pit).
- **pause_trick**: MM1 pause trick (re-applying damage/i-frames on unpause) only noted; not modelled.
- **no_etanks**: MM1 has no E-tanks; the death roll has no E-tank outcome.
- **multi-spawner** (record y = $FF, F:$DB02): type from F:$DB53 = {$00, $09, $06, $0E}[record]; each list is a run of (delay to the next, x offset from the camera, y); used by Guts ($00 Blader, screens $0A/$0B), Elec ($06 Watcher, screens 3/4/9/$0B) and Fire ($0E fireball, screen $0B).
- **activate** (record y = $FE): sets flag bit3 on the live entity of that type; type 9 also gets ctrl $40 and yvel 4, type $1F yvel 4. Fire uses one (screen $0E, type $08) to stop the Killer Bomb respawns.
- **CHR stream** (record type $FF): F:$C6B0 + 2*y = (destination PPU page, packed source ref); 16 tiles are uploaded when the record is crossed. Guts screens 5 and 6 swap PPU $0900-$0AFF (Blader art, then Pickelman art).
- **lift platform spawner** (record type $2C, Guts): three platforms from 7-byte records at F:$DAE6.
- **collision overrides** (stage $8E00): count, then 6-byte records (type, screen, x1, y1, x2, y2), copied to $0721; a cell inside x1 <= x < x2, y1 <= y < y2 (0 = unbounded) takes the record type: 0 off, 1 solid, 2 Guts block (liftable; $82 for the player), 3 door entry (forces $26 = 2), 4 door (does not block enemies). Flame pillars (Fire) and the appearing blocks (Elec) toggle their records at run time.
- **room transitions** (5:$A560): horizontal 63 steps of 4 px; vertical column builds; one CHR column step per transition step; the new room column record (sprite CHR $0800-$0CFF + SP2/SP3 colours) is applied on the transition and on a checkpoint respawn only. Transition permission masks 5:$938B (left) / $938F (right).
- **stage start**: player x $80, y 4, teleports down to F:$C51A[stage + checkpoint group]; READY $C0 frames; walk-in demo input 5:$9380 (Fire 00, Elec $10, Guts 00); music 5:$9394 (Fire $07, Elec $09, Guts $0A), boss $0D.
- **boss doors**: 5:$9F02[stage] = corridor screen (door 1 opens when it is crossed, boss palette 5:$9F0D + 16*stage is loaded); 5:$9EF7[stage] = door 2 screen ($FF = none); door 3 opens in the boss controller phase 2. Door column lists: stage $8F80 + {F:$D06E, $D07C, $D087}[stage]; strips stage $8F40, attributes $8F70; one strip every 6 frames with sound $24, then $FE.
- **palette animation**: only Fire (type $32 object, F:$F3BD): every 8 frames BG row 3 colours 1-3 rotate through F:$F3F2. Elec and Guts have none.
- **death roll** 5:$BEE9: rng mod 100 vs 5:$BF3E thresholds (99, 97, 95, 80, 65, 12): <12 nothing (12%), 12-64 bonus pearl $3C (53%), 65-79 weapon small $3D (15%), 80-94 life small $3E (15%), 95-96 weapon big $3F (2%), 97-98 life big $40 (2%), 99 1UP $41 (1%). No E-tank exists in MM1. Pickups spawn with flags $13 and vel row $1C.

### MM2 comparison (MM1 -> MM2 address, reuse)

| MM1 | MM2 | same? |
|---|---|---|
| blocks stage $8000 (4 x 16x16 per 32x32: TL BL TR BR), attr $8300, screens via grid index $8C00 + pointer $8C30 (64 bytes column-major) | blocks $8000, attr $8400, layouts $8500 + 64*screen (direct) | format identical; MM1 adds the grid indirection (screens can share grids) |
| collision = tile byte bits 7-6, remap F:$CD46[4*stage + bits] | bits 7-6, stage_collision_table (bank0F) | same scheme; MM1 classes 0 air 1 solid 2 ladder 3 spike 4 wall 5 ice; no ladder top, no water/conveyor |
| rooms stage $8C71 (bits: $20 right, $80 up, $40 down; low 5 = extra screens) | room flags $B400 | equivalent; MM1 has no backtrack flag (transition masks 5:$938B/$938F) |
| spawner F:$D896, 4-byte bank-6 records, live list $7B-$8A, killed = record freed | entity_spawn_scan bank0F:3160, $B600-$B900 lists, guard $FF | same rule: enemies respawn on scroll-back; MM1 has no secondary (persistent) list, placed items respawn too |
| entities 32 slots stride $20 at $0400; y vel + = up; gravity yvel -= $40 (0.25) | stride $20 arrays; y vel + = up; gravity 0x00.41 | same sign and near-same gravity |
| contact: F:$FB38/$FC06 half extents vs player +-7 x +-11; damage F:$FE89 | contact_range per type incl. player 6x8 | MM1 boxes are pure enemy halves (no player size folded in) |
| weapon damage F:$FC51.. (7 tables by $5F id), 0 = shot consumed, no tink | per-weapon tables, shield bit deflects | MM1 has no shield bit: Met/Pickelman clank by code (guarded_hit_clank 5:$AFA3, sound $1D) |
| death 5:$BEE9 -> type $1B, drop roll 5:$BF3E, score F:$FE4E | death_explode_ai bank0E $9671 -> type $06, item_drop_rng | MM1 adds score and bonus pearls; different odds; MM2 drops vanish after 250 frames |
| anim $FF path 6:$8770 -> list -> 6:$8650/$8750 -> (count, layout, tile/attr pairs) -> 6:$82AA -> Y 6:$833A, X 6:$843A/$853A | sprite defs by anim id, facing left, x' = -x-8 | same drawing convention (facing left, mirrored x = -x-8) |
| sprite CHR: 256-byte PRG pages to fixed PPU pages: bulk list stage $8D00 at start, room column records stage $8D80 (5 pages = tiles $80-$CF + SP2/SP3) on transitions | six 256-byte pages per room to $1A00 + palettes 2-3 | the MM2 load_room page loop fits; MM1 also streams 16-tile pages mid-room (type $FF records) |

Reuse in the mod (`src/`):

- **Guts lift $2C** <- `mm6_enemies_metal.c:371 ai_rail_lift` (MM2 $12 rail lift): same 40-px ride range (MM1 |dx| <= 20) and rider-by-delta; add MM1 speed 1.0, the path bounds and the tilt gaps that drop the player.
- **Met $01** <- `mm6_enemies_metal.c:318 ai_met` (MM2 $34 Neo Metall, 3 shots of $35): MM1 Met does not walk and uses different shot rows; keep the hide/clank/fire skeleton.
- **Appearing blocks $10/$27** <- `mm6_enemies_heat.c:91 appearing_block` (MM2 $53-$55 Yoku, cls $50 solid): MM1 drives them from one generator program per screen (5:$B486) and the override records.
- **Killer Bomb respawn / Watcher and Blader multi-spawners** <- `mm6_enemies_heat.c:18 ai_telly_spawner` pattern (MM2 $21 Telly spawner).
- **Screw Bombers $05/$16** <- `mm6_enemies_quick.c:219 ai_shotman` (MM2 $4B/$4C volleys) for the fan of shots.
- **Changkey $31** <- `mm6_enemies_quick.c:166 ai_changkey_maker` (MM2 $23/$24): MM2 Changkey is the MM1 one reused as a thrown fireball; MM1 Changkeys rise from the lava in a group of 3.
- **$2D / $2B / $28 / $2E shots** <- `mm6_enemies_heat.c ai_shot` (MM2 $35 straight shot); the pickaxe needs gravity.
- Everything else (Gabyoall, Big Eye / Kamadoma jumpers, Watcher, Blader, Pickelman, beams, pillars, track fireball) needs a C port; the MM1 numbers are below.

## Stage 3: Fire Man (bank $03, music $07)

Fire Man: 20 screens (0-19) in 9 rooms; kinds 03, 05, 08, 0C, 0E, 0F, 16, 18, 31, 32 + children 28, 2D = 12 (cap 30); items 3E, 3F, 40.

Gimmicks:

- Flame pillars ($0F, 15 records): 120-frame rise/hold/sink cycle, lethal on contact (3), immune to all weapons. An Ice Slasher hit freezes a pillar for 255 frames and turns its collision override record into a solid block (a platform). Override records 0-14 are these pillars (type 1 with an empty y range until frozen).
- Lava: plain BG with the palette cycler $32 (BG row 3, every 8 frames). There is no lava collision class: the pits are bottomless (death by falling). Fire class 6 (tile bits 3) has no handler found and acts as air (40 cells on screens 8-10, uncertain).
- Sprites behind the BG on screens 8-9, y $4C-$68 (F:$D328): the lava pit hides the track fireballs.
- Track fireballs $0E (screens $0A-$0B): fixed paths, plus a multi-spawner of 4 fireballs on $0B.
- Fire nozzle flames $18 and long fire beams $0C on screen 5 (the beam blinker, $3F on / $50 off).
- Changkeys $31 jump out of the lava pits in threes (screens 2, 7, 8, 9, $0A, $0E).
- Killer Bomb $08 endless respawn on screen $0C until the activate record on screen $0E.
- Screw Bombers floor $05 (screens 0-1) and ceiling $16 (screens $10-$12).

Tables (stage bank $03, file offsets): blocks $8000 (0x0C010), block attr $8300 (0x0C310), screen->grid $8C00 (0x0CC10), grid pointers $8C30 (0x0CC40), rooms $8C71 (0x0CC81), palettes $8CA0 (0x0CCB0), bulk CHR $8D00 (0x0CD10), screen->column record $8D40 (0x0CD50), column records $8D80 (0x0CD90), overrides $8E00 (0x0CE10), door strips $8F40 (0x0CF50), door attr $8F70 (0x0CF80), door lists $8F80 (0x0CF90). Object list 06:$A677 (0x1A687), 55 records.

Palettes (03:$8CA0): BG 0F 30 10 06 / 0F 1B 0B 00 / 0F 27 16 06 / 0F 26 16 06; sprites 0F 2C 11 0F / 0F 20 38 0F / 0F 27 15 0F / 0F 30 11 0F; flash set 0F 30 10 06 / 0F 20 10 00 / 0F 27 16 06 / 0F 30 10 16. Boss palette (05:$9F3D): 0F 30 10 06 / 0F 1B 0B 00 / 0F 27 16 06 / 0F 26 16 06.

Bulk sprite/BG CHR at stage start (stage $8D00): $0800 <- 02:$9E00 (0x09E10); $0900 <- 02:$9F00 (0x09F10); $0A00 <- 02:$B700 (0x0B710); $0B00 <- 02:$9E00 (0x09E10); $0C00 <- 02:$9F00 (0x09F10); $0D00 <- 02:$B800 (0x0B810); $0E00 <- 00:$B600 (0x03610); $0F00 <- 02:$9700 (0x09710); $0000-$07FF <- 00:$9000 (0x01010); BG $1000-$1FFF from the same list.

Start: screen 0, room 0, x $80, y 4, teleport down to landing y $B4 (F:$C51A). Demo walk input 0x00.

Checkpoint 1: reached at screen 8 -> restart screen 8, room 4, bounds [8, 10], spawn window index 34, landing y $94.

Checkpoint 2: reached at screen 16 -> restart screen 16, room 7, bounds [16, 18], spawn window index 51, landing y $94.

Boss doors: corridor screen 15 (door 1), door 2 screen 18; door lists door1 03:$8F80 [[240, 0], [240, 1], [236, 0], [236, 1]], door2 03:$8F89 [[240, 2], [240, 3], [236, 4], [236, 5]], door3 03:$8F92 [[12, 6], [12, 7], [16, 6], [16, 7]].

Collision map (F:$CD52 [tile byte >> 6]): bits 0 -> class 0 air (MM6 air); bits 1 -> class 1 solid (MM6 wall); bits 2 -> class 2 ladder (MM6 ladder); bits 3 -> class 6 class 6 (no handler found: behaves as air) (MM6 air).

| room | descriptor | screens | exit | grids | SP2 / SP3 | sprite CHR $0800-$0CFF | door | collision cells |
|---|---|---|---|---|---|---|---|---|
| 0 | 82 | 0-2 | up | 00 01 02 | 0F 27 15 0F / 0F 30 11 0F | bulk list |  | air 2100, ladder 112, solid 860 |
| 1 | 80 | 3-3 | up | 03 | 0F 27 15 0F / 0F 30 11 0F | 03:$8D8B: 02:$9E00 02:$BF00 02:$B700 02:$B100 02:$9000 |  | air 488, ladder 60, solid 476 |
| 2 | 42 | 4-6 | down | 04 05 06 | 0F 27 15 0F / 0F 30 11 0F | 03:$8D8B: 02:$9E00 02:$BF00 02:$B700 02:$B100 02:$9000 |  | air 1872, ladder 36, solid 1164 |
| 3 | 40 | 7-7 | down | 07 | 0F 27 15 0F / 0F 30 11 0F | 03:$8D8B: 02:$9E00 02:$BF00 02:$B700 02:$B100 02:$9000 |  | air 380, ladder 44, solid 600 |
| 4 | 82 | 8-10 | up | 08 09 0A | 0F 27 15 0F / 0F 30 11 0F | 03:$8D8B: 02:$9E00 02:$BF00 02:$B700 02:$B100 02:$9000 |  | air 2060, class 6 (no handler found: behaves as air) 40, ladder 84, solid 888 |
| 5 | 80 | 11-11 | up | 0B | 0F 27 15 0F / 0F 30 11 0F | 03:$8D8B: 02:$9E00 02:$BF00 02:$B700 02:$B100 02:$9000 |  | air 396, ladder 64, solid 564 |
| 6 | 23 | 12-15 | right | 0C 01 0D 0E | 0F 27 15 0F / 0F 30 11 0F | 03:$8D96: 02:$9E00 02:$BF00 02:$B700 02:$9800 02:$9C00 |  | air 3028, ladder 76, solid 992 |
| 7 | 22 | 16-18 | right | 0F 0F 10 | 0F 27 15 0F / 0F 30 11 0F | 03:$8D80: 02:$9E00 02:$BF00 02:$B700 02:$9E00 02:$9F00 | door 1 (entering from screen 15) | air 2304, solid 768 |
| 8 | 00 | 19-19 | boss room (end) | 11 | 0F 20 15 0F / 0F 27 15 0F | 03:$8DA1: 00:$A400 00:$A500 00:$A600 02:$9600 02:$9000 | door 2 (boss room, entering from screen 18) | air 576, solid 448 |

Collision override records (03:$8E00 (count) + 6-byte records (type, screen, x1, y1, x2, y2); x1<=x<x2, y1<=y<y2, 0 = unbounded):

| # | type | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 0 | 1 solid | 02 | 70-80 | C0-C0 |
| 1 | 1 solid | 03 | 30-40 | A0-A0 |
| 2 | 1 solid | 03 | 50-60 | E0-E0 |
| 3 | 1 solid | 04 | 70-80 | A0-A0 |
| 4 | 1 solid | 04 | 90-A0 | E0-E0 |
| 5 | 1 solid | 06 | 50-60 | A0-A0 |
| 6 | 1 solid | 06 | 70-80 | 80-80 |
| 7 | 1 solid | 07 | 90-A0 | E0-E0 |
| 8 | 1 solid | 07 | D0-E0 | E0-E0 |
| 9 | 1 solid | 08 | 50-60 | E0-E0 |
| 10 | 1 solid | 08 | 90-A0 | C0-C0 |
| 11 | 1 solid | 09 | F0-00 | E0-E0 |
| 12 | 1 solid | 0A | 30-40 | C0-C0 |
| 13 | 1 solid | 0F | B0-C0 | C0-A0 |
| 14 | 1 solid | 0F | D0-E0 | C0-C0 |
| 15 | 3 door entry (boss door trigger) | 0F | E0-00 | 60-A0 |
| 16 | 1 solid | 10 | 00-10 | 60-A0 |
| 17 | 3 door entry (boss door trigger) | 12 | F0-00 | 60-A0 |
| 18 | 1 solid | 13 | 00-10 | 60-A0 |

Object list:

| # | screen | x | y | type | room | name |
|---|---|---|---|---|---|---|
| 0 | 00 | 80 | E0 | 32 | 0 | BG palette cycler (Fire) |
| 1 | 00 | 78 | 80 | 05 | 0 | Screw Bomber (floor) |
| 2 | 00 | 78 | 40 | 05 | 0 | Screw Bomber (floor) |
| 3 | 00 | F0 | 40 | 05 | 0 | Screw Bomber (floor) |
| 4 | 01 | 58 | 04 | 05 | 0 | Screw Bomber (floor) |
| 5 | 01 | 68 | 80 | 05 | 0 | Screw Bomber (floor) |
| 6 | 01 | B8 | 40 | 05 | 0 | Screw Bomber (floor) |
| 7 | 02 | 48 | 38 | 40 | 0 | life energy big |
| 8 | 02 | 50 | E0 | 31 | 0 | Changkey (fire jumper) |
| 9 | 02 | 78 | C0 | 0F | 0 | Flame pillar (Fire) |
| 10 | 03 | 28 | 79 | 3E | 1 | life energy small |
| 11 | 03 | 38 | A0 | 0F | 1 | Flame pillar (Fire) |
| 12 | 03 | 48 | B9 | 3E | 1 | life energy small |
| 13 | 03 | 58 | E0 | 0F | 1 | Flame pillar (Fire) |
| 14 | 04 | 78 | C0 | 0F | 2 | Flame pillar (Fire) |
| 15 | 04 | 98 | E0 | 0F | 2 | Flame pillar (Fire) |
| 16 | 04 | E0 | 38 | 3F | 2 | weapon energy big |
| 17 | 04 | F0 | 38 | 3F | 2 | weapon energy big |
| 18 | 05 | 14 | B6 | 18 | 2 | Fire nozzle flame |
| 19 | 05 | 24 | 86 | 18 | 2 | Fire nozzle flame |
| 20 | 05 | 30 | B8 | 0C | 2 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 21 | 05 | 40 | 88 | 0C | 2 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 22 | 05 | C4 | 76 | 18 | 2 | Fire nozzle flame |
| 23 | 05 | E0 | 78 | 0C | 2 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 24 | 06 | 58 | A0 | 0F | 2 | Flame pillar (Fire) |
| 25 | 06 | 78 | 80 | 0F | 2 | Flame pillar (Fire) |
| 26 | 06 | 88 | C9 | 3E | 2 | life energy small |
| 27 | 06 | 98 | C9 | 3E | 2 | life energy small |
| 28 | 06 | A8 | C9 | 3E | 2 | life energy small |
| 29 | 07 | 68 | E0 | 31 | 3 | Changkey (fire jumper) |
| 30 | 07 | 98 | E0 | 0F | 3 | Flame pillar (Fire) |
| 31 | 07 | D8 | E0 | 0F | 3 | Flame pillar (Fire) |
| 32 | 08 | 58 | E0 | 0F | 4 | Flame pillar (Fire) |
| 33 | 08 | 98 | C0 | 0F | 4 | Flame pillar (Fire) |
| 34 | 08 | B0 | E0 | 31 | 4 | Changkey (fire jumper) |
| 35 | 09 | 50 | E0 | 31 | 4 | Changkey (fire jumper) |
| 36 | 09 | F8 | E0 | 0F | 4 | Flame pillar (Fire) |
| 37 | 0A | 38 | C0 | 0F | 4 | Flame pillar (Fire) |
| 38 | 0A | 48 | E0 | 31 | 4 | Changkey (fire jumper) |
| 39 | 0A | D0 | 04 | 0E | 4 | Track fireball (Fire) |
| 40 | 0B | B0 | FF | 0E | 5 | multi-spawner of type 0E (fixed $DB02) |
| 41 | 0C | E0 | A0 | 08 | 6 | Killer Bomb |
| 42 | 0D | 18 | 7C | 03 | 6 | Gabyoall |
| 43 | 0D | D8 | 3C | 03 | 6 | Gabyoall |
| 44 | 0D | F0 | BC | 03 | 6 | Gabyoall |
| 45 | 0E | 28 | 38 | 3F | 6 | weapon energy big |
| 46 | 0E | 80 | FE | 08 | 6 | activate (sets flag bit3 on live type 08) |
| 47 | 0E | 88 | E0 | 31 | 6 | Changkey (fire jumper) |
| 48 | 0E | C8 | E0 | 31 | 6 | Changkey (fire jumper) |
| 49 | 0F | B8 | C0 | 0F | 6 | Flame pillar (Fire) |
| 50 | 0F | D8 | C0 | 0F | 6 | Flame pillar (Fire) |
| 51 | 10 | B0 | 60 | 16 | 7 | Screw Bomber (ceiling) |
| 52 | 11 | 50 | 60 | 16 | 7 | Screw Bomber (ceiling) |
| 53 | 11 | E0 | 60 | 16 | 7 | Screw Bomber (ceiling) |
| 54 | 12 | 60 | 60 | 16 | 7 | Screw Bomber (ceiling) |

## Stage 4: Elec Man (bank $04, music $09)

Elec Man: 24 screens (0-23) in 22 rooms; kinds 02, 03, 06, 09, 0C, 10, 19, 24, 25 + children 27, 2A = 11 (cap 30); items 3D, 40, 42.

Gimmicks:

- Vertical climb: 18 of the 22 rooms are single screens linked upwards ($80); the stage is a tower with one right-scrolling room (19).
- Electric beams: long ($0C/$24, 60 x 12 box) and short ($19/$25) blinkers, $3F frames on / $50 off, sound $13 on the long ones.
- Appearing blocks (screens 5, 6): generator $10 + override records 0-7, blocks last $70 frames, a new one every $3F frames (sound $2C).
- Watcher swarms $06/$2A from multi-spawners (screens 3, 4, 9, $0B).
- Guts blocks (override type 2) on screens $0B, $0C, $0D, $0F block the side path to the Magnet Beam ($42, screen $0C); two more in the boss room ($17).
- Big Eye $09 on screen $13; Kamadoma fleas $02 on screen $0F; Gabyoall $03 on screens 0-1, $0A, $0D.

Tables (stage bank $04, file offsets): blocks $8000 (0x10010), block attr $8300 (0x10310), screen->grid $8C00 (0x10C10), grid pointers $8C30 (0x10C40), rooms $8C71 (0x10C81), palettes $8CA0 (0x10CB0), bulk CHR $8D00 (0x10D10), screen->column record $8D40 (0x10D50), column records $8D80 (0x10D90), overrides $8E00 (0x10E10), door strips $8F40 (0x10F50), door attr $8F70 (0x10F80), door lists $8F80 (0x10F90). Object list 06:$A754 (0x1A764), 59 records.

Palettes (04:$8CA0): BG 0F 20 27 17 / 0F 20 27 21 / 0F 0F 0F 0C / 0F 28 18 08; sprites 0F 2C 11 0F / 0F 20 38 0F / 0F 30 2A 0F / 0F 30 26 0F; flash set 0F 20 27 17 / 0F 20 27 21 / 0F 0F 0F 0C / 0F 20 10 00. Boss palette (05:$9F4D): 0F 20 27 17 / 0F 20 27 21 / 0F 0F 0F 0C / 0F 28 29 18.

Bulk sprite/BG CHR at stage start (stage $8D00): $0800 <- 02:$9B00 (0x09B10); $0900 <- 02:$A400 (0x0A410); $0A00 <- 02:$A500 (0x0A510); $0B00 <- 02:$9800 (0x09810); $0C00 <- 02:$9C00 (0x09C10); $0D00 <- 02:$B800 (0x0B810); $0E00 <- 00:$B600 (0x03610); $0F00 <- 02:$9700 (0x09710); $0000-$07FF <- 00:$9000 (0x01010); BG $1000-$1FFF from the same list.

Start: screen 0, room 0, x $80, y 4, teleport down to landing y $C4 (F:$C51A). Demo walk input 0x10.

Checkpoint 1: reached at screen 7 -> restart screen 7, room 7, bounds [7, 8], spawn window index 19, landing y $94.

Checkpoint 2: reached at screen 20 -> restart screen 20, room 18, bounds [20, 20], spawn window index 52, landing y $94.

Boss doors: corridor screen 19 (door 1), door 2 screen None; door lists door1 04:$8F80 [[240, 0], [240, 1], [236, 0], [236, 1]], door2 04:$8F80 [[240, 0], [240, 1], [236, 0], [236, 1]], door3 04:$8F89 [[120, 2], [120, 3], [152, 2], [152, 3]].

Collision map (F:$CD56 [tile byte >> 6]): bits 0 -> class 0 air (MM6 air); bits 1 -> class 1 solid (MM6 wall); bits 2 -> class 2 ladder (MM6 ladder); bits 3 -> class 0 air (MM6 air).

| room | descriptor | screens | exit | grids | SP2 / SP3 | sprite CHR $0800-$0CFF | door | collision cells |
|---|---|---|---|---|---|---|---|---|
| 0 | 80 | 0-0 | up | 00 | 0F 30 2A 0F / 0F 30 26 0F | bulk list |  | air 536, ladder 16, solid 472 |
| 1 | 80 | 1-1 | up | 01 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 572, ladder 44, solid 408 |
| 2 | 80 | 2-2 | up | 01 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 572, ladder 44, solid 408 |
| 3 | 80 | 3-3 | up | 02 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 656, ladder 76, solid 292 |
| 4 | 80 | 4-4 | up | 02 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 656, ladder 76, solid 292 |
| 5 | 80 | 5-5 | up | 03 | 0F 30 27 0F / 0F 30 26 0F | 04:$8DA1: 02:$A200 02:$B000 02:$B100 02:$9900 02:$9C00 |  | air 688, ladder 44, solid 292 |
| 6 | 80 | 6-6 | up | 04 | 0F 30 27 0F / 0F 30 26 0F | 04:$8DA1: 02:$A200 02:$B000 02:$B100 02:$9900 02:$9C00 |  | air 436, ladder 68, solid 520 |
| 7 | 81 | 7-8 | up | 05 06 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 1728, ladder 32, solid 288 |
| 8 | 80 | 9-9 | up | 07 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 512, ladder 96, solid 416 |
| 9 | 80 | 10-10 | up | 08 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 480, ladder 96, solid 448 |
| 10 | 80 | 11-11 | up | 09 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 584, ladder 76, solid 364 |
| 11 | 80 | 12-12 | up | 0A | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 496, ladder 80, solid 448 |
| 12 | 80 | 13-13 | up | 10 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 488, ladder 116, solid 420 |
| 13 | 80 | 14-14 | up | 11 | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 392, ladder 128, solid 504 |
| 14 | 80 | 15-15 | up | 12 | 0F 30 15 0F / 0F 30 26 0F | 04:$8DB7: 02:$A200 02:$9F00 02:$B100 02:$9900 02:$9C00 |  | air 504, ladder 88, solid 432 |
| 15 | 81 | 16-17 | up | 05 06 | 0F 30 26 0F / 0F 30 26 0F | 04:$8D8B: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 1728, ladder 32, solid 288 |
| 16 | 80 | 18-18 | up | 0B | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 540, ladder 36, solid 448 |
| 17 | 20 | 19-19 | right | 0C | 0F 30 15 0F / 0F 30 26 0F | 04:$8D96: 02:$9B00 02:$B000 02:$B100 02:$9900 02:$9C00 |  | air 680, ladder 16, solid 328 |
| 18 | 80 | 20-20 | up | 0D | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 | door 1 (entering from screen 19) | air 744, ladder 24, solid 256 |
| 19 | 80 | 21-21 | up | 0E | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 704, ladder 64, solid 256 |
| 20 | 80 | 22-22 | up | 0E | 0F 30 2A 0F / 0F 30 26 0F | 04:$8D80: 02:$9B00 02:$A400 02:$A500 02:$9900 02:$9C00 |  | air 704, ladder 64, solid 256 |
| 21 | 00 | 23-23 | boss room (end) | 0F | 0F 27 15 0F / 0F 30 26 0F | 04:$8DAC: 00:$AC00 00:$AD00 00:$AE00 00:$AF00 02:$9400 |  | air 600, ladder 16, solid 408 |

Collision override records (04:$8E00 (count) + 6-byte records (type, screen, x1, y1, x2, y2); x1<=x<x2, y1<=y<y2, 0 = unbounded):

| # | type | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 0 | 0 off (air) | 05 | 40-50 | 50-60 |
| 1 | 0 off (air) | 05 | 60-70 | 70-80 |
| 2 | 0 off (air) | 05 | 90-A0 | 70-80 |
| 3 | 0 off (air) | 05 | B0-C0 | 50-60 |
| 4 | 0 off (air) | 06 | 90-A0 | C0-D0 |
| 5 | 0 off (air) | 06 | A0-B0 | C0-D0 |
| 6 | 0 off (air) | 06 | B0-C0 | C0-D0 |
| 7 | 0 off (air) | 06 | C0-D0 | C0-D0 |
| 8 | 2 Guts block (liftable) | 0B | 80-A0 | 80-A0 |
| 9 | 2 Guts block (liftable) | 0C | 60-80 | 60-80 |
| 10 | 2 Guts block (liftable) | 0C | 80-A0 | 60-80 |
| 11 | 2 Guts block (liftable) | 0C | A0-C0 | 60-80 |
| 12 | 2 Guts block (liftable) | 0D | 80-A0 | 80-A0 |
| 13 | 2 Guts block (liftable) | 0F | C0-E0 | 60-80 |
| 14 | 3 door entry (boss door trigger) | 13 | E0-00 | 60-A0 |
| 15 | 1 solid | 14 | 00-10 | 60-A0 |
| 16 | 2 Guts block (liftable) | 17 | 20-40 | A0-C0 |
| 17 | 2 Guts block (liftable) | 17 | 40-60 | A0-C0 |
| 18 | 1 solid | 17 | 60-A0 | C0-E0 |

Object list:

| # | screen | x | y | type | room | name |
|---|---|---|---|---|---|---|
| 0 | 00 | 28 | 5C | 03 | 0 | Gabyoall |
| 1 | 00 | 68 | 9C | 03 | 0 | Gabyoall |
| 2 | 00 | D8 | 7C | 03 | 0 | Gabyoall |
| 3 | 01 | 58 | 7C | 03 | 1 | Gabyoall |
| 4 | 01 | 98 | 9C | 03 | 1 | Gabyoall |
| 5 | 01 | D8 | 58 | 40 | 1 | life energy big |
| 6 | 02 | 90 | 88 | 0C | 2 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 7 | 02 | C0 | A8 | 24 | 2 | Long beam (Elec) |
| 8 | 03 | 10 | FF | 06 | 3 | multi-spawner of type 06 (fixed $DB02) |
| 9 | 04 | 10 | FF | 06 | 4 | multi-spawner of type 06 (fixed $DB02) |
| 10 | 05 | 10 | 80 | 10 | 5 | Appearing-block generator (Elec) |
| 11 | 06 | 10 | 80 | 10 | 6 | Appearing-block generator (Elec) |
| 12 | 06 | 30 | 77 | 19 | 6 | Short beam (Elec, vertical) |
| 13 | 06 | 50 | CC | 3D | 6 | weapon energy small |
| 14 | 06 | 60 | CC | 3D | 6 | weapon energy small |
| 15 | 06 | 70 | CC | 3D | 6 | weapon energy small |
| 16 | 06 | D0 | 37 | 25 | 6 | Short beam (Elec, delayed) |
| 17 | 07 | 70 | B7 | 19 | 7 | Short beam (Elec, vertical) |
| 18 | 07 | D0 | D7 | 25 | 7 | Short beam (Elec, delayed) |
| 19 | 07 | F0 | C8 | 40 | 7 | life energy big |
| 20 | 09 | 10 | FF | 06 | 8 | multi-spawner of type 06 (fixed $DB02) |
| 21 | 0A | 28 | 3C | 03 | 9 | Gabyoall |
| 22 | 0A | 38 | 7C | 03 | 9 | Gabyoall |
| 23 | 0A | 68 | 5C | 03 | 9 | Gabyoall |
| 24 | 0A | 90 | 97 | 25 | 9 | Short beam (Elec, delayed) |
| 25 | 0A | C0 | 38 | 0C | 9 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 26 | 0A | C0 | 78 | 24 | 9 | Long beam (Elec) |
| 27 | 0B | 10 | FF | 06 | 10 | multi-spawner of type 06 (fixed $DB02) |
| 28 | 0B | 90 | 37 | 19 | 10 | Short beam (Elec, vertical) |
| 29 | 0B | 90 | B7 | 19 | 10 | Short beam (Elec, vertical) |
| 30 | 0C | D0 | 78 | 42 | 11 | Magnet Beam |
| 31 | 0D | 38 | 7C | 03 | 12 | Gabyoall |
| 32 | 0D | 68 | 5C | 03 | 12 | Gabyoall |
| 33 | 0D | 68 | BC | 03 | 12 | Gabyoall |
| 34 | 0D | 90 | 37 | 19 | 12 | Short beam (Elec, vertical) |
| 35 | 0D | C0 | 58 | 0C | 12 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 36 | 0D | C0 | 98 | 24 | 12 | Long beam (Elec) |
| 37 | 0E | 30 | 58 | 0C | 13 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 38 | 0E | 30 | 98 | 24 | 13 | Long beam (Elec) |
| 39 | 0E | C0 | 38 | 0C | 13 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 40 | 0F | 40 | 78 | 0C | 14 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 41 | 0F | 40 | B8 | 24 | 14 | Long beam (Elec) |
| 42 | 0F | 98 | 78 | 02 | 14 | Kamadoma (flea) |
| 43 | 0F | D8 | 58 | 02 | 14 | Kamadoma (flea) |
| 44 | 10 | 70 | D7 | 19 | 15 | Short beam (Elec, vertical) |
| 45 | 10 | D0 | D7 | 25 | 15 | Short beam (Elec, delayed) |
| 46 | 12 | 60 | 88 | 0C | 16 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 47 | 12 | 80 | A8 | 24 | 16 | Long beam (Elec) |
| 48 | 12 | D0 | 37 | 19 | 16 | Short beam (Elec, vertical) |
| 49 | 12 | D0 | 57 | 19 | 16 | Short beam (Elec, vertical) |
| 50 | 13 | 90 | D7 | 19 | 17 | Short beam (Elec, vertical) |
| 51 | 13 | B0 | 8C | 09 | 17 | Big Eye |
| 52 | 13 | D0 | B7 | 25 | 17 | Short beam (Elec, delayed) |
| 53 | 15 | 80 | 38 | 0C | 19 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 54 | 15 | 80 | 78 | 24 | 19 | Long beam (Elec) |
| 55 | 15 | 80 | B8 | 0C | 19 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 56 | 16 | 80 | 38 | 0C | 20 | Long beam (Elec, delayed) / Fire "thrower" beam |
| 57 | 16 | 80 | 78 | 24 | 20 | Long beam (Elec) |
| 58 | 16 | 80 | B8 | 0C | 20 | Long beam (Elec, delayed) / Fire "thrower" beam |

## Stage 5: Guts Man (bank $05, music $0A)

Guts Man: 19 screens (0-18) in 7 rooms; kinds 00, 01, 09, 15, 2C, 2F, 30 + children 2D, 2E = 9 (cap 30); items 3D, 3E, 40, 41.

Gimmicks:

- Rail lifts $2C (screens 0-4): three platforms on three rails (y $47, $87, $C7), 1 px/f; the rails have gaps where the platform tilts and the player drops into the pit. Lift sound on ($2F) / off ($30) triggers.
- Guts blocks (override type 2) in the boss room ($12, records 3-4): floor blocks of the boss room marked liftable (not checked in play).
- Mid-room CHR streams on screens 5 and 6 (type $FF records): Blader art, then Pickelman art at PPU $0900-$0AFF.
- Blader multi-spawners on screens $0A and $0B (3 Bladers each, $31/$23 frames apart).
- Pickelmen $15 on screens 7-9 (pickaxe arcs), Big Eye $09 on screen $0D, Mets $01 at the start and the end (screens 0-1, $0F-$11).
- Spike cells (class 3) at the pit bottoms (Guts remaps tile bits 2 to spikes; no ladders in this stage).

Tables (stage bank $05, file offsets): blocks $8000 (0x14010), block attr $8300 (0x14310), screen->grid $8C00 (0x14C10), grid pointers $8C30 (0x14C40), rooms $8C71 (0x14C81), palettes $8CA0 (0x14CB0), bulk CHR $8D00 (0x14D10), screen->column record $8D40 (0x14D50), column records $8D80 (0x14D90), overrides $8E00 (0x14E10), door strips $8F40 (0x14F50), door attr $8F70 (0x14F80), door lists $8F80 (0x14F90). Object list 06:$A841 (0x1A851), 33 records.

Palettes (05:$8CA0): BG 0F 26 17 07 / 0F 30 10 02 / 0F 26 17 02 / 0F 37 27 17; sprites 0F 2C 11 0F / 0F 20 38 0F / 0F 30 2A 0F / 0F 30 27 0F; flash set 0F 30 20 10 / 0F 30 10 02 / 0F 26 17 02 / 0F 37 27 17. Boss palette (05:$9F5D): 0F 26 17 07 / 0F 30 10 02 / 0F 26 17 02 / 0F 37 27 17.

Bulk sprite/BG CHR at stage start (stage $8D00): $0800 <- 02:$9B00 (0x09B10); $0900 <- 02:$AB00 (0x0AB10); $0A00 <- 02:$AC00 (0x0AC10); $0B00 <- 02:$A300 (0x0A310); $0C00 <- 02:$9A00 (0x09A10); $0D00 <- 02:$B800 (0x0B810); $0E00 <- 00:$B600 (0x03610); $0F00 <- 02:$9700 (0x09710); $0000-$07FF <- 00:$9000 (0x01010); BG $1000-$1FFF from the same list.

Start: screen 0, room 0, x $80, y 4, teleport down to landing y $B4 (F:$C51A). Demo walk input 0x00.

Checkpoint 1: reached at screen 10 -> restart screen 10, room 1, bounds [10, 10], spawn window index 20, landing y $54.

Checkpoint 2: reached at screen 15 -> restart screen 15, room 5, bounds [15, 17], spawn window index 29, landing y $94.

Boss doors: corridor screen 14 (door 1), door 2 screen 17; door lists door1 05:$8F80 [[240, 0], [240, 1], [236, 0], [236, 1]], door2 05:$8F89 [[240, 2], [240, 3], [236, 2], [236, 3]], door3 05:$8F92 [[12, 4], [12, 5], [16, 4], [16, 5]].

Collision map (F:$CD5A [tile byte >> 6]): bits 0 -> class 0 air (MM6 air); bits 1 -> class 1 solid (MM6 wall); bits 2 -> class 3 spike (instant death) (MM6 spike); bits 3 -> class 0 air (MM6 air).

| room | descriptor | screens | exit | grids | SP2 / SP3 | sprite CHR $0800-$0CFF | door | collision cells |
|---|---|---|---|---|---|---|---|---|
| 0 | 49 | 0-9 | down | 00 01 02 03 04 00 05 00 06 07 | 0F 30 2A 0F / 0F 30 27 0F | bulk list |  | air 7468, solid 2744, spike (instant death) 28 |
| 1 | 40 | 10-10 | down | 08 | 0F 30 2A 0F / 0F 30 27 0F | 05:$8D80: 02:$9B00 02:$AB00 02:$AC00 02:$AB00 02:$9A00 |  | air 552, solid 472 |
| 2 | 40 | 11-11 | down | 09 | 0F 30 2A 0F / 0F 30 27 0F | 05:$8D80: 02:$9B00 02:$AB00 02:$AC00 02:$AB00 02:$9A00 |  | air 456, solid 560, spike (instant death) 8 |
| 3 | 40 | 12-12 | down | 19 | 0F 30 2A 0F / 0F 30 27 0F | 05:$8D80: 02:$9B00 02:$AB00 02:$AC00 02:$AB00 02:$9A00 |  | air 440, solid 576, spike (instant death) 8 |
| 4 | 21 | 13-14 | right | 0A 0B | 0F 30 11 0F / 0F 30 27 0F | 05:$8D96: 02:$9B00 02:$B000 02:$B100 02:$9900 02:$9A00 |  | air 1128, solid 920 |
| 5 | 22 | 15-17 | right | 0C 0C 0D | 0F 30 2A 0F / 0F 30 27 0F | 05:$8D8B: 02:$A000 02:$A800 02:$A900 02:$AB00 02:$9A00 | door 1 (entering from screen 14) | air 2304, solid 768 |
| 6 | 00 | 18-18 | boss room (end) | 0E | 0F 27 15 0F / 0F 37 27 17 | 05:$8DA1: 00:$9C00 00:$9D00 00:$9E00 00:$9F00 01:$BE00 | door 2 (boss room, entering from screen 17) | air 680, solid 344 |

Collision override records (05:$8E00 (count) + 6-byte records (type, screen, x1, y1, x2, y2); x1<=x<x2, y1<=y<y2, 0 = unbounded):

| # | type | screen | x1-x2 | y1-y2 |
|---|---|---|---|---|
| 0 | 3 door entry (boss door trigger) | 0E | E0-00 | 60-A0 |
| 1 | 1 solid | 0F | 00-10 | 60-A0 |
| 2 | 3 door entry (boss door trigger) | 11 | F0-00 | 60-A0 |
| 3 | 2 Guts block (liftable) | 12 | 20-40 | A0-C0 |
| 4 | 2 Guts block (liftable) | 12 | 40-60 | A0-C0 |
| 5 | 1 solid | 12 | 00-10 | 60-A0 |

Object list:

| # | screen | x | y | type | room | name |
|---|---|---|---|---|---|---|
| 0 | 00 | 80 | FF | 2C | 0 | multi-spawner of type 2C (fixed $DB02) |
| 1 | 00 | D0 | 98 | 01 | 0 | Metall (Met) |
| 2 | 00 | F8 | 80 | 30 | 0 | Lift sound off (Guts) |
| 3 | 01 | 30 | 78 | 01 | 0 | Metall (Met) |
| 4 | 01 | 70 | 58 | 01 | 0 | Metall (Met) |
| 5 | 01 | FC | 80 | 2F | 0 | Lift sound on (Guts) |
| 6 | 04 | 58 | 80 | 2F | 0 | Lift sound on (Guts) |
| 7 | 05 | 01 | 08 | FF | 0 | CHR upload (16 tiles) -> $0900 from 02:$AB00 (0x0AB10) |
| 8 | 05 | 40 | 0A | FF | 0 | CHR upload (16 tiles) -> $0A00 from 02:$AC00 (0x0AC10) |
| 9 | 05 | 60 | 80 | 30 | 0 | Lift sound off (Guts) |
| 10 | 05 | 6C | 4C | 00 | 0 | Bunby Heli (Blader) |
| 11 | 05 | A4 | 8C | 00 | 0 | Bunby Heli (Blader) |
| 12 | 05 | B4 | 5C | 00 | 0 | Bunby Heli (Blader) |
| 13 | 06 | 10 | 04 | FF | 0 | CHR upload (16 tiles) -> $0900 from 02:$A000 (0x0A010) |
| 14 | 06 | 50 | 06 | FF | 0 | CHR upload (16 tiles) -> $0A00 from 02:$A100 (0x0A110) |
| 15 | 06 | B0 | 78 | 40 | 0 | life energy big |
| 16 | 07 | C0 | 84 | 15 | 0 | Pickelman |
| 17 | 08 | 70 | 44 | 15 | 0 | Pickelman |
| 18 | 09 | 04 | 44 | 15 | 0 | Pickelman |
| 19 | 09 | D0 | 44 | 15 | 0 | Pickelman |
| 20 | 0A | E0 | FF | 00 | 1 | multi-spawner of type 00 (fixed $DB02) |
| 21 | 0B | 28 | 78 | 3E | 2 | life energy small |
| 22 | 0B | 38 | 78 | 3E | 2 | life energy small |
| 23 | 0B | 70 | 98 | 3D | 2 | weapon energy small |
| 24 | 0B | B0 | 58 | 40 | 2 | life energy big |
| 25 | 0B | E0 | FF | 00 | 2 | multi-spawner of type 00 (fixed $DB02) |
| 26 | 0C | 30 | 58 | 41 | 3 | 1UP |
| 27 | 0C | A0 | B9 | 3E | 3 | life energy small |
| 28 | 0D | E0 | AC | 09 | 4 | Big Eye |
| 29 | 0F | E0 | 98 | 01 | 5 | Metall (Met) |
| 30 | 10 | 88 | 98 | 01 | 5 | Metall (Met) |
| 31 | 11 | 28 | 98 | 01 | 5 | Metall (Met) |
| 32 | 11 | B0 | 98 | 01 | 5 | Metall (Met) |

## Enemy types

hp: every spawned enemy starts with 20 (spawner). Damage columns are MM1 weapon id order P C I B F E G (F:$FC51, $FC8C, $FCC7, $FD02, $FD3D, $FD78, $FDB3 + type). Ice Slasher is 0 for all, but freezes (255 frames). Contact = F:$FE89 + type; hitbox = 2 x half extents F:$FB38/$FC06; score = F:$FE4E BCD x 100 (only when killed); flags / velocity row / ctrl seed = 6:$A380 / $A3C6 / $A40C + type.

| type | name | stages | flags | P C I B F E G | contact | hitbox | init vel (y, x) | ctrl | score | routine | MM2 match |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 00 | Bunby Heli (Blader) | 5 | 06 | 20 20 0 20 20 20 20 | 3 | 16x16 | 0.0, 1.125 | 00 | 500 | $AAD1 | MM2 has no Blader; the swoop resembles MM2 Telly/Bat paths only loosely |
| 01 | Metall (Met) | 5 | 06 | 20 20 0 20 20 20 20 | 1 | 16x16 | 0.0, 0.0 | 1F | 500 | $AB79 | MM2 $34 Neo Metall (mecha_fire_ai bank0E:5160): same hide/peek/3-way spread to a $35 bullet; MM2 Met also walks |
| 02 | Kamadoma (flea) | 4 | 17 | 20 20 0 20 20 20 20 | 2 | 16x16 | 0.0, 0.0 | 01 | 300 | $ABF6 | MM2 Kerog/flea-like hoppers; closest MM2 code is the jumper core |
| 03 | Gabyoall | 3,4 | 17 | 0 20 0 20 20 20 20 | 3 | 16x8 | -0.25, 0.375 | 00 | 200 | $AC5E | none in MM2 (MM3 Gabyoall is the descendant) |
| 05 | Screw Bomber (floor) | 3 | 06 | 7 20 0 20 20 20 20 | 1 | 16x16 | 0.0, 0.0 | 00 | 500 | $B2CA | no Screw Bomber in MM2; the volley is like MM2 $4B/$4C Shotman (crazy_cannon_ai bank0E:6065) |
| 06 | Watcher (closed) | 4 | 06 | 20 20 0 20 20 20 20 | 4 | 16x24 | 0.625, 0.0 | 00 | 800 | $AD28 | none |
| 08 | Killer Bomb | 3 | 06 | 20 20 0 20 20 20 20 | 3 | 12x16 | -2.0, 1.125 | 00 | 800 | $AD77 | no Killer Bomb in MM2; the endless respawn is like MM2 $21 Telly spawner (telly_spawn_ai bank0E $A485) |
| 09 | Big Eye | 4,5 | 17 | 1 1 0 4 1 4 7 | 10 | 24x40 | -0.25, 0.0 | 0F | 9000 | $ABF2 | none in MM2 |
| 0C | Long beam (Elec, delayed) / Fire "thrower" beam | 3,4 | 20 | 20 20 0 20 20 20 20 | 4 | 60x12 | 0.0, 0.0 | 3F | 300 | $B3B0 | none |
| 0E | Track fireball (Fire) | 3 | 52 | 20 20 0 20 20 20 20 | 3 | 14x8 | -4.0, 0.0 | 00 | 300 | $B4E6 | none |
| 0F | Flame pillar (Fire) | 3 | 22 | 0 0 0 0 0 0 0 | 3 | 12x60 | 0.0, 0.0 | 10 | 500 | $B59B | none |
| 10 | Appearing-block generator (Elec) | 4 | 20 | 20 20 0 20 20 20 20 | 4 | 16x16 | 0.0, 0.0 | BB | 800 | $B3F9 | MM2 $53-$55 appearing (Yoku) blocks (appear_block_a_ai bank0E $B569) are self-timed objects; MM1 uses one generator per screen |
| 15 | Pickelman | 5 | 17 | 2 2 0 20 20 4 20 | 3 | 18x24 | -0.25, 1.5625 | 20 | 1500 | $B23C | none in MM2 (the gravity arc throw with xvel = abs(dx)/frames is the same maths as MM2 thrown arcs) |
| 16 | Screw Bomber (ceiling) | 3 | 06 | 7 20 0 20 20 20 20 | 2 | 16x16 | 0.0, 0.0 | 00 | 500 | $B2D6 | see $05 |
| 18 | Fire nozzle flame | 3 | 02 | 20 20 0 20 20 20 20 | 3 | 8x8 | 0.0, 0.0 | 00 | 300 | $B6AF |  |
| 19 | Short beam (Elec, vertical) | 4 | 20 | 20 20 0 20 20 20 20 | 4 | 4x16 | 0.0, 0.0 | 01 | 300 | $B3B0 |  |
| 1B | Explosion (death) | 3,4,5 | 00 | 0 0 0 0 0 0 0 | 1 | 16x16 | 0.0, 0.0 | 00 | 0 | $B6C7 | MM2 $06 death explosion (death_explode_ai bank0E $9671) |
| 24 | Long beam (Elec) | 4 | 20 | 20 20 0 20 20 20 20 | 4 | 60x12 | 0.0, 0.0 | 20 | 300 | $B3B0 |  |
| 25 | Short beam (Elec, delayed) | 4 | 20 | 20 20 0 20 20 20 20 | 4 | 4x16 | 0.0, 0.0 | 3F | 300 | $B3B0 |  |
| 27 | Appearing block sprite | 4 | 00 | 0 0 0 0 0 0 0 | 4 | 16x16 | 0.0, 0.0 | 00 | 800 | $B4C2 |  |
| 28 | Killer Bomb shrapnel | 3 | 00 | 0 0 0 0 0 0 0 | 3 | 16x16 | 0.0, 0.0 | 00 | 0 | $B898 |  |
| 2A | Watcher (open) | 4 | 00 | 20 20 0 20 20 20 20 | 3 | 16x48 | 0.0, 0.0 | 00 | 400 | $B8AF | none |
| 2B | Watcher spark | 4 | 00 | 0 0 0 0 0 0 0 | 3 | 24x8 | 0.0, 0.0 | 00 | 0 | $B6C3 |  |
| 2C | Guts lift (rail platform) | 5 | 00 | 0 0 0 0 0 0 0 | 0 | 2x2 | 0.0, 0.0 | 00 | 0 | $B921 | MM2 $12 rail lift (rail_platform_ai bank0E:3462, waypoint loop, 40-px ride range like MM1 /dx/ <= 20); MM2 has no drop gaps |
| 2D | Enemy bullet | 3,5 | 00 | 0 0 0 0 0 0 0 | 2 | 2x2 | 0.0, 0.0 | 00 | 0 | $B6C3 | MM2 $35 enemy bullet (straight shot, contact 2): same |
| 2E | Pickaxe | 5 | 00 | 0 0 0 0 0 0 0 | 2 | 12x12 | 0.0, 0.0 | 00 | 0 | $B6C3 |  |
| 2F | Lift sound on (Guts) | 5 | 20 | 0 0 0 0 0 0 0 | 0 | 2x2 | 0.0, 0.0 | 00 | 0 | $BA6E |  |
| 30 | Lift sound off (Guts) | 5 | 20 | 0 0 0 0 0 0 0 | 0 | 2x2 | 0.0, 0.0 | 00 | 0 | $BAD0 |  |
| 31 | Changkey (fire jumper) | 3 | 20 | 20 20 0 20 20 20 20 | 2 | 12x12 | 0.0, 0.0 | 18 | 200 | $BB3F | MM2 $24 Changkey (fireball, physics only, thrown by the $23 Changkey Maker, bank0E:4503): same name and fire sprite role, different motion |
| 32 | BG palette cycler (Fire) | 3 | 20 | 0 0 0 0 0 0 0 | 4 | 2x2 | 0.0, 0.0 | 00 | 0 | $F3BD | MM2 animates palettes in the stage loop, not with an object |
| 3D | weapon energy small |  | 02 | 20 0 20 20 20 20 0 | 0 | 12x12 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |
| 3E | life energy small |  | 02 | 20 0 20 20 20 20 2 | 0 | 12x12 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |
| 3F | weapon energy big |  | 02 | 20 0 20 20 20 20 3 | 0 | 8x16 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |
| 40 | life energy big |  | 02 | 20 0 20 20 20 20 1 | 0 | 8x16 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |
| 41 | 1UP |  | 02 | 20 0 20 20 20 20 14 | 0 | 8x16 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |
| 42 | Magnet Beam |  | 02 | 20 0 20 20 20 20 0 | 0 | 8x16 | 0.0, 0.0 | 00 | 0 | F:$C833 (pickup) |  |

### $00 Bunby Heli (Blader)

5:$AAD1. Faces the player and glides at 1.125 px/f (vel row $B0). When |dx| < 40: yvel = |dy|/24 toward the player, ctrl = $33, xvel 0; ctrl $33-$1B: xvel += $18/256 per tick; at ctrl $1A the y direction reverses, then xvel += $04/256 per tick; at ctrl 0 back to the glide (yvel 0, xvel 1.125). Guts screen 5 records 10-12 and the y=$FF multi-spawner on screens $0A and $0B (fixed $DB02, list $DB5F: (cam+4, y $4C) after 1 frame, +$31 frames (cam+4, y $8C), +$23 frames (cam+4, y $5C)).

- spawn flags $06 (player contact, shootable); hitbox 16x16; contact 3; damage P C I B F E G = 20 20 0 20 20 20 20; score 500.
- states: state glide, note x 1.125 toward the player, y 0; state swoop, note ctrl $33 -> 0, dive at |dy|/24 then pull out
- anim list 06:$A281 (0x1A291): rate 2 -> 3 frames each; frames 0x0C (3 f, 6 spr), 0x0D (3 f, 6 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 5 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: MM2 has no Blader; the swoop resembles MM2 Telly/Bat paths only loosely
- MM6: C port (simple)

### $01 Metall (Met)

5:$AB79. Hides under the helmet (anim slot 0) for the initial ctrl $1F; while hidden every shot clanks (guarded_hit_clank 5:$AFA3, sound $1D, no damage). Opens when |dx| < $58 for 32 frames; at ctrl $10 fires three type $2D shots from y-4 with vel rows $54 (y -0.730, x 1.047), $50 (y +0.730, x 1.047), $4C (y 0, x 1.277) along its facing (F:$F54C + row); then closes for a random {$1F, $3E, $9C} frames. No gravity (flags $06).

- spawn flags $06 (player contact, shootable); hitbox 16x16; contact 1; damage P C I B F E G = 20 20 0 20 20 20 20; score 500.
- states: state hidden, anim_slot 0, note clank; state open, anim_slot 1, frames 32, note fires at ctrl $10
- children: $2D Enemy bullet
- sounds: $1D clank, $15 shot spawn
- anim list 06:$A284 (0x1A294): rate 15 -> 16 frames each; frames 0x27 (16 f, 5 spr), 0x28 (16 f, 6 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: MM2 $34 Neo Metall (mecha_fire_ai bank0E:5160): same hide/peek/3-way spread to a $35 bullet; MM2 Met also walks
- MM6: MM6 has Metall variants: reuse the hide/peek logic, MM1 numbers

### $02 Kamadoma (flea)

5:$ABF6 (shared jump core with Big Eye $ABF2). Moves on 3 of 4 frames. Jumps toward the player with vel row 0 (y 4.875 / x 1.1875) or row 4 (y 4.0 / x 3.0) chosen by rng; gravity (flags $17). On landing a ctrl $0F pause.

- spawn flags $17 (tile collide, player contact, shootable, gravity); hitbox 16x16; contact 2; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- states: state pause, frames 15; state jump, note low or high jump by rng bit 0
- anim list 06:$A287 (0x1A297): rate 4 -> 5 frames each; frames 0x1D (5 f, 4 spr), 0x1F (5 f, 5 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 15 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: MM2 Kerog/flea-like hoppers; closest MM2 code is the jumper core
- MM6: C port of the shared jumper

### $03 Gabyoall

5:$AC5E. Floor crawler, gravity + collide (flags $17), vel row $B4 (x 0.375). Speeds up to 1.875 px/f while (its y - 8) == player y. A hit that deals damage stuns it for $7E frames; the buster deals 0 (shot consumed, no stun), every other weapon except Ice kills it (20). Turns at walls and at platform edges (probes x+-16 at y+6).

- spawn flags $17 (tile collide, player contact, shootable, gravity); hitbox 16x8; contact 3; damage P C I B F E G = 0 20 0 20 20 20 20; score 200.
- states: state crawl, speed 0.375; state dash, speed 1.875, note same row as the player; state stunned, frames 126
- anim list 06:$A28A (0x1A29A): rate 4 -> 5 frames each; frames 0x2C (5 f, 2 spr), 0x2D (5 f, 2 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 13 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: none in MM2 (MM3 Gabyoall is the descendant)
- MM6: C port

### $05 Screw Bomber (floor)

5:$B2CA. Hidden in the floor until |dx| < $50, then rises 8 px. ctrl $60; volleys at ctrl $40 and $20, 5 type $2D shots each, from y-4: vel rows/flags $60/$02 (x 3.0 left), $5C/$02 (2.17/2.17 up-left), $58/$02 (y 3.0 up), $5C/$42 (up-right), $60/$42 (x 3.0 right). Rests a random {$20, $3F, $7D} frames between cycles.

- spawn flags $06 (player contact, shootable); hitbox 16x16; contact 1; damage P C I B F E G = 7 20 0 20 20 20 20; score 500.
- children: $2D Enemy bullet
- sounds: $15 per shot
- anim list 06:$A292 (0x1A2A2): rate 4 -> 5 frames each; frames 0x14 (5 f, 2 spr), 0x15 (5 f, 4 spr), 0x16 (5 f, 3 spr), 0x17 (5 f, 3 spr), 0x18 (5 f, 3 spr), 0x15 (5 f, 4 spr), 0x14 (5 f, 2 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: no Screw Bomber in MM2; the volley is like MM2 $4B/$4C Shotman (crazy_cannon_ai bank0E:6065)
- MM6: C port

### $06 Watcher (closed)

5:$AD28. Spawned only by the y=$FF multi-spawner (fixed $DB02, list $DB6A, first delay $7E): (cam+$58, y $08) -> 2 frames -> (cam+$A8, y $E0) -> $30 -> (cam+$38, y $08) -> $30 -> (cam+$C8, y $E0) -> $18 -> (cam+$50, y $08) -> $18 -> (cam+$98, y $E0), then ends. Drifts vertically toward the player y at 0.625 px/f (5:$AD73). Within 40 px of the player y it opens (anim rate 8) and becomes type $2A.

- spawn flags $06 (player contact, shootable); hitbox 16x24; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 800.
- states: state drift, speed 0.625
- children: $2A Watcher (open)
- anim list 06:$A29A (0x1A2AA): rate 8 -> 9 frames each; frames 0x44 (9 f, 6 spr), 0x45 (9 f, 6 spr), 0x46 (9 f, 8 spr), 0x45 (9 f, 6 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 3 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: none
- MM6: C port

### $08 Killer Bomb

5:$AD77. Sine flight: yvel += or -= $10/256 per tick in 64-tick halves (+-32 px, period 128 frames) while moving left 1.125 px/f (row $C0). Killed: a 12-way ring of type $28 shrapnel, and a husk respawn (a new hidden slot with ctrl $48); offscreen: ctrl 1. The husk reappears at camera+$F8, 22 px above the player, vel row $40. The Fire record at screen $0E x $80 y $FE (activate) stops the respawns.

- spawn flags $06 (player contact, shootable); hitbox 12x16; contact 3; damage P C I B F E G = 20 20 0 20 20 20 20; score 800.
- children: $28 Killer Bomb shrapnel
- anim list 06:$A2A2 (0x1A2B2): rate 0 -> 1 frames each; frames 0x29 (1 f, 4 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 12 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: no Killer Bomb in MM2; the endless respawn is like MM2 $21 Telly spawner (telly_spawn_ai bank0E $A485)
- MM6: C port + respawn timer

### $09 Big Eye

5:$ABF2 (jumper core with $02). Moves on 3 of 4 frames. Jumps toward the player with vel rows $6C (y 3.3164 / x 1.2031) or $70 (y 4.8984 / x 0.8164) by rng bit 0, gravity; lands with sound $29 and a ctrl $0F pause. hp 20; buster 1, cutter 1, bomb 4, fire 1, thunder 4, guts 7 (fixed $FC51.. +9). Contact 10. 9000 points.

- spawn flags $17 (tile collide, player contact, shootable, gravity); hitbox 24x40; contact 10; damage P C I B F E G = 1 1 0 4 1 4 7; score 9000.
- sounds: $29 landing
- anim list 06:$A2A4 (0x1A2B4): rate 4 -> 5 frames each; frames 0x0F (5 f, 22 spr), 0x0E (5 f, 22 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 19 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: none in MM2
- MM6: C port of the jumper; check MM6 for an existing hopper

### $0C Long beam (Elec, delayed) / Fire "thrower" beam

5:$B3B0 (blinker shared with $19/$24/$25). Visible (flags $02: hurts on contact, not shootable) for $3F frames, invisible (flags $20) for $50. The spawn ctrl ($3F) is the first invisible delay. On stage 4 the even types ($0C, $24) play sound $13 when they appear. Hitbox half 30 x 6 (a 60-px horizontal beam).

- spawn flags $20 (invisible); hitbox 60x12; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- sounds: $13 (Elec only)
- anim list 06:$A2B8 (0x1A2C8): rate 2 -> 3 frames each; frames 0x08 (3 f, 16 spr), 0x09 (3 f, 16 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 5 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: none
- MM6: C port: a timed hazard

### $0E Track fireball (Fire)

5:$B4E6. Flags $52 (contact, right-facing, gravity off). Follows waypoints $B592: 60, 50, A0, D0, FF, FF, FF, D0, B0 (legs alternate vertical/horizontal; vertical legs vel row $68 = 3 px/f up/down, horizontal row $60 = 3 px/f). On screen $0A it is forced to leg 6 (falls straight at x $D0). It re-enters at y 4 with x $B599[screen-$0A] ($D0 on $0A, $B0 on $0B). The y=$FF multi-spawner at screen $0B uses list $DB80: 4 fireballs at cam+$B0, y 4, $1F frames apart.

- spawn flags $52 (player contact, gravity, facing right); hitbox 14x8; contact 3; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- anim list 06:$A2BD (0x1A2CD): rate 4 -> 5 frames each; frames 0x1A (5 f, 8 spr), 0x1B (5 f, 8 spr), 0x1C (5 f, 8 spr), 0x31 (5 f, 8 spr), 0x32 (5 f, 8 spr), 0x33 (5 f, 8 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 10 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: none
- MM6: C port (path follower)

### $0F Flame pillar (Fire)

5:$B59B. Cycle of 120 frames: dormant $10, rise +2 px/f for $20, hold $20, sink -2 px/f for $20, dormant $18. Hitbox half 6 x 30. Damage 0 from all weapons; only an Ice Slasher hit matters: the pillar freezes (frame $19), snaps to the 16-px grid, and its collision override record (keys 5:$B698, record = index*6) gets y1 = y-$20 so the frozen pillar is a solid block until the freeze timer reaches 1, then the record is restored. Drawn behind the BG (fixed $D328 rule only for screens 8-9; the frames themselves use attr bit5 = behind).

- spawn flags $22 (player contact, invisible); hitbox 12x60; contact 3; damage P C I B F E G = 0 0 0 0 0 0 0; score 500.
- states: state dormant, frames 16; state rise, frames 32, speed 2; state hold, frames 32; state sink, frames 32, speed -2; state dormant2, frames 24; state frozen, frames 255, note Ice Slasher; solid
- anim list 06:$A2C4 (0x1A2D4): rate 4 -> 5 frames each; frames 0x47 (5 f, 16 spr), 0x48 (5 f, 16 spr), 0x49 (5 f, 16 spr), 0x19 (5 f, 16 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 2 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: none
- MM6: C port + switch cell for the frozen platform

### $10 Appearing-block generator (Elec)

5:$B3F9. Invisible; runs a program from 5:$B486 for its screen: screen 5 = override records $0C, $06, $12, $00 (records 2, 1, 3, 0); screen 6 = $2A, $24, $1E, $18 (records 7, 6, 5, 4). Each step: wait $3F frames, set the record type = 1 (solid), spawn type $27 at (x1+8, y1+11) with life $70, sound $2C. When a $27 expires its record goes back to type 0.

- spawn flags $20 (invisible); hitbox 16x16; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 800.
- children: $27 Appearing block sprite
- sounds: $2C
- anim list 06:$A2C9 (0x1A2D9): rate 4 -> 5 frames each; frames 0x0B (5 f, 6 spr), 0x10 (5 f, 6 spr), 0x11 (5 f, 6 spr), 0x12 (5 f, 6 spr), 0x13 (5 f, 6 spr), 0x10 (5 f, 6 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 5 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 $53-$55 appearing (Yoku) blocks (appear_block_a_ai bank0E $B569) are self-timed objects; MM1 uses one generator per screen
- MM6: MM6 switch groups with unswitch

### $15 Pickelman

5:$B23C. Gravity walker that effectively stands still (its x velocity is zeroed whenever grounded). Waits the initial ctrl $20, then a throw pose with {5, 10} throws: one type $2E pickaxe per 32-frame cycle, thrown on frame $20 with vel row $70 and xvel = |dx|/39 (gravity arc, about 39 frames). Rest {$3F, $BB} frames. Anim slot 0 = shield: shots clank (sound $1D). hp 20; buster 2, cutter 2, thunder 4, others 20. 1500 points.

- spawn flags $17 (tile collide, player contact, shootable, gravity); hitbox 18x24; contact 3; damage P C I B F E G = 2 2 0 20 20 4 20; score 1500.
- children: $2E Pickaxe
- sounds: $1D clank
- anim list 06:$A2E7 (0x1A2F7): rate 15 -> 16 frames each; frames 0x2E (16 f, 12 spr), 0x2F (16 f, 10 spr), 0x30 (16 f, 9 spr), 0x2F (16 f, 10 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 7 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: none in MM2 (the gravity arc throw with xvel = abs(dx)/frames is the same maths as MM2 thrown arcs)
- MM6: C port

### $16 Screw Bomber (ceiling)

5:$B2D6. Ceiling version of $05: drops 8 px, fan downwards from y+4 with rows/flags $60/$02 (x 3.0 left), $64/$02 (-2.17/2.17 down-left), $68/$02 (y -3.0 down), $64/$42 (down-right), $60/$42 (x 3.0 right).

- spawn flags $06 (player contact, shootable); hitbox 16x16; contact 2; damage P C I B F E G = 7 20 0 20 20 20 20; score 500.
- children: $2D Enemy bullet
- sounds: $15 per shot
- anim list 06:$A2EC (0x1A2FC): rate 4 -> 5 frames each; frames 0x56 (5 f, 2 spr), 0x57 (5 f, 4 spr), 0x58 (5 f, 3 spr), 0x59 (5 f, 3 spr), 0x5A (5 f, 3 spr), 0x57 (5 f, 4 spr), 0x56 (5 f, 2 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 16 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: death roll 5:$BEE9 (rng mod 100 vs 5:$BF3E): <12 none, 12-64 $3C pearl, 65-79 $3D, 80-94 $3E, 95-96 $3F, 97-98 $40, 99 $41
- MM2: see $05
- MM6: same C routine as $05, mirrored

### $18 Fire nozzle flame

5:$B6AF. Motion only (stationary flame on the nozzles of screen 5); contact 3, hitbox half 4 x 4, not shootable (flags $02).

- spawn flags $02 (player contact); hitbox 8x8; contact 3; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- anim list 06:$A2AA (0x1A2BA): rate 6 -> 7 frames each; frames 0x4A (7 f, 1 spr), 0x4B (7 f, 1 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 5 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $19 Short beam (Elec, vertical)

As $0C; hitbox half 2 x 8 (vertical spark). Initial ctrl 1 (appears at once). Odd type: no sound. Uncertain: the 2 x 8 box is narrower than the sprite.

- spawn flags $20 (invisible); hitbox 4x16; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- anim list 06:$A2AD (0x1A2BD): rate 2 -> 3 frames each; frames 0x04 (3 f, 2 spr), 0x05 (3 f, 2 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 6 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $1B Explosion (death)

5:$B6C7. The dying enemy becomes type $1B; the drop roll happens at death (5:$BEE9).

- spawn flags $00 (none); hitbox 16x16; contact 1; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- anim list 06:$A2F6 (0x1A306): rate 2 -> 3 frames each; frames 0x52 (3 f, 1 spr), 0x53 (3 f, 4 spr), 0x54 (3 f, 4 spr), 0x55 (3 f, 4 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 $06 death explosion (death_explode_ai bank0E $9671)

### $24 Long beam (Elec)

As $0C with initial ctrl $20 (out of phase with $0C).

- spawn flags $20 (invisible); hitbox 60x12; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- sounds: $13
- anim list 06:$A2B8 (0x1A2C8): rate 2 -> 3 frames each; frames 0x08 (3 f, 16 spr), 0x09 (3 f, 16 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 2 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $25 Short beam (Elec, delayed)

As $19 with initial ctrl $3F.

- spawn flags $20 (invisible); hitbox 4x16; contact 4; damage P C I B F E G = 20 20 0 20 20 20 20; score 300.
- anim list 06:$A2AD (0x1A2BD): rate 2 -> 3 frames each; frames 0x04 (3 f, 2 spr), 0x05 (3 f, 2 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 6 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $27 Appearing block sprite

5:$B4C2. Drawn block (flags 0: not collidable as an object; the solidity is the override record). Lives $70 frames.

- spawn flags $00 (none); hitbox 16x16; contact 4; damage P C I B F E G = 0 0 0 0 0 0 0; score 800.
- parent: $10
- anim list 06:$A2C9 (0x1A2D9): rate 4 -> 5 frames each; frames 0x0B (5 f, 6 spr), 0x10 (5 f, 6 spr), 0x11 (5 f, 6 spr), 0x12 (5 f, 6 spr), 0x13 (5 f, 6 spr), 0x10 (5 f, 6 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 5 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- note: spawned with flags 0 (not collidable as an object)

### $28 Killer Bomb shrapnel

5:$B898. One of 12 pieces spread in a ring; contact 3; motion only, despawns off screen.

- spawn flags $00 (none); hitbox 16x16; contact 3; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- parent: $08
- anim list 06:$A2F6 (0x1A306): rate 2 -> 3 frames each; frames 0x52 (3 f, 1 spr), 0x53 (3 f, 4 spr), 0x54 (3 f, 4 spr), 0x55 (3 f, 4 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 12 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $2A Watcher (open)

5:$B8AF. When its clock reaches $10 and |dy| < 28: spawns two type $2B sparks at x+-20, xvel 4, then flees at double the reversed speed with flag bit 3 set and turns back into $06. If |dy| >= 40 it reverts to $06 without firing.

- spawn flags $00 (none); hitbox 16x48; contact 3; damage P C I B F E G = 20 20 0 20 20 20 20; score 400.
- children: $2B Watcher spark
- parent: $06
- anim list 06:$A30F (0x1A31F): rate 0 -> 1 frames each; frames 0x46 (1 f, 8 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 3 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: none
- MM6: C port

### $2B Watcher spark

5:$B6C3 (shared motion-only routine). Moves 4 px/f horizontally; contact 3; damage 0 from every weapon; despawns off screen.

- spawn flags $00 (none); hitbox 24x8; contact 3; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- parent: $2A
- anim list 06:$A311 (0x1A321): rate 2 -> 3 frames each; frames 0x5C (3 f, 3 spr), 0x5F (3 f, 3 spr). CHR: tiles $80-$FF from the sprite CHR in force on Elec Man screen 3 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $2C Guts lift (rail platform)

5:$B921. Spawned by the type $2C record (Guts screen 0, y $FF) as 3 platforms from 7-byte records at fixed $DAE6 (x, screen, y, anim ctrl, leg counter, path, record index): lifts at y $47, $87, $C7 on three rails. Speed +-1.0 px/f ($BA2C). Path bounds $BA32: path 0 $0208-$0318, path 1 $0288-$0398, path 2 $0308-$0468 (screen:x). Rail gaps (the platform tilts open, the player falls through): path 1 at $02F0/$0300 and $0370/$0380; path 2 at $0340/$0350, $0380/$0390, $03C0/$03D0, $0400/$0410, $0440/$0450. Rideable only in anim slot 0 (flat): platform top = y-8, |dx| <= 20, carries the player 1 px/f. Hidden outside screen x $10-$F7. Types $2F/$30 records start/stop the rail sound.

- spawn flags $00 (none); hitbox 2x2; contact 0; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- anim list 06:$A314 (0x1A324): rate 2 -> 3 frames each; frames 0x64 (3 f, 5 spr), 0x65 (3 f, 7 spr), 0x66 (3 f, 6 spr), 0x65 (3 f, 7 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 $12 rail lift (rail_platform_ai bank0E:3462, waypoint loop, 40-px ride range like MM1 |dx| <= 20); MM2 has no drop gaps
- MM6: C port + platform rider API

### $2D Enemy bullet

5:$B6C3 motion only; contact 2, hitbox half 1 x 1; sound $15 at spawn.

- spawn flags $00 (none); hitbox 2x2; contact 2; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- parent: $01/05/16
- anim list 06:$A319 (0x1A329): rate 0 -> 1 frames each; frames 0x0A (1 f, 1 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 $35 enemy bullet (straight shot, contact 2): same
- MM6: mm6_enemies_heat.c ai_shot

### $2E Pickaxe

5:$B6C3 motion with gravity (flags set by the thrower); contact 2, hitbox half 6 x 6; not shootable.

- spawn flags $00 (none); hitbox 12x12; contact 2; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- parent: $15
- anim list 06:$A31B (0x1A32B): rate 2 -> 3 frames each; frames 0x34 (3 f, 3 spr), 0x35 (3 f, 3 spr), 0x36 (3 f, 3 spr), 0x37 (3 f, 3 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 7 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $2F Lift sound on (Guts)

5:$BA6E. Queues sound $23 and deletes itself.

- spawn flags $20 (invisible); hitbox 2x2; contact 0; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- sounds: $23
- anim list 06:$A322 (0x1A332): rate 0 -> 1 frames each; frames 0x00 (1 f, 3 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 1 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $30 Lift sound off (Guts)

5:$BAD0. Queues sound $FE and deletes itself ($FE keeps music, stops SFX: R4 to confirm).

- spawn flags $20 (invisible); hitbox 2x2; contact 0; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- sounds: $FE
- anim list 06:$A322 (0x1A332): rate 0 -> 1 frames each; frames 0x00 (1 f, 3 spr). CHR: tiles $80-$FF from the sprite CHR in force on Guts Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none

### $31 Changkey (fire jumper)

5:$BB3F. Starts hidden (flags $20) with ctrl $18. Spawns a child $31 at ctrl $18 and another at $10; becomes visible at ctrl 8. All three rise 4 px/f (row $1C) with no gravity and leave through the top of the screen (despawn). hp 20, contact 2, 200 points.

- spawn flags $20 (invisible); hitbox 12x12; contact 2; damage P C I B F E G = 20 20 0 20 20 20 20; score 200.
- children: $31 Changkey (fire jumper)
- anim list 06:$A324 (0x1A334): rate 8 -> 9 frames each; frames 0x06 (9 f, 4 spr), 0x07 (9 f, 4 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 2 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 $24 Changkey (fireball, physics only, thrown by the $23 Changkey Maker, bank0E:4503): same name and fire sprite role, different motion
- MM6: C port; see mm6_enemies_quick.c ai_changkey_maker

### $32 BG palette cycler (Fire)

Fixed $F3BD (bg_palette_cycle). Invisible (flags $20). Every 8 frames rotates BG palette row 3 colours 1-3 through $F3F2; on Fire this animates the lava rows (colours 26 / 16 / 06). room_reset (5:$A105) respawns it in slot $10 (y $E0, flags $20) on every room change while camera_screen < $0F.

- spawn flags $20 (invisible); hitbox 2x2; contact 4; damage P C I B F E G = 0 0 0 0 0 0 0; score 0.
- anim list 06:$A322 (0x1A332): rate 0 -> 1 frames each; frames 0x00 (1 f, 3 spr). CHR: tiles $80-$FF from the sprite CHR in force on Fire Man screen 0 (bulk list, room column records and CHR streams walked forwards); $00-$7F = b0:$9000 (file 0x01010).
- drop: none
- MM2: MM2 animates palettes in the stage loop, not with an object
- MM6: mm6x1_frame palette hook (no object)

## Items (placed in stages 3-5)

$3D weapon energy small (+2), $3E life energy small (+2), $3F weapon energy big (+10), $40 life energy big (+10), $41 1UP, $42 Magnet Beam (Elec screen $0C, behind the Guts blocks), $3C bonus pearl (drops only). Names and effects: R4 `mm1_weapons.json` items (F:$C833). Placed items respawn like enemies (no collected flags). For MM6 (framework section 4): map $3D/$3E/$3F/$40/$41 to MM6 items; the Magnet Beam stays an MM1 kind; bonus pearls have no MM6 counterpart.

## Quirks

- **Score and pickups**: every kill scores F:$FE4E x 100 (Big Eye 9000, Pickelman 1500); 53% of kills drop a bonus pearl.
- **No E-tanks** in MM1.
- **Ice Slasher freeze**: 0 damage everywhere but a 255-frame freeze (ent_timer $FF) outside boss fights; on Fire it turns pillars into platforms.
- **Enemy respawn**: killing or scrolling an enemy away frees its record; it comes back when the record re-enters the leading edge (no killed flags; room changes clear everything).
- **Pause trick**: noted only (not modelled).
- **Screen transitions**: 63 x 4 px horizontal; vertical rooms are entered up (Elec tower) or down (Fire 4-7, Guts 10-12).

## Unknowns

- Class 6 (Fire, tile bits 3) has no handler in the collision code I read: treated as air (uncertain).
- Door list entries are decoded as (PPU low byte, strip) pairs; the exact door height in tiles is R1s call.
- Short beams $19/$25: hitbox half 2 x 8 is narrower than the drawn sprite.
- Override record 13 on Fire (screen $0F) has y2 < y1 (empty range) and type-2 records in the Elec/Guts boss rooms ($17/$12): not checked in play.
- Sound $FE semantics (keep music, stop SFX) and the $23 lift sound: R4.
- Elec room descriptors after the boss room (r22-r24) are not reached.
- Frames for types that appear in several stages use the CHR of their first placement; tiles $80-$CF can differ in other areas (sprite_chr_pages lists the pages used).
- Not run in an emulator: timings and paths are from code reading only.
