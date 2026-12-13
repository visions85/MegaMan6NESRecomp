# Mega Man 3 endgame bosses for the MM6-engine crossover

Doc Robots, Break Man and the Wily Castle (stages $0C-$11). This is the companion to
`MM3_BOSSES.md` (the eight Robot Masters) and follows `../mm2/MM2_WILY.md` §3 per boss.

Source: the MM3 ca65 disassembly (`/home/david/code/mega-mega-man/mm3`). Numbers were
checked against `Mega Man 3 (USA).nes` (CRC 603AAA57) with read-only scripts: da65 of
single banks and table readers. Nothing was run in an emulator, and the disassembly was
not assembled. No ROM bytes or tables are copied here: tables are cited by label, CPU
address or file offset, and only scalar constants (speeds, timers, hp) are given.

Items marked **[?]** are inferred but not confirmed.

## 0. Conventions and corrections

### Conventions
Same as `MM3_BOSSES.md` "Conventions":
- **Speeds** are whole.sub hex, plus px/frame.
- **y velocity:** positive = up for `move_vertical_gravity`, `move_sprite_up` and
  `apply_y_speed`.
- **Gravity:** $00.55 per frame; terminal speed $F9.00.
- **Hitbox byte:** bit7 = hurts on contact, bit6 = shootable, bit5 = reflects shots,
  low 5 bits = shape.
- **Entity arrays:** stride $20, enemy slots $10-$1F (`DATA_REFERENCE.md` §11).
- **RNG:** the LFSR at $E4-$E7, advanced once per frame. Bosses read it as
  ($E4 + $E5/$E6 + carry) & mask and store the sum back.

**File offsets.** PRG bank n, CPU address a → `0x10 + n*0x2000 + (a & 0x1FFF)`; the fixed
bank $C000-$FFFF → `a + 0x30010`.
- Bank $12 (the fortress bosses): `0x24010 + (a - $A000)`.
- Bank $0A (the damage tables): table T (contact $A000, buster $A100, needle $A200,
  magnet $A300, gemini $A400, hard $A500, top $A600, snake $A700, spark $A800,
  shadow $A900) and routine r → file `0x14010 + (T - $A000) + r`.

### Bank $12 entry points
Dispatch is `$A000 + 3*(routine & $1F)`. Routine $ED is an inline nop/nop/rts; $F6-$F8
are rts.

| routine | entry | file | what it really is |
|---|---|---|---|
| $E0 | $A058 | 0x24068 | Yellow Devil MK-II controller (slot $1F) |
| $E1 | $A364 | 0x24374 | Devil block flying horizontally |
| $E2 | $A424 | 0x24434 | Devil block in a column (falls / hops / rebuilds) |
| $E3 | $A7BA | 0x247CA | Wily Machine 3: walker controller **and form-2 target** (slot $1F) |
| $E4 | $AC97 | 0x24CA7 | WM3 form-1 looping energy ball |
| $E5 | $ABD6 | 0x24BE6 | WM3 **form-1 target** (slot $1E) |
| $E6 | $AD25 | 0x24D35 | WM3 form-2 lobbed bomb |
| $E7 | $ADE0 | 0x24DF0 | Gamma intro (fade-in, bar) |
| $E8 | $AE95 | 0x24EA5 | Gamma phase 1 (body) |
| $E9 | $B03B | 0x2504B | Gamma phase 2 (head) |
| $EA | $B17B | 0x2518B | Gamma phase-2 floor objects (platform, kill zones) |
| $EB | $B1DE | 0x251EE | Wily 4 teleporter pod |
| $EC | $B210 | 0x25220 | Wily 3 invisible conveyor pusher (not a teleporter) |
| $EE | $B245 | 0x25255 | Dr. Wily figure in the post-WM3 walk [?] (labelled "Break Man") |
| $EF | $B27A | 0x2528A | Dr. Wily falling out of Gamma |
| $F0 | $B664 | 0x25674 | Kamegoro Maker |
| $F1 | $B7D8 | 0x257E8 | Kamegoro (turtle) |
| $F2 | $BA2F | 0x25A3F | Kamegoro's floating bomb |
| $F3 | $BADB | 0x25AEB | Wily 1 current spawner |
| $F4 | $BC0A | 0x25C1A | Wily 1 current |
| $F5 | $BC7D | 0x25C8D | Holograph Mega Man (real one and copies) |
| $F9/$FA/$FB | $B290/$B38A/$B3A7 | | Ending debris (after Gamma) |
| $FC | $B474 | | Giant Met (Doc Needle mid-boss; out of scope) |

### Labels and docs that are wrong
Trust the code over these:
- **Bank $12's "giant_met_\*" and "kamegoro_maker_\*" labels are swapped in places.**
  - `kamegoro_maker_init` is the Maker ($F0).
  - `kamegoro_maker_phase_init` and everything after it, up to `kamegoro_maker_effect_spawn_2`,
    is the turtle ($F1).
  - `kamegoro_room_block_*` is the turtle's floating bomb ($F2).
- **`holograph_tentacle_*` has nothing to do with tentacles.**
  - `holograph_tentacle_spawn` spawns the two fake copies.
  - `holograph_tentacle_entity` fires a shot.
  - `holograph_tentacle_id_check` is the re-warp step.
  - `holograph_tentacle_chr_table` / `_chr_alt` are Y positions.
- **Wily Machine labels are mixed up.**
  - `wily_machine_a_*` is routine $E3.
  - `wily_machine_b_dispatch` is $E5.
  - `wily_machine_b_move_dir` is the ball $E4; `wily_machine_b_attack_vert` is the bomb $E6.
  - The `wily_machine_b_*_table`s belong to $E3/$E4.
  - Names in `wily_machine_b_yvel_table`/`_xvel_sub_table` are swapped: see §5.5.
  - "move up/down" comments on $5E are inverted.
  - Comments that call `$03DA`/`$03DB` "X pos" are wrong: those are slot $1A/$1B **y**.
  - The comment that calls `$0604-$060F` the "sprite palette" is wrong: those are **BG palettes 1-3**.
- **Gamma labels:** `gamma_b_*` is the body ($E7/$E8), `gamma_f_main` the head ($E9), and
  `gamma_f_collision_check` the floor objects ($EA).
  - `gamma_b_spawn_mine` spawns the phase-1 explosion and does the phase change.
  - `gamma_b_spawn_homing_loop` spawns straight horizontal shots, not homing ones.
- **`wily_machine_c_*` is the ending debris (routines $F9-$FB).** It is not a Wily Machine.
- **`DATA_REFERENCE.md` fortress table.** "Wily Machine C $ED" is a stub. Doc Flash's
  weakness is Needle/Gemini 4, not "Shadow Blade (2)". The Break Man fight is routine $53,
  not $3E/$EE. $8B-$8D are not teleporters.
- **"Invincible bit" comments** on `status |= $40` are wrong. That is the **boss bit**: it
  makes `check_weapon_hit` write `boss_hp_display`.
- **Holograph does not set `boss_active`.** Every other bank-$12 intro does.

---

## 1. Castle map, flow and shared machinery

### 1.1 Stage map
`load_stage` uses `prg_bank = stage_id`. Wily 3 data is therefore in bank $0E and Wily 5 in
bank $10. Only some helpers use `ensure_stage_bank_table`, which maps both to $0D.

Stage music (`frame_loop_stage_music_table`): $09 for W1-2, $0A for W3-4, $0B for W5-6.

**Every bank-$12 boss intro plays $0D (boss theme)** and does the same intro:
- player state $09 (frozen)
- `boss_hp_display` = $80, `$B3` = $8E
- `boss_active` = $80, except Holograph
- the fixed `player_boss_wait` fills the bar +1 every 4th frame (`$95 & 3`, SFX $1C) to
  $9C (28 ticks ≈ 112 f), then releases the player

| stage | boss | entity / routine | room screen, x,y (spawn list idx) |
|---|---|---|---|
| $0C Wily 1 | Kamegoro Maker + current spawner | $5E/$F0 + $5F/$F3 | scr $10 (50,2C) idx $20; spawner (80,E8) idx $21 |
| $0D Wily 2 | Yellow Devil MK-II | $81/$E0 | scr $0A (C8,61) idx $23 |
| $0E Wily 3 | Holograph Mega Man | $33/$F5 | scr $0C (80,24) idx $2C |
| $0F Wily 4 | 8 Robot Master refights | $47-$4E | hub scr 8, arenas $0A-$18 (§5.4) |
| $10 Wily 5 | Wily Machine 3 (9 entities) | $82-$89 | scr 1, idx 4-$0C |
| $11 Wily 6 | Gamma (8 entities) | $7A/$E7 + $79,$7B-$80 | scr 2, idx 7-$0E |

### 1.2 After each boss
- **Wily 1-3: the generic death runs.**
  1. Player state $0C (victory). It waits for the explosions, plays jingle $38 and counts down 255 f.
  2. `teleport_start_phase_check` → state $0D (beam out).
  3. Off the top of the screen, `wily_stage_clear` (fixed ~$DC76) sets `$74 = $FF`,
     **$75++**, and refills **HP only** to $9C.
  4. `stage_clear_handler` runs the bank $0B $8003 Wily map (music $36), then sets
     `stage_id = $0C + $75`.
- **Wily 4:** cleared by the hub's exit pod (§5.4).
- **Wily 5:** the WM3 death is followed by the scripted walk (§5.5.8), then `wily_stage_clear`.
- **Wily 6:** the Gamma death is followed by the Wily-crushed scene (§5.6.6). Then `$75 = 6`
  and the bank $0C ending runs.

### 1.3 Dispatch and the fake return
- **Which bank runs a routine:** `process_sprites` (bank $1C $800C) sends routine ≥ $E0 to
  bank $12. Routines $Ax-$Dx go to banks $04-$07.
- **After the AI:** a fake return to $8077 runs `check_weapon_hit` (slots ≥ $10, routine ≠ 0),
  then `check_player_hit` if hitbox bit 7 is set.
- **Bank-$1C entry points used by bank $12:**

  | address | label | what it does |
  |---|---|---|
  | $8003 | `check_weapon_hit_top_spin_entry` ($8109) | Weapon check that **skips the `hitbox & $60 == 0` gate**. Many fortress AIs call it themselves, so they can be hit with a non-shootable hitbox byte. |
  | $8006 | `entity_ai_defeat` = `check_weapon_hit_boss_death_sound` ($82B8) | Boss death |
  | $8009 | `check_player_hit` | Contact damage |

### 1.4 `check_weapon_hit` rules that matter here (bank $1C $8102)
1. **Gate.** If `hitbox & $60 == 0`, return. The $8003 entry skips this test.
2. **Top Spin.** If the player's anim is $A3, take the Top Spin contact path (§1.6).
3. **Weapon overlap:**
   - hitbox bit 5 → tink (SFX $19; the shot reverses with yvel −4 and becomes routine $0F)
   - table value 0 → tink
   - Spark-table value $58 → freeze instead of damage
4. **Window.** If `hp & $E0 ≠ 0`, the shot is eaten and does no damage.
5. **Damage.** `hp −= damage`, clamped at 0.
6. **Still alive:**
   - Non-boss: `hp |= $20` (a one-frame blink, hittable again next frame).
   - **Boss: `hp |= $E0` only on stage $0F or stages < $0C.** On Wily 1-3, 5 and 6 the
     fortress bosses have **no invulnerability window**: every shot that connects does damage.
7. The shot despawns. For a boss: `boss_hp_display = hp | $80`; at hp 0 the death runs.

### 1.5 Generic boss death ($82B8)
1. Music stop $F2, SFX $17.
2. Slots $1F..$10 are overwritten by 16 explosion children:
   - anim $5B if `boss_active` bit 7, else $7A
   - routine $10, flags $90, hitbox 0
   - velocities from fixed $D7E1/$D7F1/$D801/$D811 (y positive = down; slot $10 goes
     straight up at 3 px/f)
3. Hard Man's stage only: `scroll_y = 0`.
4. Weapon slots 1-3 and player var1 are cleared.
5. Then by stage:
   - stage $0F → the Wily 4 handler (§5.4)
   - player dead → nothing more
   - otherwise → player state $0C

### 1.6 Top Spin (bank $1C ~$8270-$82A7)
This path runs for any entity whose weapon check runs while the player's anim is $A3.
- **Reflect bit set** (hitbox bit 5): immune, no recoil.
- **Otherwise, on player contact** (`check_player_collision`; the entity needs flags bit 7
  set and bit 2 clear):
  1. Top Spin ammo `$A7 −= buster[routine]`.
  2. The player goes to state $0A (8 f of knock-back; the anim stays $A3).
  3. Damage comes from the **Top table ($A600)**, with no "0 = tink" test.
- **Repeat hits.** The anim stays $A3, so the next overlapping frame hits again. Against a
  fortress boss (no window) that is **damage every overlapping frame** [inferred]. Against the
  Doc Robots, Robot Masters and Wily 4 refights it is once per 28-frame window.
- **Gamma rule (§5.6).** The head (routine $E9) has a hitbox without bit 6, so only its own
  `jsr $8003` checks it. Its row deals 0 to every shot except Search Snake (2), and Top
  Spin deals 2 at **0 ammo cost** (buster[$E9] = 0).

---

## 2. Doc Robots (Doc Needle / Gemini / Spark / Shadow, stages $08-$0B)

Sources:
- `src/bank04_doc_robot_a.asm` and `src/bank05_doc_robot_b.asm`
- `main_doc_robot_intro` in `bank1C_1D_entity_ai.asm` (bank $1D $B6E8, file 0x3B6F8)

Code corrections to the disassembly comments:
- **Facing.** `move_right_collide` ($F580) sets flags bit 6 and `move_left_collide` clears it.
  Every Doc that walks with them turns to face the way it moves.
- **"Rising/falling" comments are inverted** (`bpl yvel` = rising).
- **Doc Air's** `doc_air_tornado_spawn_delay_table` is indexed by pattern, not by tornado.
- **Doc Crash's** `doc_crash_bomb_x_offset_table` is the reverse of its comment.

### 2.0 Shared

#### Ids and rooms
| Doc | enemy id | intro | fight routine (bank:entry) | stage (bank) | spawn idx | screen | x,y | order |
|---|---|---|---|---|---|---|---|---|
| Air | $6D | $95 | $B3 (05:$A561) | Doc Needle $08 | 20 | 10 | 192,176 | 1st |
| Crash | $6C | $94 | $A2 (04:$A49A) | Doc Needle $08 | 62 | 30 | 192,176 | 2nd |
| Flash | $68 | $90 | $A0 (04:$A030) | Doc Gemini $09 | 35 | 17 | 192,160 | 1st |
| Bubble | $69 | $91 | $B0 (05:$A1DD) | Doc Gemini $09 | 61 | 30 | 200,176 | 2nd |
| Metal | $6E | $96 | $A3 (04:$A6E5) | Doc Spark $0A | 19 | 11 | 192,176 | 1st |
| Quick | $6A | $92 | $B2 (05:$A393) | Doc Spark $0A | 36 | 25 | 200,176 | 2nd |
| Wood | $6B | $93 | $A1 (04:$A250) | Doc Shadow $0B | 32 | 15 | 192,176 | 1st |
| Heat | $6F | $97 | $B1 (05:$A022) | Doc Shadow $0B | 53 | 25 | 192,176 | 2nd |

- **Spawning.** Each Doc is an ordinary spawn-list entry that appears when its screen
  scrolls in. The first Doc does not trigger the second. None of the four stages has $40-$46
  screen markers.
- **The two Docs differ by screen.** The first is on a screen < $18 and the second on one ≥ $18.
  This threshold decides the exit (death, below).
- **Doors:** whether there are boss shutter doors was not checked [?].
- **Spawn properties** (the same for all eight; bank $00 tables):
  - flags $90, routine $90+i, hitbox $00, anim $01, hp $FF, speed 0
  - `face_player` sets ent_facing only (the sprite is drawn facing left)
  - gravity $FF.AB; timer and vars cleared

#### Intro (`main_doc_robot_intro`; i = routine & 7, order Flash, Bubble, Quick, Wood, Crash, Air, Metal, Heat)
The body is frozen on def $03 for the whole intro (`ent_anim_frame = 0` every frame).

**State 0** (one frame):
1. `init_boss_wait`: player state $09, `boss_hp_display = $80`, `boss_active = $80` (slots
   $10-$1F now draw from bank $15), `$B3 = $8E`, music $0C. ($0C is the boss theme; its
   constant is mislabelled MUSIC_WILY_MAP.)
2. State 1.
3. **Mini figure.** It spawns a child, routine $61 `main_shutter_descend`:
   - x = Doc x, y = $10, var1 = Doc y, yvel $00.80, hitbox $80
   - anim from `doc_robot_intro_sprite_anim[i]` (1D:$B7F3, file 0x3B803)
   - This child is a **small full-body sprite of the mimicked MM2 Robot Master**, not a
     shutter: 10-18 sprites, palette 3, tiles $C0-$FF of page $ED.
4. Sprite CHR `$ED = doc_robot_intro_chr_bank[i]` (1D:$B803, file 0x3B813), then `update_CHR_banks`.
5. SP3 in both buffers = $0F,$0F,c,s from the pair table at 1D:$B80B (file 0x3B81B), entry 2i.

**The figure ($61):**
- It moves down 0.5 px/f and forces `boss_hp_display = $80` each frame, which holds back
  the bar until it is down.
- It deletes itself when y == the Doc's y: (Doc_y − 16)·2 frames, so 320 f (288 f for Flash at y 160).
- Contact table[$61] = 0.

**Bar:** `player_boss_wait` fills 28 ticks (~112 f), then releases the player.

**State 1 (morph),** when `boss_hp_display == $9C`:
- routine = `doc_robot_master_main_indices[i]` (1D:$B7FB)
- hitbox $CA, hp 28, reset_gravity, status $C0
- xvel = `doc_robot_intro_xvel/_xvel_sub[i]` (1D:$B84B/$B843):

  | Doc | xvel |
  |---|---|
  | Flash | 1.00 |
  | Wood | $01.B3 |
  | Crash | $01.4C |
  | Metal | $02.80 |
  | Heat | $04.00 |
  | Bubble, Quick, Air | 0 |

- `$ED = doc_robot_intro_chr_lookup[i]` (1D:$B81B, file 0x3B82B): $21 for Flash, Quick,
  Crash, Metal; $22 for Bubble, Wood, Air, Heat.
- SP3 = 4 bytes from `doc_robot_intro_palette_data + 4i` (1D:$B823, file 0x3B833).

#### CHR and palette in a Doc room
- **Room param $0F:** pages $EC=$20, $ED=$21; SP2 = SP3 = $0F,$0F,$27,$15. (Bank $01
  $A200+$1E, file 0x222E; palettes at bank $01 $A030+$78, file 0x20B8.)
- **Body: bank $15 anims $01-$07, $1C, $1D.**
  - Tiles $A0-$BF are on page $20 with SP2 (the shared Doc skeleton); tiles $B4/$B5 are on SP1 (face).
  - Extra pose tiles $C0-$F2 come from page $ED. The same anim id therefore shows a different
    pose under page $21 and page $22: anim $05 is a walk under $21 and Heat's flame body under $22.
  - There is **no separate head sprite.** The MM2 master only appears as the intro figure.
- **Projectiles** are bank $15 anims, mostly on SP3:
  - page $21: $0B Crash Bomb, $0C/$0D its blast, $0E Metal Blade, $0F Quick Boomerang
  - page $22: $0A Heat fire, $10 tornado, $11 Bubble Lead, $12 leaf, $1B Leaf Shield
  - $58: pellet (tile $BF, SP1)
- Hit flash: def $AF.

#### Damage
- Rows at bank $0A table + routine (routines $A0-$A3, $B0-$B3; for example Flash buster =
  $A1A0, file 0x141B0). Rush items use the buster table.
- Stage < $0C, so each hit gives a 28-frame window.
- Top Spin applies unless the hitbox has bit 5.
- **Contact damage is not skipped** in player state $07 (Flash's time stop) or $09.

#### Death
1. The generic death (§1.5) runs, killing every projectile, the Leaf Shield and tornadoes included.
2. In `player_victory`, once slots $10-$1F are empty:
   - **First Doc (camera screen < $18):** player state 0 and the stage music resumes. The
     stage continues: no jingle, no refill, no weapon.
   - **Second Doc (screen ≥ $18):** music $38, a 255-frame hold, then teleport (state $0D).
     No weapon is awarded.
3. Not checked: whether `boss_active`, $ED and SP3 are reset after the first Doc [?]. Later
   enemies in the stage would otherwise draw from bank $15.

#### Code shared by several Docs
- `doc_flash_projectile_x_offset_table` (04:$A13A, file 0x814A; ±23 by facing) is used by
  Flash's shots and by the Crash and Metal spawns.
- **Routines shared with the Robot Masters:**
  - $A8 `metal_blade_init` is also Needle Man's needle.
  - Bank $05 routines $B8/$B9/$BA (Doc Air's tornado code) are what the RMs use as Spark's
    ball, Gemini Laser and Search Snake.
- `ent_spawn_id = $80` tags Wood's shield and Crash's bomb.

### 2.1 Doc Flash ($68 → $A0; Doc Gemini scr 17, first)
**Body:** hp 28, contact 4 (file 0x140B0), hitbox $CA, page $21, walk 1.00.

| state | behaviour |
|---|---|
| 0 | status \|= $40; timer 96; var1 8 → state 1 |
| 1 walk | Gravity probe $1E. Walks with `move_*_collide` ($20/$21). On the ground timer−−; at 0 → anim $06, state 2. A wall hit while grounded → anim $03, yvel $04.9E, `face_player` (hops toward the player). Otherwise anim $05. |
| 2 time stop | Waits for anim $06 to loop once (18 f). Then: `flash_copy_explosion_oam` writes 27 star sprites (tiles $F7-$F9, attr 3, table 04:$A1E4, file 0x81F4) into OAM $0200-$026B; the player goes to state $07 with timer 30 (unless dead); anim $02; face the player. Every 8 f one shot, 6 shots in all; then anim $05, timer 96, state 1, player state 0. |

**Player state $07** (`player_special_death`, fixed $D831) is not a kill:
- The player is frozen in place, mid-air included. The stars cycle every 30 f, and
  `prepare_oam_buffer` keeps OAM 0-26 for them. Pause is off.
- A hit (state $06) ends the freeze.

**Shot** ($A4, 04:$A13C):
- Anim $58, hitbox $8B, contact 2.
- Spawned at x ± 23.
- If |dx| ≥ 24 it homes once at **8.00**. The target is (player x, *shot* y + table[rng & 15])
  (04:$A1A4, file 0x81B4; −32..+36).
- Otherwise it flies straight at 8.00. No gravity.

**Weapons:** weak to Needle and Gemini (4); Shadow 2; buster 1; Hard and Spark tink.

**vs MM2 (`mm6_boss_flash.c`):**
- Walk: 96 grounded f before the stop (MM2: 187).
- Pose: 18 f (MM2: 28).
- Shots: 6 aimed ones at 8 px/f, 8 f apart (MM2: a spread).
- No backdrop flash; the stars are raw OAM.
- Hops only on a wall bump.
- Reuse the mod's freeze/park code; rewrite the AI.

### 2.2 Doc Bubble ($69 → $B0; Doc Gemini scr 30, second)
**Body:** hp 28, contact 4, hitbox $CA, page $22, xvel 0, intro page $10.
- No water physics in the AI. Whether the room is water was not checked [?].

**Phase 0 (ground):**
- `face_player` every frame. The cooldown var1 counts down; the burst count var2 counts too.
- When |dy| < 5: var2 = 2 + (rng mod 3), giving 1-3 Bubble Leads 30 f apart (dec-then-test order).
- **Then jump:** `calc_homing_velocity` toward (player x, y $50) at $01.60; anim $1C.

**Phase 1 (swim):**
- The same attack routine runs with threshold |dy| < 7 and count 5: 4 pellets 20 f apart.
- Rises with `move_up_collide` until y < $50.
- Then sinks at a constant 1.00 with `move_down_collide`.
- Lands → phase 0. No gravity anywhere.

**Bubble Lead** ($B5, 05:$A360; anim $11, hitbox $80, contact 4):
- Starts with yvel $05.AB and xvel $01.A8.
- Updates only on even `$95` frames.
- Bounces with $05.A8 (gravity probe $08).
- Deleted on a wall hit.

**Pellet:** routine $41 (horizontal mover), anim $58, 4.00, hitbox $80, contact 2, x ± 26.

**Weapons:** weak to Spark and Shadow (4); buster 1; Magnet and Snake tink.

**vs MM2:**
- Same structure.
- Level thresholds 5/7 (MM2: 3).
- Spacing 30/20 f (MM2: 31/18).
- **No 4/5 water frame skip.**
- The lead moves at half rate.
- **Reuse with parameters.**

### 2.3 Doc Quick ($6A → $B2; Doc Spark scr 25, second)
**Body:** hp 28, contact 8, hitbox $CA, page $21. Phase pointers at 05:$A4F0; data at 05:$A4F3 (file 0xA503).

- **Phase 0** (falls into phase 1 the same frame):
  - y = rng & 3
  - timer (jump count) = [3, 2, 2, 1][y]
  - var2 (the jump that throws) = [1, 1, 0, 0][y]
- **Phase 1:** gravity probe $1E. On each landing: face the player, timer−−.
  - **If timer ≥ 0, jump again.** r = rng & 3:
    - yvel = [$06.88, $08.15, $09.3D, $08.15][r]
    - xvel = D / [39, 48, 55, 48][r] via `divide_16bit`
    - D = |dx| + [−64, 0, +64, 0][r]; if the offset would wrap, D = |dx|
  - **Otherwise** go to phase 2.
  - At the apex of the jump where timer == var2: 3 boomerangs.
- **Phase 2:** runs 60 f at 2.00 (anim $05), then faces the player → phase 0.

**Boomerang** ($B6, 05:$A50E; anim $0F, hitbox $80, contact 2):
1. Spawned in order idx 2, 1, 0 and aimed at 4.00 at (player x, player y + [−24, 0, +24]).
2. Flies 37 f, stops 31 f.
3. Re-aims at the player at 4.00 and flies until it leaves the screen.

**Weapons:** weak to Gemini and Snake (4); buster 1.

**vs MM2:**
- 1-3 jumps per cycle (MM2: 3), with the volley on a random jump.
- Jump offsets ±64 (MM2: ±32).
- No stun on a deflected hit.
- The boomerang path differs.
- **Rewrite the states; reuse the 3-way aim.**

### 2.4 Doc Wood ($6B → $A1; Doc Shadow scr 15, first)
**Body:** hp 28, contact 8, hitbox $CA, page $22, xvel $01.B3. State pointers at 04:$A263 (file 0x8273).

| state | behaviour |
|---|---|
| 0 | yvel $04.9E stored; timer 18; var3 96; spawn the Leaf Shield → 1 |
| 1 | A rising leaf every 18 f; after the 4th, var1 = 46 → 2 |
| 2 | 46 f, then 4 falling leaves; var2 = 36 → 3 |
| 3 | 36 f, then release the shield (routine $3C, hitbox $8D, 4.00 straight); var2 = 15 → 4 |
| 4 | 15 f, then a hop at $01.B3 in facing (anim $1D/$03); on landing yvel = $04.9E → 5 |
| 5 | 96 f, then face the player, new shield → 1 |

**Leaf Shield** (spawn_id $80, anim $1B, routine $A9 = rts):
- A stationary sprite at Wood's position. Hitbox $AD: contact + reflect, about a 48×48
  box, contact 8.
- Whether shots can reach Wood through it depends on slot order [?].

**Rising leaf:** $A5 (04:$A44D), up at 4.00, deleted at y < 4, contact 4.

**Falling leaf:** $A6 (04:$A465).
- Spawned at x $40/$70/$A0/$D0 (04:$A449, file 0x8459), y $20.
- Moves 1.38 on both axes and zig-zags every 15 f. Contact 4.

**Weapons:** weak to Needle and Snake (4); Hard, Top and Shadow 2; buster 1; Magnet tinks.

**vs MM2:**
- 4 rising leaves (MM2: 3) on fixed timers; does not wait for the leaves to leave.
- Hop 4.62/1.70.
- Static reflecting shield.
- **Heavy edit.**

### 2.5 Doc Crash ($6C → $A2; Doc Needle scr 30, second)
**Body:** hp 28, contact 4, hitbox $CA, page $21, xvel $01.4C.

- **Walk.** Paces between x $34 and $CC (gravity $1E).
- **Jump trigger.**
  - The first jump comes only from a new **B press** by the player.
  - After that: a B press, or a 150-frame countdown.
- **Jump.** yvel $07.88; xvel = [1.00, 1.50, 1.00, 2.00][rng & 3] (04:$A5B9, file 0x85C9).
  It goes in the walk direction; only the sprite turns toward the player.
- **At the apex:** anim $04 and one bomb, only if none is alive (spawn_id $80).

**Bomb** ($A7, 04:$A633; anim $0B, hitbox $80, contact 4):
- Spawned at x ± 23.
- Its homing origin is shifted ∓24 by facing (04:$A6E3); it homes at 4.00 with collision.
- On any tile hit it explodes: anim $0C → $0D for 30 f, still harmful.
- Then anim $59 and gone.

**Weapons:** weak to Hard (7); Top 4; buster 2; Gemini tinks.

**vs MM2:**
- The walk and B-press skeleton are the same.
- The jump and the bomb differ (no sticking, no 8 blast waves).
- **Rewrite those two.**

### 2.6 Doc Air ($6D → $B3; Doc Needle scr 10, first)
**Body:** hp 28, contact 8, hitbox $CA, page $22. Never faces the player.

**Phase 0:**
- 3 volleys, 150 f apart (var2 = $96).
- 30 f before the next volley, `$36 = 0` stops the wind.
- **Volley:**
  - p = rng mod 5
  - 6 tornadoes from data 6p..6p+5 (yvel, xvel, rise frames; tables at 05:$A700+)
  - common hold `delay[p]` (05:$A6FB, file 0xA70B; 66-74 f)
  - each: anim $10, hitbox $A0, routine $B7

**Phase 1:**
- Two jumps: $05.A8/$01.6A, then $08.A4/$01.DA. No collision.
- Landing 3: turn round, snap x to $C8/$38, back to phase 0.

**Tornado** ($B7, 05:$A68E; contact 4, reflects shots):
1. **Rise** for timer frames.
2. **Hold** until the shared delay ends.
3. **Push:** accelerates $00.10/f to $04.00 in facing. Every frame it writes `$36/$37/$38`,
   and the fixed prelude (`prelude_platform_push_apply`, game_loop.asm ~721) pushes the
   player at that speed.

**Weapons:** weak to Magnet and Spark (4); buster 2; Shadow tinks.

**vs MM2:**
- **The tornado tables are byte-identical to MM2's** (the mod's T_* tables at MM2 PRG
  0x2C37E-0x2C418).
- Differences: fixed 150 f volleys, different jumps, the x snap, wind through the push hook.
- **Closest to reuse.**

### 2.7 Doc Metal ($6E → $A3; Doc Spark scr 11, first)
**Body:** hp 28, contact 6, hitbox $CA, page $21, leap xvel $02.80, intro page $10.
- No conveyor in the code. The room tiles were not checked [?].

**State 0:**
- timer 180, var3 7
- jump set r = rng & 3 (04:$A83E, file 0x884E): yvel [6.53, 8.00, 4.62, 6.53]; throw
  interval var1 = var2 = [10, 8, 13, 10]

**State 1 (stand, facing unchanged):**
- |dx| < 40 → leap (yvel $08.2A, state 3).
- Else timer → 0 → state 2.
- A new B press → state 2.

**State 2 (straight-up jump):**
- While falling, every interval: a blade, anim $04, and a **7-frame hover** (gravity skipped).
- Landing → new set, state 1.

**State 3 (leap):**
- $02.80 in facing, no collision.
- After the apex: face the player, one blade, restore the facing.
- On landing: turn round, state 1.

**Blade** ($A8): anim $0E, hitbox $80, contact 3; homes once at 4.00, then flies straight.

**Weapons:** weak to Magnet and Hard (4); Spark and Shadow 2; buster 1; Needle, Top and Snake tink.

**vs MM2:**
- 180 f stand.
- 4 jump sets.
- Throw intervals 8-13 f with a hover.
- Leap at < 40 px.
- Never faces the player; no conveyor.
- **Partial reuse.**

### 2.8 Doc Heat ($6F → $B1; Doc Shadow scr 25, second)
**Body:** hp 28, contact 4, page $22, xvel $04.00. Phase pointers at 05:$A035.

**Phase 0:**
- Faces the player every frame and calls $8003 itself.
- **Any weapon contact** (a hit, a 0-damage tink, or a hit during the window) → phase 1:
  - anim $07, hitbox $AA (reflect)
  - timer = [30, 60, 90][rng mod 3] (05:$A1A6, file 0xA1B6)
- **Otherwise** it throws 3 fireballs (anim $02, frame 0 of state 1), then waits until no
  fire (anim $0A) is left.

**Phase 1:**
1. Charge for timer frames.
2. hitbox $80 (not shootable); anim $08; ~13 f.
3. Anim $09; var1 = player x; dash at 4.00 with no collision until past var1.
4. Anim $08 ~7 f → anim $01, hitbox $CA, phase 0.

**Fireballs** ($B4, 05:$A1B4):
- base = (|dx| + $40) & $FF (8-bit wrap).

  | idx | distance | yvel | divisor |
  |---|---|---|---|
  | 2 | base − 32 | $08.54 | 52 |
  | 1 | base − 64 (clamped at 0) | 6.53 | 42 |
  | 0 | base − 96 (clamped at 0) | 4.00 | 28 |

- xvel = distance / divisor.
- On the floor each becomes a 64-frame fire pillar (anim $0A). Contact 4.

**Weapons:** weak to Top (7, phase 0 only); Shadow 4; buster 1. Hitbox $AA tinks; $80 is unhittable.

**vs MM2:**
- Charge waits 30/60/90 (MM2: 31/62/93).
- Dashes to the player's x at dash start.
- Any contact triggers the dash.
- **Reuse with parameters.**

### 2.9 Reuse verdicts
| Doc | mod file | verdict |
|---|---|---|
| Air | mm6_boss_air.c | Reuse + parameters (identical tornado data) |
| Heat | mm6_boss_heat.c | Reuse + parameters |
| Bubble | mm6_boss_bubble.c | Reuse + parameters; remove the water skip |
| Metal | mm6_boss_metal.c | Partial reuse; drop the conveyor |
| Flash | mm6_boss_flash.c | Keep the freeze machinery; rewrite the AI and stars |
| Wood | mm6_boss_wood.c | Heavy edit |
| Crash | mm6_boss_crash.c | Keep the walk / B-press; rewrite the jump and bomb |
| Quick | mm6_boss_quick.c | Rewrite |

New code shared by all eight:
- the intro figure plus the 112 f bar
- the page $21/$22 + SP3 swap at the morph
- the two Doc-stage exits

---

## 3. Break Man (Proto Man), the Wily gate (routine $53)

### 3.1 Where and how it starts
- **Trigger.** Clearing all four Doc stages sets `$60 = $12` (bank $18 ~$1729). Picking the
  centre tile on stage select then runs `wily_gate_init` (bank $18 $9ABE). A password with all
  Docs beaten but not Break Man also lands here (bank $03 `check_doc_robot_complete`;
  "Break Man beaten" is password cell $0168).
- **Arena: Hard Man's bank.**
  - Layout: `stage_id = $03`, camera screen $18, room $0D.
  - CHR: BG $E8=$50, $E9=$52; sprites $EC=$1D, $ED=$1E.
  - Palette: all 32 bytes from bank $18 $9E2A (file 0x31E3A).
  - Collision: walls at x 0-15 and 240-255; floor top y 192; a central block x 64-191,
    top y 160.
- **Setup** (bank $18 ~$9AF0):
  - Slot $1F: status $80 (**no boss bit: no boss bar**, and `boss_active` stays 0, so the
    anims come from banks $1A/$1B).
  - flags $94 (invisible), routine $53, **hp 24**, hitbox $C2, xvel 1.00, x $C0, y 0,
    facing left, anim $99 (beam). The player starts at x $30.
  - Music $0C, then READY / teleport-in.
- **Whistle** (`cutscene_init`, bank $1D $A249):
  - Once the player stands, he is held in state $0F.
  - Music $11; timer 180.
  - At 0: player released; flags bit 2 cleared (Break Man visible); music $0C (routine $52
    plays the stage theme instead).

### 3.2 AI (`main_proto_man`, bank $1C $9FF7 → bank $1D $A000-$A1E1, shared with $52)
**Variant tables** (bank $1D $A176-$A17F, file 0x3A186), as [$52, $53]:

| table | $52 | $53 |
|---|---|---|
| timer | 0 | 1 |
| beam-done anim | $88 | $8A |
| jump anim | $86 | $8F |
| walk anim | $83 | $8C |
| shoot anim | $85 | $8E |

**States** (hp 0 → defeat):

| state | behaviour |
|---|---|
| 0 fall-in | Beam frozen. `apply_y_speed` while y < $90, then `move_vertical_gravity` probe 0. Landing → state 1. |
| 1 walk | Waits for beam anim state 4, then sets the "beam-done" anim. If \|dx\| < $60 → state 2. Walk step: 1.00 in facing with collision. When landed: turn at x < $2A (moving left) / x ≥ $D6 (moving right); a wall → jump yvel $05.A8. |
| 2 attack | Stands for var2 frames, then moves 1.00 in facing (edge reversal, no landed test). **Landed:** var2 = 4, yvel $05.A8 (a hop); if \|dx\| ≥ $60 → state 1 and reset_gravity. **Rising:** shoot anim; a shot each time anim state reaches 1, i.e. every 7 f → 2 shots per hop (rising frames 8 and 15). **Falling:** jump anim. |

**Shot** (bank $1D $A293):
- x ± 13, xvel 4.00, anim $73, hitbox $8B, routine $1B (straight mover), contact 2 ($A01B).
- Goes in the movement facing, not at the player.

**ROM bug.** `lda ent_timer,x / tya` where `tay` was meant, at bank $1D $A043, $A0AA,
$A150 and $A15C. Y is 0 at the jump and shoot sites, so $53 shows Proto Man's **$86 jump and
$85 shoot** anims instead of $8F/$8E. Those differ from his own by 2 face tiles. At
$A043 a one-frame glitch anim is possible if the player is within 96 px when the beam ends [?].

**Anims** (bank $1B):

| anim | what | defs | timing |
|---|---|---|---|
| $8C | walk | $2F,$30,$31,$30 | 7 f each |
| $8F | jump | $38 | — |
| $8E | shoot | $36,$37 | 7 f |
| $8A | post-beam | $2D,$2E | 7 f |
| $99 | beam | $55-$57 | 3 f |

Body tiles use SP2, the visor SP1.

### 3.3 Damage, end condition
- **Hitbox $C2** (shape 2): contact 4 ($A053, file 0x14063).
- **Row $53:** only the buster hurts (1). Every special weapon tinks. Top Spin costs 1 ammo
  and does 0.
- **Not a boss:** a hit gives a 1-frame blink, not a window.
- **At hp 0** the normal death is skipped for $52/$53 (bank $1C $81D5).

**End** (`proto_man_defeated_start`, bank $1D $A180):
1. hitbox 0; he falls to the ground.
2. Beam anim $99 from state 1, ~12 f.
3. He rises, accelerating $00.55/f, capped at 12.0.
4. Off the top: status 0 and player state $13 (beam out). When the player is off-screen:
   - `$74 = $80`, `$60 = $FF`
   - **all 12 energy slots $A2-$AD = $9C**
5. `stage_clear_handler` runs the bank $0B $8000 Wily-reveal cutscene (Light's lab, the Rush
   Jet flight, the Wily map, music $36), then `stage_id = $0C + $75`.

**Death during the fight:** `$60 == $12` sends `death_handler` back to `wily_gate_init`,
whistle included.

### 3.4 Reuse
`mm6_enemies3_magnet.c` already implements Proto Man $52: whistle, AI, shot, fly-off.
Break Man needs a variant switch:
- the $53 anims, with the bug reproduced ($86/$85)
- hp 24 and the $53 damage row
- music $0C after the whistle
- no wall opening; the end → player beam-out + full refill + castle cutscene

The other Proto Man appearances (Magnet scr 5, Hard scr $13, Shadow scr 5; $78 Gemini
cutscene) are as the mod already has them.

---

## 4. (reserved: numbering follows MM2_WILY.md; the castle bosses are §5)

## 5. The Wily Castle bosses

### 5.1 Kamegoro Maker: Wily 1 (stage $0C, scr $10)
**Entities:**
- **Maker** $5E: flags $90, routine $F0, hitbox **$AA** (contact + **reflect**), hp 1,
  speed 1.00, anim $31, at (50,2C) on the ceiling.
- **Current spawner** $5F/$F3 at (80,E8), invisible.

**HP is the bar, not ent_hp.** The Maker cannot be damaged (every shot tinks off $AA). The
bar (`boss_hp_display`) drops each time a turtle wave is cleared, by
`kamegoro_maker_timer_table[n]` = **2, 3, 5, 8, 10** for waves 1-5 (sum 28).

#### Maker AI (`kamegoro_maker_init`, $B664)
| state | behaviour |
|---|---|
| 0 | Intro (§1.1). When the bar is full: `kamegoro_maker_death_counter` picks r = rng & 3, timer = [$40,$A0,$70,$D0][r], facing = [R,L,R,L][r] → state 1. |
| 1 | **If anim = $4F (opening):** wait for anim state 2, then spawn a turtle, var2++, anim $31, var1 = 1 (a wave alive). **Else if var1 ≠ 0:** count live turtles (spawn_id $80, slots $10-$1F). While any are alive it stands still with anim $31 and re-picks r every frame. When none: var1 = 0, bar −= table[var2]; if the bar is 0 → `jmp entity_ai_defeat` (generic death). **Else if var2 ≥ 5:** state 2 (idle). **Else if timer = 0:** anim $4F (open). **Otherwise** it moves 1.00 along the ceiling with `move_right/left_collide` ($20/$21), reverses at walls, timer−−. |

#### Turtle (Kamegoro) $F1 ($B7D8)
**Spawn:**
- At Maker x, y+24; hitbox $C2, **hp 3**, spawn_id $80, anim $5E.
- var2 = wave w (0-4).
- facing = [$06,$05,$05,$06,$05][w] (diagonal: down + L/R).
- Speed on **both axes** = [0.5, 1.0, 1.5, 2.0, 3.0][w] (`kamegoro_maker_spawn_facing` sub /
  `_spawn_timer_b` whole).

**State 1 (swim; status bit 1 clear):**
- Moves diagonally with `move_right/left_collide` ($0C/$0D) and `move_down/up_collide` ($0E/$0F).
- A wall hit toggles the horizontal direction; if it had no vertical bit, it gains "up".
- A floor/ceiling hit toggles the vertical direction.
- Crawl anims: $5E/$60, or $62/$64 once in "continuous" mode.
- **Water surface y $45:**
  - Crossing below it the first time → splash (anim $67, harmless), var1 = 1.
  - Crossing back above it → splash and the **leap**.
- **Timer (120 f):** at 0, if y < $68 it reloads. Otherwise it drops one **floating bomb**
  ($F2), turns its anim, and sets timer = $FF ("continuous": no more bombs).

**Leap** (status bit 1):
- Velocities by wave from `kamegoro_maker_spawn_id_table` / `_spawn_type` (y) and
  `_facing_table` / `_speed_table` (x): y $01.A2…$04.00, x 1.00…3.00.
- Gravity probe $0F; moves horizontally with collision.
- Ends on a tile hit, or when falling above y $20. It then toggles vertical, restores the
  wave speed and goes back to swimming.

**Damage** (row $F1):
- buster/needle/magnet/gemini 1; **Hard, Top, Snake 6** (one hit); Shadow 3.
- **Spark = $58: freeze.**
- Not a boss: 1-frame blink.
- Contact 4.

#### Floating bomb $F2 ($BA2F)
- anim $66, hitbox $CA, hp 1, contact 4.
- Rises 0.5 px/f for 50 f, then bobs (2 f, then 4 f per direction).
- Lifetime 240 f, then 242 more with a flicker below 120. Then anim $59, routine $19, gone.
- **Any weapon that touches it destroys it** (its own `check_sprite_weapon_collision`; the
  shot is deleted too).

#### Currents ($F3/$F4)
- **Spawner** (`kamegoro_spawner_*`): after 60 f, one current every 120 f, practically
  forever (var1 counts down from 0).
- Each spawn re-picks rng & 3:
  - 0/1: a **horizontal** current ($5D) from x $14 going right / x $EC going left; y from a
    16-entry table ($48-$B8).
  - 2/3: a **vertical** one ($5C) from y $CC−24 at a random x ($28-$D8).
- **Current** $F4 (hitbox $20 = reflect only, flags |= 2, hp 0):
  - moves 2 px/f (wall probes 8/9) and despawns at a wall / above y $48
  - a **horizontal** current within 24 px x / 20 px y pushes the player 2 px/f its way (`$36-$38`)
  - vertical currents do not push

**Palettes / CHR:** no mid-fight change in the code. Room CHR from the stage data [?].

**Death:** the generic one (anim $5B pieces, since `boss_active` is set) → §1.2.

### 5.2 Yellow Devil MK-II: Wily 2 (stage $0D, scr $0A)
**Entity:** $81 in **slot $1F** (the code hard-codes $1F). flags $94 (invisible), routine
$E0, hitbox $00, hp 28, anim $70, spawned at (C8,61).
- **The body is BG:** each 16×16 block is written into the nametable when a flying piece
  lands, and erased when a piece leaves.
- **Only the eye is a sprite** (slot $1F, anims $6F/$70).

#### States (`yellow_devil_routine_table`/`_addr_table`: 0 $A06B, 1 $A095, 2 $A13E, 3 $A20D, 4 $A26B)
| state | behaviour |
|---|---|
| 0 | Intro. When the bar is full: facing L, timer 255, `$10 = 1` (pieces come from the left) → 1. |
| 1 build | timer → 0, then one piece per `yellow_devil_timer_table[idx]` (34-48 f; left-start entries 0-23, right-start entries 24-47; the last entry 0 ends the run). Piece idx = var1 (0-23). **From the left** (`$10` odd): x = 4, anim $7E, facing R. **From the right:** x = `yellow_devil_x_pos_right_table[idx]`, anim $71 (detaching, 2 states → $7E), facing L. y = `yellow_devil_y_pos_table[idx]` ($58-$98). Routine $E1, hitbox $80, flags $90, xvel 4.00. **After 24 pieces:** facing ^= 3, status $82, timer 120, var1 3 shots. |
| 2 eye | Every frame: (a) **body contact** with hitbox $18 at y+$20 (bit 2 cleared for the test; contact 8 = row $E0); (b) status \|= $40 (boss bit). When timer = 0 and the eye anim is in state 2 (open): a **shot** $58, routine $8F (8-way straight), hitbox $80, contact 2, aimed at 4.00 from the eye; timer 21 (`$15`); var1−−. After 3 shots: status = [$83, -, $84][facing & 2] (facing R → state 3, L → state 4), timer 30, var1 0. While timer ≠ 0 the eye anim is held at frame 0 until it starts. Then `jsr $8003` (the eye can be hit). **At hp 0:** BG palettes 2-3 ($0608-$060F, $0628-$062F) → $0F, and the death proceeds. |
| 3 fly-left | When timer = 0: eye hidden, x = $38. If the NT buffer is free: **erase** block var1 of the right-side body (NT addr from `yellow_devil_chr_even2_table`/`_chr_comp_table`; 2×2 tile 0). Then `$10 = 2` and the state-1 spawner: a piece leaves from the right side (anim $71 → $7E) and flies left to `yellow_devil_x_pos_left_table[idx + $18]` ($18-$58). After 24: facing ^= 3, status $82, timer 120. |
| 4 columns | When timer = 0 (holding the eye frame meanwhile): eye hidden; **erase column** var1 of the left body (NT $2100 + `yellow_devil_chr_offset_table` = $214A…$2142, 2 columns × 10 rows). Then up to 5 pieces ($E2, anim $71, yvel 4.00) at x = `yellow_devil_y_step_table[col]` ($58…$18), y $98, $88, $78, $68, $58; timer = order 0-4. The bottom piece (order 0) gets var2 = target x `yellow_devil_x_pos_table[col]` ($E8…$A8) and var1 = delay `yellow_devil_var1_pos_table[col]`. timer 20 between columns. After 5 columns: facing ^= 3, status $82, x $C8, **timer 240**. |

#### Flying piece $E1 ($A364)
1. Anim $71 → $7E at anim state 2 (right-start pieces only).
2. Moves 4.00 in facing to the target x (`yellow_devil_x_pos_left_table[idx + off]`, off = 0
   for facing R, $18 for L; the off byte is `yellow_devil_status_table[1]`, an overlapped table).
3. At the target: state 1, anim $7F.
4. At anim state 3, when the NT buffer is free: the piece deletes itself and writes its 2×2 block:
   - address from `yellow_devil_chr_even_table`/`_chr_odd_table[idx + off]`
   - tiles from `yellow_devil_chr_attr_80/81/80_dup/large + 4*yellow_devil_chr_index_table[idx + off]`
5. **The last piece (idx $17):** slot $1F bit 2 cleared (the eye shows), `$051F = 0`, eye anim =
   `yellow_devil_palette_indices[facing & 1]` ($6F/$70).
6. The anim frame is held while it waits for the buffer.

#### Column piece $E2 ($A424)
- **Anim:** $71 → $7E. Then it splits into three kinds.
- **Order 1-4 (timer ≠ 0):** fall at 4.00 (`move_sprite_down`) and vanish at y $98.
- **Order 0 (the bottom block): delay var1 frames, then hops.**
  1. Hop 1: yvel $04.A3, xvel $01.BD.
  2. Hop 2: the same.
  3. Hop 3 and every later hop: $06.87 / $02.72.
  - Gravity (`apply_y_speed`); floor y $98; moves right.
  - Past var2: clamp x, column = (x − $A0) / 16, var3 = `yellow_devil_var3_timer_table[column]`
    (20, 15, 10, 5, 0), y = $58, yvel 4.00, state 1.
- **Rebuild (state 1):** falls 4.00. Every time `y & 15 == 8` it drops a child:
  - anim $7F, routine $E2, timer = var3++ (the rebuild index)
  - it is removed at y $98
- **Rebuild children (anim $7F):** each sets the eye timer `$051F = 60` every frame (holding
  the eye), then at anim state 3 writes block `yellow_devil_timer_seq_table[timer]`:
  - address from `yellow_devil_nt_even_table`/`_nt_odd_table`, same tile table
  - entry $FF: nothing written
  - index $14 (the last): eye visible, anim $70, `$051F = 0`

**Cycle:** build from the left (once) → eye → fly left → eye → columns hop right → eye → fly
left → … States 3 and 4 alternate.

#### Damage
- **Eye:** row $E0 (file 0x14010 + $E0 + table): buster/needle/magnet/gemini 1, **Hard 5**,
  Shadow 3; Top, Snake and Spark tink.
  - Top Spin costs 1 ammo and does 0.
  - Hits only land in state 2, where the boss bit is set and the eye is visible. Whether a
    closed eye can be hit is not settled: `$8003` does not test the anim [?].
  - No invulnerability window on stage $0D.
- **Pieces:** contact 4 ($E1/$E2). **Body:** 8 (shape $18, only in state 2). **Eye shot:** 2.
- The BG body is not solid: collision comes from the room map [?].

**CHR / palette:** none in code. Block tiles $80-$D4 are BG tiles of the Wily 2 BG CHR
(`$AA80` pair of bank $0D) [?].

**Death:** BG palettes 2-3 black → generic death → §1.2.

### 5.3 Holograph Mega Man: Wily 3 (stage $0E, scr $0C)
**Entity $33:** flags $94 (invisible), routine $F5, hitbox **$C1** (contact + shootable,
shape 1), **hp 28**, anim $13, speed 1.00, at (80,24). spawn_id = list idx **$2C**: this is
how the code tells the real one from the copies.
- **The intro does not set `boss_active`.** The anims ($13 beam-in, $04 stand, $05 shoot,
  $01) are therefore from the bank $1A/$1B namespace, i.e. Mega Man look-alike sprites [?].
- The explosion pieces would be anim $7A [?].

**Copies** (`holograph_tentacle_spawn`, 2 per cycle):
- routine $F5, hp $F5, spawn_id $F5, status $81, flags $94, **hitbox $81** (contact,
  **not shootable**), xvel 1.00, timer 60, var1 54, x $80.
- y / facing from `holograph_tentacle_chr_table`/`_facing` at index $01 (pairs).
- Contact 6 (row $F5) for both kinds.

#### States (shared by real and copies)
| state | behaviour |
|---|---|
| 0 (real only) | Intro (no `boss_active`). When the bar is full: status \|= $40 (boss bit); spawn copies 0 and 1 (y $74 facing L, y $C4 facing R); timer 60, var1 54, facing R → 1. |
| 1 appear | While invisible (flags bit 2): timer−−, then visible. Wait for anim $13 state 4 → anim $04, timer 60 → 2. |
| 2 walk | Moves 1.00 in facing (hflip follows). var1−− → reverse, var1 = 108, var2++. After 2 reversals, when var1 < 54 (back at the centre, x ≈ $80) → state 3: var3 30, **hitbox $A1 (reflects)**, anim $01. **Shooting while walking:** timer → 0 → anim $05; shot $8F (anim $73, hitbox $8B, contact 2) from x + [−18, +18] by facing, homing once at **$04.19**; next timer = [30, 60, 30, 60][rng & 3]. Back to anim $04 at anim state 3. |
| 3 warp | var3 → 0 → anim $13, var3 60. At anim state 4, once (flags bit 2 as the "done" flag): **real one:** p = rng & 7; y = `holograph_tentacle_chr_alt[p]` ($24/$74/$C4), facing = `_facing_alt[p]`, hitbox $C1; 2 new copies from pair index 2p. **Copy:** deletes itself. Then var3 → 0: timer 6, var1 54, var2 0, anim $13, flags $94, x $80, status $C1 → state 1. |

All three always stand at x $80 on the three rows y $24 / $74 / $C4. The real one's row is
random each cycle.

**Damage:** row $F5: buster/needle/gemini 1, **Hard 4**, **Top 7, Snake 7**, Shadow 2;
Magnet and Spark tink.
- No window on stage $0E.
- Hittable only while its hitbox is $C1, i.e. states 1-2. During state 3 ($A1) shots tink.
- Whether invisible frames block hits is not checked [?].

**Death:** generic → §1.2.

### 5.4 Robot Master refights: Wily 4 (stage $0F)

#### RAM
- `warp_dest` $6C
- `$6E` = refight-beaten mask (bit n = RM n in stage order)
- `$6F` = the furthest screen reached

#### Layout
- **Screens 0-5:** descent.
- **Screen 6:** pod (entity $8A, $EB) → destination 0.
- **Screen 7:** pod → destination 1, which the pod code rejects [?].
- **Screen 8 = hub** (checkpoint).
- **Screen 9:** 8 weapon pickups, a 1-up, and the exit pod → destination 2.
- **Arenas:** screens $0A, $0C, … $18 hold RMs $47-$4E (list idx $1B-$22), at each RM's own
  stage spawn x, y 0.

#### Hub pods (bank $09 `wily4_teleporter_spawn` ~$84A0)
- **When:** stage $0F, camera on screen 8, slot $1F free, player state ≠ $11.
- **Per pod:** for each clear bit n, slot $18+n becomes a pod: routine $EB, anim $67,
  hitbox $0B, spawn_id $12+n. Positions: Needle (30,30), Magnet (30,70), Gemini (30,B0),
  Hard (70,B0), Top (90,B0), Snake (D0,30), Spark (D0,70), Shadow (D0,B0).
- **Touching a pod** (`teleporter_collision` $B1DE; contact plus |dx| < 2):
  - snaps player x
  - destination = spawn_id − $0F; destination 1 is rejected
  - player state $11, anim $13; the pod is deleted

#### Warp (`player_warp_init`, fixed ~$DDAA; tables $DE5E/$DE72/$DE86/$DE9A/$DEAE by $6C)
- **Destination 2** (screen $FF): `$74 = $FF`, $75++, HP = $9C (no weapon refill). This is the
  Wily 4 clear.
- **Every other destination:**
  1. Fade, clear all entities.
  2. **Destination 0 clears `$6E`.**
  3. Camera to the target screen. The spawn cursors `$9E/$9F` are set to the RM's list index,
     so the RM spawns at once.
  4. Room CHR param = the RM's own stage boss-room param ($25,$23,$27,$24,$2A,$26,$28,$29):
     the same sprite CHR and SP2/SP3 as the stage fight.
  5. `boss_active = 0`; music $0A on the hub.
  6. Fade in, beam in.
- **Arrival:** player x $20; y $C0 (Needle), $A0 (Spark), $B0 (the others).
- **Destinations 12-19** go back to the hub at that RM's pod.

#### Arena differences
BG tiles and palettes are Wily 4's.
- **Needle:** floor top y 208 (stage room 224).
- **Hard:** ceiling solid to y 31 (stage 15).
- **The other six:** identical to their stage rooms.

#### Fight differences
- **Intro:** the same (`main_robot_master_intro`, indexed by routine & 7): drop, pose, bar,
  music $0C, hp 28. It may cut the player's beam-in short (state 9 on its first frame) [?].
- **AI:** identical. The bank $06/$07 code reads no stage id.
- **Window:** `check_weapon_hit` gives stage $0F the same 28-frame window as a stage fight.
- **Death** (`boss_death_wily4_handler`, bank $1C $8360):
  1. Same burst, but no victory, weapon or jingle; a stunned player is released.
  2. Slot $0F = **large HP energy** (anim $F9, routine $64) at the boss.
  3. Slot $0E = a **return pod** (`spawn_weapon_orb` fixed $E11A): routine $EB, x $20,
     spawn_id = destination + $18. `$6E |= bit`; `$EC = $0C`.
  4. Silence until the pod; `boss_active` stays $80 until the warp.
- **Hard Man quirk:** the `scroll_y = 0` reset is only done for stage $03. If Hard Man dies
  mid-shake here, the screen can stay shifted 2 px [?].

#### Hub exit, death, continue
- **Exit:** blocked while any slot $10-$1F is active (`update_camera` ~$E28F). The pods sit in
  $18-$1F, so the exit opens only after all 8.
- **Death:** respawn in the hub with `$6E` kept.
- **Continue:** one that restarts at screen 0 makes you retake the screen-6 pod, which clears
  `$6E` [?].

#### Reuse
The mod's `src/mm6_boss3_*.c` AIs and `MM3_BOSSES.md` intro apply unchanged. Needed:
- the hub with the mask-driven pods
- the arena warp tables and the two arena collision tweaks
- the large-energy drop and return pod
- no weapon award

### 5.5 Wily Machine 3: Wily 5 (stage $10, scr 1)

#### 5.5.1 Entities and slots
The code hard-codes slots $17-$1F. Spawn list idx 4-$0C (bank $10), in list order:
- $82 → **$1F**
- $83 → **$1E**
- $88 → $1D
- $89 → $1C
- $84 → $1B
- $84 → $1A
- $85 → $19
- $86 → $18
- $87 → $17

(Spawning takes the highest free slot. It is assumed the room is entered with $10-$1F empty [?].)

| slot | id | routine | flags | hitbox | hp | anim | at | role |
|---|---|---|---|---|---|---|---|---|
| $1F | $82 | $E3 | $94 | 0 | 28 | $6B | (80,4F) | Controller; hidden in form 1; **form-2 target** (cockpit [?]) |
| $1E | $83 | $E5 | $94 | $80 | 28 | $5F | (80,98) | **Form-1 target** |
| $1D/$19 | $88/$85 | 0 | $94 | 0 | — | $63 | (48,7B) | Left leg parts |
| $1C/$18 | $89/$86 | 0 | $D4 | 0 | — | $63 | (B8,7B) | Right leg parts (h-flipped) |
| $1B/$1A | $84 | $ED (stub) | $B4 | $94 | — | $6A | (48/B8,A0) | Feet: invisible, behind BG, contact 4 |
| $17 | $87 | 0 | $94 | 0 | — | $68 | (80,4F) | Body part |

The two $56 entries on screen 0 are surprise boxes.

#### 5.5.2 BG body and the IRQ split
The machine's body is nametable art spanning both nametables. `$6A/$6B` is its 9-bit
horizontal **offset** (walk position) and `$5E` the split line (crouch height).
- **State 1 sets `game_mode = $0D`.** The NMI then loads `irq_scanline = $5E` and the
  handler `irq_cutscene_scroll` (fixed irq.asm). The screen has three bands:
  1. **Lines 0..$5E−1:** normal scroll.
  2. **Line $5E:** `$2006` = (($6B << 2) | $20) : ($E0 | $6A >> 3), i.e. **NT `$6B`, pixel row
     58** (coarse 7, fine 2), and fine x $6A. So from line $5E down the screen shows the
     nametable from row 58 on, scrolled by the offset. A larger `$5E` draws the body
     **lower**: a crouch.
  3. **Line $AE (174):** `irq_cutscene_secondary` resets to $22C0 (NT0 row 22), x 0: the
     static floor.
- **Sprite parts:** each frame, for slots $17-$1F, screen x = var3 (the world x saved at the
  intro) + $100 − offset. Off-screen (high byte ≠ 0) → flags bit 2 set (hidden); otherwise
  bit 2 is cleared.
- **Offset range:** starts at $40, so the machine starts **off-screen right** and walks in. It
  then oscillates between $C0 and $140 (centre x $C0 ↔ $40).

#### 5.5.3 Controller $E3 (`wily_machine_a_dispatch` $A7BA)
It pushes a return to **$AB04** (the per-frame "post" block) before dispatching on state
(`wily_machine_b_addr_a/b`: 0 $A7D3, 1 $A81D).

- **State 0:** intro.
  - Clears `$69/$6A/$6B`; var3 of $17-$1F = their x.
  - When the bar is full: `game_mode $0D`, `$5E = $3A`, var1 64, var2 50, `$6A = $40` → state 1.
- **State 1:** move handler h = ent_timer (`wily_machine_b_routine_ptr`/`_addr_c`). h0-h7
  each run 64 f (var1). "Even frames" = var1 even, so 0.5 px/f over 32 f.

  | h | entry | effect (world x of parts / foot y / anim) |
  |---|---|---|
  | h0 | $A8A3 | left-leg parts $1D,$19,$1B x −0.5/f; foot $1B y −1/f; at var1 $20 anim state $1D,$19 ++ |
  | h1 | $A8C6 | **offset +0.5/f** and all 6 leg parts' x +0.5/f (legs stay, body moves left 32 px); $1B y +1/f; at $20 anim $1D,$19 −−, $1C,$18 ++ |
  | h2 | $A905 | right-leg parts $1C,$18,$1A x −0.5/f; $1A y −1/f; at $20 anim $1C,$18 −− |
  | h3 | $A928 | $1A y +1/f |
  | h4 | $A92E | right-leg parts x +0.5/f; $1A y −1/f; at $20 anim $1C,$18 ++ |
  | h5 | $A951 | **offset −0.5/f**, leg parts −0.5/f (body moves right); $1A y +1/f; at $20 anim $1C,$18 −−, $1D,$19 ++ |
  | h6 | $A98F | left-leg parts x +0.5/f; $1B y −1/f; at $20 anim $1D,$19 −− |
  | h7 | $A9B2 | $1B y +1/f |
  | h8 | $A82D | **crouch:** `$5E += 2` and every part y += 2 except the feet $1A/$1B, until `$5E = $5A` (16 f); then var1 = 30 (pause); at var1 0 → h9 |
  | h9 | $A86C | **rise:** −2/f until `$5E = $3A`; then var1 64, h = saved direction (`$053E`) |

  - **End of each 64 f** (`wily_machine_a_move_timer_dec`): h = (h+1) & 7.
    - On reaching h0: if offset ≠ $C0, force h = 4 (keep walking right).
    - On reaching h4: if offset ≠ $140, force h = 0 (keep walking left).
    - So it walks 32 px per 4×64 f until it hits the far end, then turns.
    - At every h0/h4 boundary, **if form 1 is over** (slot $1E inactive): save h in `$053E`,
      h = 8 (crouch). In form 2 it crouches every 256 f.
  - **Firing** (`wily_machine_a_bullet_fire`; h8/h9 also fire):
    - **Form 1** (slot $1E active), and only while $1E is drawn (flags bit 2 clear):
      - if var2 = 0, |dx| ≥ 72 and a slot is free: **ball $61**, routine **$E4**, at
        (x of $1F, y $A8), hitbox $80, aimed by `calc_homing_velocity` at **1.00**, var1 =
        var2 = 2
      - var2 = **180**
    - **Form 2** (slot $1E gone): if var2 = 0, a slot in $16..$10:
      - **bomb $58**, routine **$E6**, yvel $04.00, hitbox $80
      - y = $1F y + 12; x = $1F x + `wily_machine_b_bullet_param[k]` (−32/+32 alternating)
      - faces the player; xvel = |dx| / 36 (`divide_16bit`: it reaches the player's x in 36 f)
      - var2 = `wily_machine_b_param_table[k]` = 50, 60, 50, 60, 50, 90; k = `$051E`, cycling 0-5
- **Post block ($AB04),** every frame:
  1. Part visibility / screen x (above).
  2. Leg flags alternate every frame (`$95 & 1`) between `wily_machine_b_flip_table`/`_alt`
     ($90/$94) on $1D/$19 and (h-flipped) $1C/$18: the legs flicker as alternate halves.
  3. While $1E is active, $1F is hidden.
  4. The anim frames of $18/$19/$1C/$1D are frozen (the anim state is driven by h).
  5. If $1F is on screen: contact test with hitbox **$18** at y+24 (row $E3 contact 8).
  6. If $1F is visible: hitbox 2, `jsr $8003` (the weapon check). **At hp 0:** slot $10 anim
     **$6D** (Wily figure [?]) and BG palettes 1-3 ($0604-$060F, $0624-$062F) = $0F. The
     generic death has run inside $8003: explosions in $10-$1F, so slot $10 flies up at 3 px/f
     as anim $6D [?].

#### 5.5.4 Form-1 target $E5 (`wily_machine_b_dispatch` $ABD6, slot $1E)
- Idles until `$B3` bit 7 and player state ≠ 9.
- **While hp ≠ 0:** `jsr $8003`; `boss_hp_display = hp | $80`. It is not a boss (status $80),
  so a hit gives a 1-frame blink and no window.
- **At hp 0:**
  - routine stays $E5; flags $94, anim 0
  - the NT patch `wily_machine_b_nt_data` (rows at $250A, $252A, $254A, $256A: the broken
    front, tiles $E6-$F8) is queued
  - 3 debris pieces (anim $59, routine $19, harmless) at offsets ($00,−$40), (−$10,−$30), (+$10,−$30)
- **Next frames (hp 0): bar refill.** `boss_hp_display` +1 every 4th frame of its timer, SFX
  `SFX_HP_FILL`. The player is **not** frozen. When full:
  - slot $1F visible
  - slot $1E deactivated (status, timer, var1, var2 = 0)
  - **slot $1F status |= $40** (boss bit): form 2

#### 5.5.5 Projectiles
- **Ball $E4** (`wily_machine_b_move_dir` $AC97). Each frame:
  1. `move_sprite_*` by its 8-way homing facing at the 1.00 components.
  2. Plus a rotating offset: step s = ent_timer (0-15). y += (`wily_machine_b_xvel_sub_table[s]`
     whole . `wily_machine_b_yvel_table[s]` sub) (names swapped); x += (`_xvel_sign_table[s]` .
     `_xvel_table[s]`). That is a 3 px/f vector turning through 16 directions (y −3 at s 0,
     x +3 at s 4, …).
  3. Each step lasts var1 frames (from var2: 2 at first). After every full turn var2++, so
     the circles grow (32 f, 48 f, …).
  4. Deleted if its y screen changes.
  - Contact 4.
- **Bomb $E6:** `apply_y_speed` (gravity), then x at xvel. No floor collision (falls off-screen
  [?]). Contact 4.

#### 5.5.6 Damage (no window on stage $10)
- **Form 1 ($1E, row $E5):** buster 1, magnet 1, **Hard 7**, **Spark 7**, Snake 4, Shadow 2;
  Needle, Gemini and Top tink. Top Spin costs 1 ammo and does 0.
- **Form 2 ($1F, row $E3):** buster/needle/gemini 1, magnet 2, **Hard 7**, Snake 4, Shadow 2;
  Top and Spark tink.
- **Contact:** $E3 8 (turret box), $E5 4, feet ($ED) 4.

#### 5.5.7 Palettes / CHR
No CHR change in code. The body art comes from the stage's BG CHR and nametables [?]. Death:
BG palettes 1-3 → black.

#### 5.5.8 After the death (stages ≥ $10)
1. The victory runs with an SP0 colour-0 flash every 8 f.
2. `teleport_restore_palette` → player state $14 (`player_auto_walk`, fixed $DF8A):
   1. The player walks to x $50.
   2. Slot $1F = anim $6D, routine **$EE**, at (C0,0). It descends 4 px/f to y $A8, then anim $6C.
   3. 120 f wait; the player walks right to x $A0.
   4. Slot $1F anim $6E, held 16 f.
   5. 60 f; the player jumps (yvel $04.E5) drifting left 1 px/f.
   6. First landing → 120 f; second landing → beam out.
3. Then `wily_stage_clear` → the map → Wily 6.

### 5.6 Gamma: Wily 6 (stage $11, scr 2)

#### 5.6.1 Entities (bank $11 list idx 7-$0E; slots by list order)
| slot | id | routine | flags | hitbox | anim | at | role |
|---|---|---|---|---|---|---|---|
| $1F | $7A | $E7→$E8→$E9 | $90 | $CA | $72 | (80,43) | Gamma (hp from spawn 0; set to 28) |
| $1E | $7C | 0 | $94 | 0 | $74 | (80,3F) | Part sprite |
| $1D | $7D | 0 | $94 | 0 | $75 | (80,3F) | Part sprite |
| $1C | $7B | 0 | $96 | $0F | 0 | (D0,50) | Invisible box, no AI (purpose unknown [?]) |
| $1B | $79 | 0 | $90 | 0 | $73 | (80,8F) | Part sprite |
| $1A | $7E | $EA | $96 | $19 | 0 | (10,D0) | Phase-2 kill zone |
| $19 | $7F | $EA | $96 | $18 | 0 | (40,C0) | Phase-2 carrying platform (spawn idx $0D) |
| $18 | $80 | $EA | $94 | $18 | 0 | (80,C0) | Phase-2 kill zone |

#### 5.6.2 Intro $E7 (`gamma_b_init` $ADE0)
**State 0:**
- `$95 = 0`; intro (player state 9, bar, `boss_active`, music $0D); timer $30.
- **BG CHR: `$E8 = $6C`, `$E9 = $6E`** (both 2 KB BG halves: Gamma's body is BG art).
- `$69/$6A/$6B = 0`.

**Fade:** on frames with `$95 & 15 == 0` (every 16 f):
- BG palettes 1-3 ($0604-$060F) = `gamma_b_pal_hi_table` − timer, and SP2-SP3 ($0618-$061F)
  = `gamma_b_pal_lo_table` − timer (underflow → $0F), in both buffers.
- timer −= $10.
- 4 steps ($30, $20, $10, $00): about 64 f. The bar is held at $80 meanwhile.

**Bar full:** player state 0, status $C0, **routine $E8, hp 28**.

#### 5.6.3 Phase 1 $E8 (`gamma_b_main_update` $AE95)
- **Bomb:**
  - If timer = 0 and |dx| < 80: face the player; spawn $58, routine **$0C** (`main_shotman_bullet`:
    gravity probe $12, wall probes $1E/$1F, destroyed on a tile hit), yvel $04.00, hitbox $8B,
    at (x, y − 16).
  - xvel by |dx|: < $1F → 0.5; < $2E → 1.0; < $3D → 1.5; else 2.0.
  - timer = 31.
  - Contact 2.
- **Shot pairs:**
  - If a burst is running (var2 ≠ 0) or |dy| < 48: when var1 = 0, two shots $58, routine
    **$51** (straight horizontal mover), hitbox $8B, hp 0, xvel $01.80, at x ± 15 by facing.
  - The facing flips after each, so the pair goes **left and right**.
  - var1 = 31, var2++; after 3 pairs var1 = 121, var2 = 0.
  - Contact 4.
- **Phase change** when hp < 15 (`gamma_b_spawn_mine`):
  - **Explosion:** slots $17..$08 get explosion children (anim $5B for $10-$17, $7A for
    $08-$0F; routine $10; velocities from fixed $D7E9/$D7F9/$D809/$D819 + slot).
  - **Player state $10** (`player_screen_scroll`, fixed $DD14), described below.
  - **Gamma itself:** status $C0, xvel 0, timer **180** (first fist), var1 **$F0**, var2 2,
    **routine $E9**, flags |= 4 (hidden), **hitbox &= $BF** ($8A: contact only), anim **$6B** (head).
  - **hp continues from the remaining value** (≤ 14). The bar is not refilled.

**Transition: player state $10:**
1. Draws metatile column $04 of bank $11 into nametable select 4, one column per frame
   (`$52 = $26`, vertical mirroring).
2. Waits until slots $08-$17 are free (the explosion).
3. `game_mode = $0B`, `camera_x_hi |= 1`, `scroll_y = $50`, `$5E = $52`.
4. `scroll_y −= 3` per frame (27 f) → 0, then player state 0.
5. Meanwhile slots $1C-$1F get y = [$48, $3F, $3F, $3F] − `scroll_y`, made visible as they
   come on screen. $1E is kept hidden until the end.

#### 5.6.4 The phase-2 split (game mode $0B/$0C, fixed irq.asm)
Three bands:
1. **Lines 0-81:** the camera scroll (NT1, `scroll_y`; the head area).
2. **Line 82** (`irq_title_first`): NT0 row 10, x 0, static.
3. **Line 158** (`irq_title_second`): **x scroll = `$6A`**. The lower band slides horizontally.

#### 5.6.5 Phase 2 $E9 (`gamma_f_main` $B03B)
**Fist:**
- When timer = 0: spawn $77, routine **$50** (8-way straight mover), hitbox $80, at (x, y + $38),
  aimed at **4.00**; timer $B5 (one fist every 181 f).
- Contact 3.

**Floor scroll** (`$6A`):
1. Pause var1 frames ($F0 at first, then $F1 each cycle).
2. Then (var2 = 2) `$6A` += speed. The speed starts at 0 and grows $00.10/f, capped at 3.00,
   until `$6A ≥ $A0`.
3. Then clamp; speed $01.80; var2 = 1; `$6A` −= 1.50/f until it underflows.
4. Then `$6A = 0`, speed 0, var1 = $F1, var2 = 2.

**Damage:** `jsr $8003`.

**Death (hp 0):**
1. `$6A/$6B = 0`; BG palettes 1-3 = $0F.
2. NT attribute patch `gamma_f_nt_data` ($23C0, 16 × $55).
3. **Slot $10 = Dr. Wily:** status $80, flags $90, anim $6D, routine $EF, yvel $04.A3, hitbox 0.
4. §5.6.6.

**Floor objects $EA** (`gamma_f_collision_check` $B17B), each frame:
1. If drawn (flags bit 2 clear) and the player is not hurt or dead:
   - **Carry:** if the player's box with y+1 overlaps, the player is pushed with `$36/$37/$38`
     = slot $1F's var2 (direction 1/2) / xvel (the scroll speed). He rides the scroll.
   - **Kill:** unless spawn_id = $0D (the $7F platform), with no invincibility frames and an
     overlap → **player state $0E (instant death)**.
2. Then flags |= 4. x = base − `$6A`, with base by slot ($18: $80, $19: $40, $1A: $10; read as
   `gamma_f_collision_byte + slot`, the three bytes after the routine at $B1DB).
   - If that **borrows**: x = base + 256 − `$6A` and bit 2 is cleared (shown).
   - So the objects slide in from the right as `$6A` grows.

What the band shows (floor, pits, spikes) was not traced [?].

**Damage (no window on stage $11):**
- **Phase 1 (row $E8):** **Hard 4**, Shadow 2. Everything else tinks, the buster included.
  Contact **16**. Top Spin costs 0 ammo and does 0.
- **Phase 2 (row $E9):** only its own `$8003` checks it (the hitbox has no bit 6).
  - **Top Spin 2** per contact frame at **0 ammo**.
  - **Search Snake 2.**
  - Every other shot tinks. Contact 8.
  - About 7 Top Spin frames from 14 hp.

#### 5.6.6 After Gamma (trigger only)
1. The generic death ran first. The victory code skips slot $10 on Wily 6.
2. **Wily ($EF):** `move_vertical_gravity` probe 8, x+1 per airborne frame, anim $6C on landing.
3. Music $37 → player state $15 (`player_auto_walk_2`, fixed $E08C):
   1. The player walks to x $68.
   2. 4 debris (anim $7C, routine $F9: `apply_y_speed`, floor y $B0) at x $E0/$30/$B0/$68,
      ~256 f, then every 64 f.
   3. Debris #2 removes slot $10 (Wily).
   4. Debris #3 hides the player and spawns routines $FA/$FB; $FB streams text $0A.
   5. State $0D.
4. `wily_stage_clear` sets `$75 = 6` → bank $0C ending.

### 5.7 Other castle entities
- **Wily 3 pushers** $8B/$8C/$8D (routine $EC $B210):
  - invisible; flags $92; shapes $1A/$0F/$17; screens 9-$0A
  - each frame: x+1 if y ≠ $68, else x−1
  - push a standing player 1 px/f (`$36-$38`)
  - invisible moving conveyors
- **Ending debris** $F9-$FB (labelled `wily_machine_c_*`), §5.6.6.

---

## 6. Damage-row offsets and weaknesses

- **Offset of a value:** `file = 0x14010 + (T − $A000) + r`.
  - T = $A000 contact, $A100 buster, $A200 needle, $A300 magnet, $A400 gemini, $A500 hard,
    $A600 top, $A700 snake, $A800 spark, $A900 shadow.
  - The contact column below is `0x14010 + r`. Add $100 per table for the weapon columns.
- **Rush:** Coil, Marine and Jet use the buster table.
- **Doc rows:** the Doc rows equal some RM rows: $A1 = $D4, $A2 = $C2, $A3 = $D0, $B0 = $D2.
  ($A0 is $C0 with Gemini 4 in place of 7.)

| boss / part | routine | contact (file) | weak (best) | buster | tinks |
|---|---|---|---|---|---|
| Doc Flash | $A0 | 4 (0x140B0) | Needle, Gemini 4 | 1 | hard, spark |
| Doc Wood | $A1 | 8 (0x140B1) | Needle, Snake 4 | 1 | magnet |
| Doc Crash | $A2 | 4 (0x140B2) | Hard 7 | 2 | gemini |
| Doc Metal | $A3 | 6 (0x140B3) | Magnet, Hard 4 | 1 | needle, top, snake |
| Doc Bubble | $B0 | 4 (0x140C0) | Spark, Shadow 4 | 1 | magnet, snake |
| Doc Heat | $B1 | 4 (0x140C1) | Top 7 | 1 | — (reflects in its charge) |
| Doc Quick | $B2 | 8 (0x140C2) | Gemini, Snake 4 | 1 | — |
| Doc Air | $B3 | 8 (0x140C3) | Magnet, Spark 4 | 2 | shadow |
| Break Man | $53 | 4 (0x14063) | buster only | 1 | every special weapon |
| Kamegoro Maker | $F0 | 8 (0x14100) | none (reflect hitbox) | — | all |
| Kamegoro (turtle) | $F1 | 4 (0x14101) | Hard, Top, Snake 6 (hp 3); Spark freezes | 1 | — |
| Floating bomb | $F2 | 4 (0x14102) | any weapon destroys it | — | — |
| Yellow Devil MK-II eye | $E0 | 8 (0x140F0) | Hard 5 (Shadow 3) | 1 | top, snake, spark |
| Devil pieces | $E1/$E2 | 4 | — | — | — |
| Holograph | $F5 | 6 (0x14105) | Top, Snake 7 (Hard 4) | 1 | magnet, spark |
| WM3 form 1 | $E5 | 4 (0x140F5) | Hard, Spark 7 (Snake 4) | 1 | needle, gemini, top |
| WM3 form 2 | $E3 | 8 (0x140F3) | Hard 7 (Snake 4) | 1 | top, spark |
| Gamma phase 1 | $E8 | 16 (0x140F8) | Hard 4 (Shadow 2) | 0 | all others |
| Gamma phase 2 | $E9 | 8 (0x140F9) | Top Spin 2 (contact), Snake 2 | 0 | all others |

**Projectile contact:**

| projectile | routine | contact |
|---|---|---|
| Devil eye shot, Holograph shot | $8F | 2 |
| WM3 ball | $E4 | 4 |
| WM3 bomb | $E6 | 4 |
| WM3 feet | $ED | 4 |
| Gamma bomb | $0C | 2 |
| Gamma shot pair | $51 | 4 |
| Gamma fist | $50 | 3 |
| Break Man shot | $1B | 2 |

### 6.1 Chart rows ("MM3 Wily Castle", same rule as MM2's; approved 2026-12-12 — final picks in WEAKNESS_CHART.md)
Bold = the boss's best MM3 weapon (MM3 damage kept). The other five are themed picks: above
its buster entry and below its best. These picks are suggestions for `mm6_weak.c` and need
the user's approval. As for MM2, no Time Stopper / Flash Stopper picks.

| Boss | MM1 | MM2 | MM3 | MM4 | MM5 | MM6 | themed dmg |
|---|---|---|---|---|---|---|---|
| Kamegoro Maker (turtles in water) | Thunder Beam | Crash Bomber | **Hard Knuckle / Top Spin / Search Snake** | Drill Bomb | Power Stone | Knight Crusher | 1 hit (a turtle, hp 3) |
| Yellow Devil MK-II (blocks) | Thunder Beam | Crash Bomber | **Hard Knuckle** | Dust Crusher | Power Stone | Knight Crusher | 3 |
| Holograph Mega Man (copies) | Thunder Beam | Quick Boomerang | **Top Spin / Search Snake** | Dive Missile | Crystal Eye | Centaur Flash | 4 |
| Wily Machine 3 (both forms) | Thunder Beam | Atomic Fire | **Hard Knuckle** | Pharaoh Shot | Napalm Bomb | Flame Blast | 4 |
| Gamma phase 1 (giant robot) | Super Arm | Crash Bomber | **Hard Knuckle** | Drill Bomb | Power Stone | Knight Crusher | 2 |
| Gamma phase 2 (head, contact) | Rolling Cutter | Leaf Shield | **Top Spin / Search Snake** | Skull Barrier | Charge Kick | Plant Barrier | 1 |

- **Doc Robots:** the natural chart is the mimicked MM2 Robot Master's existing row, with the
  MM2 column replaced by MM3's bold best (Flash: Needle/Gemini; Wood: Needle/Snake; Crash:
  Hard; Metal: Magnet/Hard; Bubble: Spark/Shadow; Heat: Top; Quick: Gemini/Snake; Air:
  Magnet/Spark) and an MM2 themed pick taken from that RM's own MM2 weakness.
- **Break Man:** only the buster hurts. A chart row would change his design; suggest none.
- **Gamma phase 2:** only contact and Snake work. Contact-type themed picks (barriers, Charge
  Kick) fit. Projectile picks would have to be allowed explicitly through its own `$8003`-style check.
- **Kamegoro:** the picks act on the turtles (one-hit kills), as Picopico-kun's do.

---

## 7. Porting notes

### 7.1 What existing mod code covers
- **Wily 4 refights:** `src/mm6_boss3_*.c` as is, plus the hub/warp/pod logic (new) and
  `MM3_BOSSES.md` intro and death.
- **Break Man:** the Proto Man AI in `mm6_enemies3_magnet.c` with a $53 variant.
- **Doc Robots:** §2.9. Air, Heat and Bubble reuse the MM2 boss files with parameters; the
  others need edits or rewrites. The intro figure and exits are new.
- **Fortress framework:** `src/mm6_boss2w.c/.h` provides:
  - slot 8 boss + bar: `b2w_to_slot8`, `b2w_start_bar`, `b2w_fill_bar`
  - the input lock during the bar: `b2w_lock_input`
  - the BG canvas: `b2w_canvas_put/pal/upload` onto CIRAM $400/$000
  - the layer request: `b2w_layer` → `mm6x4_layer` with mod-written splits [S]
  - `b2w_end_fight`, `b2w_aim`, `b2w_rng`

  An MM3 sibling (say `mm6_boss3w*.c`) can reuse all of it. Its damage hook must read MM3's
  bank $0A rows. Its window rule is "no window on fortress stages, one 28-frame window on
  Wily 4" (§1.4).

### 7.2 BG-drawn bosses and splits
- **Yellow Devil.** No split. The body is 24 2×2 nametable blocks written one per arrival
  and erased one per departure, through the 8-byte NT buffer `$0780` (one block per frame, and
  only when `nametable_dirty` is clear). That wait (`inc timer` / hold the anim) shifts
  timings by a frame when the buffer is busy. **Replicate the "buffer busy → retry next frame"
  rule** to stay frame-exact. `b2w_canvas_put` is a direct fit.
- **Wily Machine 3.** Three bands:
  1. normal scroll above `$5E` (58-90)
  2. the body nametable from row 58 scrolled by the 9-bit offset
  3. from line 174, NT0 row 22 at x 0

  This maps onto the layer's mod-written splits [S] (any nametable, row and x per split). The
  body spans 2 nametables (512 px). MM6 runs with horizontal mirroring and one free CIRAM page,
  so the 512-px picture needs either a canvas that is re-drawn as the offset moves (only the
  visible 256 columns), or a sprite/CHR-bank trick [?]. The 9 part sprites follow from
  var3 − offset.
- **Gamma.** The body is BG art with BG CHR $6C/$6E: two 2 KB banks swapped at the intro.
  - **Phase 2:** the camera band (with a 27-frame vertical slide during the transition), a
    static band, and a horizontally scrolled lower band (`$6A`, 0-$A0) carrying the platform
    and kill zones. The kill zones' x is base − `$6A`, so the mod must use the same `$6A`
    for the band and the objects.
  - **The player-state-$10 transition** draws a column set from bank $11. It needs the Wily 6
    room data available.

### 7.3 Other traps
- **No invulnerability window** for fortress bosses (§1.4). Every connecting shot counts, and
  Top Spin hits **every overlapping frame**: Gamma phase 2 dies in ~7 frames of contact.
  Holograph and WM3 can be hit by every shot of a rapid burst.
- **The bar is not always ent_hp.**
  - Kamegoro: the bar itself, drained by waves.
  - WM3: the form-1 slot $1E writes the bar, then refills it (player free) before slot $1F
    becomes the boss.
  - Gamma: one hp across both phases, threshold 15.
- **Hard-coded slots.** YD ($1F; pieces write `$051F`/`$059F`/`$05DF`), WM3 ($17-$1F, `$1E`,
  `$1F`) and Gamma (floor objects by slot $18-$1A; `$1C-$1F` in the transition). In the mod,
  keep a fixed object table per fight rather than relying on MM6's slot allocator.
- **Holograph.** Real vs copy is told by spawn_id $2C. The copies' hitbox is never shootable.
  The real one reflects during its warp-out (hitbox $A1).
- **Kamegoro.** The water surface is y $45 (splash + leap), and the turtle drops its bomb only
  below y $68. The currents are the stage's (spawner at idx $21), and they push only horizontally.
- **Music:** $0D for the castle bosses; $0C for the Docs, refights and Break Man; $11 whistle;
  $38 victory; $37 Wily crushed; $36 map. Use the mod's MM3 driver path (`mm6_music_mm3`).

### 7.4 Not traced
- the exact boss-room CHR/palette params for Wily 1/2/3/5 rooms
- the bank $15 anim contents of $5F-$7F (fortress sprites)
- what the Gamma lower band looks like
- whether the WM3 room clears slots before the 9 spawns
- the post-WM3 and ending scenes frame by frame (run that code rather than rewrite it)
