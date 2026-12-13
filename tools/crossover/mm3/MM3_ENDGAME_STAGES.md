# Mega Man 3: endgame stages for the MM6-engine crossover (Doc Robot, Break Man, Wily 1-6, cutscenes)

Source: the MM3 disassembly in `/home/david/code/mega-mega-man/mm3`. File
abbreviations:

| Prefix | File |
|---|---|
| `GL:` | `src/fixed/game_loop.asm` |
| `PS:` | `src/fixed/player_states.asm` |
| `PW:` | `src/fixed/player_warp.asm` |
| `CAM:` | `src/fixed/camera.asm` |
| `COL:` | `src/fixed/collision.asm` |
| `PPU:` | `src/fixed/ppu_utils.asm` |
| `IRQ:` | `src/fixed/irq.asm` |
| `03:` | `src/bank03_stage_hard.asm` |
| `09:` | `src/bank09_per_frame.asm` |
| `0B:` | `src/bank0B_cutscenes.asm` |
| `0C:` | `src/bank0C_ending.asm` |
| `0E:` | `src/bank0E_cutscene_text.asm` |
| `12:` | `src/bank12_fortress_bosses.asm` |
| `18:` | `src/bank18_stage_select.asm` |
| `1C:` | `src/bank1C_1D_entity_ai.asm` |

A number after a file prefix is a source line number. Hex values are MM3-native.

ROM file offset of bank N, CPU address A: `0x10 + N*0x2000 + (A & 0x1FFF)`.
Stage banks are mapped at $A000. Banks $0B/$0C/$18 run their code from $8000.

No ROM tables are reproduced here. Read every value from the player's ROM
through the labels and addresses given. The room and checkpoint summaries in
§1 are derived from the tables, not copied from them.

`[?]` marks something inferred from code that was not confirmed by tracing or
playing.

Out of scope: boss AI (§3 is left out; another document covers the bosses).

---

## 0. Corrections to existing docs and labels

Correct these before trusting DATA_REFERENCE.md, ENGINE.md or the label names.

- **Shared bank $0D (Wily 2 / Wily 3 / Wily 5).** DATA_REFERENCE §stage table
  says Wily 3 lives in bank $0D. That is only half true. The engine reads a
  shared-bank stage from **two banks**:
  - **Per-stage tables come from bank = `stage_id`.** `stage_init`, `load_stage`,
    `handle_checkpoint` (GL:479), the collision path (COL:87/263/350) and
    `metatile_screen_ptr` (CAM:1118) all do `lda stage_id / sta prg_bank`.
    These tables are $AA00 (screen → layout id), $AA40 room configs, $AA60
    room pointers, $AA80/$AA81 CHR, $AA82 room data, checkpoints
    $AAF0/$AAF8/$ABC0, and the spawn list $AB00-$AEFF.
  - **Geometry comes from the mapped bank.** `metatile_chr_ptr` (CAM:1094)
    first calls `ensure_stage_bank` (PPU:707), which maps the bank through
    `ensure_stage_bank_table`. The geometry is the layout grids
    $AF00 + id*64, the metatiles $B700, the CHR planes $BB00-$BE00, and the
    collision table $BF00.
  - So Wily 3 (stage $0E) reads its tables from bank $0E and its geometry from
    bank $0D. Wily 5 (stage $10) reads its tables from bank $10 and its
    geometry from bank $0D.
  - The layout ids continue through the shared geometry:
    - bank $0D $AA00 uses ids $00-$0A (Wily 2);
    - bank $0E uses ids $0B-$17 (Wily 3);
    - bank $10 uses ids $18-$19 (Wily 5).
  - Bank $0E's own $AF00+ area is stage $16, the cutscene backdrop set
    (cliff and Wily map). Bank $10's own geometry area belongs to stage $14.
- **Bank $0E / $10 file headers.** "WILY 6 (STAGE $16)" and "STAGE $14 DATA —
  Doc Robot Gemini+Spark" are wrong or misleading:
  - stage $16 is the cutscene backdrop set used by 0B and 0C;
  - Wily 6 is stage $11 in bank $11;
  - the $A000 tables of banks $0E/$10 belong to stages $0E/$10.
- **`stage_select_page` Doc value.** Comments say $0A. The code stores
  **$09** (18:1745), and the lookup uses `$9CE1 + page`. The non-centre guard
  `cmp #$0A / bcs` is what allows $09.
- **"Doc Robot Gemini nametable prep" (09:411, `docrobot_gemini_prep`).** It
  tests `STAGE_DOC_NEEDLE` ($08), not Doc Gemini. It runs on screens $15 and
  $1A, which are the two **Giant Met** screens of Doc Needle (spawns at screens
  21 and 26). The trigger `$033F == $FC` is `ent_routine[31] == $FC`
  (`giant_met_init`, 12:2136). The subsystem fills the other nametable
  progressively and then sets `game_mode = 3` (IRQ $03 nametable swap after
  the HUD). `giant_met_mode_check` (12:2186) waits for `game_mode >= 3`. So it
  is the Giant Met's BG set-up; it has nothing to do with Gemini.
- **"Wily 2 camera Y transition" (09:380).** It tests `STAGE_WILY3` ($0E),
  screens $09/$0A. It sets `game_mode = $09` and `$5E = $2F`, and increments
  `$69` every frame. Game mode $09 is IRQ `irq_wave_set_strip` (IRQ:317):
  three 14-scanline strips at Y $30/$60/$90 that scroll by -$69, +$69 and -$69.
  - These are the **Wily 3 moving-conveyor rows**. The matching solid
    entities are $8B-$8D (routine $EC, 12:1864), on rows y $38/$68/$98
    on screens 9 and 10. They move 1 px/frame (the row at y $68 moves left,
    the other rows move right) and push the player through $36-$38.
  - ENGINE.md calls IRQ $09/$0A "Water wave (Gemini Man)". That is wrong as
    far as this survey found: the only setter of game mode $09 is this
    subsystem [?]. Gemini / Doc Gemini use game mode $02 (GL:143-150).
- **Entities $8B-$8D.** DATA_REFERENCE lists them as "Rematch teleporters".
  They are the Wily 3 conveyor platforms above. Only **$8A** (routine $EB) is
  a teleporter.
- **"wily3_spawn_x/y/type" (09:635).** These are the **Wily 4** hub pod tables.
- **`main_wily_machine_C` / `wily_machine_c_*` (12:1929-2135) and routine $F9
  "teleporter_fall_rts".** They are not a Wily Machine. They are the **post-Gamma
  debris and dialogue scene** of Wily 6 (§5.8).
- **`break_man_descend` (routine $EE, 12:1893).** It is the actor that drops in
  after the Wily Machine (§5.7). The disassembly calls it Break Man. The
  sprite identity is unconfirmed [?].
- **`bank03_wily_stage_entry` (03:386).** This label sits on a data row. The
  real target of the password screen's "Game Start" in a Wily stage is
  bank $03 **$A879** = `progression_all_complete_exit` (03:777).
- **Music $36** is named `MUSIC_DOC_ROBOT`, but its only use found is the Wily
  map (0B:608) [?].
- **`wily_map_init` entity anim $7B** is commented "Doc Robot". It is the
  map's skull/castle icon [?].

---

## 1. Stage data

### 1.1 Stage ids, banks, rooms, checkpoints

Stage id → data bank comes from `ensure_stage_bank_table` (PPU:704-729). It
affects geometry only (see §0). Room and screen counts were derived from each
bank's $AA40 (terminated by $FF for the fortress stages; the Doc stages end
at the first $00 after the boss room). Checkpoints come from $AAF8 (screen),
$AAF0 (room) and $ABC0 (fine scroll), and end at the first $FF.

**Room config byte:**

| Bits | Meaning |
|---|---|
| 7-6 | Vertical-entry code (0 = entered from the side, 1 or 2 = up or down) |
| 5 | H-scroll |
| 4-0 | Screens - 1 |

**Doc Robot stages:**

| Stage | Name | Tables / geometry bank | Screens on the route | First Doc boss (id, screen) | Second Doc boss (id, screen) | Checkpoints (screen / room) |
|---|---|---|---|---|---|---|
| $08 | Doc Needle | $08 / $08 | 0-30 (rooms 0-15) | $6D Air, scr 10 | $6C Crash, scr 30 | 11/7, 29/14 |
| $09 | Doc Gemini | $09 / $09 | 0-30 (rooms 0-13) | $68 Flash, scr 17 | $69 Bubble, scr 30 | 18/6, 29/12 |
| $0A | Doc Spark | $0A / $0A | 0-25 (rooms 0-14) | $6E Metal, scr 11 | $6A Quick, scr 25 | 16/11, 24/13 |
| $0B | Doc Shadow | $0B / $0B | 0-25 (rooms 0-13) | $6B Wood, scr 15 | $6F Heat, scr 25 | 16/9, 24/12 |

Notes on the Doc stages:
- Doc Needle also has the Giant Met ($57) on screens 21 and 26.
- In every Doc stage, the configs after the boss room are runs of 1-screen
  rooms with config $00 (junk/unused).

**Break Man and fortress stages:**

| Stage | Name | Tables / geometry bank | Rooms, screens | Boss / end screen | Checkpoints | Music |
|---|---|---|---|---|---|---|
| $03 room 13 | **Break Man** | $03 / $03 | one screen, scr 24 (`$18`) | Break Man spawned by code | none (death restarts the fight, §4.3) | $0C |
| $0C | Wily 1 | $0C / $0C | 9 rooms, scr 0-16 | Kamegoro Maker $5E + current spawner $5F, scr 16 | 8/2, 14/6 | $09 |
| $0D | Wily 2 | $0D / $0D | 5 rooms, scr 0-10 | Yellow Devil $81, scr 10 | none | $09 |
| $0E | Wily 3 | **$0E / $0D** | 9 rooms, scr 0-12 | Holograph $33, scr 12 | 7/4 | $0A |
| $0F | Wily 4 | $0F / $0F | 26 rooms, scr 0-25 | refight hub scr 8; arenas scr 10, 12, ... 24; exit pod scr 9 | 8/8 (the hub) | $0A |
| $10 | Wily 5 | **$10 / $0D** | 2 rooms, scr 0-1 | Wily Machine $82/$83 (+ parts $84-$89), scr 1 | none | $0B |
| $11 | Wily 6 | $11 / $11 | 3 rooms, scr 0-2 | Gamma $79-$80, scr 2 | none | $0B |
| $16 | cutscene backdrop | $16 / $0E | layout ids used directly by 0B/0C | — | — | — |

- Every stage starts at room 0, screen 0 (`stage_init`, GL:42), except Break
  Man (`wily_gate_init`, 18:2402) and the Wily 4 arenas (`player_warp_init`,
  PW:113).
- The music column comes from `frame_loop_stage_music_table` (GL:81). The Doc
  stages reuse their Robot Master's track.
- BG CHR pages: each bank's $AA80/$AA81.
  - The Doc stages use the same pages as their RM stage: Needle, Gemini,
    Spark and Shadow.
  - Their layout grids and metatiles are their own. A byte compare against the
    RM bank's $AF00-$B6FF grids matches almost nothing, so the Doc stages are
    rebuilt maps, not copies.

### 1.2 How each endgame stage is reached

- **Doc stages.** Stage select page $09: the four corners only.
  - Grid lookup `$9CE1 + $09 + cell` (bank $18): TL → $0A, TR → $08,
    BL → $09, BR → $0B.
  - The cells already marked in `bosses_beaten` are locked. The first Doc
    entry sets `$61 = $3A` (18:1741), which locks Hard, Top, Snake and Magnet.
  - Mask per cell: `$9DED` (bank $18).
- **Break Man.** Centre cell when `$60 == $12` (18:1174) → `wily_gate_entry`
  ($9ABC). The `wily_gate_init` set-up (18:2402):
  - stage_id = $03, so the Hard Man bank;
  - room `$2B = $0D`, camera and player screen $18, `$29 = $17`, `$2A = $20`;
    player x $30;
  - CHR $50, $52, $1D, $1E; palette `$9E2A`;
  - entity slot $1F, routine $53 (`main_proto_man`, 1C:~4104): flags $94,
    hitbox $C2, x $C0 on screen $18, facing left;
  - music $0C, then `game_entry_set_hp_scroll` (READY).

  Screen 24 is the Hard bank's room 13. That room is a one-screen
  vertical-entry room directly after Hard Man's boss room (room 12, screen 23).
  The converter's `mm3_rooms()` trims exactly this room today (§6.2).
- **Wily 1-6.** Only through the Wily map (§5.4). It sets
  `stage_id = $0C + $75` and returns into `stage_init` with
  `prg_bank = stage_id`.

### 1.3 Engine code keyed on the stage id (endgame only)

| Site | Condition | Effect |
|---|---|---|
| GL:143-150 | stage $02 or $09 | `game_mode = 2`, `$5E = $9F` (the Gemini split; also Doc Gemini) |
| COL:386-394, COL:431-433 | stage $02 or $09 | Breakable blocks ($70 collision) are live; in other stages $70 is plain |
| CAM:1046-1048 | stage $02 or $09 | Gemini-specific camera/metatile handling [?] |
| 09:411 | stage $08, scr $15/$1A | Giant Met nametable fill → `game_mode 3` (§0) |
| 09:449 | stage $0C, scr $0D | Falling-debris spawner (zone 4: anim $2C, hitbox $17, a group every 60 frames, 7-cycle loop) |
| 09:380 | stage $0E, scr $09/$0A | Conveyor-row IRQ (game mode $09) |
| 09:577 | stage $0F, scr $08 | Spawns up to 8 hub pods into slots 24-31, skipping bits set in `$6E` |
| PS:1196+ (`player_victory`) | stage ≥ $10 | SP0 colour-0 flash during the victory jingle |
| PS:1196+ | stage $11 | Skip slot $10 in the "explosions done" wait; music $37 instead of $38 |
| PS:1196+ | stage $08-$0B and `camera_screen < $18` | First Doc Robot: no jingle, play continues (§4.2) |
| PS:1447 (`teleport_start_phase_check`) | stage ≥ $10 | Player state = stage + 4 → $14 (W5 auto-walk) / $15 (W6 auto-walk) |
| PS:1505 (`player_teleport`) | stage < $0C | `bosses_beaten |= mask[stage]`, `inc $59` |
| PS:1505 | stage ≥ $0C | `wily_stage_clear` (PS:1590): `$74 = $FF`, `inc $75`, HP full |
| GL:383 (`death_handler`) | `$60 == $12` | Restart the Break Man fight via bank $18 $9006 |
| 1C:~4128 (`proto_man_defeated_start`) | routine $53 | When off-screen → player state $13 (`player_teleport_beam`, PW:307) |

Doc bits OR'ed into `bosses_beaten` by `player_teleport`:

| Stage | Bit |
|---|---|
| $08 | $01 |
| $09 | $04 |
| $0A | $40 |
| $0B | $80 |

---

## 2. Set pieces and special objects per stage

Spawn lists: `$AB00/$AC00/$AD00/$AE00` of the stage's **table** bank
(screen / x / y / global id; sorted; $FF-terminated). Read them from the ROM.
Only the endgame-specific entries are listed here.

### 2.1 Doc stages ($08-$0B)

- **Two Doc Robots per stage** (ids $68-$6F, routines $90-$97 →
  `main_doc_robot_intro`, bank $1C/$1D).
  - All Doc rooms use chr_param $0F. The intro swaps R5 and SP3 per Robot
    Master (DATA_REFERENCE §7).
  - The first Doc robot sits mid-stage (screen < $18). Beating it does **not**
    end the stage (PS:1447 "normal exit", stage music resumes).
  - The second Doc robot (screen ≥ $18) ends the stage like an RM. There is no
    weapon award: `victory_weapon_id_table` covers RM stages.
    Rush items: only Needle and Shadow award them [?].
- **Doc Needle Giant Met** ($57, routine $FC, 12:2136), screens 21 and 26.
  - BG-assisted: see the "Doc Robot Gemini nametable prep" item in §0.
  - It drops Met children ($FC phases) and loads its own BG palette on death.
- **Doc Gemini:**
  - Gemini breakable blocks are active (COL:393). Block state lives in a
    64-entry array indexed `($13 & 1) << 5 | ($28 >> 1)`.
  - Gemini split mode 2 (GL:143).
- Proto Man walls (`proto_man_wall_override`, COL:455) and the Big Snakey and
  Tama mid-bosses are RM-stage only. `proto_wall_stage_offsets` and
  `item_stage_offsets` have 8 entries, so stages ≥ 8 read past them.
  They do no harm because `$68` is never set there [?].

### 2.2 Break Man (stage $03, screen 24)

- Single screen with the Hard bank's room-13 palette and CHR (overridden by
  `wily_gate_init`).
- Break Man's `cutscene_init` (1C:4411):
  - The player is frozen (state $0F).
  - Whistle music $11 plays for $B4 = 180 frames.
  - Then the player is released, routine $53 selects music $0C, and the fight
    starts.
- On defeat (1C:4312):
  - Hitbox off. He waits to land, then plays anim $99 (teleport beam).
  - He rises with acceleration `+gravity` per frame (cap 12 px/f).
  - Off-screen: status cleared and player state $13.

### 2.3 Wily 1 ($0C)

- Water tiles ($80) are in use.
- Screen 13: the falling-debris spawner (09:449, zone 4).
- Screen 16: Kamegoro Maker $5E and the current spawner $5F (routines
  $F0-$F4, 12:2343+).

### 2.4 Wily 2 ($0D)

- Screen 10: Yellow Devil $81 (routine $E0). It is BG-drawn: the pieces write
  the nametable (`yellow_devil_piece_right_nt` etc., 12:~509).

### 2.5 Wily 3 ($0E)

- Screens 9-10: conveyor rows (§0). There are 16 entities $8B-$8D, all
  routine $EC. The BG rows are scrolled by IRQ mode $09 in step with them
  (`$69` ticks every frame, so the speed is 1 px/f).
- Screen 12: Holograph $33 (routine $F5).
- Checkpoint at screen 7.

### 2.6 Wily 4 ($0F): the teleporter hub

Route (from the room configs and spawn list):

1. Screens 0-5: one-screen vertical rooms.
2. Screen 6: teleporter $8A, spawn index $0F → `warp_dest` 0.
3. `warp_dest` 0 → screen 7. It also **clears `$6E`** (PW:141).
4. Screen 7: inert pad. Spawn index $10 → dest 1 is rejected by
   `teleporter_collision` (12:1842).
5. Screen 8: the hub. The checkpoint is here.

**Hub pods** (09:577, `wily4_teleporter_spawn`):
- Routine $EB, anim $67, slots 24-31, hitbox $0B.
- Positions and subtypes come from the table pair at 09:635 (mislabelled
  `wily3_spawn_*`). Subtypes are $12-$19.
- `teleporter_collision` computes `warp_dest = subtype - $0F`, because its
  SBC runs with carry clear. That gives 3-10.
- Skipped while slot 31 is active or the player state is $11.

**Warp** (state $11, `player_warp_init`, PW:113). Tables in the fixed bank,
indexed by `warp_dest`:

| Table | Address | Contents |
|---|---|---|
| `warp_screen_table` | PW:223 / $DE5E | screen |
| | $DE72 | x |
| | $DE86 | y |
| | $DE9A | `$9E/$9F` boss param |
| | $DEAE | chr_param |

What each destination does:
- dest 3-10 → arena screens 10, 12, ..., 24, in the order Needle, Magnet,
  Gemini, Hard, Top, Snake, Spark, Shadow. The RM spawns $47-$4E sit in the
  stage list on those screens.
- dest $0C-$13 → screen 8 (back in the hub), with the arrival x/y taken from
  the same tables.
- dest 2 → screen value $FF → `$74 = $FF`, `inc $75`, HP full (stage clear).

Arena set-up:
- fade; clear entities; set camera, room and `$29` to the screen;
  `$2A = $20`;
- chr_param through bank $01 $A000;
- render 33 columns, one per frame;
- music $0A only when the screen is 8 (the return to the hub);
- teleport-in anim $13 → state $12 → normal play.

**After a refight**, `spawn_weapon_orb` (PW:565) runs:
- slot $0E: routine $EB, anim $67, at the boss's x/y;
- `ent_spawn_id = warp_dest + $18`, so touching it gives `warp_dest` =
  arena + $09 = $0C-$13 (return);
- sets the beaten bit `$6E |= warp_defeat_mask_base[dest]`.

**Final pod:**
- Spawn index $11 at screen 9 (x $30, y $50) → dest 2 → stage clear.
- How the player gets from the hub to screen 9 once `$6E == $FF` was not
  traced [?]. Room 8 has its h-scroll bit set and room 9 is an h-scroll room.
- The stage list's eight id-$53 entries at screen 9 (indices $12-$19) are
  index placeholders that match the pod subtypes [?].

**Progress:**
- `$6E` lives in RAM only. It is not in the password.
- It is cleared on every entry through dest 0.
- Death in an arena: `$6F` is at least 10, so the checkpoint is the hub
  (screen 8). `$6E` survives.

### 2.7 Wily 5 ($10)

- Screen 1: Wily Machine A/B ($82/$83, routines $E3/$E5) plus parts $84-$89.
  They are BG-assisted (`wily_machine_b_nt_loop`).
- Victory flashes SP0 (PS:1196+), then player state $14 (§5.7).

### 2.8 Wily 6 ($11)

- Screen 2: Gamma ($79-$7D) and the arena hazards $7E-$80.
- Gamma is BG-drawn with scroll writes (`gamma_f_set_scroll`, 12:1715).
- Victory music $37 and the camera reset. Then player state $15 → the debris
  scene (§5.8) → state $0D → `wily_stage_clear` → `$75 = 6` → ending.

---

## 4. Flow: deaths, game over, passwords, ending

### 4.1 Progress variables

| RAM | Meaning |
|---|---|
| `$60` `stage_select_page` | 0 = RM tier; $09 = Doc tier; $12 = all Docs beaten, Break Man pending; $FF = Break Man beaten (fortress) |
| `$61` `bosses_beaten` | RM bits, then reused for Doc progress (seeded with $3A) |
| `$74` | stage-clear request: $80 = Gamma cutscene path; $FF = fortress stage clear |
| `$75` | fortress progress 0-6 |
| `$6E` | Wily 4 refight bitmask |
| `$6F` | farthest screen (checkpoint scan) |
| `$59` | boss beaten → bank $18 $9000 |
| `$3C` | death |
| `lives` $AE | BCD |
| `etanks` $AF | E-tanks |
| `$A2-$AD` | ammo (bit 7 = owned) |

### 4.2 After each boss

- **RM or second Doc robot:**
  - `player_teleport` (PS:1505) sets the beaten bit and `inc $59`.
  - Main loop → bank $18 $9000 `robot_master_intro` ($9410). It refills the
    owned weapons. Stage < 8 → RM weapon screen; else `stage_load_dispatch`
    (18:1630).
  - `stage_load_dispatch` → `doc_robot_select_setup` (18:1648) when
    `bosses_beaten == $FF`:
    - **First time** (`$60 == 0`, after the 8th RM): 240-frame wait,
      `$61 = $3A`, `$60 = $09`, BG CHR R1 = $74, palette `$9D36`, Doc
      portraits.
    - **Returning** (`$60 != 0`, after the 4th Doc): `$60 = $12`, centre
      portrait, Wily face sprites.
- **First Doc robot:** victory without a jingle (screen < $18). The player
  keeps going in the same stage.
- **Break Man:** state $13 `player_teleport_beam` (PW:307). It sets
  `$74 = $80`, `$60 = $FF` and all 12 ammo full. Stage clear handler
  (GL:438) → bank $0B $8000: the Gamma cutscene, then the Wily map, then
  Wily 1.
- **Wily 1-4 bosses** (and the Wily 4 final pod): `$74 = $FF`, `inc $75`,
  HP full; **ammo is not refilled**. Handler → bank $0B $8003 (Wily map) →
  next stage.
- **Wily 5 / Wily 6:** auto-walk scenes (§5.7, §5.8), then the same clear.
  After Wily 6, `$75 == 6` → `game_mode = $11` → bank $0C $8000 ending
  (GL:466-477).

### 4.3 Death

`death_handler` (GL:383) decrements lives in BCD. On underflow it goes to
`game_over`; otherwise:

- **`$60 == $12`** (only during Break Man): bank $18 $9006 `wily_gate_setup`
  restarts the Break Man fight from the top.
- **Otherwise:** `handle_checkpoint` (GL:479) scans `$6F` against `$AAF8`,
  using the table bank = `stage_id`.
  - A match restores screen `$AAF8`, fine scroll `$ABC0` and room `$AAF0`.
  - No match → `stage_init` (screen 0).
  - Weapon energy is kept. HP is set full by `game_entry_set_hp_scroll`.
- Wily 2, Wily 5 and Wily 6 have no checkpoints, so a death restarts the stage.

### 4.4 Game over and continue

`game_over` (GL:417) → banks $18/$13 → `password_screen_init` (18:2042;
`password_screen_entry` $985D):

1. Fade, then music $0E.
2. Draw the password screen with the current password, CHR $7C/$76/$36/$34,
   IRQ mode $07.
3. Wait 120 frames, then show the "Game Start / Stage Select" cursor.
4. Up/Down moves the cursor; Start chooses. No timeout.
5. On Start, every owned weapon slot (bit 7 set) is filled to $1C.

The two choices:
- **Stage Select** (cursor y $C7) → `password_set_lives`: lives = 2. If
  `$60 == $12`, go to `wily_gate_entry` (Break Man again). Otherwise return
  to stage select.
- **Game Start** (cursor y $B7):
  - stage < $0C → re-enter stage select through the same lives code.
  - stage ≥ $0C → bank $03 **$A879** (03:777): `$74 = $80`, **`$75 = 0`**,
    clear `$0150-$016F`, then `stage_clear_handler`.
  - So a game over anywhere in the fortress restarts at the **Gamma cutscene,
    then the map, then Wily 1**. All fortress progress and `$6E` are lost.
  - Lives on this path: no reset was seen [?]. Check against the real game.
- With `$60 == $FF` the stage-select path has no selectable cell: the
  non-centre cells need page < $0A and the centre needs $12. Whether
  "Stage Select" after a fortress game over is a dead end was not
  traced [?].

### 4.5 Passwords

- Decode: `stage_select_progression` (03:645). Cell map at 03:945.
- Tiers: 0, $09, $12, $FF (Break Man cell). E-tanks are stored. Weapon energy
  is restored full by `restore_weapon_energy`. Lives = 2 (03:826).
- **No Wily progress is stored.** A Break-Man-beaten password goes through
  `progression_all_complete_exit` (03:777): `$74 = $80`, `$75 = 0`, then the
  Gamma cutscene, the map and Wily 1.
- A `$12` password → `wily_gate_entry` (Break Man).

### 4.6 Ending

Bank $0C $8000 runs through to the end of the credits. The scenes are listed
in §5.9. It ends at `final_transition_init` (0C:814) and returns to
`game_entry_stage_reinit`, which leads to the title [?].

---

## 5. Cutscenes, in play order

Text strings live in bank $0E. The streamer entries are $A000 (clear rows),
$A003 (next character) and $A006 (start string X); `call_text_stream_*` at
fixed $FD8C/$FDA6 are used from bank $12. The pointer table is at $A0A5.

| String | Used in |
|---|---|
| 8, 9 | Gamma cutscene |
| 10 | post-Gamma |
| 11-13 | ending |
| 0-7 | credits roll call |

Cutscenes never read the joypad unless stated.

### 5.1 Stage select → Doc tier (18:1648)

- Fade out. Rebuild the select screen in IRQ mode $07, scanline $58.
- First time: wait **240 frames**. Then:
  - CHR R1 = $74; palette `$9D36` is written to both buffers;
  - portrait frames from index 1, then the Doc faces;
  - `$61 = $3A`, `$60 = $09`.
- Music: the stage-select theme continues [?].
- **Standalone?** It is a variant of MM6's own stage select. Re-implement it
  in C as a crossover select page, the way the MM2 Wily map was done.

### 5.2 Stage select → Break Man gate

- When the 4th Doc is beaten: `$60 = $12`, the centre portrait, and the Wily
  face OAM (`$9DF6`, palette `$9E1A`; `load_wily_center_face` $9A87).
- Picking the centre → `wily_gate_entry` → arena (§2.2). There is no extra
  cinematic; the stage just loads.

### 5.3 Break Man fight bookends

- **Before:** READY (60 frames), then the whistle: music $11, player frozen,
  **180 frames** (1C:4420). Then music $0C.
- **After:** Break Man teleports up and away (anim $99, accelerating). Then
  player state $13 makes Mega Man beam out (`player_teleport_beam`, PW:307),
  sets `$74 = $80`, `$60 = $FF`, refills all ammo, and the Gamma cutscene runs.

### 5.4 The Gamma cutscene, bank $0B $8000 (`cutscene_phase1_init`, 0B:75)

Three phases, then it falls straight into the Wily map.

**Phase 1: cliff at sunset**
- Backdrop: stage $16 layout $02 (geometry bank $0E).
- CHR $78, $7A, $00, $01, $1B, $3B. Music: silence ($F0).
- Mega Man (anim $13 beam) drops from y 0 to $A4, lands (anim $04), walks left
  at 1.5 px/f to x < $98, then stands (anim $01).
- Dr. Light (anim $60) stands at (x $58, y $A4).
- Sunset: palette bytes 5-7 step every 4 frames, 6 steps.
- Text: string 8, then string 9. One character every 4 frames; a **$B5-frame**
  pause after each string; the rows are cleared between them.

**Phase 2: night sky** (`cutscene_phase2_init`, 0B:282)
- Backdrop: bank $13 layout $08. CHR from `cutscene_phase2_chr_bank_table`
  (0B:923); palette from `cutscene_phase2_palette_table` (0B:910).
- Mega Man on Rush Jet (anim $5F) starts at (x $80, y $E8). He rises 1 px/f
  and weaves sideways (4 phases × $10 frames).
- Palette flash every 16 frames, star twinkle every 8, wind SFX $28 every 16.
- Ends when `ent_y_scr != 0`, about $E8 frames.

**Phase 3: Proto Man meets Mega Man in the air** (`cutscene_phase3_init`, 0B:398)
- Black BG. Mega Man rises from $E8 to $60 at 1 px/f, then anim $5D.
- Proto Man is entity 1 (anim $5C), driven by a timer:
  - approach until the timer reaches $21;
  - rise while it runs $21 → $11;
  - whistle delay $B4, with Mega Man in anim $5E at y $78.
- Proto Man descends until his timer runs out and is removed.
- Mega Man flies off: **$F0 frames** of upward acceleration (+$10 sub/frame,
  cap 4), then left at 4 px/f until x wraps. 10 star sprites.
- Music: none found in phase 3 [?]. Music $11 may play at the whistle; check.

**Standalone?** Yes. It uses only stage-$16 / bank-$13 BG layouts, a
handful of sprite anims and two strings. Re-implement it in C (like MM2's
`mm6_scene2.c`), reading the layouts, CHR pages and text from the ROM at run
time.

### 5.5 The Wily map, bank $0B $8003 (`wily_map_init`, 0B:605)

Runs after the Gamma cutscene (`$75 = 0`) and after every fortress clear
(`$75` = 1-5).

1. Fade. Music $36.
2. Backdrop: stage $16 layout $00 (geometry bank $0E). Palette
   `wily_map_palette_table`; CHR $70, $72, $09, $39, $36, $35.
3. 40 bytes of scenery OAM. Entity 0 (anim $7B, the icon [?]) at (x $60,
   y $24).
4. **48-frame** flash of SP0 colour 0 ($20/$0F, toggled every 8 frames).
5. `wm_draw_markers` (0B:762) draws markers 0-5 except `$75`. Hold
   **60 frames**.
6. `wm_reveal_marker` (0B:804) draws the `$75` marker sprite by sprite, with
   SFX $1C every 4 frames.
7. If `$75 == 5`, a second $7B entity appears at (x $60, y $4C).
8. Hold **60 frames**.
9. `stage_id = $0C + $75` → `stage_init`.

- The marker blinks (tile $02/$03 every 8 frames) only while `$75 < 4`.
- Data: `wily_map_marker_data_off_table`, `wily_map_marker_count_table`,
  `wily_map_reveal_oam_base`, `wily_map_marker_oam_off_table`.
- Never waits for input.
- **Standalone?** Yes. In C, inside MM6's castle-map screen, the same way as
  MM2's.

### 5.6 Wily 1-4 stage ends

There is no cutscene: victory jingle $38 (255 frames), then teleport ($0D).
The stage-clear handler then runs the Wily map (§5.5).

### 5.7 After the Wily Machine (Wily 5): player state $14 (`player_auto_walk`, PW:366)

1. Mega Man walks to x $50.
2. Slot $1F spawns: anim $6D, routine $EE `break_man_descend`, x $C0, y 0.
   It falls 4 px/f to y $A8 and switches to anim $6C on landing.
3. Mega Man faces right and waits **120 frames**.
4. He walks right to x $A0. Slot $1F switches to anim $6E (teleport-out).
5. Wait **60 frames**. Mega Man jumps (velocity $04.E5) and drifts left at
   1 px/f.
6. When he lands: wait **120 frames**, then teleport → `wily_stage_clear` →
   the map with `$75 = 5`.

- The actor's identity is unconfirmed [?] (the disassembly calls it Break
  Man).
- Music: the victory jingle from `player_victory` (with the W5 palette flash)
  carries through.
- **Standalone?** No. It is an in-stage script. Port it as a crossover
  player-state script in the Wily 5 arena.

### 5.8 After Gamma (Wily 6): player state $15 (`player_auto_walk_2`, PW:494) and the debris scene (12:1929-2135)

1. Mega Man walks to x $68 and stands.
2. Every **$C0 frames** a debris entity spawns: anim $7C, routine $F9, at
   x $E0, $30, $B0, then $68. It falls to y $B0. By its index:
   - 0-1: despawn;
   - 2: clears slot $10 (the Gamma remains [?]);
   - 3 (lands on Mega Man's x): freezes the player (flags bit 2) and starts
     the rest of the scene.
3. After **60 frames**: anim $79, and 4 block fragments (child $78, routine
   $FA) scatter.
4. After `ent_var1` wraps (≈256 frames), a falling object spawns: child $7D,
   routine $FB, own SP palette. It lands at y $94 and switches to anim $7A.
5. After **60 frames**: `game_mode = $11`, `$5E = $D0`. String **10**
   ("WHERE'S DR. WILEY?... OH NO, TOO LATE.") streams through `$B8`.
6. Then anim $7B and a launch (y velocity $04.A3).
7. When it falls past y $B4: the player is unfrozen and teleports ($0D) →
   `wily_stage_clear` → `$75 = 6` → ending.

- Music: $37 (Wily victory).
- **Standalone?** No. It is in-stage with sprites and a text window on IRQ
  mode $11. Port it as a scripted sequence in the Wily 6 arena, or fold it
  into a C ending scene.

### 5.9 Ending, bank $0C $8000

| Step | Label (line) | What happens |
|---|---|---|
| 1 | $8000 | Wait **180 frames**; fade; silence ($F0); blank nametable; palette `ending_scene_palette_table`; CHR `ending_scene_chr_bank_table` with R0 = $66; "EPILOGUE" card (bank $0D PPU buffer $12); **240 frames** |
| 2 | $8084 (0C:~150-310) | Cliff scene: stage $16 BG, Mega Man (anim $01) at x $98, Dr. Light (anim $60) at x $58; strings 11, 12, 13 at 1 character per 4 frames with a **180-frame** pause after each; **music $12 starts with string 12**; then Mega Man walks right 1 px/f to x $D0 and beams up (accelerating +$3F sub/frame) |
| 3 | $81E1 `results_screen_init` (0C:322) | "Number list of robots made by Dr. Light": scrolling list, sections timed by `ent_timer`; **$A1-frame** section delays |
| 4 | $836D `mega_man_pose_wait` (0C:523) | Hold the pose **120 frames**, then a split-wipe |
| 5 | $839F `credits_nametable_setup` (0C:554) | Vertical scroll reveal |
| 6 | `credits_flyby_init` (0C:590) | Mega Man on Rush (anim $65) fly-by with two actors (anims $66/$63) |
| 7 | `continue_screen_init` (0C:662) | Hold **240 frames**; **music $0F**; staff screen; hold **180 frames** |
| 8 | $850F `weapon_showcase_loop` (0C:754) | 8 RM portraits with roll-call strings 0-7, 4 frames per character, **180-frame** pause each |
| 9 | $8589 `final_transition_init` (0C:814) | Dimmed palette; continue-screen CHR; exit |

- No input is read anywhere in the ending [?]. The final screen may wait for
  Start; check `final_transition_init`.
- **Standalone?** Yes. In C, like `mm6_ending2.c`. The robot list and staff
  text are in banks $0D/$0E. The portraits use bank $15 boss anims with the
  RM chr_params.

---

## 6. Porting notes (what the converter in `src/mm6_crossover.c` does not handle today)

### 6.1 Split-bank stages (Wily 3, Wily 5)

- `mm3_at(bank, addr)` with a single `bank = s` is wrong for stages $0E and
  $10.
- `mm3_sub()` / `mm3_cell_type()` must read $AA00 from bank `s`, but
  $AF00/$B700/$BF00 and the CHR planes from `ensure_stage_bank_table[s]`
  (bank $0D).
- Room configs, room data, palettes, checkpoints and spawns stay in bank `s`.
- Wily 1 is bank $0C, which also holds the ending code at $8000. The $A000
  half is plain stage data.

### 6.2 `mm3_rooms()` rules break on the endgame stages

Today it stops at the first $00, then trims trailing vertical-entry rooms
(`while (n > 3 && (cfg[n-1] & 0xC0)) --n`). Problems:

- **Fortress configs end in $FF, not $00.** The $FF would be read as a
  32-screen room, and the walk would run on into whatever follows.
- **The trim removes real rooms:**
  - the boss rooms of Wily 1 and Wily 5 (vertical-entry, one screen);
  - most of Wily 4 (alternating vertical and horizontal one-screen rooms);
  - the Break Man arena (Hard room 13).
- **Break Man needs a stage starting at room 13 / screen 24 of bank $03.** It
  is a one-screen stage with no route. A new start-room parameter is needed,
  like `mm2_rooms()`'s `r0` for MM2 Wily.
- **Doc stages fit:** 31 or 26 screens, last screen ≤ 30, under the 32-page
  limit. Doc Needle and Doc Gemini end at screen 30, which is close to the
  limit.

### 6.3 Doc Gemini mechanics keyed on `s == 2`

- `mm3_switch_kind` handles Gemini breakable blocks for `s == 2` only. Doc
  Gemini ($09) needs them too (COL:393). Their collision nibble 7 is mapped to
  wall today.
- The Gemini split (game mode 2, `$5E = $9F`) also applies to $09.
- The Doc stages use their RM's CHR pages but **their own** metatiles. The
  per-stage switch tables (Proto walls for 1/3/7, Big Snakey, Tama) must not
  be copied onto them.

### 6.4 IRQ effects and BG-drawn objects

| Effect | Where | Notes |
|---|---|---|
| Conveyor rows, IRQ mode $09/$0A | Wily 3 screens 9-10 | Three 14-scanline strips at a fixed Y. Needs a strip scroll in MM6 (MM6 has its own scanline IRQ) plus the push entities $8B-$8D |
| Giant Met nametable swap, game mode 3 | Doc Needle screens 21 and 26 | — |
| Yellow Devil, Wily Machine, Gamma | Wily 2, 5, 6 | BG-drawn bosses; see the boss document. Same class of problem as MM2's Dragon / Guts-Dozer / Wily Machine (`mm6_layer4.c`) |
| Text windows, IRQ mode $11 | post-Gamma | The cutscenes use $0D-$11 |

### 6.5 Wily 4 hub (refights)

New machinery, comparable to the MM2 Wily 5 hub:
- pod spawns, skipping bits in `$6E`;
- warp to arena screens (non-contiguous screen jumps; each arena is a
  one-screen room with its own chr_param);
- the return orb in slot $0E;
- the final pod at screen 9.

Watch these:
- `$6E` is cleared on the dest-0 entry.
- Death in an arena returns to the hub checkpoint.
- MM3's refight arenas are the **Wily 4 rooms**, not the RM boss rooms. The
  RM boss AI is reused through `$9E/$9F` and chr_param.

### 6.6 Flow differences from MM2's castle

- **Game over or a password inside the fortress restarts at the Gamma
  cutscene and Wily 1** (`$75 = 0`). MM2 continues at the current Wily stage.
  Decide whether to keep this; the HANDOFF save format can store `$75`.
- **Break Man is a separate pre-fortress stage.** Its death rule differs: no
  checkpoint, the fight restarts, and the gate is keyed on `$60 == $12`.
- **The first Doc robot does not end the stage.** The MM6 boss-victory hook
  must special-case "Doc stage and screen < 24 → continue". That is a new
  path in `mm6_bosses.c`, where today every boss exits.
- **Ammo is refilled only after RM/Doc stages, at Break Man, and on
  continue.** It is not refilled between Wily stages; HP is.
- **Doc stage select:** the four corners only. Already-beaten RM cells stay
  locked by `$61 = $3A`, and Doc beaten bits reuse the RM masks.

### 6.7 Numbering and budget

- Crossover k numbering ends at 43 (`MM6X_STAGES` 44; MM2 Wily = 38-43).
- MM3's endgame needs 11 more stages: 4 Doc, Break Man and Wily 1-6, which
  gives k 44-54. Check every `k < 44` / `k >= 32` range test
  (`mm6x_game_of`, `mm6x_alias_set`, `mm6x_mm2_stage`) and the
  per-stage arrays sized `MM6X_STAGES` (`s_tsa_copy` is 8 KB per stage).
- The Wily 3 / Wily 5 converter must accept the (table bank, geometry bank)
  pair. Stage $16 (cutscene backdrops) is not a play stage.

### 6.8 Cutscene re-implementation list

All of these need C versions in the style of `mm6_scene2.c` /
`mm6_ending2.c`, with assets read from the ROM at run time:

| Cutscene | Section | Kind |
|---|---|---|
| Doc stage-select switch | §5.1 | select-screen variant |
| Gamma cutscene | §5.4 | 3 phases, text |
| Wily map | §5.5 | castle-map screen |
| Wily 5 auto-walk | §5.7 | in-stage script |
| Post-Gamma debris and text | §5.8 | in-stage script |
| Ending | §5.9 | — |

The text needs MM3's font shift: strings 8-13 use $0B-$24 = A-Z (0E:240).
