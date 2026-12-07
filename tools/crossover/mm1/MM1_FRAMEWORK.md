# MM1 in the MM6 crossover: framework audit (worker F)

Read-only audit of `MegaMan6NESRecomp` (branch `crossover/mm2-mm4`, the working tree as of
2026-12-06). It lists every place in the mod that assumes 32 crossover stages, 42 weapons,
four source games or 32-bit masks, and what must change to host **Mega Man 1 stages 32-37**
and **weapons 43-49**. All `file:line` references are to `src/` unless a path is given.
Nothing here was built or run. Each claim comes from reading the code, except where it is
marked *verify*.

## 0. Numbering this document assumes

MM1 stage order (MM1 `current_stage` `$31`, mm1-plasticsmoke `DATA_REFERENCE.md` section 6;
stage data bank = stage): **0 Cut, 1 Ice, 2 Bomb, 3 Fire, 4 Elec, 5 Guts**. Crossover stage
`k = 32 + MM1 stage`. Names for `k_names` / `--mm2-stage`: `cut ice bomb fire elec guts`.
None of them clashes with an existing name.

Weapon numbers 43-48 follow the MM1 codes already recorded in `mm6_weak.c:19`
(1 Cutter, 2 Arm, 3 Ice, 4 Bomb, 5 Fire, 6 Thunder), plus 42. Weapon 49 is the Magnet Beam.
MM1's own weapon id (`$5F`, DATA_REFERENCE section 6) uses a different order:

| mod weapon | name (8-char menu) | MM1 `$5F` id | MM1 energy | given by | crossover k |
|---|---|---|---|---|---|
| 43 | Rolling Cutter | 1 | `$6B` | Cut Man | 32 |
| 44 | Super (Guts) Arm | 6 | `$70` | Guts Man | 37 |
| 45 | Ice Slasher | 2 | `$6C` | Ice Man | 33 |
| 46 | Hyper Bomb | 3 | `$6D` | Bomb Man | 34 |
| 47 | Fire Storm | 4 | `$6E` | Fire Man | 35 |
| 48 | Thunder Beam | 5 | `$6F` | Elec Man | 36 |
| 49 | Magnet Beam | 7 | `$71` | pickup in Elec Man's stage | - |

So boss k gives `k_mm1_weapon[k-32] = {43, 45, 46, 47, 48, 44}`. It is not linear, which
differs from MM2-MM5. MM1 weapon id `$5F` maps to mod weapon `{-, 43, 45, 46, 47, 48, 44, 49}[id]`.
R4 should key `mm1_weapons.json` by the mod number 43-49 and give the MM1 id beside it.

ROM: `Mega Man (USA).nes` = 131088 bytes. Its header is `NES\x1a`, 8 x 16 KB PRG, 0 CHR (CHR-RAM),
flags6 `$21` (mapper 2 UNROM, vertical mirroring). The full-file CRC32 is `5DED683E` and its SHA-1
matches the plasticsmoke README. File FNV-1a = `0x4EF1E095`, which is what `mm6_select_data.h`
already uses. **PRG-only FNV-1a = `0xA4E4DC08`**: the crossover's loader should validate with it,
as `mm6_crossover.c:62-75` does for MM2.

## 1. The systemic hazard: open-ended "else MM5" ladders

Almost every per-game branch in the mod is written as `k < 8 ? MM2 : k < 16 ? MM3 : k < 24 ? MM4 : MM5`
or `if (k >= 24) {MM5} else if (k >= 16) ...`. **Stage 32 falls into the MM5 branch in all of
them.** If `MM6X_STAGES` is raised before every one of these is guarded, MM1 stages run MM5
code. Some of these index past arrays (`k_tick5[stage-24]` with index 8 is out of bounds) or
write into other games' banks (`tsa_bank`, `M4_BLOCK`, the CHR redirect source). The first
step of the work (section 10, step 1) is to give every ladder an explicit MM1 arm (or `k < 32`
on the MM5 arm). Here is the full list. Each item is detailed in its file's section:

| file:line | expression | what goes wrong for k = 32-37 |
|---|---|---|
| mm6_crossover.c:53 | `have_game`: `k<24 ? mm4 : mm5` | asks for the MM5 ROM |
| mm6_crossover.c:111-112 | `mm6_crossover_frame`: `s_current >= 24` | runs `mm6x5_frame` + `mm4_beam` |
| mm6_crossover.c:256-257 | `cell_type` | reads MM5 cells |
| mm6_crossover.c:603-608 | `convert_stage`: `lay = stage>=16`, `mm5 = stage>=24` | converts as MM5 stage 8+ |
| mm6_crossover.c:708, 713, 814 | switch kinds, `flood`, door top | MM5 / MM4 rules |
| mm6_crossover.c:876-877 | `tsa_bank`: `MM6X_MM5_TSA_FIRST + 2(k-24)` | k=32 gives bank 461 (MM5 stage CHR): **overwrites** |
| mm6_crossover.c:879 | `tsa_alias`: `0xB0 + 2((k-16)&7)` | aliases MM4 stage 0's pair |
| mm6_crossover.c:895 | `mm4_beam`: `k>=24 ? mm6x5_beam_y` | MM5 call with stage 8 |
| mm6_crossover.c:925 | `M4_BLOCK(k)`: `MM5_LISTS + 0x400(k-24)` | k=32 gives bank 466 (MM5 enemies): **overwrites** |
| mm6_crossover.c:936-938 | CHR redirect src: `MM5_STCHR + 0x1000(k-24)` | k=32 gives bank 465 (MM5 lists) |
| mm6_crossover.c:960 | `tsa_game_aliases(k>=24 ? 5 : 4)` | switches to MM5 |
| mm6_crossover.c:1089-1100, 1196 | stage CHR copy / CHR set `0xF0+(k-24)` | MM5 bank, set `$F8+` |
| mm6_crossover.c:1106 | `if (k < 32)` boss palette | **skips** MM1 (stays stock) |
| mm6_crossover.c:1118-1149 | `k >= 16` config / list paths | MM4 block macro (above) |
| mm6_crossover.c:1203 | weapon-get name `k - 24 + MM6_WEAPONS_MM5_FIRST` | names weapon 41+ |
| mm6_crossover.c:1207 | slot bytes `if (k >= 24)` | MM5 beam / intro / boss |
| mm6_crossover4.c:598 | `mm6_crossover_current() >= 24` | calls `mm6x5_sprites()` on MM1 stages |
| mm6_gravity5.c:92, 100 | `mm6_crossover_current() < 24` (return) | MM5 Gravity hooks run on MM1 stages |
| mm6_enemies.c:62-66 | `BANK_PHYS` / `BANK_ALIAS` | MM5 enemy banks + aliases |
| mm6_enemies.c:102 | `mm6_item`: `stage >= 24` | MM5 item ids |
| mm6_enemies.c:147 | `game_of`: `stage<24 ? 4 : 5` | game 5 |
| mm6_enemies.c:180, 186 | `layout_of`, `page_of_screen` | MM5 layout |
| mm6_enemies.c:208-209 | entries: `stage >= 24 && type == 0xB6` | MM5 filter |
| mm6_enemies.c:410 | build: `k<24 ? s_mm4 : s_mm5` | builds from MM5 ROM |
| mm6_enemies.c:452 | `game_aliases(k>=24 ? 5 : 4)` | MM5 aliases |
| mm6_enemies.c:465, 485-492 | `room_of`, `load_room`: `stage >= 16/24` | MM5 tiles |
| mm6_enemies.c:588-594 | `on_frame`: `k_tick5[stage - 24]()` | **out-of-bounds call** |
| mm6_enemies.c:889-897 | `en4_coll`, `en4_metatile`: `stage >= 24` | MM5 cells |
| mm6_enemies.c:1099 | `en_boss_hits`: `o->stage >= 24` | MM5 damage path |
| mm6_enemies.c:1311 | `has_ai_in`: `stage >= 24 ? ai5_for` | MM5 AIs |
| mm6_enemies.c:1412-1419 | `stage >= 16` player-placed wait, `stage >= 24` stun / fall-up | MM4/5 rules |
| mm6_enemies.c:1573 | `mm6_enemies_mm5_type`: `stage < 24` | reports MM1 objects as MM5 |
| mm6_tanks.c:101 | `stage >= 24 && type == 0xB6 && sub == 0x73` | MM1 type `$B6` would be an M-tank |
| mm6_intro.c:85-89 | `GAME`, `BANK_FIRST`, `BANK_ALIAS` | MM5 boss 8 banks |
| mm6_music.c:184-185 | `k < 32 ? k / 8 : -1` | MM1 gets no music (safe, but wrong) |
| mm6_weapons.c:94 | `src_of`: game 1 falls to `s_mm2` | MM2 ROM bytes as MM1 tiles |
| mm6_weapons.c:104 | `is5(k)`: `k >= 33 && k <= WPN_COUNT` | 43-49 treated as MM5 |
| mm6_weapons.c:774 | `owned_by`: `k >= 33` gives `beaten >> (24 + k - 33)` | shift 34-40 on a `uint32_t`: UB |
| mm6_weapons.c:876-877 | `page_of` / `cell_of` final `: 3` / `k - 35` | MM1 weapons on the Rush page |
| mm6_weak.c:69-73 | `game_of`, `own_game`: `boss < 32 ? ... : 6` | MM1 bosses = MM6 bosses |
| mm6_host.c:166 | `weapon_name`: `v>=0x5C ? v-0x45` | (see section 6.4) |

## 2. Resources: banks, aliases, redirects, free space

### 2.1 Physical 8 KB banks (cartridge = 640 banks, `mm6_crossover.h:9-10`)

In use: 0-63 stock MM6. 64-95 MM2 PRG. 96-111 MM2 TSA/map. 112-127 MM2 intro. 128-143 MM2 enemies.
144-145 weapons (MM2+MM3 kinds). 160-207 MM3 PRG+CHR. 208-223 MM3 TSA. 224-227 MM3 BG CHR.
228 MM3 lists. 230-245 MM3 enemies. 246-261 MM3 intro. 262-325 MM4 PRG. 326-341 MM4 TSA. 342-345 MM4 CHR.
346 MM4 lists. 347-362 MM4 enemies. 363-378 MM4 intro. 379-380 MM4 weapons. 381-444 MM5 PRG+CHR.
445-460 MM5 TSA. 461-464 MM5 CHR. 465 MM5 lists. 466-481 MM5 enemies. 482-497 MM5 intro. 498-499 MM5 weapons.
**500-639 free** (`mm6_crossover.h:35`). 146-159 and 229 are not assigned in the headers either.
I would not rely on them.

Proposed MM1 block (no change to `MM6X_TOTAL_BANKS`):

| banks | content | macro |
|---|---|---|
| 500-515 | MM1 PRG, 128 KB: MM1 16 KB bank n = 500+2n, 501+2n | `MM6X_MM1_FIRST 500u`, `MM6X_MM1_BANKS 16u` |
| 516-527 | stage j TSA 516+2j, map 517+2j | `MM6X_MM1_TSA_FIRST 516u` |
| 528-530 | stage j BG CHR at the start, 4 KB each (3 banks for 6 stages) | `MM6X_MM1_STCHR_FIRST 528u` |
| 531 | 1 KB per stage: object list, scroll config pointers + configs (as `MM6X_MM4_LISTS`) | `MM6X_MM1_LISTS 531u` |
| 532-543 | enemy sprite bank pairs, stage j 532+2j | `MM6X_MM1_ENEMIES 532u` |
| 544-555 | boss intro bank pairs, boss j 544+2j | `MM6X_MM1_INTRO 544u` |
| 556-557 | MM1 weapon kinds' sprite bank pair | `MM6X_WEAPONS1 556u` |
| 558-639 | free | |

`mm6_crossover_power` (`mm6_crossover.c:1293-1306`) copies MM1's 0x20000 PRG bytes to
`add + (MM6X_MM1_FIRST - 64) * 0x2000` and adds "(Mega Man 1 in banks 500-515)" to the log line.
MM1 stage data then sits at physical `500 + 2j` (`$8000-$9FFF`: metatiles, grids, rooms, palettes,
CHR lists, overrides, doors, plus the start of the CHR pool) and `501 + 2j` (`$A000-$BFFF`, the CHR pool).
Fixed bank 7 is at 514/515.

### 2.2 PRG bank aliases (R6/R7 values >= `$40`, `cyc_mod_set_prg_alias`)

In use: `$40-$4F` MM2 TSA. `$50-$5F` MM2 intro. `$60-$6F` MM2 enemies. `$70/$71` weapons 1. `$72/$73` MM2 music.
`$74-$77` MM3 music. `$78-$7B` MM4 music. `$7C-$7E` MM5 music. `$80-$8F` MM3 TSA. `$90-$9F` MM3 enemies.
`$A0-$AF` MM3 intro. `$B0-$BF` **MM4/MM5 TSA (switched per game)**. `$C0-$CF` **MM4/MM5 enemies (switched)**.
`$D0-$DF` **MM4/MM5 intro (switched)**. `$E0-$E3` weapons 4/5. **Free: `$7F`, `$E4-$FF` (29 values).**
I found no other `cyc_mod_set_prg_alias` user (grep over `src/`).

MM1 needs 12 + 12 + 12 aliases for TSA/map, enemies and intro, plus 2 for weapons and 2 for music.
That is 40 values, more than the 29 free. **Recommendation: MM1 joins the three game-switched
ranges.** MM1 stage j uses `$B0+2j` (TSA/map), `$C0+2j` (enemies) and `$D0+2j` (intro), for j = 0-5.
The three switches are already re-applied on every `mm6_crossover_choose`, which also runs on savestate load:

- `tsa_game_aliases(game)` (mm6_crossover.c:906-916): the loop `k = (game==5 ? 24 : 16) + j, j<8`
  becomes a per-game base/count `{4: 16/8, 5: 24/8, 1: 32/6}`. Call sites: line 960
  (`k >= 32 ? 1 : k >= 24 ? 5 : 4`) and line 1257 (initial game: `has_mm4 ? 4 : has_mm5 ? 5 : 1`).
- `game_aliases` (mm6_enemies.c:426-438, 447, 452): the same change.
- `alias_game` (mm6_intro.c:230-238, 248, 260): the same change. Its loop runs `8g .. 8g+8`,
  which must become per-game first/count.

New fixed aliases: **`$E4/$E5`** for the MM1 weapon sprite pair (mm6_weapons.c:50-55, see section 6).
**`$E6/$E7`** for MM1 bank 4, the sound engine (MM1 8 KB banks 8/9 = physical 508/509, see section 7).

### 2.3 PRG read redirects (`CYC_MOD_PRG_REDIRECTS_MAX 8`, runner `cyc_mod.h:106`)

In use: the list window (mm6_crossover.c:934), `CHR_PAGE` (935), `CFG_PTRS` (940), `CFG_TAIL` (941)
and the intro text window (mm6_intro.c:262). That is 5 of 8. MM1 adds none if it reuses these
four crossover redirects and the intro window as MM3-MM5 do.

### 2.4 Stock-ROM space the per-stage loop writes (checked in the MM6 ROM)

- **Palette + boss palette set at `$37:$8400 + 32k`** (mm6_crossover.c:1103, 1110). For k = 32-37
  this is `$8800-$88BF`. I read the stock ROM: `$8600-$89FF` holds the same alternating
  32-byte `$FF` / `$00` filler. MM4/MM5 already use `$8600-$87FF` (k 16-31) with that filler.
  So `$8800-$88BF` is very likely free. *Verify* that no MM6 pointer targets it before use.
- **CHR set ids** (`$37:$8000 + 4*id`, mm6_crossover.c:1100, 1196): k<24 uses `$E0+k`, MM5 uses `$F0+j`.
  Sets `$E0-$FB` are all-zero in the stock ROM. `$FC-$FF` are real data (confirmed). The formula
  `0xF0 + (k-24)` gives `$F8-$FD` for MM1, and `$FC/$FD` would **overwrite stock sets**.
  Every CHR_PAGE set is the identical `{0,0,0,CHR_PAGE}`, with the source chosen by the
  redirect. So MM1 stage j should share **`$F0+j`**, as MM5 does (comment at line 1099).
  Both line 1100 and line 1196 need `k >= 32 ? 0xF0 + (k-32)`.
- **Scroll configs.** The global pool (k < 16: `k_free_cfg` = 7 ids, bank `$39` tail 96 bytes,
  mm6_crossover.c:884, 1120-1135) is shared by all MM2+MM3 stages and has no room budgeted for
  six more stages. MM1 must use the per-stage blocks (`mm4_configs`, lines 996-1025) with its own
  copies of the pointer tables, through the `CFG_PTRS` / `CFG_TAIL` redirects. `M4_BLOCK(k)` (line 925) needs
  `k >= 32 ? MM6X_MM1_LISTS*0x2000 + 0x400*(k-32)`. The limits stay: list ≤ `M4_PTRS` (0x210 bytes,
  about 128 entries), configs ≤ 96 bytes per stage.
- Object-list window (`s_window`, lines 1152-1159): it covers every k ≥ 8 that is ready, so MM1 is
  included once `s_list_src` / `s_list_len` are set. MM1 lists must fit the shared window after the MM2 lists.

### 2.5 Per-stage limits MM1 must fit (convert_stage)

32 MM6 pages (`map[0x800]` = 8 rows x 256 columns; `M4_MAX_PAGES 32`; `--mm2-checkpoint` page ≤ 31),
≤ 255 16x16 ids minus switch ids (`fail(2)`), ≤ 256 32x32 blocks (`fail(3)`),
`MAX_ENTRIES 128` list entries (`fail(8)`), 64 scroll objects (`fail(5)`), 30 enemy kinds per stage
(`k_types[30]`, mm6_enemies.c:56; `build_stage` line 274), and `MAX_SW 400` switch cells.
R1/R2: report screens per stage and kinds per stage against these.

## 3. `mm6_crossover.c` / `.h` (the stage converter)

### 3.1 Header (`mm6_crossover.h`)
- Line 49: `MM6X_STAGES 32` becomes **38**. This sizes `s_ready`, `s_sw`, `s_nsw`, `s_tsa_copy` (8 KB per stage,
  304 KB static: fine), `k_names`, `s_pages`, `s_slot_val`, `s_list_src/len`, `list_at`,
  `text_ptr`, and `mm6_tanks.c:65 s_list`.
- Add the bank macros of section 2.1, and `mm6_crossover_set_mm1_rom` / `_has_mm1` / `_mm1` (`const uint8_t *`, 128 KB PRG).
- Update the stale comments: lines 49, 52-58 and 87-91 ("0-7 MM2 ... 24-31 MM5"), and line 946 ("k (0-15)").

### 3.2 Loader and state
- New `mm6_crossover_set_mm1_rom` (as lines 62-75): header `NES\x1a`, `head[4] == 8`, `head[5] == 0`,
  PRG FNV `0xA4E4DC08`, size 0x20000. Keep `s_mm1`. Either put it in a new `mm6_crossover1.c`
  (the MM5 precedent: `mm6_crossover5.c:60-75`) or here.
- `k_names` (48-51): append `"cut","ice","bomb","fire","elec","guts"`.
- `have_game` (53): add `k < 32 ? has_mm5 : has_mm1`.
- `mm6_crossover_frame` (109-119): test `s_current >= 32` first → `mm6x1_frame(k); mm4_beam(k)`.
- `mm6_crossover_json` (1324-1330): add `"mm1":true/false`.
- `enable_modules` (1270-1281): every "any game" condition (`s_mm2 || s_mm3 || has_mm4 || has_mm5`,
  lines 1041, 1045, 1186, 1273-1277, 1308) gains `|| has_mm1`. `mm6_music_enable` gets an MM1 flag (section 7).
- The savestate (`mm6.crossover`, 1333-1348) is one byte, the stage id. 32-37 fit and `ss_valid` uses
  `stage_ready`. **No format change.**

### 3.3 `convert_stage` (600-846): recommended route

**Recommendation: give MM1 its own `mm6_crossover1.c`, modelled on `mm6_crossover5.c`, that produces an
`M4Layout`. Feed it through convert_stage's existing `lay` path. Do not graft it onto the MM2 path.**

Why not the MM2 path, although MM1's *format* is close to MM2's:
- The MM2 path is wired to MM2 specifics in about 10 places: `mm2_rooms` reads `$B400` room flags
  (158-169), `mm2_cell_*` reads `$8000/$8400/$8500` (172-184, 677-683), `fail(4)` requires MM2's exact
  "door A room, 1-page corridor, 1-page boss room" ending (776-777), the door top comes from MM2
  shutter objects `$2F` (`mm6_enemies_door_top`, mm6_enemies.c:228-237), `mm2_switch_kind` is
  Crash walls, and `METAL` conveyors.
- It also uses **fixed resources that are full**: BG CHR in stock banks `$0B-$0E` (one 4 KB half
  per MM2 stage, line 1085-1088), MM2's fixed TSA aliases `$40-$4F`, lists in bank `$3A`'s tail
  (1138-1141) and the global 7-id config pool.
- The layout path already does what MM1 needs: per-stage config blocks (any number of exits with
  explicit pages, which helps vertical shafts), an appended-bank list, CHR via `CHR_PAGE`, and a
  per-frame runtime hook (`mm6x4_frame` / `mm6x5_frame`) for room CHR, palettes and gimmicks.

What carries over from the MM2 code into `mm6_crossover1.c` nearly 1:1 (R1 to confirm the details):
- **Cell decoding.** MM1 metatiles hold 4 tile quads at `$8000`, attributes at `$8300` (bits 0-1
  palette, top 2 bits collision class), and per-stage class remap at fixed `$CD46` (4 entries per stage).
  This is the same scheme as MM2's quads `$8000`, attributes `$8400`, class in bits 7-6 remapped by
  `stage_collision_table` (bank0F:1916, `k_class23` at line 151). MM1 adds an indirection:
  screen → grid index `$8C00` and grid pointers `$8C30`, against MM2's direct `$8500 + page*$40`.
  Write `mm6x1_cell(s, page, x16, y16, tiles[4], &pal)` returning the MM6 type, after
  `mm2_cell_type` / lines 677-683.
- **Rooms → scroll objects.** MM1 room descriptors are at `$8C70` (screen ranges + scroll type,
  `read_room_descriptor` `$C613`). The MM2 room-to-config logic at lines 790-810 (flags 1/2,
  exits 1 fall / 2 climb / 5 right, back 3/4, doors 1/2/3) can be copied into `mm6x1_build` to emit
  `M4Obj` with `dest = 0xFF`.
- **Ladder fix-ups** at lines 691-700. The ladder-top rule is gated `stage < 8` (MM2 has no
  ladder-top class). If MM1's classes lack one too (R1), gate it `stage < 8 || stage >= 32`. The
  "ladder ends one cell above the floor" rule applies to all games already.
- **BG CHR.** MM1 is CHR-RAM like MM2: assemble the start's 4 KB BG CHR from the stage's bulk load list
  (`$8D00`, `load_stage_chr`), as lines 630-640 do from MM2's `$BC00` list. Then
  `mm6x1_chr(s)` / `mm6x1_palette(s)` (palette block `$8CA0`).
- **Teleport landing** `mm6x1_beam_y` (as `mm6x5_beam_y`, used by `mm4_beam` for restart pages)
  and the door row / top (`mm6x1_door_top/row`; MM1 door column lists at `$8F80` in the stage bank).

Changes inside `convert_stage` for an `mm1` flag (`stage >= 32`, `s1 = stage - 32`):
- 603-608: `lay = stage >= 16`. Add `mm1`, make `mm5 = stage >= 24 && stage < 32`, and pick `L4 = mm6x1_layout(s1)`.
- 614-641: CHR / palette from `mm6x1_chr/palette`.
- 646-648: door row / rows from `mm6x1_*` (MM1 door height: R1).
- 668-684: tiles via `mm6x1_cell`.
- 708: `sk = mm1 ? mm1_switch_kind(...)`. Disappearing blocks (Ice, Fire), Guts blocks (Super Arm) and
  collision-override cells (`$8DFF`) become switch groups. The existing switch / `unswitch` / `cell_at`
  API (with redraw, lines 286-393) covers "appear / vanish / lifted" cells. Disappearing blocks
  that cycle need `unswitch` too, which exists (`[E3]`, for Ring's bridges).
- 814: door top from `mm6x1_door_top`.
- Lines 319 and 350 (`j != i && k < 16`): shared-id redraw is limited to MM4+. That is harmless for MM1
  if MM1 switch cells get their own ids.

### 3.4 `install_all` (1031-1266), `tsa_*`, `set_list_window`, `choose`
- `tsa_bank` (876-877): add `k >= 32 ? MM6X_MM1_TSA_FIRST + 2(k-32)`. `tsa_alias` (879): `k >= 32 → 0xB0 + 2(k-32)`.
- `M4_BLOCK` (925): see section 2.4.
- `set_list_window` (931-944): the CHR source needs `k >= 32 ? MM6X_MM1_STCHR_FIRST*0x2000 + 0x1000(k-32)`
  first. `mm4 = k >= 16 && alt` (the config redirects) should stay true for MM1. Rename it, since it means
  "uses its own config block".
- `mm6_crossover_choose` (949-965): the line 960 game selector (section 2.2). `mm6_enemies_choose` and
  `mm6_intro_choose` must handle k ≥ 32 too.
- Per-stage loop: CHR copy 1089-1098 (`k >= 32 → MM6X_MM1_STCHR_FIRST + j/2`, with `j = k - 32`,
  **not** `k & 7`: `k & 7` gives 0-5 for 32-37 by luck. Use explicit `k - 32` for clarity).
  CHR set 1100 (section 2.4). Boss palette set 1106: `if (k < 32)` becomes `k < MM6X_STAGES`
  (needs `k_mm2_boss[38]`, section 4). Configs 1118: MM1 goes through `mm4_configs`. Lists 1143.
- Slot bytes (1187-1250): add an `if (k >= 32)` arm **before** `k >= 24`, shaped like the MM5 arm:
  `v[33] = mm6x1_beam_y(...)`, `v[34]` tile-remap row (0 unless MM1 has belts; MM1 has none known),
  intro text pointer `v[12..13]`, boss type / palette / probes `v[16..23]`.
- Weapon-get name (1203): `k >= 32 ? k_mm1_weapon[k-32]`. Better, call a single
  `mm6_bosses_weapon(k)` exported from mm6_bosses.c so the mapping lives in one place.
  The 8-letter name uses the weapon-get font (`A=$0B`, `.`=`$25`).
- Initial aliases 1253-1257: line 1257 (section 2.2).

### 3.5 Other modules of the converter family
- `mm6_crossover4.c:598`: `>= 24` becomes `>= 24 && < 32`. Add an MM1 foreground hook only if MM1 needs one (R1).
- `mm6_gravity5.c:92,100`: the guard `< 24` becomes `< 24 || >= 32`.
- `mm6_layer4.c:60,80,85`: already bounded to 16-31. Fine.
- `mm6_wpn5_gravity.c:33`: `flash = current() < 16`. If `mm6x1_frame` owns `$0360` (MM1 palette
  animation), extend this to `|| >= 32`.
- `tools/crossover/verify_mm6_stages.py`: MM2-only (`NAMES`, `CLASS23`, the `$3A` list tail).
  Extend it, or write a sibling script for MM1. It reads `--mm2-dump` output, so it needs the MM1 bank
  layout above.

## 4. Enemies and bosses (`mm6_enemies.c`, `mm6_enemies_data.h`, `gen_enemy_data.py`)

- `NSTAGES 32` (mm6_enemies.c:61) becomes 38, or better `MM6X_STAGES`. It sizes `s_st`, `s_have`, `s_keep_hp`.
- `BANK_PHYS` / `BANK_ALIAS` (62-66): add `k >= 32 → MM6X_MM1_ENEMIES + 2(k-32)` / `0xC0 + 2(k-32)`.
- `game_of` (147): add `stage >= 32 ? 1`. `Mm2Kind.game` gets value **1**, and the generator comment (gen 875) says so.
- `layout_of` / `page_of_screen` (178-189): MM1 returns `mm6x1_layout`. MM1 objects are placed by MM1 screen,
  and MM1's screen → MM6 page map comes from that layout.
- `mm6_item` (98-125): add an MM1 arm **first**. MM1 placed pickups (R1/R2: types and sub-types) map to
  MM6 `$39/$38/$4A/$49/$37`. MM1 has no E-tank. **Bonus balls / score** have no MM6 counterpart:
  drop them, or turn them into small energy. That is a design call; I recommend dropping them.
  The Magnet Beam pickup must stay *ours* (an MM1 kind, like MM5's Beat plates `plate5`,
  mm6_enemies.c:1281-1295, which calls a weapons API).
- `mm6_enemies_entries` (194-226): the `stage >= 16 && !L` and the 208/209 filters need MM1 rules.
- `mm6_enemies_build` (387-422): the ROM source ladder at 410. The MM2 secondary-list `s_keep_hp` block
  (414-418, `k < 8`, reads MM2 `$3D805` flags) applies to MM1 only if MM1 keeps child hp the same way
  (R1: MM1 enemy-respawn rules).
- Room CHR (`load_room`, 481-525). **MM1's sprite CHR is the MM2 kind**: per-screen column records
  at `$8D80`, each with 5 sprite-CHR page refs + 6 sprite palette bytes (DATA_REFERENCE section 7),
  against MM2's six 256-byte pages per room to `$1A00` + palettes 2-3. If R1 confirms MM1 pages are
  256-byte PRG pages uploaded to a fixed sprite CHR range, the MM2 page loop (517-522, `Mm2Room.page[6]`,
  `lowmask`) can serve MM1 with `s_mm1` as the source. It needs a `game == 1` / `stage >= 32`
  arm and the generator emitting `page[]` offsets into the MM1 PRG (no header), as for MM2.
  Otherwise use the MM4 tile-list arm (485-494). **R1: say which.**
- `on_frame` (573-605): an MM1 arm before 588 with `k_tick1[6]` (`mm6_tick1_cut .. _guts`) and MM1's RNG
  if any (R1, "the RNG").
- Hit rules `en_take_hits` (972-1052) dispatch on `o->kd->game` (5, 4, 3, else MM2). `game == 1` falls
  into the **MM2** arm, which calls `mm6_weapons_mm2_damage`. Add a `game == 1` arm with
  `mm6_weapons_mm1_damage(type, v)` (MM1 tables: "Hitbox and Damage Tables", DATA_REFERENCE section 10). The MM2
  "hp = buster hits" model (lines 1039-1051, and `build_stage` 282-286 `kd->game >= 3`) may also
  fit MM1 if MM1's enemy hp works like MM2's (R1).
- `en_offscreen` (959-970): the margin per game. Add MM1's despawn rule (R1).
- `en_boss_hits` (1089-1170): add `if (o->stage >= 32)` **first**, using MM1's buster damage, the
  `dmg1[]` row for MM1 weapons, `td` for the chart's picks, MM1's post-hit invulnerability (R3) and the
  hp convention (R3: MM1 bosses have 28 hp; MM6's bar draws hp+1).
- AI lookup: `kind_ai` (1305-1308) needs `kd->game == 1 ? ai1_for`, and `has_ai_in` (1309-1312) the same.
  `ai1_for` lists `mm6_ai1_<stage>` and `mm6_boss1_<stage>` (new files `mm6_enemies1_*.c`, `mm6_boss1_*.c`).
- `on_object` (1391-1420): the 1412 `stage >= 16` wait for the player on a restart probably suits MM1 too
  (MM1 checkpoints, DATA_REFERENCE section 6: `$AB` 0/`$0C`/`$18`). The 1414/1419 MM5-only lines need `< 32`.
- `mm6_enemies_mm5_type` (1571-1584): `stage < 24 || stage >= 32` returns -1. Add `mm6_enemies_mm1_type` for MM1 weapon damage.
- `en4_coll` / `en4_metatile` (887-912): MM1 equivalents if MM1 AIs need raw collision (R1).
- Freeze: Ice Slasher freezes enemies individually (MM1 quirk). `on_object` already asks
  `mm6_weapons_freezes(s)` first (line 1398). Extend that (mm6_weapons.c) with a per-slot Ice timer
  kept in C + savestate, or in a free object field.
- **Data** (`gen_enemy_data.py`): line 906 `k_mm2_stage[32]` and line 922 `k_mm2_boss[32]` become 38.
  The `Mm2Boss` struct (gen 921, data 67126) gains **`dmg1[8]`**: the MM1 boss damage row indexed by MM1
  weapon id `$5F` 0-7 (P C I B F E G M). Add an `mm1_data()` after `mm5_data()` reading
  `../mm1/mm1_stage0-2.json`, `mm1_stage3-5.json`, `mm1_bosses.json`, emitting stage rows 32-37 and boss rows
  32-37 (body, pose, buster, weak, weak_dmg, pal, intro, probe_x/y, dmg1). The JSON keys should copy MM5's
  (`stages[].rooms`, `objects[]`, `types{}` with `frames.sequence[]`, `hp`, `contact`, `hit_w/h`,
  `buster`, `mm1_anim` instead of `mm5_anim` in `mm3_anims`, gen line 81-82).

## 5. Defeat masks, save file, tanks, stage select

### 5.1 `mm6_bosses.c` / `.h`
- `s_beaten` (line 23) is `uint32_t`; `1u << k` at 51 and `>> k` at 67 are UB for k ≥ 32. Make it
  **`uint64_t`** (`1ull << k`). The API `mm6_bosses_beaten()` / `_set_beaten()` (h:9-10, c:94-95) becomes
  `uint64_t`. Callers: mm6_select.c:397, mm6_save.c:139/198/206, mm6_weapons.c:766/783/785/1139.
- `boss_weapon` (30-36): `k >= 32 && k < 38 → k_mm1_weapon[k-32]` (section 0). Export it (see section 3.4).
- `on_record` (46-58): the Magnet Beam is not given by a boss (section 6.5).
- Savestate `mm6.bosses` (97-111): write 5 bytes (bits 32-37 in byte 4). `ss_valid` `len <= 4` becomes `<= 5`, or
  `<= 8` with a `uint64_t` loop. Older 1-4 byte states still load.
- Comments: h:5-8, c:8-11, c:20-29.

### 5.2 Save file `mm6_save.c` (versioned; keep older files loading)
Current v7 layout (lines 16-23, 50-56, 127-147): `"MM6X"`, version, 5 password bytes (5-9), E-tanks (10),
the 32-bit mask (11-14), MM5 letters (15), W (16), M (17), count (18 = `GOT_AT`), keys, checksum.
**Version 8:** insert **byte 18 = MM1 byte** (bits 0-5 = bosses 32-37, bit 7 = Magnet Beam picked up;
bit 6 spare). The count moves to 19.
- `enum` line 50: `SAVE_BYTES 14`, `VERSION 8`, `FILE_MAX` +1. `GOT_AT` becomes version-dependent:
  `got_at(v) = v > 7 ? 19 : 18`.
- `file_bytes` (53-56): `4+1+6 + (v>7 ? 8 : v>5 ? 7 : v>4 ? 5 : v) + (v>6 ? 1+2*got : 0) + 1`.
- `read_save` (103-125): use `got_at(b[4])` at 115-122.
- `write_save` (127-147): `b[18] = mask >> 32 | magnet << 7`, and the count / keys at `got_at(8)`.
- `on_password_entry` (186-202): mask `|= (uint64_t)(b[13] & 0x3F) << 32` (b is the 14-byte payload:
  index 13 = file byte 18); set the Magnet flag.
- `on_new_game` (203-207): also clear the Magnet flag.
The `mm6.save` savestate (`ss_valid` line 223: 2 or 4 bytes: pending flag and tanks) is unchanged.
Passwords: MM6's own 5-byte password (`$0692-$0696`) does not carry crossover progress at all. The
progress file replaces it, so **no password change** is needed.

### 5.3 `mm6_tanks.c`
- `s_list[MM6X_STAGES][LIST_MAX]` (65) grows with the constant. Keys `stage << 8 | index` (139-141) stay
  below `0x8000` for 32-37. **No format change.**
- Line 101 `stage >= 24 && type == 0xB6 && sub == 0x73` becomes `stage >= 24 && stage < 32 && ...`.
- MM1 has no E-tanks. W/M spots (`k_w_spot`, `k_m_spot`, 79-93) are optional design additions for MM1 stages.

### 5.4 Stage select `mm6_select.c`
**How picking works today on the MM1 page:** `cell_stage` (58-63) returns -1 for page 1, so
`playable` (488-493) returns `stage_ready(-1)` = 0. `on_input` (523) then masks A/Start (`$42 & ~$90`),
so nothing can be chosen and `on_choose` (529-540) never runs for page 1. The page only shows
portraits (`fit_page`, from `mm1.json` via `mm6_select_data.h`; MM1 cells: Cut 0, Guts 2, Elec 3, Ice 5,
Fire 6, Bomb 8; cells 1 and 7 are empty, per `portraits/mm1.json` note).
Changes:
- Add `k_mm1_stage[9] = {32, -1, 37, 36, -1, 33, 35, -1, 34}` and `page == 1 ? k_mm1_stage[cell]` in `cell_stage`.
  Cells 1 and 7 stay unplayable through `stage_ready(-1)`.
- `beaten` (395-398): shift a `uint64_t` (`>> 32+` is UB on the current `uint32_t`).
- `mm6_select_add_dir` (335-353): `if (g == 1 && !mm6_crossover_has_mm1()) mm6_crossover_set_mm1_rom(path)`.
- The `on_choose` comment at line 528 and `mm6_select.h:4` ("Only MM6 and (with the crossover) MM2 are playable") are stale.
- The select savestate `mm6.select` is unchanged (page 1-6).

### 5.5 Host options (`mm6_host.c`)
- 274: `--mm1-rom` only feeds the select. Make it `mm6_select_add_rom(value,1); return mm6_crossover_set_mm1_rom(value);`
  as the MM2-MM5 options do (273-277). Help text at 449.
- 280 `--mm2-stage NAME`: it works for the new names once `k_names` has them (`mm6_crossover_set_stage`, crossover 121-125).
  Update the help text at 457. It only lists MM2 names; MM3-MM5 names already work but are undocumented.
- 281-282 `--mm2-dump`, `--mm2-checkpoint`: game-agnostic (checkpoint page ≤ 31).
- 162-168 `weapon_name`: see section 6.4.

## 6. Weapons (`mm6_weapons.c`, `.h`, `mm6_weapons_data.h`, `gen_weapon_data.py`)

### 6.1 Numbering and data
- `WPN_COUNT 42` (`mm6_weapons_data.h:38`, generated by gen_weapon_data.py:315) becomes 49.
  `k_wpn[42]` gains 7 rows with **`game = 1`**. The generator's header comment, the `WpnInfo.game`
  comment ("2 MM2, 3 MM3, 4 MM4, 5 MM5") and `mm6_weapons.h:9` ("weapon 1-42 ...") must be updated.
  Add `#define MM6_WEAPONS_MM1_FIRST 43` to `mm6_weapons.h` beside `MM6_WEAPONS_MM4_FIRST` (h:44) and
  `MM6_WEAPONS_MM5_FIRST` (h:51).
- MM1 is CHR-RAM: tile and icon offsets are MM1 PRG offsets, as for MM4. `src_of` (90-94) needs
  `g == 1 ? (s_built1 ? s_mm1 : NULL)`. Today game 1 falls through to `s_mm2`.
- Sprite bank: `WPN_KINDS1_FIRST` (MM1 kinds after MM5's: `k_wpn_kind` ranges at data:31-33), a fourth pair
  `BANK1_PHYS MM6X_WEAPONS1` / `BANK1_ALIAS 0xE4`. Update `bank_of` / `alias_of` (101-102), `s_fs_ptr[3]` → `[4]`
  (96-97), the build loop `bk < 3` with `k_first/k_end` (162-208), `s_built1`, and `mm6_weapons_aliases` (212-220).
- `def_of` (128-138): append `mm6_wpn1_cutter, _arm, _ice, _bomb, _fire, _thunder, _magnet`
  (new files `mm6_wpn1_*.c`, API `mm6_weapons_ai.h`).
- `apply_palette` (695-700): `game == 1` takes `k_wpn[].pal` (static colours, as MM2-MM4).

### 6.2 `$0699` value and energy RAM (the main design point)
`$0699` must stay 0-9 for MM6's own code. Crossover weapons use values whose `$0688+v` byte is free RAM:
1-22 → `$28-$3D` (`$06B0-$06C5`), 23-32 → `$5C-$65` (`$06E4-$06ED`). **There is no free RAM left**, so all
of MM5 shares `$0699 = $3E` (`VAL5`), whose byte is `$06C6` (`W5_LIVE`). The other MM5 energies are C state
(`s5_cur`, `s5_en[10]`, lines 82-83, 104-126; `mm6_weapons_ai.h:85-98`, RAM up to `$06FF` is allocated).
**MM1 must share the same mechanism.** Extend the "shared live byte" from 10 to 17 weapons:
- `s5_cur` 1-10 → **1-17**, with `k = 32 + s5_cur`, so 11-17 = weapons 43-49 and the arithmetic stays
  contiguous. `s5_en[10]` → `[17]`.
- Split `is5(k)` (104) into `is_shared(k)` (`33 ≤ k ≤ 49`: `val_of`, `en_get/en_set`, `sel5`, `k_of`)
  and a true `is5(k)` (`33 ≤ k ≤ 42`) for MM5 identity. `mm6_weapons_mm5_index` (1107-1111,
  `k_mm5_id[k-33]`) indexes past its 10 entries for k ≥ 43 today.
- `k_of` (106-110): `s5_cur >= 1 && s5_cur <= 17`. `sel5` (120-126): same bounds.
- Host virtual values `VIRT5 0xA0` (1147-1148): `value_k` accepts `$A0-$B0` (17 values).
  `mm6_weapons_cycle` (1158-1180) needs the `s5_cur <= 17` bound in `want`.

### 6.3 Ownership, menu page, get screen
- `owned_by` (766-778): add `k >= 43 && k <= 48 → beaten >> boss_of_weapon(k) & 1` (inverse of section 0),
  and `k == 49 → magnet flag`. Put them **before** `if (k >= 33)`, change that line to `k >= 33 && k <= 40`,
  and make the argument `uint64_t`.
- `on_stage_entry` (779-791): `uint64_t beaten`; the QA env `MM6_WPN_BEATEN` `strtoul` → `strtoull` (785).
- Menu: `NPAGES 7` → 8, page **7 = MM1** (cells 1-7 = weapons 43-49; cell 9 stays reserved for MM6's Beat,
  comment at 860-867). `k_page_next` (89) `{1,4,5,0,2,6,3}` → **`{7,4,5,0,2,6,3,1}`**
  (Select order: MM6 → MM1 → MM2 → MM2 items → MM3 → MM4 → MM5 → Rush → MM6).
  `k_at` (868-874): `page == 7 && i <= 7 ? 42 + i`. `page_of` / `cell_of` (876-877): `k >= 43 → 7` / `k - 42`
  **before** the final `: 3` / `k - 35`.
- The weapon-get screen (`mm6_weapons_get`, `on_get_demo` 800-811, `W_GET` = `$0698` holds k ≤ 49: fine) and
  `on_palette` (701-711) work by k once `src_of` / palette know game 1.
- `boss_tables` (1257-1268) uses `mm6_weak_mm6_entry` (section 8). No change here.

### 6.4 `mm6_host.c:162-168 weapon_name`
It re-derives k from a value (`v >= 0xA0 ? 33 + v - 0xA0`), which yields 43-49 for `$AA-$B0` once
`VIRT5` spans 17. That works, but the logic is duplicated. Export `mm6_weapons_value_k(int v)` and use it here.

### 6.5 Magnet Beam (49)
MM1's Magnet Beam is a pickup in Elec Man's stage (DATA_REFERENCE section 6, award bit `$80`). Options:
(a) the MM4 precedent: grant it with a boss (`owned_by` line 776: Wire with Dive's boss);
(b) the MM5 Beat-plate precedent: a placed MM1 kind that grants on touch and is remembered.
**Recommend (b)**, true to MM1: `mm6_weapons_mm1_magnet()` / `_set_magnet()`, C state saved in the weapons
savestate and in save byte 18 bit 7 (section 5.2).

### 6.6 Weapons savestate (1222-1245)
11 bytes (old) or 24. **New: 32 bytes** = 24 + `s5_en[10..16]` (7 MM1 energies, bytes 24-30) +
Magnet flag (31). `ss_valid`: `len == 11 || (len == 24 && in[12] <= 10) || (len == 32 && in[12] <= 17)`;
`in[1] <= WPN_COUNT` is fine. `reset5` (1235) clears 17. Older 24-byte states load with MM1 energies at `$80`.
(MM1 weapons' own needs, for section 10 step 5: Ice freeze → `mm6_weapons_freezes`,
Super Arm block pickup → switch cells + a carried object, Magnet Beam platforms → the `is_plat` /
`W_PLAT` platform path that MM2 Items 1-3 and Rush use.)

## 7. Music (`mm6_music.c`)

MM1's driver is in MM1 bank 4, `$9000-$9980`, with data in the same 16 KB bank. Its entries are
**`$9000` tick / `$9003` submit** (A = id), from plasticsmoke `include/bank_entries.inc:11-12`. Its RAM is
**`$E0-$F5` + `$0500-$057D`** (ENGINE.md section 17; `$0580-$058F` is the game-side `sound_queue`). Stop
codes: `$FE` music, `$FF` all, `$FD` fade. That is **the same RAM footprint as MM2's entry**
(`k_drv[0]`: zp `$E0` x `$16`, RAM `$0500` x `$80`, stop `$FF`, fade `$FD`), so `SHADOW_N` (line 56) is
large enough. What differs: MM6's call path `C8C1` does `JSR $8003` (at `$C8DD`) and `JSR $8000` (at `$C8E8`).
I located these in the stock ROM. Add two more qualified read overrides for MM1, beside
`OP_LO 0x7C8C7` / `OP_HI 0x7C8D1`: PRG **`0x7C8DF`** and **`0x7C8EA`** (the operand high bytes,
`$80` → `$90`). A `Driver.entry_hi` field (0 = none) set in `mm6_music_frame` (310-332) does it.
R4 should confirm that bank 4 makes no calls into MM1's fixed bank (a quick scan of `bank04.asm`
shows only local JSR/JMP).
- `GAMES 4` (62) → 5. `k_drv[4]` = `{0xE6, MM6X_MM1_FIRST + 8, 0, 0, 0xE0, 0x16, 0x0500, 0x80, 0xFF, 0xFD, {0,0}, ...}`.
- `on_request` (184-185): `game = k < 32 ? k / 8 : k < 38 ? 4 : -1`, plus `mm1_track_for(id, k - 32)`
  (stage tracks and boss / clear / game-over / weapon-get ids from R4).
- `mm6_music_enable(mm2, mm3)` (340-355): scan k 32-37 for `mm1`. `s_on` ORs 5 drivers. Call site:
  mm6_crossover.c:1280. Debug text `S.game + 2` (329, 186) prints "MM6" for MM1, which is cosmetic.
- The presentation savestate stores `S.game` (≤ 4 now valid, `ss_set` line 335 bounds by `GAMES`). Same size.
- Header comment (1-37): add MM1.

## 8. Weakness chart (`mm6_weak.c`, `.h`)

**Index collision:** `MM6_WEAK_MM6 = 32` (h:7) puts **MM6's own bosses at chart rows 32-39**, and
`mm6_weak_hit(stage)` (80-91) treats stage ≥ 32 as "not a crossover boss". MM1 stages 32-37 collide.
- `enum { MM6_WEAK_BOSSES = 46, MM6_WEAK_MM6 = 38 }`. Insert six MM1 rows (Cut, Ice, Bomb, Fire, Elec,
  Guts) at index 32-37 of `k_weak` (25-66), before the MM6 rows. Each row needs picks from MM2-MM6 + `dmg`
  (themed, as the others). Column 0 is the boss's own MM1 weakness: Cut ← Arm, Ice ← Thunder, Bomb ← Fire,
  Fire ← Ice, Elec ← Cutter, Guts ← Bomb (R3 to confirm from MM1's tables).
- **Column 0 recode:** columns 1-4 hold mod weapon numbers and column 5 the MM6 id; column 0 still holds
  MM1 codes 1-6. Recode column 0 to **43-48** (code + 42) in all 46 rows. `game_of(k)` (69-72) gains
  `k >= 43 && k <= 48 ? 1` (49 Magnet = 0, like the utility items). `mm6_weak_pick`'s doc (h:9-10)
  changes to "MM1 43-48".
- `own_game` (73): `boss < 32 ? 2 + boss/8 : boss < 38 ? 1 : 6`.
- `mm6_weak_hit` / `time_drain` / `flash_freezes` bound by `MM6_WEAK_MM6`. They are correct once the constant moves.
  `mm6_weak_mm6_entry(row)` uses `MM6_WEAK_MM6 + row`: correct after the move.
- Header comment h:1-2 ("crossover 0-31, MM6's own 32-39").

## 9. Intro (`mm6_intro.c`, `mm6_intro_data.h`, `gen_intro_data.py`)

- `INTRO_STAGES 32` (35) → 38; `GAMES 4` (36) → 5. `GAME(k)` (85): `k >= 32 ? 4`. `BANK_FIRST` (86-87):
  `k >= 32 → MM6X_MM1_INTRO + 2(k-32)`. `BANK_ALIAS` (88-89): `0xD0 + 2(k-32)`.
- `s_src[4] = mm6_crossover_mm1()`, `k_src_size[4] = 0x20000` (96-97, 184). MM1 tiles are PRG offsets,
  as for MM4. `k_text` (45-83) gets six MM1 entries (name, stats, location, subtitle).
- Text placement loop (209-221) and `alias_game` (230-238) assume **8 bosses per game** (`8g .. 8g+8`).
  Make them per-game first/count (MM1: 32, 6). Otherwise the loop reads `k_text[38..39]`.
- `mm6_intro_aliases` (239-246) initial game, and the `on` / `alias_game` condition in `mm6_intro_choose` (257-264).
- `mm6_intro_enable` (288-292) ORs `s_built[0..4]`. `mm6_intro_build` returns the same.
- Generator: `k_intro_bosses[32]` (gen_intro_data.py:105) → 38, plus an MM1 section reading
  `../mm1/mm1_bosses.json`. MM1 has no boss-intro pose: R3's `MM1_INTRO.md` gives frames for MM6's.

## 10. Order of work

1. **Guard pass (no MM1 content yet).** Add the `k ≥ 32` arms or `< 32` bounds of section 1 everywhere;
   64-bit boss mask (5.1); save v8 (5.2); bosses savestate 5 bytes; weak chart renumbered with MM1 rows
   (8); weapons savestate 32 bytes with the shared live byte widened to 17 (6.2, 6.6); bank / alias
   macros (2.1-2.2) and the per-game base/count in the three alias switches; `MM6X_STAGES` 38,
   `NSTAGES`, `INTRO_STAGES`. Regression: MM2-MM5 stages, old saves (v1-v7) and old savestates still load.
2. **ROM + stages.** `mm6_crossover1.c` (loader, `mm6x1_build/layout/cell/chr/palette/door/beam/frame/register`),
   convert / install / choose wiring (3.3-3.4), select page 1 (5.4), host options (5.5). Check with
   `--mm2-stage cut --mm2-dump` and an MM1 `verify` script.
3. **Enemies.** Generator `mm1_data()`, `game == 1` arms in mm6_enemies.c (4), `mm6_enemies1_*.c` AIs, `mm6_item` MM1.
4. **Bosses + intro.** `k_mm2_boss[32..37]` with `dmg1`, the `en_boss_hits` MM1 arm, `mm6_boss1_*.c`, slot bytes
   `v[16..23]`, intro (9).
5. **Weapons 43-49.** Generator `game 1`, 4th sprite pair, page 7, `src_of`, Magnet pickup, `mm6_wpn1_*.c`,
   `mm6_weapons_mm1_damage/_index` for 4/5.
6. **Music** (7).
7. **Gimmicks runtime** in `mm6x1_frame` + switch groups: disappearing blocks, Guts lift / drop-out,
   Guts blocks, Ice floor (MM6 type `T_ICE` exists), Fire pillars.

## 11. Things for the other workers (JSON / agreements)

- R1/R2: say whether MM1 sprite CHR is uploaded as fixed-size pages (then the MM2 `load_room` path fits) or
  per tile. Give screens per stage (32-page cap), kinds per stage (30-kind cap) and list entries (≤ 128).
  Say whether MM1 has a ladder-top collision class, and give the MM1 door height and the per-stage
  class-remap table at fixed `$CD46`. JSON keys like MM5's, with `mm1_anim` for anim ids.
- R3: the `dmg1` row order agreed here is **MM1 weapon id `$5F` 0-7 (P C I B F E G M)**. Also give the
  boss probe_x/y and own weaknesses (for chart column 0).
- R4: weapons keyed 43-49 with the MM1 `$5F` id beside each; music track ids; confirm the `$9000/$9003`
  entries and no fixed-bank calls.
- Pseudo-id ranges for MM1 children: none are reserved by the framework. Kinds are per stage
  (`k_types`, 30 MM6 type ids reused per stage).

## 12. Not checked / uncertain

- `$37:$8800-$88BF` free: inferred from the filler pattern (2.4), not from an MM6 reference.
- Banks 146-159 and 229 may be free; not used here.
- I did not measure how full the global scroll-config pool (`$39` tail) is. The recommendation avoids it.
- Whether MM1's own collision / CHR formats fit the MM2-style decoders is for R1 to confirm. This audit only
  read the plasticsmoke `DATA_REFERENCE.md` sections 2, 6 and 7 and ENGINE.md sections 10 and 17.
