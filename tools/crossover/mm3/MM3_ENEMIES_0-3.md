# MM3 enemies and stage gimmicks: Needle, Magnet, Gemini, Hard (MM3 stages 0-3)

Data: `mm3_stage0-3.json` (same folder). Source: Mega Man 3 (USA) ROM and the annotated disassembly in `mm3/`. I rebuilt it with ca65, and the PRG matched the ROM byte for byte. Enemy AI is in `src/bank1C_1D_entity_ai.asm` (bank $1C below $A000, $1D above). The engine is in the fixed bank. File offset of bank N address A = 0x10 + N*0x2000 + (A & 0x1FFF); fixed bank = 0x3C010 + (A - $C000); CHR page p = 0x40010 + p*0x400. Behaviour comes from reading the code, not from emulation. Sprite assembly was checked by rendering every frame from the JSON to an image (see Verification). Only the Robot Master stages are covered: the stage banks 0-3 hold nothing else; Doc Robot and Wily stages are other banks.

## Engine rules shared by all objects

- **Spawn list.** One list per stage bank: `$AB00/$AC00/$AD00/$AE00` = screen/x/y/global id, sorted by (screen, x), $FF-terminated. `check_new_enemies` (bank1A $9C00) keeps two cursors (`$9E/$9F`).
  - Scrolling right, an entry spawns when its (screen, x) <= camera+255. Scrolling left, it spawns when its (screen, x) >= camera.
  - An entry is skipped if a slot $10-$1F still holds its `ent_spawn_id`, or if it is a placed item whose bit in `$0150` is set.
  - Free slots are searched from $1F down. A killed enemy comes back when its spawn point re-enters from an edge.
- **Despawn.** An object dies when its 16-bit x leaves [camera, camera+255] or it is on another Y screen: status 0, spawn id $FF. Flags bit3 gives a 72 px margin. An anim state whose def is 0 also deletes the object.
- **Type tables** (bank 0, indexed by global id): `$A000` flags, `$A100` routine, `$A200` hitbox byte, `$A300` first anim, `$A400` HP, `$A500` speed id (x speed `$A700`.`$A600`).
  - Spawn init does `face_player` (facing only; AIs copy it to the hflip bit) and sets y velocity FF.AB.
- **Flags.**
  - bit7 drawn
  - bit6 hflip (facing right; art faces left)
  - bit5 behind BG
  - bit4 world coords
  - bit3 wide margin
  - bit2 invisible and no collision
  - **bit1 solid box**: the player is pushed out on all sides, using the type's contact ranges, push <= 8 px
  - **bit0 one-way top platform** (only while the player falls)

  Any object with bit0/bit1 is terrain for the player. In these stages, only the Magnet appearing blocks (A2) use it.
- **Hitbox byte.**
  - bit7 contact damage
  - bit6 shootable
  - bit5 deflects shots: the shot reverses, gets y velocity -4 and routine $0F
  - bits 5 and 6 both clear: shots pass through
  - low 5 bits: shape

  A shot is a point, tested at its origin: |dx| < `hitbox_weapon_widths[shape]` ($FC23) and |dy| < `hitbox_weapon_heights` ($FC03). JSON `hitbox` = 2x those, the true box.

  Player contact uses separate tables, `hitbox_mega_man_widths/heights` $FB5B/$FB3B (`contact_range`), which already include the player's size. Only weapon slots 1-3 are tested. Many AIs change the hitbox byte at runtime (open/closed, ground/air), so "buster hits" says "not shootable at spawn" for those.
- **HP and damage.** Each type has real HP (`$A400`; 255 = never damaged). Damage per weapon is in bank $0A tables indexed by routine (contact, buster, needle, magnet, gemini, hard, top, snake, spark, shadow). Damage 0 means the shot is deflected even when the shootable bit is set. Spark 88 means freeze.
  - A hit sets a flash bit: the enemy is invulnerable and not drawn for 1 frame (bosses longer).
  - After contact, Mega Man gets knockback of 0.5 px/f, then 60 frames of i-frames.
- **Death and drops.** At HP 0 the object becomes explosion anim $71 (routine $7A, hitbox 0). At anim state 4, it rolls RNG mod 100:

  | roll | drop |
  |---|---|
  | 0 | 1-up |
  | 1-9 | small HP |
  | 10-11 | large HP |
  | 12-26 | small weapon |
  | 27-28 | large weapon |
  | 29-99 | nothing (71%) |

  The item keeps the slot, falls with gravity and lives 240 frames. There are no drops while a boss is active.
- **Physics.**
  - Entity gravity 0x55/256 = 0.332 px/f^2 (the player's is 0.25), terminal velocity -7. Rest y velocity is FF.AB.
  - **Y sign depends on the routine.** `move_vertical_gravity` / `apply_y_speed` / `move_sprite_up` treat + as up. Routines that add y velocity directly treat + as down: linear projectiles $0F/$36/$43, chibee $3B/$75 and Nitron. Each behaviour below says `+up` or `dy +down`.
  - Terrain probes are config indexes: `h$NN` floor/ceiling, `cfg $NN` walls. They are decoded in `engine.terrain_probe_configs`.
- **Sprites.**
  - Anim id < $80 is in bank $1A, >= $80 in bank $1B. A sequence is [states-1, ticks, def ids]; each state shows for ticks+1 frames and the sequence loops. Def = [count, layout, (tile, attr)...], with offsets from bank $19 (or $14).
  - The mirror layout (layout+1) gives x' = -x-8 with hflip toggled.
  - Sprite tile windows:
    - $00-$3F: page 0 (Mega Man and shared)
    - $40-$7F: page `$EB` (1 with the buster; weapon and Rush selection change it, so enemies avoid it except shared explosion tiles $60-$6F)
    - $80-$BF: page `$EC`, per room
    - $C0-$FF: page `$ED`, per room

    `$EC/$ED` and sprite palettes 2-3 come from the room's chr param (bank01 `$A200+2p`, `$A030+8p`). Palettes 0-1 are fixed: 0F-0F-2C-11 (Mega Man; weapon colours change it) and 0F-0F-30-37.
- **Placed items** set a bit in `$0150` that is cleared only on stage (re)entry, not on death or checkpoint. Collected items stay gone.
- **Water.** No player or enemy water physics in MM3: tile $80 matters only to Rush Marine.


## Stage 0: Needle Man

Rooms (screen ranges, scroll): 0: 0-2 h-scroll (param 0x2E, pages $27/$10), 1: 3-9 h-scroll, entered going down (param 0x00, pages $08/$09), 2: 10-12 h-scroll, entered going down (param 0x0A, pages $08/$19), 3: 13-13 no h-scroll, entered going up (param 0x2E, pages $27/$10), 4: 14-14 no h-scroll, entered going up (param 0x17, pages $13/$0B), 5: 15-16 h-scroll, entered going up (param 0x0B, pages $15/$1A), 6: 17-17 h-scroll (param 0x0B, pages $15/$1A), 7: 18-18 h-scroll (param 0x25, pages $2A/$2B).

Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-30-37 / 0F-00-00-00 / 0F-0F-30-26 (palettes 2-3 change per room; see the JSON). BG CHR 0x48/0x4A. Checkpoints: screen 10 (room 2, list cursor 17), screen 17 (room 6, list cursor 30).

**Objects** (list order; screen:x,y type):

`0 1:16,180 1B` `1 1:128,132 1B` `2 2:64,132 1B` `3 2:160,100 1B` `4 4:72,164 09` `5 4:184,168 52` `6 4:208,116 0A` `7 5:112,116 0A` `8 5:208,84 0A` `9 6:72,116 09` `10 6:200,24 08` `11 7:104,116 09` `12 7:168,24 08` `13 8:72,116 09` `14 8:168,100 09` `15 9:104,32 08` `16 9:200,32 08` `17 10:112,56 23` `18 10:254,152 23` `19 11:80,152 23` `20 11:112,152 23` `21 11:176,104 23` `22 11:208,104 23` `23 11:240,104 23` `24 12:144,40 23` `25 13:72,116 1B` `26 13:208,40 54` `27 14:104,64 03` `28 14:168,144 03` `29 15:248,104 13` `30 18:192,0 47`

| id | name | HP | buster hits | contact | hitbox (w x h) | hitbox byte | routine |
|---|---|---|---|---|---|---|---|
| 03 | Hammer Joe | 8 | not shootable at spawn (deflects) | 4 | 30x36 | 0xA1 | main_hammer_joe $8BFD |
| 08 | Yambow | 3 | 3 | 3 | 22x28 | 0xC8 | main_yambow $96C5 |
| 09 | Met | 1 | not shootable at spawn (deflects) | 4 | 30x20 | 0xA3 | main_met $9783 |
| 0A | Cannon (Needle stage turret) | 3 | not shootable at spawn (deflects) | 6 | 38x28 | 0xA9 | main_cannon $98B3 |
| 13 | Bikky | 6 | not shootable at spawn (deflects) | 8 | 38x60 | 0xA5 | main_bikky $9D31 |
| 1B | Hari Harry | 6 | 6 | 6 | 38x24 | 0xC6 | main_hari_harry $A2EC |
| 23 | Needle Press | - | not shootable at spawn | 4 | 22x20 | 0x80 | main_needle_press $B2FE |
| 47 | Needle Man (Robot Master intro object) | 28 | buster deflected (damage 0) | - | 38x36 | 0xCA | main_robot_master_intro $B853 |
| 52 | Small health energy | 28 | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 54 | E-tank | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 92 | Hammer Joe hammer | 1 | buster deflected (damage 0) | 2 | 22x20 | 0xC0 | main_block_breaker $85C9 |
| 93 | Met bullet | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_linear_projectile $9885 |
| 94 | Cannon shell | 1 | 1 | 2 | 22x20 | 0xC0 | main_cannon_shell $999B |
| 98 | Hari Harry needle (up) | 1 | 1 | 2 | 10x8 | 0xCB | main_linear_projectile $9885 |
| 99 | Hari Harry needle (horizontal) | 1 | 1 | 2 | 10x8 | 0xCB | main_linear_projectile $9885 |
| 9A | Hari Harry needle (diagonal) | 1 | 1 | 2 | 10x8 | 0xCB | main_linear_projectile $9885 |

**Behaviour** (types first seen in this stage; speeds whole.sub hex px/f):

- **03 Hammer Joe**: Stationary. Shield phase: 30-frame timer, face_player each frame (set_sprite_hflip). Anim $26 = closed (hitbox $A1: contact+deflect), on open anim $27 and hitbox EOR $60 -> $C1 (contact+shootable). At anim $27 state $0A tick 0 throws a hammer: anim $28, routine $2D (constant horizontal xvel 03.33 = 3.2 px/f), hitbox $C0, HP 1, x+-19 by facing, y-6. When anim $27 ends: back to $26 + hitbox $A1, restart 30-frame timer. Anims: 0x26, 0x27. Spawns: 92.
- **08 Yambow**: Spawns invisible (flags $94). Waits until |dx| < 81 ($51), then clears invisible bit. State machine: (a) descend with apply_y_speed (rest FF.AB ~ -0.33 px/f, i.e. downward) until the y distance to the player <= 77; (b) swoop horizontally toward the player at 4.00 px/f until |dx| < 41; (c) re-check y (within 9 px); (d) fly forward forever at 4.00 (despawns offscreen). 20-frame timers between states; during the even-state timers it flaps: y speed += $10/256 per frame up to a 2 px/f cap. Anims: 0x74.
- **09 Met**: Hidden under helmet (hitbox $A3: contact + deflect) while timer > 0 (60 at spawn). When timer=0 and |dx| < 65 ($41): opens (hitbox $C3 shootable), anim $1C; at anim state 2 fires 3 bullets (anim $73, routine $0F, hitbox $8B, y+4) with velocities (x, dy +down): (00.FB, FF.50 up), (01.33, 0), (00.FB, 00.B0 down), x by facing. Then walks 19 frames (anim $1D, speed 2.19 px/f... see speed id) with gravity cfg h$00 and walls cfg 0/1; then hides again (anim $1C, hitbox $A3) with timer = met_hide_delay[rng&3] = 30/60/150/60. Anims: 0x1C, 0x1D. Spawns: 93.
- **0A Cannon (Needle stage turret)**: Stationary. Anim frozen closed until |dx| < 81 ($51), then plays $6E (26 states x5): hitbox $C9 while open. At anim states 9 and $12 (tick 0) fires a shell: anim $6F, routine $13, hitbox $C0, x+-12, y-12, yvel 04.00 (+up), xvel by |dx|: <31 00.80, <46 01.00, <61 01.80, else 02.00. Shell: gravity cfg h$08, walls cfg 7/8, explodes (anim $71, routine 0) on floor/wall. Anim end: closed (hitbox $A9) and idle 60 or 120 frames (RNG). Anims: 0x6E. Spawns: 94.
- **13 Bikky**: Big jumper (guards boss corridors). On ground: hitbox $A5 (contact + deflect), plays anim $72 states 0-7 (stomp sound $20 on landing). At state 8: jumps with yvel 05.A8 (+up), face_player, hitbox $C5 (shootable). Moves horizontally at 1.33 px/f only while airborne (walls cfg $0E/$0F, gravity cfg h$10). Only shootable in the air. Anims: 0x72.
- **1B Hari Harry**: Hedgehog. Hides 60 frames (anim frozen, hitbox $C6). State 2 (curled, anim $76): fires a 5-needle volley at anim state 1 tick 1 and again at state 3 tick 1 (from routine path, tick 2 on later cycles). Needles: routine $36 linear, hitbox $CB, HP 1; (x, dy +down) / facing / anim / flags: (0, FD.00 = 3 up) f2 $40 $90; (02.1F, FD.E1) f2 $79 $90; (03.00, 0) f2 $78 $90; (03.00, 0) f1 $78 $D0; (02.1F, FD.E1) f1 $79 $D0 -> up, up-left, left, right, up-right. At state 4 tick 2 -> 16-frame pause, then walk: anim $77, face_player, 90 frames at 1.B3 px/f, hitbox $AA (contact + deflect) on the floor, gravity cfg h$0E, walls $1C/$1D, reverses at walls. Then curl (anim $76, hitbox $C6) for 255 frames, then fire again. Anims: 0x76, 0x77. Spawns: 98, 99, 9A.
- **23 Needle Press**: Ceiling spike crusher; invulnerable (buster 0). Retracted = flags bit2 (invisible, no collision). Activates when |dx| < 97 ($61). Anim $96 frames: frame 0 -> hitbox $80 and retract with a 30-frame hold; frame 2 (extended) -> hitbox $AE (contact + deflect) held 30 frames; other frames hitbox $A4. Anim ticks frozen during the holds. Anims: 0x96.
- **92 Hammer Joe hammer**: Constant horizontal 03.33 px/f by facing (block_breaker routine). Buster damage 0 -> buster shots deflect. Anims: 0x28.
- **93 Met bullet**: Linear: x by facing at xvel, y += dy (+down). Despawns on Y-screen change or offscreen. Anims: 0x73.
- **94 Cannon shell**: Lob: yvel 04.00 up + entity gravity, xvel by distance; explodes (anim $71) on floor/wall. Anims: 0x6F, 0x71.
- **98 Hari Harry needle (up)**: Linear projectile, dy FD.00 (3 px/f up). Anims: 0x40.
- **99 Hari Harry needle (horizontal)**: Linear projectile, x 03.00. Anims: 0x78.
- **9A Hari Harry needle (diagonal)**: Linear projectile, x 02.1F, dy FD.E1 (up). Anims: 0x79.

**Gimmicks.** Needle Presses ($23) are the stage hazard: invulnerable, deflect shots, retract to nothing (flags bit2). No spike, water or breakable tiles exist in the Needle collision table (only solid, ladder, ladder top). On the boss-gate scroll the camera copies 4 bytes from `$AAA2` into BG palette 3 (cosmetic). Bikky ($13) guards the corridor before the boss.

## Stage 1: Magnet Man

Rooms (screen ranges, scroll): 0: 0-4 h-scroll (param 0x09, pages $0A/$18), 1: 5-5 no h-scroll, entered going down (param 0x0E, pages $1D/$1F), 2: 6-7 h-scroll, entered going down (param 0x13, pages $0C/$1B), 3: 8-8 no h-scroll, entered going down (param 0x08, pages $15/$17), 4: 9-10 h-scroll, entered going down (param 0x09, pages $0A/$18), 5: 11-11 no h-scroll, entered going down (param 0x01, pages $0A/$19), 6: 12-15 h-scroll, entered going down (param 0x09, pages $0A/$18), 7: 16-16 no h-scroll, entered going up (param 0x09, pages $0A/$18), 8: 17-17 no h-scroll, entered going up (param 0x06, pages $13/$14), 9: 18-18 h-scroll, entered going up (param 0x13, pages $0C/$1B), 10: 19-19 h-scroll (param 0x00, pages $08/$09), 11: 20-20 h-scroll (param 0x23, pages $2E/$28).

Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-30-37 / 0F-0F-30-27 / 0F-0F-30-15 (palettes 2-3 change per room; see the JSON). BG CHR 0x44/0x46. Checkpoints: screen 12 (room 6, list cursor 23), screen 19 (room 10, list cursor 35).

**Objects** (list order; screen:x,y type):

`0 1:72,40 0F` `1 1:200,104 0F` `2 2:120,40 0F` `3 2:200,40 0F` `4 3:56,104 0F` `5 3:168,40 0F` `6 4:104,40 0F` `7 5:48,4 3E` `8 6:168,176 5C` `9 7:200,176 5C` `10 8:80,56 36` `11 8:112,88 36` `12 9:176,176 25` `13 9:176,176 16` `14 9:216,136 36` `15 9:248,136 36` `16 10:16,128 25` `17 10:16,128 16` `18 10:40,56 36` `19 11:80,60 51` `20 11:112,60 51` `21 11:144,60 51` `22 11:176,60 51` `23 13:144,144 25` `24 13:144,144 16` `25 14:80,144 25` `26 14:80,144 16` `27 14:208,176 3D` `28 14:208,176 31` `29 16:136,108 53` `30 16:120,108 53` `31 16:72,184 52` `32 16:40,184 50` `33 17:128,84 02` `34 18:216,80 5C` `35 20:200,0 48`

| id | name | HP | buster hits | contact | hitbox (w x h) | hitbox byte | routine |
|---|---|---|---|---|---|---|---|
| 02 | New Shotman | 3 | 3 | 4 | 26x28 | 0xC2 | main_new_shotman $9DB4 |
| 0F | Mag Fly | 1 | 1 | 4 | 22x36 | 0xC4 | main_mag_fly $9ABB |
| 16 | Magnet Force (pull, faces left) | - | not shootable at spawn | - | 0x0 | 0x00 | main_magnet_force $9D84 |
| 25 | Magnet (wall magnet sprite, faces left) | - | not shootable at spawn | - | 0x0 | 0x00 | none (no AI) |
| 31 | Magnet (wall magnet sprite, faces right) | - | not shootable at spawn | - | 0x0 | 0x00 | none (no AI) |
| 36 | Peterchy | 3 | 3 | 4 | 26x28 | 0xC2 | main_peterchy $B47C |
| 3D | Magnet Force (pull, faces right) | - | not shootable at spawn | - | 0x0 | 0x00 | main_magnet_force $9D84 |
| 3E | Proto Man (stage encounter) | 28 | 28 | 4 | 26x28 | 0xC2 | main_proto_man $9FF7 |
| 48 | Magnet Man (Robot Master intro object) | 28 | buster deflected (damage 0) | - | 38x36 | 0xCA | main_robot_master_intro $B853 |
| 50 | Large weapon energy | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 51 | Large health energy | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup $BDF9 |
| 52 | Small health energy | 28 | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 53 | Small weapon energy | 28 | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup $BDF9 |
| 5C | Giant Springer | 8 | 8 | 6 | 38x36 | 0xCA | main_giant_springer $9194 |
| 90 | New Shotman horizontal shot | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_block_breaker $85C9 |
| 91 | New Shotman lobbed shot | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_shotman_bullet $9F12 |
| 9F | Proto Man buster shot | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_block_breaker $85C9 |
| A0 | Small springer | 1 | 1 | 2 | 22x20 | 0xC0 | main_chibee $92B6 |
| A2 | Magnet appearing block (sprite platform) | - | not shootable at spawn | - | 16x16 | 0x17 | none |

**Behaviour** (types first seen in this stage; speeds whole.sub hex px/f):

- **02 New Shotman**: Stationary (speed 0, no gravity call). Two independent attacks. (1) Horizontal pair: every 30 frames fires 2 shots (one left, one right) at x+-15, y-4: anim $73, routine $1B (constant horizontal mover, xvel 01.80 = 1.5 px/f), hitbox $8B (contact only), 3 pairs then a 90-frame pause, repeat. (2) Lob: while |dx| < 80 ($50) switches to anim $5A, face_player, and every 30 frames lobs a shot: routine $0C, anim $73, yvel 04.00 (+up), y-16; xvel by |dx|: <31 -> 00.80, <46 -> 01.00, <61 -> 01.80, else 02.00 (table shotman_distance_table/xvel). Shot uses gravity probe cfg h$12, walls cfg $1E/$1F, explodes (anim $71, routine 0) on floor/wall. After 2 lobs, 120 frames with no lob. Anim returns to $59 when $5A ends. Anims: 0x59, 0x5A. Spawns: 90, 91.
- **0F Mag Fly**: Flies horizontally at 1.00 px/f in the direction set at spawn (face_player), no terrain. Magnet: if the player is below it with |dx| < 16 and in state 0/1, the player enters state 5 (ride): player yvel += 0.25/f (cap 7) and is moved up with move_up_collide (if he was falling, yvel = 00.55); once 32 px above the mount Y the player's yvel = 0 and he is carried horizontally with the Mag Fly at 1.00. D-pad up/down nudge 0.25; A jumps off. Ride ends when the player is above the Mag Fly or |dx| >= 16 (yvel FF.AB). Anims: 0x62.
- **16 Magnet Force (pull, faces left)**: Invisible field object paired with a $25 magnet sprite at the same spot. Each frame: if |dy| < 28 and |dx| < 104 and the player is on the entity's facing side (no hflip: player to its LEFT; $3D variant with hflip: player to its RIGHT), writes $36/$37/$38 so the player prelude moves the player 1.00 px/f toward the magnet (move_left/right_collide). Flags $90 so it IS drawn: anim $36 (2 states x4, tiles $F0-$F2 from the room page) - presumably the magnetic-field sparkle in front of the $25/$31 magnet body (not checked in an emulator). No hitbox: cannot be hurt and does not hurt. Anims: 0x36.
- **25 Magnet (wall magnet sprite, faces left)**: No AI (routine 0). Static animated magnet graphic (anim $2D, 3 frames x5), no hitbox. Placed at the same point as a $16 force object. Anims: 0x2D.
- **31 Magnet (wall magnet sprite, faces right)**: No AI. As $25 with flags $D0 (hflip). Paired with $3D. Anims: 0x2D.
- **36 Peterchy**: Walking eye. Walks at 0.80 (gravity cfg h$08, walls $1A/$1B), reverses at walls. After coming within 16 px of the player it reverses once the player is > 48 px away. Anims: 0x50.
- **3D Magnet Force (pull, faces right)**: Same as $16 but spawns with flags $D0 (hflip): pulls when the player is to its right. Anims: 0x36.
- **3E Proto Man (stage encounter)**: Cutscene init: whistle (music $11) 180 frames, player stunned if grounded, then stage music restarts and Proto Man becomes visible. Falls until y >= $90, then normal gravity. Walks at 1.00 between x $2A and $D6, jumping (05.A8) at walls. Within 96 px attacks with repeated jumps, firing on the way down at anim state 1: anim $18, routine $1B (4.00 px/f), hitbox $8B, x+-13; 4-frame cooldown after landing. HP 28; at 0 no normal death: hitbox 0, waits to land, anim $99 (teleport), rises with +0.332/f^2 (cap 12), offscreen -> proto_man_flag = $80. Then bank09 clears wall metatiles: Magnet: metatiles $31,$39 at (x $18,y $C0),($28,$D0); Hard: $23,$24,$2B,$2C,$33,$34,$3B,$3C at x $70/$90, y $90/$B0/$D0/$E0; proto_man_wall_override makes those columns passable. Anims: 0x83, 0x86, 0x85, 0x88, 0x99. Spawns: 9F.
- **5C Giant Springer**: Walks at 0.80 for 30 frames (hitbox $CA, gravity cfg h$1E, walls $20/$21), reversing at walls. Then anim $BC; when it ends, if no child alive (spawn_id $80 marker) spawns a small springer: anim $BD, routine $75 (chibee set 0: speed 2.00, 16 directions, anims $BD-$C1 by direction, re-aim every 8 frames; first 8 frames move up 2 px/f), hitbox $C0, HP 1, y-23. If the player is within 48 px: bounce state anim $C2 for 60 frames (hitbox $DB if the player is above, $CA if below) until the player is > 48 px away. Anims: 0xBB, 0xBC, 0xC2. Spawns: A0.
- **90 New Shotman horizontal shot**: Constant horizontal 01.80 px/f, no terrain; despawned offscreen. Anims: 0x73.
- **91 New Shotman lobbed shot**: yvel 04.00 up, gravity (probe cfg h$12), xvel by distance; explodes (anim $71) on floor/wall. Anims: 0x73, 0x71.
- **9F Proto Man buster shot**: Constant horizontal 4.00 px/f. Anims: 0x18.
- **A0 Small springer**: Chibee set 0: speed 2.00, re-aim every 8 frames; anim chosen by direction (BD/BE/BF/C0/C1, hflip for rightward directions). Anims: 0xBD, 0xBE, 0xBF, 0xC0, 0xC1.
- **A2 Magnet appearing block (sprite platform)**: Spawned by bank09 stage_clear_spawner (not the spawn list). flags $9A = drawn, world, wide margin, bit1 SOLID BOX (player is pushed out on all sides using the shape $17 player ranges 16x20). Lives 108 frames (anim $2C 12 defs x9 then def 0). Anims: 0x2C.

**Gimmicks.**
- **Magnet pull** ($16/$3D + visual $25/$31 at the same point): horizontal pull of 1.00 px/f toward the magnet while |dy| < 28 and |dx| < 104 on the side it faces. It adds to the player's own walking (applied through `move_*_collide`, so walls still stop it).
- **Mag Fly** ($0F) lifts the player (ride state 5, see table notes); not terrain, but it carries the player.
- **Appearing blocks** (screens $0C-$0F): NOT list objects. Bank09 `stage_clear_spawner` spawns sprite platforms (pseudo-type A2: anim $2C, flags $9A = solid box) every 60 frames in a per-zone cycle, chosen by the PLAYER's 16-bit x (zones end at $0CE0, $0D80, $0E40, $0FC0; nothing after $0FC0). Each block is solid for its whole 108-frame life (no contact damage), sized 16x16 for collision (contact ranges 16/20 against the player origin). Full group list: `gimmicks.magnet_appearing_blocks.zones` in the JSON. Zone change restarts the zone's cycle with a fresh 60-frame timer.
- **Proto Man** ($3E, screen 5) fights on arrival; when he leaves, metatiles $31,$39 at (x $18,y $C0) and ($28,$D0) of that screen are erased and made passable (`proto_man_wall_override`). That opening is the path on.
- Spikes (collision $50) only on screens $11 and $1B.

## Stage 2: Gemini Man

Rooms (screen ranges, scroll): 0: 0-8 h-scroll (param 0x04, pages $0F/$16), 1: 9-9 h-scroll (param 0x16, pages $1D/$35), 2: 10-12 h-scroll, entered going down (param 0x03, pages $0C/$0E), 3: 13-13 no h-scroll, entered going up (param 0x03, pages $0C/$0E), 4: 14-18 h-scroll, entered going up (param 0x33, pages $08/$0E), 5: 19-19 no h-scroll, entered going down (param 0x09, pages $0A/$18), 6: 20-25 h-scroll, entered going down (param 0x33, pages $08/$0E), 7: 26-26 no h-scroll, entered going up (param 0x02, pages $0C/$0D), 8: 27-27 h-scroll, entered going up (param 0x0B, pages $15/$1A), 9: 28-28 h-scroll (param 0x00, pages $08/$09), 10: 29-29 h-scroll (param 0x27, pages $32/$33).

Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-30-37 / 0F-0F-30-27 / 0F-0F-30-11 (palettes 2-3 change per room; see the JSON). BG CHR 0x4C/0x4E. Checkpoints: screen 20 (room 6, list cursor 35), screen 28 (room 9, list cursor 60).

**Objects** (list order; screen:x,y type):

`0 1:88,56 18` `1 2:24,88 18` `2 2:52,180 3B` `3 2:184,72 18` `4 3:40,88 18` `5 3:120,164 3B` `6 3:136,56 18` `7 4:40,104 18` `8 4:72,168 18` `9 4:168,148 3B` `10 5:72,152 18` `11 5:168,104 18` `12 6:104,136 18` `13 6:136,168 18` `14 6:152,180 3B` `15 7:24,88 18` `16 7:104,120 18` `17 7:200,152 18` `18 8:56,104 18` `19 8:88,72 18` `20 8:136,148 3B` `21 9:128,0 78` `22 9:128,176 74` `23 10:72,56 55` `24 10:184,88 50` `25 11:144,71 56` `26 14:48,72 52` `27 15:232,24 08` `28 16:104,24 08` `29 16:192,156 1C` `30 16:216,24 08` `31 18:24,24 08` `32 18:32,156 1C` `33 18:216,24 08` `34 19:64,72 50` `35 21:240,216 55` `36 21:248,200 1A` `37 22:152,200 1A` `38 22:168,24 08` `39 22:240,216 54` `40 22:248,200 1A` `41 23:8,136 52` `42 23:120,200 1A` `43 23:136,24 08` `44 23:200,24 08` `45 23:248,200 1A` `46 24:104,200 1A` `47 24:136,24 08` `48 24:200,200 1A` `49 24:216,136 52` `50 24:248,24 08` `51 25:72,24 08` `52 25:120,200 1A` `53 25:168,200 1A` `54 25:200,24 08` `55 25:231,200 1A` `56 25:232,56 54` `57 26:44,88 26` `58 26:76,120 26` `59 27:168,168 13` `60 29:216,0 49`

| id | name | HP | buster hits | contact | hitbox (w x h) | hitbox byte | routine |
|---|---|---|---|---|---|---|---|
| 08 | Yambow | 3 | 3 | 3 | 22x28 | 0xC8 | main_yambow $96C5 |
| 13 | Bikky | 6 | not shootable at spawn (deflects) | 8 | 38x60 | 0xA5 | main_bikky $9D31 |
| 18 | Nitron | 1 | 1 | 4 | 26x28 | 0xC2 | main_nitron $A498 |
| 1A | Gyoraibo | 2 | 2 | 6 | 38x36 | 0xCA | main_gyoraibo $A66B |
| 1C | Penpen Maker | 10 | not shootable at spawn | 8 | 70x68 | 0x98 | main_penpen_maker $A7CB |
| 26 | Mechakkero | 1 | 1 | 3 | 22x20 | 0xC0 | main_mechakkero $B1BD |
| 3B | Bomber Pepe | 6 | 6 | 6 | 30x36 | 0xC1 | main_bomber_pepe $AA0A |
| 49 | Gemini Man (Robot Master intro object) | 28 | not shootable at spawn | - | 38x36 | 0x8A | main_robot_master_intro $B853 |
| 50 | Large weapon energy | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 52 | Small health energy | 28 | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 54 | E-tank | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 55 | 1-up | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 56 | Surprise box | - | not shootable at spawn | - | 0x0 | 0x00 | main_surprise_box $BED2 |
| 74 | Proto Man cutscene prop (Gemini) | - | not shootable at spawn | - | 0x0 | 0x00 | none (no AI) |
| 78 | Proto Man cutscene (Gemini) | - | not shootable at spawn | - | 0x0 | 0x00 | main_proto_man_gemini_cutscene $A1E2 |
| 95 | Nitron bomb | - | not shootable at spawn | 2 | 14x92 | 0x93 | main_nitron_bomb $A5FE |
| 96 | Gyoraibo torpedo | 1 | buster deflected (damage 0) | 2 | 22x20 | 0xC0 | main_gyoraibo_child $A735 |
| 97 | Gyoraibo bubble | - | not shootable at spawn | - | 0x0 | 0x00 | none |
| 9B | Penpen | 1 | 1 | 4 | 22x20 | 0xC0 | main_penpen_walk $A93F |
| 9E | Bomber Pepe bomb | 1 | 1 | 3 | 22x20 | 0xC0 | main_pepe_bomb $AAE0 |
| A1 | Gemini breakable-block debris bug | 1 | 1 | 1 | 22x20 | 0xC0 | main_block_debris $A63A |

**Behaviour** (types first seen in this stage; speeds whole.sub hex px/f):

- **18 Nitron**: Approaches horizontally at 0.CC px/f (move_sprite, no terrain) until |dx| < 64. Then 6 steps x 13 frames with (x speed, dy +down) = (00.C3,01.D9) (01.6A,01.6A) (01.D9,00.C3) (02.00,0) (01.D9,-00.C3) (01.6A,-01.6A) (x always in facing direction): a dive-and-recover arc. Bombs during the arc: first immediately at arc start, then every 27 / 17 / 27 frames (cooldown 26, 16 after the 2nd bomb, else 26): anim $81, routine $26, hitbox $93 (contact only, HP 0), x+0, y+16. After the 6 steps climbs straight up at 3.00 px/f forever. Anims: 0x53. Spawns: 95.
- **1A Gyoraibo**: Swimmer (Gemini water). Moves horizontally at 2.00 (walls cfg $14/$15); after hitting a wall it sinks at 0.80 px/f forever. Once, when |dx| < 8: anim $33 then $32 with xvel 4.00, and spawns a torpedo: anim $34, routine $29, hitbox $C0 (buster damage 0 -> deflects shots), y-16, rises at 2.00 px/f (cfg h$17) and explodes at the ceiling (anim $71, routine $56 = part spawner, 8 harmful fragment sprites with hitbox $80). One cosmetic bubble (anim $68, plays once) when y < $B4. Anims: 0x32, 0x33. Spawns: 96, 97.
- **1C Penpen Maker**: Large stationary generator. On spawn sets BG palette 3 colours $060D-$060F. Weapon hit test at y-16 (shootable part); body hitbox $98 (contact, shots pass). Spawns a Penpen every [60,30,120,60] frames (RNG): anim $93, routine $46 (slides at 2.80 px/f in facing direction, explodes at walls), hitbox $C0, HP 1, x-8, y+28. On death: routine $63 explosion sequence (4 explosions at offsets, palette swaps); no item drop path checked. Anims: 0x95. Spawns: 9B.
- **26 Mechakkero**: Hopping frog robot. State 0 (air): moves horizontally at 2.00 (walls cfg $18/$19), gravity cfg h$18; anim $2A, hitbox $C3. On landing: random jump yvel 04.52 or 05.A8 (RNG bit0), hitbox $CB, anim $2B, state 1. State 1: when $2B reaches state 2 -> anim $29 (held at frame 0); then if timer==0: timer=60, face_player, back to state 0 (jumps with the stored yvel); else timer--. Net: first landing jumps right after the squat; every later landing waits 60 frames. Anims: 0x29, 0x2A, 0x2B.
- **3B Bomber Pepe**: Hopping penguin. Hops: on landing yvel 03.44 (gravity cfg h$20, walls $0A/$0B), x speed 1.00; anims $3C air / $3D landing / $3B. Bounce state 30 then 60 frames, then face_player. Throws a bomb every [60,30,120,60] frames: anim $3E, routine $1D, hitbox $C0, HP 1, x+-8. Bomb bounces 3 times with (yvel +up, xvel) = (04.9E,01.00) (03.44,01.00) (02.4F,00.80), then counts down 30 frames -> explosion anim $71, routine $39 (part spawner: 8 fragments, hitbox $80 contact 6). Anims: 0x3B, 0x3C, 0x3D. Spawns: 9E.
- **74 Proto Man cutscene prop (Gemini)**: No AI (routine 0); anim $A8 (6 states x9, ends on def $6E held? loops). Placed under the $78 Proto Man cutscene object on Gemini screen 9. Exact role unverified (likely the item/marker Proto Man stands on). Anims: 0xA8.
- **78 Proto Man cutscene (Gemini)**: Routine $71 (main_proto_man_gemini_cutscene $A1E2): whistle, player stunned, Proto Man drops in and lands at y $9C, anim $88 for 255 frames, then teleports up/away and sets proto_man_flag (which reloads BG CHR $E9=$4E and palette from $AABE for the Gemini wall section). Anims: 0x88, 0x99.
- **95 Nitron bomb**: Falls with gravity (cfg h$12) from rest; on landing explosion $71 + sfx $24 (hitbox stays $93, contact 2), when $71 reaches state 4 -> anim $80 flame (17 states x4, ends with def 0 = despawn after 64 frames), still harmful. Anims: 0x81, 0x71, 0x80.
- **96 Gyoraibo torpedo**: Rises 2.00 px/f; at ceiling: anim $71, routine $56 part spawner (harmful fragments hitbox $80, routine $54 contact 4). Buster damage 0 (deflects). Anims: 0x34, 0x71.
- **97 Gyoraibo bubble**: Cosmetic, plays once and despawns (def 0). Anims: 0x68.
- **9B Penpen**: Slides at 2.80 px/f by facing; explodes at walls. Anims: 0x93.
- **9E Bomber Pepe bomb**: Bounces 3x then 30-frame fuse -> explosion with harmful fragments (routine $39 -> parts $55, contact 6). Anims: 0x3E, 0x71.
- **A1 Gemini breakable-block debris bug**: Spawned when a player shot breaks a $70 block (max 3 alive). Plays $71, then anim $92 and homes on the player at 00.40 px/f on each axis independently (nutton_homing_entry), no terrain. HP 1. Anims: 0x71, 0x92.

**Gimmicks.**
- **Breakable blocks**: BG sub-tile $09 has collision $70 (screens $0B-$0E, $1E). A player shot with routine $01 (the Mega Buster and the other weapons whose `weapon_main_ID` is $01) that probes such a tile at its feet (cfg h$06) while 16 <= screen x < 240 erases the 2x2 metatile, is consumed, and records the break in `$0110-$014F` (cleared only on stage entry, so broken blocks stay broken after death). It also spawns debris pseudo-type A1: an explosion that turns into a small homing bug (anim $92, 0.25 px/f per axis toward the player, HP 1, contact 1). At most 3 bugs; extra breaks just explode.
- **Water** (collision $80, screens $14-$19): only Rush Marine reacts. Mega Man and enemies use normal physics. IRQ mode $09 draws a wavy strip (cosmetic).
- **Behind-BG tiles** (collision $60) on most screens from $0A: passable; things inside render behind BG.
- **Stage start**: from screen 0, `game_mode` = 2 and `$5E` = $9F, so the NMI scrolls X from `$5F` with Y 0 (a background effect). The first room transition clears it, forces BG CHR `$E9` = $42 and reloads the room. Purpose not checked in an emulator.
- **Proto Man cutscene** ($78 at 9:128,0, with prop $74 at 9:128,176): no fight. When he leaves, `proto_man_flag` makes bank09 reload BG CHR `$E9` = $4E and the palette from `$AABE`.
- Penpen Maker ($1C) is mostly background art: only small sprite parts are drawn, and it sets BG palette 3 colours on spawn.

## Stage 3: Hard Man

Rooms (screen ranges, scroll): 0: 0-5 h-scroll (param 0x2F, pages $11/$16), 1: 6-6 no h-scroll, entered going up (param 0x17, pages $13/$0B), 2: 7-9 h-scroll, entered going up (param 0x05, pages $11/$12), 3: 10-10 no h-scroll, entered going up (param 0x17, pages $13/$0B), 4: 11-11 no h-scroll, entered going up (param 0x05, pages $11/$12), 5: 12-15 h-scroll, entered going up (param 0x2D, pages $0C/$0D), 6: 16-16 no h-scroll, entered going up (param 0x00, pages $08/$09), 7: 17-18 h-scroll, entered going up (param 0x2F, pages $11/$16), 8: 19-19 no h-scroll, entered going down (param 0x0E, pages $1D/$1F), 9: 20-20 no h-scroll, entered going down (param 0x0E, pages $1D/$1F), 10: 21-21 h-scroll, entered going down (param 0x0B, pages $15/$1A), 11: 22-22 h-scroll (param 0x0B, pages $15/$1A), 12: 23-23 h-scroll (param 0x24, pages $27/$29), 13: 24-24 no h-scroll, entered going up (param 0x0D, pages $1D/$1E).

Sprite palettes for room 0: 0F-0F-2C-11 / 0F-0F-30-37 / 0F-0F-30-27 / 0F-0F-27-15 (palettes 2-3 change per room; see the JSON). BG CHR 0x50/0x52. Checkpoints: screen 12 (room 5, list cursor 16), screen 22 (room 11, list cursor 39).

**Objects** (list order; screen:x,y type):

`0 1:120,40 1F` `1 2:136,40 1F` `2 3:136,40 1F` `3 4:112,184 21` `4 4:144,184 21` `5 4:176,184 21` `6 5:48,88 50` `7 5:80,104 21` `8 5:112,104 21` `9 5:144,104 21` `10 6:120,80 03` `11 8:40,176 1D` `12 8:200,160 1D` `13 10:40,152 50` `14 10:104,144 03` `15 11:104,176 1D` `16 13:40,132 12` `17 14:40,164 12` `18 15:72,68 12` `19 15:136,88 54` `20 16:56,164 09` `21 16:72,60 51` `22 16:88,60 51` `23 16:104,60 51` `24 16:120,52 09` `25 17:80,184 21` `26 17:112,184 21` `27 17:144,184 21` `28 17:168,56 1F` `29 17:176,184 21` `30 17:208,184 21` `31 17:240,216 21` `32 18:16,184 21` `33 18:48,184 21` `34 18:80,200 21` `35 18:112,184 21` `36 19:48,4 3E` `37 20:216,184 50` `38 21:200,168 13` `39 23:200,0 4A`

| id | name | HP | buster hits | contact | hitbox (w x h) | hitbox byte | routine |
|---|---|---|---|---|---|---|---|
| 03 | Hammer Joe | 8 | not shootable at spawn (deflects) | 4 | 30x36 | 0xA1 | main_hammer_joe $8BFD |
| 09 | Met | 1 | not shootable at spawn (deflects) | 4 | 30x20 | 0xA3 | main_met $9783 |
| 12 | Pickelman Bull | 3 | 3 | 6 | 30x52 | 0xCC | main_pickelman_bull $9C56 |
| 13 | Bikky | 6 | not shootable at spawn (deflects) | 8 | 38x60 | 0xA5 | main_bikky $9D31 |
| 1D | Returning Monking | 8 | 8 | 3 | 38x44 | 0xC7 | main_returning_monking $AEC3 |
| 1F | Have Su Bee | 3 | 3 | 6 | 38x36 | 0xCA | main_have_su_bee $AD09 |
| 21 | Wanaan | - | not shootable at spawn | 4 | 30x20 | 0x83 | main_wanaan $AFD7 |
| 3E | Proto Man (stage encounter) | 28 | 28 | 4 | 26x28 | 0xC2 | main_proto_man $9FF7 |
| 4A | Hard Man (Robot Master intro object) | 28 | buster deflected (damage 0) | - | 46x44 | 0xD0 | main_robot_master_intro $B853 |
| 50 | Large weapon energy | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 51 | Large health energy | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup $BDF9 |
| 54 | E-tank | - | not shootable at spawn | - | 0x0 | 0x00 | main_item_pickup_large $BDFD |
| 92 | Hammer Joe hammer | 1 | buster deflected (damage 0) | 2 | 22x20 | 0xC0 | main_block_breaker $85C9 |
| 93 | Met bullet | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_linear_projectile $9885 |
| 9C | Beehive | 1 | buster deflected (damage 0) | 2 | 38x20 | 0xCF | main_beehive $AE28 |
| 9D | Chibee (bee) | 1 | 1 | 3 | 22x20 | 0xC0 | main_chibee $92B6 |
| 9F | Proto Man buster shot | - | not shootable at spawn | 2 | 10x8 | 0x8B | main_block_breaker $85C9 |

**Behaviour** (types first seen in this stage; speeds whole.sub hex px/f):

- **12 Pickelman Bull**: Bulldozer with a rider. Hit test: the weapon check is done twice: with y-23 and hitbox $C3 (rider, shootable) via process_sprites_top_spin_check; otherwise body hitbox $AC (contact, deflects). Drives at 1.00 px/f for a timer from [16,32,48,16] (RNG), walls cfg $10/$11, probes the floor ahead (move_down_collide cfg $2A) and reverses at ledges or walls. Then stops 30 frames with a +-1 px x jiggle every 2 frames. Repeat. Anims: 0x31.
- **1D Returning Monking**: Monkey. Spawns standing (anim $43), waits 30 frames, jumps with yvel 09.3C (+up, entity gravity 0.332) holding anim $45 until it touches the ceiling (tile result bit4 set) -> anim $44 (hanging). Hangs until |dx| < 40, then drops (anim $45, gravity cfg h$15). On landing: hopping chase: walks at 1.B3 (walls $16/$17), every landing yvel 06.BB, face_player, anim $43 for one frame then $46 in the air. Once, when HP == 4 exactly, it jumps back to the ceiling (09.3C), hangs 90 frames, then drops and resumes. Anims: 0x43, 0x44, 0x45, 0x46.
- **1F Have Su Bee**: Spawns invisible ($9C). When |dx| < 40: becomes visible and teleports 80 px forward in its facing (it faces the player, so it lands 40-80 px past the player), face_player. Flies toward/past the player at 4.00 px/f (no terrain) until |dx| >= 80, then hovers 48 frames moving vertically at 00.80 px/f (direction flips after 30 frames), turned to face the player. Then anim $3A and drops a beehive (anim $35, routine $2F, hitbox $CF, HP 1, y+24, falls at constant 04.50 px/f with floor probe cfg h$08). Then flies on at 4.00 forever. Beehive on landing: anim $71 explosion (routine $3A part spawner, harmless fragments) and 5 bees (anim $41, routine $3B chibee, hitbox $C0, HP 1) at (dx,dy) (-24,-24) (-24,+24) (+1,+1) (+24,-24) (+24,+24): first 8 frames move down at 01.33, then re-aim every 8 frames toward the player at speed ~1.2 (chibee set 1, 16 directions). Anims: 0x3F, 0x3A. Spawns: 9C, 9D.
- **21 Wanaan**: Pipe trap (flags $B4: behind BG, invisible). Waits until |dy| < 24 and |dx| < 24. Then after 33 frames becomes visible with hitbox $A3 (contact + deflect, never damaged: buster 0), rises 3 px/f for 6 frames (anim state 0, jaws open), sound clamp, then snaps (anim state 1) and moves down 2 px/f for 16 frames, then resets y to the start, invisible again, hitbox $83, back to waiting. Anims: 0x42.
- **9C Beehive**: Falls constant 04.50 px/f (floor cfg h$08); on landing explodes and releases 5 bees. Anims: 0x35, 0x71.
- **9D Chibee (bee)**: Chibee set 1: re-aims every 8 frames (track_direction_to_player turns one 22.5-degree step per call), speed ~1.2 px/f (01.33 on axes); dy +down; despawns on Y-screen change. Anims: 0x41.

**Gimmicks.** No special collision tiles at all (solid / ladder / ladder top only). Proto Man ($3E at 13:48,4) fights; when he leaves, 8 metatiles ($23,$24,$2B,$2C,$33,$34,$3B,$3C at x $70/$90, y $90/$B0/$D0/$E0) are erased and made passable, opening the way. Wanaan ($21) pipe traps are invulnerable. Room 13 (screen 24) follows the boss room and looks unused by the Robot Master stage.

## Shared pickups

| id | item | anim |
|---|---|---|
| 50 | large weapon energy (+10) | $FB |
| 51 | large health (+10) | $F9 |
| 52 | small health (+2) | $FA |
| 53 | small weapon energy (+2) | $FC |
| 54 | E-tank | $FD |
| 55 | 1-up | $FE |
| 56 | surprise box | — |

- **Collection.** Contact collects. Energy refills one unit per 4 frames.
- **Placed items.** They fall with gravity and set their `$0150` bit (see engine rules).
- **Surprise box (56).** Any weapon hit opens it: explosion, then a random item. RNG thresholds 5/15/25/35/65/99 map to anims FB, F9, FA, FC, FE, FD.
- **Bosses.** The Robot Master objects 47-4A (`main_robot_master_intro` $B853, boss anims in bank $15) are listed for position only. Their fights are covered elsewhere (`MM3_BOSSES.md`).

## Verification

- **PRG.** The disassembly rebuilt byte-identical to the ROM's PRG. All tables, labels and addresses come from that build.
- **Sprites.** Every type's frames were rendered from the JSON (tile file offsets, offsets, flips, room palettes) into a contact sheet and inspected. The assembled sprites look correct:
  - Met, Hammer Joe throw cycle, Bikky, Have Su Bee, Proto Man incl. teleport beam
  - Hari Harry and needles, Giant Springer, Pickelman Bull, Cannon
  - Needle Press, Yambow, Nitron and its flame, Gyoraibo, Monking, Mechakkero, Bomber Pepe, Peterchy, Mag Fly, New Shotman, Gemini debris bug
- **Not run in an emulator.** Behaviour numbers come from the code, not from fceux. `verified.frames_matched` is null.

## Unverified / caveats

- **Display-only objects.**
  - $25/$31 (magnet bodies) rendered as faint dots with room 4's palette. The page or palette choice for them may be wrong, or the sprite is just a small overlay.
  - Magnet Force $16/$3D are drawn (flags $90, anim $36). I assumed that is the field sparkle.
  - $74 (anim $A8) under the Gemini Proto Man cutscene: role not confirmed.
- **Penpen Maker.** Its body is background tiles; only parts are sprites. Its death sequence (routine $63) was only skimmed.
- **Gemini start-of-stage scroll mode** (`game_mode` 2, `$5F`): purpose not confirmed.
- **Terrain probe configs.** h$0F, h$15 and v$0A decode oddly. They are kept as decoded.
- **Timings.** Frame counts like "fires at state N tick M" are from the code paths; exact frame offsets relative to spawn were not measured.
- **Names.** Taken from the disassembly labels.
- **Code quirks** (reproduce or ignore as wanted):
  - The Magnet block spawner does not check that a free slot was found.
  - The block-debris homing step tests the wrong flag for "same x".
  - Proto Man's AI has `tya` slips noted in the disassembly.

