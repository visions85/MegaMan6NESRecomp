# Mega Man 2 — Wily Castle (stages $08-$0D) for the MM6-engine crossover

Source: the MM2 disassembly in `/home/david/code/mega-mega-man/mm2`. File
abbreviations: `0B:` = `src/bank0B_boss_ai.asm`, `0D:` = `src/bank0D_menus.asm`,
`0E:` = `src/bank0E_game_engine.asm`, `0F:` = `src/bank0F_fixed.asm`, `bNN:` =
the stage bank file `src/bankNN_*.asm`. Numbers after a label are source line
numbers. Hex is MM2-native. No ROM tables are reproduced here. Read every
value from the player's ROM through the labels and addresses given.

"Unconfirmed" marks something inferred from code, not from playing the game
or tracing it.

---

## 0. Corrections to existing docs and labels

Correct these before trusting DATA_REFERENCE.md or the label names:

- **"Screen" column in DATA_REFERENCE §3.** `boss_default_screen` (0B:4619) is
  not a screen number. It is the boss's **hitbox-size index** into
  `contact_damage_range_x/y_tbl` (0F:3022/3059). The Dragon's $0D is a large box.
- **ENTITY_MECHA_FIRE.** `ENTITY_MECHA_FIRE = $33` and "Mecha Dragon fireball
  ($33)" are wrong. `$33` is Blocky phase 2. The Dragon breathes type **$68**.
- **Wily gate constants.** `ENTITY_WILY_GATE_BOSS/OPEN/BG` ($7C/$7D/$7E) in
  `include/constants.inc` say "Wily 4". They belong to **Wily 5** (stage $0C,
  the teleporter hub).
- **Misnamed labels in 0E:6848-6960.** The labels `wily4_timer_check`,
  `wily4_boss_active` and `wily4_*` are the **Wily 1 Mecha Dragon room
  controller** (type $64).
- **Misnamed labels in 0B:2907-3048.** `boobeam_*` there is Wily Machine code.
  Two more misnamed labels:
  - `mecha_fire_ai` (0E:5160) is the Neo Metall ($34) AI.
  - `picopico_wily3_entry` (0E:5263) is the Guts-Dozer-launched Metall.
- **"dead_boss_spawn_projectile" (0E:~7190).** It is not dead code. It is the
  live Boobeam turret-fire path.
- **Wily 6 music.** DATA_REFERENCE §10 says Wily 6's rooms queue music directly.
  In fact `stage_music_table` (0E:345) has 13 entries and a `$FF` terminator,
  so stage $0D reads `$FF`. That is a stop-music command, and **Wily 6 starts
  in silence**. Boss music `$0B` starts when the boss screen is reached (§4).
- **Fortress boss HP.** "All 14 bosses use 28 HP" is true for the health bar.
  However:
  - Picopico-kun and Boobeam take bar damage per destroyed sub-entity.
  - Wily Machine refills once, so it has 2 × 28.
  - The Alien is refilled by every non-Bubble weapon.

---

## 1. Stage data: finding a Wily stage inside its shared bank

### 1.1 Bank and index

- **Data bank.** It is `current_stage & 7`. Wily 1-6 share banks $00-$05 with
  Heat, Air, Wood, Bubble, Quick and Flash.
- **Rooms and screens.**
  - `$B400` (`screen_conn_flags`) is indexed by **room** (`current_screen`,
    $38).
  - `$8500 + screen*$40` (layouts) is indexed by **screen**
    (`nametable_select` / `ent_x_screen`).
  - Both index spaces continue from the RM stage into the Wily stage.
- **Room flag byte.** Bits 0-4 are screens-1. Bits 5-7 are the exit, the way
  the next room is entered: `$20` right, `$40` down, `$80` up, `0` = no exit
  (boss/terminal). The crossover's `Room.exit` already uses this convention.

### 1.2 Where the Wily stage starts

The engine never chains on from the RM rooms. `game_init_checkpoint` (0E:192)
sets `checkpoint_idx = 3` when `current_stage & 8`. Then `checkpoint_respawn`
(0F:865) loads checkpoint **slot 3** from the bank:

| Table | Address | Holds |
|---|---|---|
| `chk_cur_screen` | $BB30+3 | first room |
| `chk_screen` | $BB06+3 | first screen |
| `chk_scroll_lo/hi` | $BB36/$BB3C+3 | first room's screen range |
| `chk_spawn_idx` / `chk_spawn2_idx` | $BB0C/$BB12+3 | spawn scan start indices |
| `chk_metatile_*` / `chk_column_*` | $BB18-$BB2A | pointers |
| `chk_boss_entry_y` | $BB00+3 | teleport-in landing Y |

Values derived from those tables and `$B400`:

| Stage | Bank | First room | First screen | Rooms (exit-0 room last) | Screens | Boss screen (`stage_max_screen_table`) | Mid checkpoint (slot 4) |
|---|---|---|---|---|---|---|---|
| W1 $08 | 00 | $07 | $18 | $07-$0D | $18-$2A (19) | none ($00). The Dragon room is $0D = $26-$2A, triggered by entity $64 | room $08, screen $21 |
| W2 $09 | 01 | $05 | $16 | $05-$0C | $16-$27 (18) | $27 | room $09, screen $1F |
| W3 $0A | 02 | $0E | $18 | $0E-$17 | $18-$27 (16) | $27 | room $14, screen $22 |
| W4 $0B | 03 | $08 | $16 | $08-$14 | $16-$26 (17) | $26 | room $0E, screen $1C |
| W5 $0C | 04 | $12 | $18 | $12 only (1 screen, exit 0) | $18, plus $19 / $28-$2A reached by teleport | none ($00) | slot 4 = room $12, screen **$28** (post-8-refights room) |
| W6 $0D | 05 | $0A | **$16** | $0A-$0E | $16-$1F (10) | $1F | none (slot 4 = slot 3) |

Notes on the table:

- **Gap in Wily 6.** Flash Man's boss room ends at screen $13, but Wily 6
  starts at **$16**. Screens $14/$15 are skipped. Elsewhere the Wily stage
  directly follows the RM boss room.
- **Slot 5** equals slot 4 in every Wily bank.
- **Death checkpoint.** `player_death_sequence` (0F:476) picks the slot by
  scanning `ent_x_screen` against `$BB07..$BB0B`. It ends at slot 3, 4 or 5,
  and slots 4 and 5 are the same.
- **Dying at a boss.** You respawn at the mid checkpoint. For W1 that is the
  start of the climb ($21), not the Dragon room. No Wily boss room has its own
  checkpoint.

### 1.3 Change needed in `mm2_rooms()` (src/mm6_crossover.c:180)

Today it starts at room 0 / screen 0 and stops at the first exit-0 room, which
is always the RM boss room. For Wily stage `w` (bank `b = w & 7`):

```c
const uint8_t *ck = mm2_at(b, 0xBB00);
int room   = ck[0x30 + 3];          /* chk_cur_screen[3] */
int screen = ck[0x06 + 3];          /* chk_screen[3]     */
/* then the same loop from flags[room], stopping at the first exit == 0 room */
```

- Pages must be rebased: MM6 page = MM2 screen − first screen. Every later
  screen-indexed lookup needs that offset: layouts, spawn screens, switchable
  cells and `mm2_cell_type`.
- Every Wily stage fits in 32 pages (the largest is 19).
- **Wily 5** produces a single room, the hub. Its teleport destinations must be
  added by hand (§2.5).
- **Wily 6** must start at $16, not at $14.

### 1.4 Other per-bank tables: RM vs Wily

**CHR upload list.** `chr_upload_init` (0F:800) uses `$BC00` for RM stages and
`$BD00` (`chr_upload_list_wily`) when `current_stage & 8`. Same format:
`[count, (page, pages, bank)×n]`.
- The sprite part ($0000-$0FFF) and the HUD ($1000+, bank $09) look alike in
  both lists.
- The BG tiles differ. Example: W1 BG = bank $00 $AA00, Heat = $A000.
- W6's list loads 8 HUD pages and then BG from bank $02 $B000.

**Palette block.** `$BE00` for RM, `$BF00` for Wily, chosen by the same
`inc temp_0B` (+2 pages after the list). Layout: anim target, anim count,
32-byte palette, 4×16-byte animation frames. W1's block has no palette
animation (0/0).

**Per-room overlay.** `$B42C` (`screen_overlay_base`) is indexed by **room**.
It selects an 18-byte record in `$B460` (`chr_overlay_sets`): 6 × (page, bank)
pairs for CHR $0A00-$0FFF, plus 6 sprite-palette bytes.
- Wily rooms use the entries after the RM rooms.
- Some Wily rooms point at an all-`$FF` record. Example: W1 room $0D, the
  Dragon room, points at base $48. **Treat `$FF` as "upload nothing".**
- Loaders: `scroll_column_render` (0F:1708), `checkpoint_respawn`, and
  `scroll_col_load_palette` (0F:1759).

**Spawns.** The primary (`$B600/$B700/$B800/$B900`, 1-indexed) and secondary
(`$BA00/$BA40/$BA80/$BAC0`) arrays are shared. They are sorted by screen, so
Wily entries come after RM entries.
- The engine never filters by stage. It starts scanning at
  `chk_spawn_idx[3]` / `chk_spawn2_idx[3]` and compares screen numbers, and the
  screen numbers of the two stages never overlap.
- **To extract a Wily stage's spawns, take entries with screen ≥ the first
  Wily screen.** For RM stages the existing code should stop below that screen,
  if it does not already.
- W5 has no spawns. W6 has primary spawns only.

**Collision classes 2/3.** These come from `stage_collision_table` (0F:1916),
indexed by full `current_stage` × 2, **not** `& 7`. The Wily rows differ from
the paired RM rows:

| Stage | Class 2 | Class 3 | Paired RM stage |
|---|---|---|---|
| W1 | ladder | empty | Heat had spike |
| W2 | ladder | spike | |
| W3 | **water** | spike | Wood was ladder/empty |
| W4 | **ladder** | spike | Bubble was water/spike |
| W5, W6 | empty | empty | |

`k_class23[8][2]` in mm6_crossover.c needs 6 more rows.

### 1.5 Fixed-bank / engine code keyed on stage ≥ 8 or on a Wily stage

**Stage start and checkpoints**

| Site | Effect |
|---|---|
| `game_init_wily_check` (0E:180) | Stage ≥ 8 shows the Wily map. **Weapon energy is refilled only when the stage is < 9** (before Wily 1) and on game-over continue (`game_init_refill` 0E:187). Ammo carries over between Wily stages and across deaths. HP is always refilled (`game_init_respawn`). |
| `game_init_checkpoint` (0E:192) | Checkpoint slot 3 for Wily stages; `boss_mode_flag = 0`, which clears Wily 5 progress (§2.5). |
| `game_init` / `game_init_respawn` (0E:293) | Stage $0C runs `wily_game_loop` (0E:404) instead of `main_game_loop`. **That loop does not call `entity_spawn_scan`** and spawns the 8 teleporters every frame through `wily_spawn_gate_entities` (0E:369). |
| `checkpoint_respawn` (0F:926) | When `checkpoint_idx == 2`, calls `banked_0E_wily_check` ($9115). This is an RM-slot path and not Wily-specific. Unconfirmed what it does. |

**Scrolling and transitions**

| Site | Effect |
|---|---|
| `stage_min/max_screen_table`, `stage_attr_base/mode_table` (0E:2301-2310) | 14 entries. Max = boss-trigger screen (see §1.2). `check_screen_transition` (0E:472) calls `boss_trigger_entrance` when a right transition lands on it. In `transition_right_col_loop` (0E:2257), reaching the max screen queues **music $0B** for every stage. Stage $0B (Boobeam) keeps rendering attribute columns; other Wily stages skip the boss-room attribute pass. |
| `stage_palette_offset/src/count` (0E:2441) | Palette swap on horizontal transitions for W3 ($0A) and W6 ($0D), and for Air, Bubble and Crash. |
| `rail_platform_ai` (0E:3462) | Type $12 in **W4** uses its own path tables `rail_platform_wily_path_data/entry`, with track offset = screen − $1B (Crash uses screen − 4). |

**Player and sprite behaviour**

| Site | Effect |
|---|---|
| `render_priority_fix` (0F:1992) | Stage 1 only (Air Man sprite priority). Not used by Wily. |
| `player_ground_collision` (0E:~1500) | Water physics come from tile type 4 or from boss_id 3 (Bubble Man). The second case matters for the W5 Bubble refight, whose arena has no water tiles. |
| `mecha_fire_ai` (0E:5160) | Neo Metall ($34) takes a different path in stage $0A (Guts-Dozer's Metalls). |
| `boss_body_ai` (0E:6817) | Type $63 is a 32-px block in stage $08 and the 176-px tank deck elsewhere. |

**Pause menu**

| Site | Effect |
|---|---|
| `wselect_check_boss_stage` (0D:1380) | During a fortress boss fight the pause menu resets `scroll_x` and increments `nametable_select`, except for $0A/$0B. This is because the BG bosses move the camera. Stage $0A also blacks out and then restores BG palette 1 (`wselect_wily10_pal_data`). |

**Boss defeat and stage advance**

| Site | Effect |
|---|---|
| `process_sound_and_bosses` (0F:987) | In stage $0C, a boss kill with `boss_mode_flag != $FF` (an RM refight) does not end the stage (§2.5). |
| `boss_defeated_sequence` (0F:516) | In stage $08, falling into a pit (`transition_type 3`) during the Dragon's death wait kills the player. For any stage ≥ 8: no beaten-boss bit and no weapon get; goes to `advance_to_next_stage` (0F:569). At $0E it runs the ending. |

**Music:** `stage_music_table` (0E:345) gives $08 for W1-W2 and $09 for W3-W5.
W6 gets `$FF` (silence).

---

## 2. Per-stage set pieces and special objects

DATA_REFERENCE §4 has full per-RM-stage enemy lists. The table below lists the
spawn types in the Wily ranges, with Wily-only types in **bold**. "RM" means
the type is also placed in some RM stage.

| Stage | Primary spawns (screen) | Secondary (persistent) spawns |
|---|---|---|
| W1 | Pipi spawn/despawn $37/$39 ($18-$1C); Scworm nest $50 ($1D-$20); **Sniper Joe $4F placed directly** ($21-$22; in RM stages it only appears out of Sniper Armor); Springer $46 ($23); Telly spawners $21 ($25); **$63 ×4 + $64 at screen $2A** (Dragon room) | 1UP ($20), large weapon ($21) |
| W2 | Fly Boy spawner $2B ($17-$18); Crazy Cannon $4B/$4C ($1D); Mole $47 + despawners $4A ($1F-$22); Press $30 ($22-$23) | Crash walls $57 ($1B, $1D); E-tanks, 1UPs, large weapon ×2, **a cluster of 9 placed small-weapon $79** ($1C, an E-tank/ammo room); large health ($26) |
| W3 | Tanishi $0A ($1A); **Big Fish $71** ($1D, $1E, from pits); Crazy Cannon $4B ($25-$26); Neo Metall flip $56 ($23) | Crash wall variant $2D ×4 ($19); E-tank; large weapon ×3 |
| W4 | Neo Metall $34 ($17-$1B); Telly spawners $21 and **rail platforms $12** ($1E-$21, Wily path tables); Sniper Armor $4E / Joe $4F ($22-$25) | large weapon ×2 ($16), 1UP, E-tank; at boss screen $26: BossDoor $2F ×2 and Crash walls $57 ×5 |
| W5 | none (`entity_spawn_scan` is not even run) | none |
| W6 | **$72/$73 drippers ×19** ($1A-$1E) | none |

**AIs needed beyond the 8 RM stages:** $63/$64 (Dragon blocks and controller),
$71 Big Fish, $72/$73/$74 (drippers and drips), placed $4F, the W4 rail paths,
and the boss sub-entities in §3.

**Corrections to the task's assumptions.** Wily 1 and Wily 2 have no appearing
(Yoku) blocks: no $53-$55 in either Wily range. Wily 1 has no auto-scroll
either: the Dragon "chase" is faked with a locked camera (§3.1).

### 2.1 Wily 1: Mecha Dragon room
- Room $0D (screens $26-$2A) scrolls normally until the **$64 controller**
  (screen $2A, x $FF) spawns.
- The controller then sets `scroll_screen_lo = scroll_screen_hi`, which locks
  the camera, and starts the boss (`boss_id 8`, `boss_phase 1`).
- It spawns $63 rideable blocks that drift **left at 1 px/f**, and sets a
  conveyor of the same speed so the player keeps pace.
- The four pre-placed $63 at $2A become the final fight's floor blocks.
- Blocks the dragon passes get gravity and fall (`dragon_phase3/4_ai`).
- Details: §3.1.

### 2.2 Wily 2
- Nothing special apart from Crash walls guarding items and Picopico-kun's
  room.
- Picopico's blocks are part of the BG wall: the boss AI erases wall cells with
  `metatile_render` when it spawns each pair (§3.2).

### 2.3 Wily 3
- **Terrain.** Water (class 2), with Big Fish jumping from pits (10 contact
  damage, `big_fish_ai_main` 0E:7240). Only Quick Boomerang and Crash Bomber
  hurt them. They have 1 HP.
- **Guts-Dozer.** The player rides the tank deck (type $63 spawned by the boss,
  176 px wide). It is a platform that carries the player at the tank's speed.
  §3.3.

### 2.4 Wily 4: Boobeam Trap
- **Boss room ($26).**
  - Two invisible solid BossDoor $2F (flags $B0, tile-override entities) seal
    the left entrance.
  - Five Crash walls $57 are tile-override solid blocks with a sprite, 16×32
    each.
  - Crash walls take only Crash Bomber, $0A per hit: 1 hit on Normal (doubled),
    2 on Difficult.
- **Turrets.** The five turrets ($6D) take **only Crash Bomber** (20 = one
  bomb). Their per-type weapon damage table enforces this.
- **Ammo.** Crash Bomber costs 4 energy per shot (`fire_weapon_crash`
  0F:3638), so a full bar gives 7 bombs.
  - MM2 does **not** guarantee ammo. There is no refill on room entry, no
    special drop and no weapon-menu logic for it.
  - Weapon energy is only refilled at Wily 1 entry and on continue.
  - Only ammo pickup: the large weapon ×2 on screen $16.
  - 5 turrets need 5 bombs. Walls in the way can cost extra (2 bombs each on
    Difficult).
  - A dry run forces a death and game over: continuing refills weapons.
  - The common "not enough ammo, die" situation is real MM2 behaviour.
    Unconfirmed that it is always solvable without a game over.

### 2.5 Wily 5: teleporter hub and Robot Master refights

**Hub.** Screen $18 (room $12), run by `wily_game_loop` (0E:404).
- Each frame, `wily_spawn_gate_entities` (0E:369) spawns a $7C capsule in
  **slot i for every clear bit i** of `boss_mode_flag` ($BC, the refight
  bitmask, distinct from `beaten_bosses`).
- Capsule positions come from `wily_gate_x_table` / `wily_gate_y_table`
  (0E:433):

| Slot / bit / boss | Position (x,y) |
|---|---|
| 0 Heat | (20,3B) |
| 1 Air | (20,7B) |
| 2 Wood | (20,BB) |
| 3 Bubble | (70,BB) |
| 4 Quick | (90,BB) |
| 5 Flash | (E0,3B) |
| 6 Metal | (E0,7B) |
| 7 Crash | (E0,BB) |

**Touching a capsule.** The capsule AI `wily_gate_indicator_ai` (0E:7432)
sets `wily_stage_index` ($BA) = slot + 1 on contact. The pickup path then calls
item handler $7C = `wily_gate_enter_boss` (0E:607):
1. Teleport-out animation (`wily_teleport_sequence`).
2. Temporarily sets `current_stage` = that boss's RM stage and streams
   `wily_gate_overlay_tbl[idx]` (0E:641) with `wait_screen_fade` →
   `scroll_column_render`. The table value is the **RM boss room index** in
   that RM bank. So the refight loads the RM's own boss-room sprite CHR
   overlay and sprite palette.
3. Restores `current_stage = $0C`.
4. `set_palette_colors` writes BG colours 9-11: X=5 normally, X=2 for Bubble
   (`palette_color_data` 0E:738).
5. Increments screen, room and scroll bounds, so every refight arena is
   **screen $19** (room $13).
6. Player at (20,B4), music $0B, `boss_id = idx-1`, then `boss_wily_entrance`
   (0F:1254) → `boss_init` with the normal RM AI, HP and weakness tables.

**Refight win.** In `process_sound_and_bosses` (0F:996), with
`boss_mode_flag != $FF`:
- Entity slots are cleared.
- `fortress_enemy_no_boss` (0B:4040) drops a **large health $76** and resets
  `boss_phase` to 0.
- A $7D capsule spawns at (20,AB) in slot $0F.

**Touching the $7D capsule.** This runs `wily_gate_mark_beaten` (0E:680):
- Teleport out, then `boss_mode_flag |= boss_beaten_mask_lo[boss_id]`.
- **Not yet $FF:** back to the hub, one screen left. The player is placed at
  that capsule's position +7 y, with music $09.
- **$FF (all 8 done):** stream overlay room $14, render screen **$28**, and set
  every scroll bound to $28. `wily_spawn_gate_entities` then spawns the single
  **$7E** gate (slot $0E, at (80,3B)).
- No weapon refill. No `beaten_bosses` change.

**Touching $7E.** This runs `wily_gate_enter_final` (0E:742):
- Renders $29, streams overlay room $15, renders $2A, player at (28,B4),
  music $0B.
- Then `boss_trigger_entrance` with `boss_id = $0C`: the Wily Machine.

**Completion and death rules**
- Completion = all 8 bits of `boss_mode_flag`, kept across deaths.
- A death in the hub or an arena (screen < $28) respawns at slot 3 (hub). Beaten
  capsules stay gone, because `game_init_respawn` does not clear
  `boss_mode_flag`.
- A death at $28-$2A respawns on screen $28 with only the $7E gate.
- **Game over + continue** goes through `game_init_checkpoint`, which zeroes
  `boss_mode_flag`: **all 8 refights again**.

### 2.6 Wily 6
- **Terrain.** Empty/empty collision classes. No water and no low gravity: no
  gravity writes exist in the stage or the Alien code. The stage starts silent.
- **Drippers $72/$73.** `flash_hazard_ai` (0E:7300); flags $81, indestructible,
  10 contact damage.
  - Every ~62 frames plus the animation, a dripper spawns a **$74 drip**
    (`pickup_ai_check` 0E:7336; gravity, 10 damage).
  - The drip falls to the floor and splashes.
  - No behavioural difference between $72 and $73 was found (likely
    sprite/animation only; unconfirmed).
- **Boss.** Screen $1F triggers the Alien (§3.6).

---

## 3. The six fortress bosses

### 3.0 Shared machinery

**Fight flow**
1. **Trigger.** Usually `boss_trigger_entrance` (0F:1251): `boss_id =
   current_stage`, `boss_init` (0B:4570), then `boss_fight_frame` with input
   zeroed until `boss_phase ≥ 2`. Phase 1 (drawing and health fill) is
   **input-locked**. The Dragon is the exception: §3.1.
2. **Per frame.** `boss_ai_frame` (0B:63) dispatches by `boss_phase-1`. When
   `boss_phase` bit 7 is set, it runs `enemy_ai_fallback` (0B:3977) →
   `fortress_boss_ptr[boss_id-8]` (0B:4117), which is the death path.
3. **Health bar.** `boss_health_bar_tick` (0B:4140) adds +1 every 4 frames to
   28, with sound $28.
4. **Kill.** Sets `boss_hit_count`. Then `boss_defeated_sequence` →
   `reset_sound_state` (`boss_phase = $FE`) runs the fallback death handler.
5. **Leaving the fight.** Most bosses end in `fortress_post_defeat` (0B:4064).
   It waits ~$FD frames, plays victory jingle $15, waits again, teleports the
   player out (`game_substate $0B`, sound $3A, rising 8 px/f) and sets
   `boss_phase = $FF`.
6. **Next stage.** `advance_to_next_stage` (0F:569).

**Damage**
- **Weapon hits.** `weapon_boss_collision_check` (0B:4704) uses per-boss weapon
  tables (0B:5192-5216).
  - Normal difficulty doubles the damage (`weapon_difficulty_scale` 0B:5181).
  - Flags bit 3 means "shield": the shot is deflected.
  - A table value of `$FF` calls `boss_restore_full_hp` (0B:5173).
- **Atomic Fire charge.** Charge level <2 deals buster damage, level 2 deals 3×
  buster, full charge uses the Atomic table.
- **Sub-entity damage.** Uses the bank0F per-type tables
  (`weapon_dmg_*_tbl` 0F:5438-5544, `contact_damage_to_player_tbl` 0F:5559).
  Enemy HP is 20.

**Time Stopper** (`boss_spawn_check` 0B:104)
- Freezes every fortress boss.
- Drains none of them (`enemy_spawn_enable_table` is 0).
- For the Alien it **forces `boss_hp = 28` every frame**.

**BG bosses** (Dragon, Guts-Dozer, Wily Machine)
- **Drawing.**
  1. Upload the boss tiles into BG CHR-RAM with `banked_column_copy` (0F:1023):
     32 bytes per frame, source pointer in `boss_work_var1/2`.
  2. Write nametable row runs of incrementing tile IDs plus attribute bytes into
     the **off-screen** nametable.
  3. Blank the rest of that nametable.
- **Movement.** `dragon_apply_movement` (0B:2230) adds the boss velocity to
  `camera_x_offset` / `camera_y_offset`. The NMI (0F:~2449) subtracts these
  from the scroll, so the whole BG (= the boss) slides.
  - No IRQ, split or sprite-0. The HUD and every interactive part are sprites.
  - A quirk: the X offset is skipped when its low byte is 0 (`beq` at
    0F:2455).
- **Hitboxes.** These are the boss slot (its sprite) and companion
  sprite/hidden entities that copy the boss velocity
  (`wily4_enemy_shared_ai` 0E:6961).

**Contact damage to the player** (`boss_contact_damage_table` 0B:5223; not
scaled by difficulty)

| Boss | Damage |
|---|---|
| Dragon | 28 (instant kill) |
| Picopico | 8 (its boss slot is never active) |
| Guts | 4 |
| Boobeam | 8 (never applied) |
| Wily Machine | 10 |
| Alien | 20 |

### 3.1 Mecha Dragon: boss_id 8, Wily 1

`dragon_ai` (0B:1783); phase table at 0B:2281. Init: flags $8B (shielded),
(70,6B), sprite $70, hitbox index $0D.

**Controller $64** (0E:6848, the "wily4_*" labels)

| State | What it does |
|---|---|
| 0 | Locks the camera. `inc current_screen`; boss_id 8, phase 1. CHR source bank 9 $B800 → PPU $1800. Blacks the BG palette. Existing $63 blocks get x_vel 1. Timer $18, count 7. |
| 1 | Spawns a $63 block every $40 frames, 7 times. Every frame sets conveyor 1 px/f (`conveyor_type`, `scroll_lock_lo/hi`). |
| 2 | Spawns four more blocks from `wily4_timer_table` / `wily4_y_pos_table` (0E:6958), then stops every block (x_vel 0). State $FF, `inc boss_phase`, music $0B. |

**Block $63** (`boss_body_ai`, stage $08 branch)
- 32 px wide, top surface at y-8. Harmless.
- The player riding it inherits its x velocity.

**Phases**

| Phase | Label | Behaviour |
|---|---|---|
| P1 | `dragon_phase1_ai` 0B:1791 | **Draw.** s0: 64 frames of CHR copy (bank 9 $B800, $800 bytes → BG tiles $80-$FF). s1: 15 row runs into NT $2000 (`dragon_column_addr_hi/lo/length_table` 0B:1896). s2: 4 attribute writes from `dragon_attr_data`. s3: clears NT $2400 over 30 frames. Runs during normal play, not input-locked. |
| P2 | `dragon_phase2_ai` 0B:1906 | **Appear.** Spawns $67 at (30,E0); it rises at 8 px/f to y $80, animates, then despawns. Loads `dragon_palette_data` (the dragon becomes visible), runs `boss_init`, phase 3. Spawns sprite parts $65 (40,87) and $66 (38,BF); both are 28-damage shields that follow the boss. Sound $2C. |
| P3 | `dragon_phase3_ai` 0B:1958 | Bobs y $53-$73 at 0.5 px/f. Blocks left of x $60 fall with random x speed. Invulnerable. Ends when the controller increments the phase. Unconfirmed ordering race: about 545 frames for the controller vs about 115 frames + the rise for P1/P2. |
| P4 | `dragon_phase4_ai` 0B:2019 | Blocks left of x $90 fall. Health bar fills, then P5. |
| P5 | `dragon_phase5_ai` 0B:2071 | Advances toward x $A0 at the player's y at 0.77 px/f; flags $C3 (vulnerable). If within 4 px of the player's y it breathes $68 and goes to P6; otherwise goes to P6 at x ≥ $A0. |
| P6 | `dragon_phase6_ai` 0B:2131 | Retreats to x $58 at 0.77 px/f without firing, then back to P5. |

- **Breath $68** (`dragon_fire_breath` 0B:2046): from y+16, aimed at the player
  at 2 px/f, 6 damage, not hittable. No limit but free slots: at x <= $58 P5 and P6 alternate every
  frame, so while the player stays within 4 px of its y the dragon streams breaths (checked in MM2).
  Moved by apply_entity_physics (y, then x by facing; gone at y >= $F0, x >= $F8 / < 8); contact
  range x 18 / y 16 (bank $0F $D981 + $68), tested before the move. With breaths out MM2 overruns
  its frame often (its frame counter, counted only by a finished frame's NMI, stands still, the pad
  is not read, nothing moves): in its own run the stream builds at one breath per 3 frames (P5, P6,
  lag), 10 at most with the room's 6 other entities.
- **Lag (cycle counts, MM2 trace frames 5585-5860).** Frame 29781 cycles. NMI = ~1.43k fixed + the
  sound driver's tick (2.4k-4.65k by the music's notes and queued effects). Logic: P5 frame 25.6k-28.4k
  (~2k more while a slot is free: the spawn search; fc 2 mod 4 ~550 more than 0 mod 4; ~40 more per
  breath within 16 px of the player), P6 23.5k-24.4k (+~300 while the player is hurt). So: P5 with a
  free slot or on fc 2 mod 4 overruns; P5 on fc 0 mod 4 with all slots full ends within ±300 of the
  limit (made it 14 of 28, until the stream reaches the player); P6 overruns only after a P5 that made it
  (the NMI then ~5.8k-5.95k: over in 7 of 16, decided by the driver's tick). The 11th breath lands
  +195..+198 frames after the first in four runs entering 0-3 frames apart, the 21st +312..+315.
- **P4 length.** boss_health_bar_tick adds 1 when frame_counter & 3 = 0: 28 steps, 109-112 MM2
  frames by the counter's phase (110-113 frames with lag in four runs entering 0-3 frames apart).
- **Y movement.** Y velocity reverses outside y $20-$A0. If the player's y ≥ $B0
  (falling), the dragon's y velocity is zeroed.

**Weapons** (Difficult; Normal ×2)

| Weapon | Damage |
|---|---|
| Buster | 1 |
| Atomic Fire (full) | 8 |
| Quick Boomerang | 1 |
| Crash Bomber | 1 |
| Air Shooter, Leaf Shield, Bubble Lead, Metal Blade | immune |

**Death** (`dragon_phase7_ai` 0B:2165)
- Flash, plus a 13-step BG and sprite palette fade over 208 frames.
- Then `fortress_post_defeat`.
- A pit death during this wait still kills the player (0F:519).

### 3.2 Picopico-kun: boss_id 9, Wily 2

`picopico_ai` (0B:2287). The boss slot is inactive (flags $00, immune). The
health bar is the score: **14 robots, each worth 2 HP**.

| Phase | Label | Behaviour |
|---|---|---|
| P1 | `picopico_phase1_ai` 0B:2295 | Input-locked. Music $0B, fill to 28. |
| P2 | `picopico_spawn_phase` 0B:2315 | When no $6A is alive, after a short delay it spawns pair `boss_action_timer` (0-13). |
| P3 | `picopico_phase3_ai` 0B:2434 | Waits for HP 0, then kill. |

**Spawning a pair**
- `picopico_spawn_idx_tbl` (0B:2390) picks one of three 8-byte motion records
  in `picopico_spawn_data` (0B:2429): horizontal, vertical, or vertical
  swapped.
- Positions come from `picopico_x/y_pos_table` (0B:2392/2396).
- Speed tier: `picopico_phase_id_table`, 4 tiers.
- The matching wall cells in the BG are erased with `metatile_render`
  (0F:1403). That only queues a PPU write: collision is read from the ROM map
  (`lookup_tile_from_map`), so the erased cells stay solid.

**Halves $6A** (`picopico_phase_check` 0E:7055)
- While sliding: shielded, 8 contact damage. They meet after 80 frames.
- On meeting, the left half vanishes and the right half becomes the robot.

**Robot loop**
1. Vulnerable (flags $83), 8 contact damage, 20 HP.
2. Aims at the player with `calc_entity_velocity`. Per tier: 1.0, 1.41, 2.0 or
   2.5 px/f.
3. Flies for $3E or $1F frames, or until it leaves the box x $30-$CF /
   y $30-$BF.
4. Rests 62 frames, then repeats.
5. On death, `boss_hp -= 2`.

**Robot weapons** (bank0F per-type tables)

| Weapon | Damage per hit |
|---|---|
| Buster, Quick Boomerang, Metal Blade | 7 |
| Atomic Fire (full), Bubble Lead | 20 |
| Air Shooter, Leaf Shield, Crash Bomber | 0 |

**Death:** `fortress_fallback_picopico_ai` (0B:2445). It flashes for 187 frames,
then `fortress_post_defeat`.

### 3.3 Guts-Dozer: boss_id 10, Wily 3

`gutsdozer_ai` (0B:2478). The tank is BG art in NT $2000. The arena is
screen $27 (odd), so NT $2400 is visible and the tank enters by camera offset.

**P1 `gutsdozer_phase1_ai` (0B:2486): draw (input-locked)**
- Palette cycling on (`palette_anim_target 2`, count 4).
- CHR: bank $0B $B200 → BG tiles $10-$E1, over 105 frames.
- Nametable: row runs from `gutsdozer_nt_addr/length`, 22-byte rows from
  `gutsdozer_nt_tile_data` (0B:5242), attributes from `gutsdozer_attr_data`
  (0B:5274).

**P2 `gutsdozer_phase2_ai` (0B:2615): entrance**
- The tank rolls in left at 0.375 px/f.
- At camera offsets from `gutsdozer_spawn_screen_table` (0B:2662) it attaches
  its parts:

| Part | Role |
|---|---|
| $69 turret | `gutsdozer_turret_ai` 0E:7025; shielded, 4 contact damage |
| Boss head sprite $71 | the hitbox |
| $63 deck | platform 176 px wide, top y $90, hidden, 4 contact damage; **the player rides it** |
| $67 | hidden front contact box, 4 damage |

**P3-P6 (0B:2668-2698): shuttle**
- Left to camera $30 at 0.375 px/f, pause 125 frames.
- Right to camera $80, pause 125 frames. Repeat.

**Attacks** (`gutsdozer_spawn_tick` 0B:2714, every 63 frames, including pauses)
- **Far** (|dx| ≥ $38): raises the turret and launches a **Neo Metall $34**
  (max 2 alive) in an arc toward the player. Wily 3 gives $34 its own branch (0E picopico_wily3_entry):
  a second kick up (3.xx) at y >= $80, then on the floor it walks left at 1 px/f for good (no hiding, no shots).
  20 HP; every weapon except Air Shooter kills it in one hit.
- **Near:** lobs a $35 shell, 2 damage, with x speed scaled to the distance.

**Weapons on the head** (Difficult; Normal ×2)

| Weapon | Damage |
|---|---|
| Buster | 1 |
| Atomic Fire (full) | 8 |
| Bubble Lead | 1 |
| **Quick Boomerang** | **2** |
| Crash Bomber | 1 |
| Air Shooter, Leaf Shield, Metal Blade | immune |

**Death:** `gutsdozer_death_fade` (0B:2801) → `dragon_phase7_ai` fade →
`fortress_post_defeat`.

### 3.4 Boobeam Trap: boss_id 11, Wily 4

`boobeam_ai` (0B:2834). The boss slot is invisible and inert.

| Phase | Label | Behaviour |
|---|---|---|
| P1 | `boobeam_phase1_ai` 0B:2842 | Fills the bar. Spawns 5 turrets $6D from `boobeam_turret_x/y/flags_table` (0B:2870). |
| P2 | `picopico_phase3_ai` | Waits for HP 0. |

**Turret** (`boobeam_turret_ai` 0E:7170)
- 20 HP, 4 contact damage. Only Crash Bomber hurts it (20).
- Each death does `boss_hp -= 6` (28 → 0 after five).
- **Firing:** a 375-frame countdown, then a charge animation, then shot $6E
  aimed at the player at ~8 px/f (4 damage, not hittable).
- All five start together, so they fire in unison. Inferred.

**Death:** Picopico's flash path → `fortress_post_defeat`.

The room itself (doors, walls, ammo) is covered in §2.4.

### 3.5 Wily Machine 2: boss_id 12, Wily 5 (screen $28-$2A)

`wilymachine_ai` (0B:2877). Flags $83, (78,77), sprite $72. The body is BG
tiles in NT $2400 that move by camera offset.

**P1 `wilymachine_phase1_ai` (0B:2885): draw**
- BG palettes black.
- CHR: bank $08 $B000 → PPU $15A0-$1FDF, 82 frames.
- Attributes: `fortress_attr_data`. Strips: `fortress_nt_addr/len` entries
  0-$0D.
- Palette fade-in, then health fill.
- Spawns the hidden body hurtbox $56 (`neo_metall_flip_ai` 0E:6523 →
  `wily4_enemy_shared_ai`): 10 contact damage, immune.

**Form 1 (phases 2/3: 0B:3052, 0B:3125)**
- Patrols x $38-$98 at 0.77 px/f.
- Every 62 frames fires **ball $6B**, which reaches the player's x in ~26
  frames on an arc, 6 damage. Arc details unconfirmed.

**Form change (`wilymachine_phase4_ai` 0B:3134)**
- Sprite $73. Rewrites strips $0E-$15 with `wilymachine_tile_data`.
- Spawns harmless $6C debris.
- **Refills HP to 28**, then phases 5/6 at 0.64 px/f.

**Form 2**
- Balls fall under gravity and bounce on the floor (`picopico_late_vert_check`
  0E:7154).

**Weapons** (`wily_machine_hit_check` 0B:3310; Difficult, Normal ×2)

| Form | Damage | Immune | Deflected (shield) |
|---|---|---|---|
| 1 | Buster 1, Atomic (full) 14, Crash 4, Metal 1 | Leaf, Bubble | Air, Quick |
| 2 | Buster / Air / Quick / Metal 1, Crash 4 | Leaf, Bubble | Atomic |

**Death** (0B:3341 → `wilymachine_phase7_ai` 0B:3230). This is the "Wily
escapes" cutscene:
1. Sprite $74; the machine rises at 0.5 px/f and hides. Unconfirmed: this is
   Wily's saucer leaving.
2. The floor explodes: DEATH_EXPLODE at random x, y $C8-$E7, for ~240 frames.
3. Palettes go black. The player falls at 2 px/f to y $E0 and is hidden.
4. `boss_phase $FF` → stage $0D.

There is **no** `fortress_post_defeat` teleport here. The player falls into
Wily 6.

### 3.6 Alien: boss_id 13, Wily 6 (screen $1F)

`alien_ai` (0B:3400), 11 phases. Flags $00 at first, then $83. (B4,7C), sprite
$75, 20 contact damage.

| Phase | Label | Behaviour |
|---|---|---|
| P1 | `alien_phase1_ai` 0B:3409 | Intro. A weapon-slot object (preset $0F, type $74) descends in slot $0E; boss activates as it passes y $90. Sprite $76 with an 8-byte sprite-palette cycle for 128 frames, then sprite $77. Slides to x $D8 while the bar fills. Spawns 13 star entities $70 (`alien_body_ai` 0E:7228) that scroll right at 3 or 2 px/f and wrap (parallax). |
| P2 | `alien_phase2_ai` 0B:3541 | The BG scrolls by camera offset at +1.375 px/f. The Alien flies an 8-step orbit (`alien_movement_pattern` 0B:3602), a figure-8 about 170 px wide. Every 62 frames it fires **$6F** aimed at the player at 4 px/f (6 damage). |

**Weapons**
- Only Bubble Lead hurts it: 1 on Difficult (28 hits), 2 on Normal (14 hits).
- Every other weapon's table entry is `$FF`, which restores full HP and
  destroys the shot.
- Time Stopper also holds HP at 28.

**Physics:** no water or low gravity.

**Death** (fallback → `alien_phase3_ai` 0B:3624, sub-states P3-P11,
input-locked). This is the "hologram reveal":

| Step | What happens |
|---|---|
| P3 | Music off; Alien hidden. |
| P4 (0B:3667) | Full-palette flash. CHR upload from bank $08 $9400 → PPU $0FE0+. |
| P5 (0B:3683) | `scroll_column_render` until `general_counter` reaches $60. |
| P6 (0B:3701/3710) | Temporarily `current_stage = $0C`. Draws 64 metatile columns of the real room from bank $04 layout data at $8D00, i.e. W5 bank screens. |
| (0B:3730) | `alien_scroll_setup_entities`: moves to the next screen, `alien_stage_palette`. Projector objects: preset $10 at (E0,A7), preset $11 at (80,37). Wily (sprite $78) at (D8,80). Sound $2A. |
| P7 (0B:3779) | Wily flies the same orbit for $24 steps. |
| P8 (0B:3813) | Falls and bounces twice. |
| P9 (0B:3860) | BG fade. |
| P10 (0B:3913) | Wily jumps, lands, kneels (sprite $7B, inferred). Music **$16** (Wily Defeated). |
| P11 (0B:3945) | ~$FD + 2×$80 frames, then `boss_phase $FF` → stage $0E → ending (§4). |

There is no ceiling-collapse code.

---

## 4. Flow between stages, continues, passwords, ending

### 4.1 Entering the castle
- After the 8th Robot Master's weapon-get screen, `boss_defeated_sequence`
  (0F:563) sees `beaten_bosses == $FF`, sets `current_stage = 7`, then
  increments it to 8.
- Boot with an all-8 password: `game_init` (0E:168) sets stage 8.
- Stage select (0D:156): the centre slot with all 8 beaten sets stage 8.
- Every one of these goes through `game_init_wily_check`: Wily map (§5) →
  weapon refill (stage 8 only) → stage.

### 4.2 After each fortress boss
- `fortress_post_defeat` teleport (Wily Machine: the fall instead).
- Then `advance_to_next_stage` → `current_stage++` → `game_init_wily_check` →
  **Wily map before every stage $09-$0D** → stage.
- No weapon get, no refill. Lives, ammo and E-tanks carry.

### 4.3 Death inside the castle
- `player_death_sequence` → checkpoint slot by screen (§1.2) →
  `game_init_respawn`.
- Keeps lives, ammo and `boss_mode_flag`. Refills HP.
- No Wily map is shown.

### 4.4 Game over (`game_over_screen_init` 0D:4760; menu: Continue / Stage Select / Password)

| Choice | Result |
|---|---|
| **Continue** | `banked_0E_init_refill` (0E:187): refills weapons and **restarts the same Wily stage from its start** (slot 3). Clears `boss_mode_flag`, so Wily 5's refights all return. No map. |
| **Stage Select** | `game_init_restart` → stage select. Lives are reset to 3 in either case. With all 8 beaten, the centre slot restarts at **Wily 1** (unconfirmed: whether the cursor/centre logic always lands there). |
| **Password** | Shows the grid, then back to the menu. |

### 4.5 Passwords
- They encode only E-tanks and `beaten_bosses` (`password_show_grid` 0D:~4885;
  decode 0D:3497).
- No Wily progress is stored. An all-8 password always starts at Wily 1.

### 4.6 Ending
- Alien phase 11 → `boss_phase $FF` → `advance_to_next_stage` →
  `current_stage == $0E` → `banked_0D_ending` (`ending_scene_init`, 0D:5122).
- On return: `jmp cold_boot_init` (0F:577).

---

## 5. Cutscenes, in play order

All the full-screen scenes live in bank $0D. They are entered through the jump
table at 0D:$8000 (0D:52-58) from small fixed-bank wrappers. They own the frame
loop (`wait_for_vblank_0D`), draw with sprites + nametables + CHR-RAM, and use
no IRQ or sprite-0 split (MMC1 has no IRQ, and bank $0D never polls sprite 0).

### 5.1 Weapon get for the 8th Robot Master (`weapon_get_screen_init`, 0D:5586)
- The normal per-RM screen, music $17. Called from `boss_defeated_sequence`
  for stages < 8.
- It is not Wily-specific, and the existing RM conversion already covers this
  point in the flow.

### 5.2 Wily castle intro + map (`wily_map_screen_init`, 0D:2028)

**Entry:** `show_wily_map` (0F:297) from `game_init_wily_check` (0E:183) for
every stage ≥ 8. It returns to `game_init_wily_check`, which continues to the
refill and stage load.

**Reads:** `current_stage` only.
- Stage $08 plays the full intro.
- Stages $09-$0D go straight to the fade-in and route.
- The route length and marker sprites depend on `current_stage`.

**Setup (all stages)**
- MMC1 control $0F (horizontal mirroring) via `mmc1_write_control`;
  `reset_scroll_state`.
- **CHR:** group 1 via `chr_ram_bank_load` (0F:1069): 16 pages from bank $06
  $9000 + 16 pages from bank $09 $9000, i.e. all 8 KB.
- **Nametables:**
  - NT $2000: 16 runs of 64 tiles from `wily_nametable_fill_tiles` (0D:2674).
    This is the sky (inferred).
  - NT $2800: 1 KB from bank $03 $AC00 via `ppu_fill_from_ptr` (4 pages,
    including attributes). This is the castle picture.
- **Palette:** `wily_map_palette_data` (0D:2676).
- **On exit:** `disable_nmi_and_rendering`, `sprite_8x16_flag = 0`, MMC1
  control $0E (back to vertical mirroring).

**Stage $08 intro**

The labels say "Boss Get", but this is the castle intro. Music **$12** at
`wily_map_normal_init` (0D:2079). Sprite visuals are unconfirmed; the timings
are from the code.

1. **Walk-in:** two sprite entities walk in from the left at 1.25 px/f to
   x $68 (~100 frames).
2. **Idle:** 62 frames.
3. A third entity (map sprite type 4) appears at (6C,70).
4. **Rise:** 80 frames at 0.5 px/f.
5. **Shimmer:** 250 frames, entity 2 alternating sprite types 4/5 every
   8 frames.
6. **Land:** 80 frames.
7. Sound $FD (fade).
8. **Bounce section** (`wily_map_bounce_main` 0D:2234): entity 0 swings
   between x $18 and $B8 with spring acceleration; its sprite type comes from
   `bounce_entity_type` per swing.
   - After the 3rd reversal: music **$11** (Wily map).
   - Meanwhile `apply_gravity` (0D:2460) accelerates `scroll_y` to pan the
     view. At $F0 it sets `sprite_8x16_flag = 2`, which apparently means "the
     castle nametable is now shown". That flag is misnamed; inferred.
   - Ends after 5 reversals.
9. **Fall:** the entity falls (type $0A frame) until x < $68.
10. **Wait:** 62 frames.
11. Continue with the route below.
12. **Stars:** `render_stars_overlay` (0D:2483) draws five star sprites
    relative to `scroll_y`.

**Stages $09-$0D intro** (`wily_intro_palette_clear` 0D:2626)
- Palette black, `sprite_8x16_flag = 2` (castle view), rendering on.
- Fade in through three 32-byte palettes from `wily_fade_palette_data`
  (8 frames each).
- Music **$11**, then hold 2 × 160 frames.

**Route** (`wily_map_flash_palette` 0D:2361 onward; all stages)
1. 56 frames with sprite colour 0 blinking $0F/$30 every 8 frames.
2. 62 frames showing the route drawn so far (start length
   `wily_map_scroll_start[stage]`).
3. Grows by one segment sprite every 4 frames (sound $28) up to
   `wily_map_scroll_end[stage]`. The segments are the `wily_map_route_oam`
   records in `wily_map_route_render` (0D:2523).
4. Holds 125 frames.
5. **Marker:** the current stage's marker (`wily_map_header_oam` slot
   `(stage-7)*4`, tile $73, palette 3) blinks with `frame_counter` bit 3.
   Stages ≥ $0C draw extra markers, and stage $0D more still. Inferred: the
   underground path.

**Total and input**
- No input is read. Roughly 1,300 frames for stage $08 and about 700 for later
  stages. Unconfirmed totals.

**Standalone?** Yes, a good candidate.
- It touches only bank $0D code, fixed-bank helpers (`chr_ram_bank_load`,
  `ppu_fill_from_ptr`, `wait_for_vblank` + the NMI's OAM DMA / palette /
  scroll upload, `sound_queue_push`) and its own RAM.
- Its only input is `current_stage`.
- It could run as MM2 code in an isolated CPU context, like the MM2 sound
  driver in src/mm6_music.c, but more is needed:
  - the MMC1 bank map;
  - capture of `$2006/$2007` writes into a private 8 KB CHR + 2 KB nametable
    PPU model (horizontal mirroring);
  - per frame, MM2's NMI work: palette RAM `palette_ram` → PPU, OAM from
    `oam_buffer` ($0200), and scroll;
  - sound requests routed to the existing MM2 driver path.
- The result is presented as a full-screen picture. Re-implementing it is also
  feasible (it is mostly sprite choreography), but the sprite meanings above are
  not all confirmed.

### 5.3 Between Wily stages
- **After Dragon, Picopico, Guts and Boobeam:** in-engine victory
  `fortress_post_defeat` (0B:4064): music $15 and the teleport out. Then the
  Wily map (§5.2) for the next stage.
- These in-stage pieces use the gameplay engine (entities, player state,
  `boss_fight_frame`) and need **reimplementation** in MM6 terms. The crossover
  already does the RM equivalent.

### 5.4 Wily 5 → Wily 6
- The Wily Machine death scene (`wilymachine_phase7_ai` 0B:3230): saucer
  leaves, floor explodes, Mega Man falls.
- In-engine, so it needs reimplementation (§3.5).
- Then the Wily map for stage $0D, then Wily 6 in silence.

### 5.5 Before the Alien
- No separate cutscene. Reaching screen $1F plays music $0B and starts the
  fight.
- The Alien's own intro is P1 (§3.6, input-locked, in-engine).

### 5.6 Alien defeat / Wily reveal
- `alien_phase3_ai`… P11 (0B:3624-3960), music $16.
- In-engine, and it re-renders W5-bank screens into the stage nametable:
  **reimplement**.

### 5.7 Ending (`ending_scene_init`, 0D:5122)

**Drawing**
- CHR group 4 (`chr_ram_bank_load`).
- Temporarily sets `current_stage = 5` so the metatile renderer
  (`metatile_column_render_loop`) draws two screens from bank $05 layout data
  at $8EC0 and $8F00. These are layouts beyond Wily 6's rooms, reserved for the
  ending. Bank $05 $8E00 also feeds the game-over screen.

**Sequence**
1. Palettes black, music stop ($FF), 187-frame wait.
2. Music **$13** (epilogue). Palette fade (`palette_inc_range`).
3. A timed scene sequence (`ending_scene_timer_lo/hi`,
   `ending_palette_per_scene`, `ending_sky_color_table`): the seasons walk.
4. `ending_walk_main_init` (0D:5296), music **$14** (credits). The walk scrolls
   in new columns (`ending_walk_next_column`), with the helmet-off frame
   (`ending_scene_helmet_off` 0D:5385).
5. `ending_wait_for_start` (0D:5363): **waits for START**.

**Return:** to 0F:577, `jmp cold_boot_init` (title).

**Standalone?** Yes, with the same requirements as 5.2, plus controller input
for START. It reads no game state except what it sets itself. Running it
isolated is easier than re-implementing the scene timing. It uses fixed-bank
helpers `ending_*` at $D624-$D64D (0D:51-55), so the fixed bank must be mapped
too.

---

## 6. Porting notes

### 6.1 BG-drawn bosses (Dragon, Guts-Dozer, Wily Machine; Alien star scroll)
- MM2 draws the boss into the second nametable and moves it with a camera
  offset applied to the whole screen. MM6's engine has its own scroll.
- Possible approaches:
  1. Turn the boss tiles into a large sprite meta-object. The Dragon is about
     11×14 tiles and the Guts tank 22 tiles wide, which is too many sprites per
     line.
  2. Put them in a nametable the converter controls, with an MM6 camera
     override while the fight lasts. The arenas are single locked screens, so
     scrolling the BG with the boss is acceptable as long as all interactive
     things are sprites/entities.
  3. Use MMC3 IRQ splits, which the 5 MB MMC3 cart has, to keep a static
     floor/HUD while the boss layer moves.
- The hit and contact boxes are separate entities (boss slot, $65/$66, $56,
  $63/$67/$69), so collision does not depend on the BG.

### 6.2 Dragon "auto-scroll"
- There is none. Use a locked camera, platforms drifting left at 1 px/f, a
  matching conveyor on the player, and falling blocks.
- MM6 has conveyor tiles but not "conveyor on moving platform". Carry the
  player in the platform AI instead.
- Pit deaths during the boss death count.

### 6.3 Mid-fight CHR uploads
- Dragon: $800 bytes. Guts: $D20 bytes. Wily Machine: $A40 bytes. Alien
  reveal: $1000 bytes.
- MM2 streams 32 bytes per frame. With MMC3 CHR banking in the expanded cart
  these can be pre-built banks swapped in at once.

### 6.4 Picopico-kun
- Needs the BG wall cells removed as each pair spawns, using MM6's
  switchable-cell mechanism (`mm6_crossover_switch_at`).
- The boss bar = remaining robots × 2.

### 6.5 Wily 5
- **Its own stage type:** a one-screen hub with 8 capsules from a bitmask, and
  teleports to a shared arena.
- **Each refight needs:**
  - the RM boss CHR overlay (from that RM bank's boss room, via
    `wily_gate_overlay_tbl`);
  - the RM AI;
  - the large-health drop and the return capsule.
- **Persistence:** keep the refight bitmask across deaths but clear it on
  continue.
- **Bubble Man's refight** needs underwater player physics although the arena
  has no water.
- MM6 has no "hub" stage. The simplest port may be a custom room set: hub page,
  arena page, final 3 pages, with teleports implemented as page warps.

### 6.6 Weapon rules that differ from RM stages
- No refill between Wily stages.
- Alien: only Bubble Lead, and other weapons heal it.
- Boobeam: only Crash Bomber, and no ammo guarantee.
- Time Stopper heals the Alien.
- The crossover's MM2 weapon/damage code must use the fortress tables
  (0B:5192-5216 for bosses, bank0F per-type tables for sub-entities).

### 6.7 Collision and music
- **Collision rows:** add the Wily `stage_collision_table` rows. W3 = water,
  and W4 is **not** water even though Bubble Man's bank is.
- **Music:**

  | Track | Use |
  |---|---|
  | $08 | W1-W2 |
  | $09 | W3-W5 |
  | silence | W6 |
  | $0B | boss |
  | $11 | map |
  | $12 | castle intro |
  | $15 | fortress clear |
  | $16 | Wily defeated |
  | $13 / $14 | ending |

  All are playable through the existing MM2 driver path in mm6_music.c.

### 6.8 Smaller details
- **Wily 6's first screen is $16.** Two unused screens sit between the Flash
  rooms and Wily 6.
- **Wily 1 spawn list.** It includes the $63 ×4 + $64 records at screen $2A
  with x $FF for the controller. It sits right at the screen edge, so the
  converter must place it so that it activates when the camera reaches $2A.
- **Not traced:** the exact frame-by-frame visuals of the castle intro sprites
  and of the Alien preset objects. The ending's internal scene timings were not
  traced either; run that code rather than rewriting it.
