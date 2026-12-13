# Fortress flow: MM6's castles, and how a crossover stage runs today (2026-12-10)

Research notes for an MM2 Wily Castle (Wily 1-6, Robot Master refights in Wily 5) inside the
crossover mod. Addresses are `bank:CPU address` from the MM6 (USA) disassembly
`/home/david/code/mega-mega-man/mm6-rl` (`bank38_3F.asm` unless named; bank pairs mapped by the far
call 3E:CB28 run at $8000/$A000, so bank $3B code at $A000+ is listed under `org $BA3F`). Object and
stage names come from `/home/david/code/mega-mega-man/mm6-lsmmega`. **[?]** marks what I did not
confirm in code (inferred or partly read).

RAM used below: `$51` stage, `$F0` stage exit code, `$05C8` (on the select screen) MM6 bosses not
yet beaten, `$0692-$0695` MM6 beaten / weapon bits, `$0684` restart page, `$0685/$0686` restart
extras, `$0688+x` weapon energy, `$A9` lives, `$11` scratch / menu result, `$57` current screen.

## 1. How MM6 runs its own stages and fortresses

### Stage numbering (`$51`)
16 stages; every per-stage table is 16 bytes wide (stage tables 3E:DF21, DF31 .. DF81, loader
3E:DBD7; object list pointers 3A:80BF lo / 80CF hi / 80DF count).

| $51 | stage | | $51 | stage |
|---|---|---|---|---|
| 0 | Blizzard Man | | 8-11 | Mr. X Fortress 1-4 (`x1`-`x4`) |
| 1 | Wind Man | | 12-15 | Wily Castle 1-4 (`wily1`-`wily4`) |
| 2 | Plant Man | | | |
| 3 | Flame Man | | | |
| 4 | Yamato Man | | | |
| 5 | Tomahawk Man | | | |
| 6 | Knight Man | | | |
| 7 | Centaur Man | | | |

Order 0-7 inferred from the object list include order in `mm6-lsmmega/stages.asm:653-668` (and the
rematch flag order in `constants/flags.asm`); stage 0 = Blizzard Man is confirmed by the mod. Bit 3 of
$51 (`BIT $FF5C`, FF5C = $08) is MM6's "fortress" test everywhere; bit 2 picks Wily over Mr. X.

### Main loop (3E:CD41 - CDC0)
```
CD41  JSR F05E          stage select (or, in a fortress, the castle map)
CD49  JSR CE58          new stage: clear checkpoint $0642 $EF $0686 $0684 $06A0 $0685 $069E,
                        CE4A clears $0650-$066F and $0340-$035F, far call $47 = 3A fn 7 (3B:BA3F)
CD4C  JSR CDC3          load stage $51 (CDF8: F52F "boss beaten?" -> $06A0; CE0F JSR DBD7)
CD52  play loop until $F0 != 0
CD84  $F0 == 3 (game over) -> F2B4 password + continue menu; $11 = 0 -> CD41, else CD49
CD97  $F0 == 1 (stage clear): INC $51; if the OLD $51 had bit 3 -> JMP CD41 (fortress: next stage)
                        else DEC $51, F6FB weapon get, F2B4 password + menu -> CD41 / CD49
CDB6  $F0 == 2 (death, lives left) -> CD4C (same stage, checkpoint kept)
CDBD  $F0 >= 4 -> F6CF (Wily castle map) then CD49            [?] what sets $F0 >= 4
```
$F0 is set by: player teleport-out after a boss, 38:923D ($F0 = 1); death, 38:8E83-8E90 (DEC $A9,
2 or 3 when lives run out); two scripted clears in bank $39 (39:8DE4 after cutscene $6E, 39:8EC5) [?].

### Stage select and the way into the Mr. X Fortress (3F:F05E - F1AF)
- F0BB-F0F0: for each MM6 boss y = 7..0, `F52F` (beaten bit `$0692 + F6AF[y]` & `F6B7[y]`) blanks
  its portrait and decrements `$05C8` (starts at 8).
- F0F2: **if `$05C8 == 0` and `$51 & 8`: JMP F193** (skip the cursor: the screen was built black and
  is never shown). This is the fortress continuation.
- Cursor: `$04` column, `$05` row; F17E `LDA $F22E + row*4 + col` = stage. The table is
  `00 01 03 / 02 FF 05 / 04 06 07` (centre cell = $FF). A negative entry: F183 if `$05C8 != 0` back to
  the cursor, else `A = $08`. **The centre cell is Mr. X Fortress 1 once all 8 MM6 bosses are beaten.**
- F18A `STA $51` (mod hook `mm6.select.choose`), F190 fade, F193: if `$51 & 8`: `$51 & 4` ? F6CF
  (far call $48 = 3B:BA9D, the Wily castle map) : F6D4 ($49 = 3B:BB06, the Mr. X castle map); else
  F1A8 far call $03 = 3C:80C5, the boss intro ("boss show").

### Fortress chaining: map screen, no select, no weapon get
After a fortress boss: $F0 = 1 -> CD97 `INC $51` -> CD41 -> F05E builds the select screen black ->
F0F2 jumps to F193 -> castle map (3B:BB4C common part: `$51 |= 8` at BB74, path drawn from `BC5D`
tables by `$51 & 7`, the marker by `$51 & 3`, ~5 s of animation) -> RTS -> CD49 next stage. So MM6
chains fortress stages directly via the castle map, never via the cursor. Other fortress differences:
- Weapon energy: 3A fn 7 at 3B:BA3F (mod hook `mm6.wpn.stage-entry`) refills every owned weapon to $1B
  only when `$51 < 9`: entering Mr. X 1 refills, later fortress stages carry energy over.
- Boss defeat (3F:F946): `F523` beaten test; 3F:F4E7 records only `$51 < 8` (CPY #8 BCS); F964 waits
  $3C frames instead of $F0 in a fortress; F99C skips the walk-to-centre / wait for Y >= $B4 when
  `$51 & 8`; player teleport-out 38:9162-9171 skips the victory dance when `$51 & 8` (or $06A5 < 0).
- Boss door (3F:FA03): music $0C, $18 for stage $0F; **checkpoint at the door: `$0684 = $57 - 1`**
  (FA1C), `$0685 = $064F`, `$0686 = $069E`.
- Continue menu (bank $3C fn 2, 3C:801D, reached from F2B4): 3C:805F `$51 & 8` skips the
  CONTINUE / STAGE SELECT choice [? read only up to 80A8]: a game over in a fortress continues there
  (CD41 -> F0F2 -> map -> same stage, since $51 was not incremented).
- Stage $0E (Wily 3) clears `$0642` and `$EF` on load (3E:CDEB) [? meaning unknown].

### Refight capsule room (MM6: Wily 3, stage $0E)
`mm6-lsmmega/stages/wily3/wily3_objects_set.asm`: page 7 has one `objects_teleport` ($D5) at
x $D1 y $58; page 8 is the hub with 8 `objects_teleport` at x $21/$71/$81/$91/$E1, y $28/$68/$A8;
pages 9-$10 are eight one-page rooms, each with a scroll object of config $72 (the boss room config).
`constants/flags.asm` names "rematch flags", one bit per RM in stage order (bit 0 Blizzard .. 7
Centaur). Traced 2026-12-11 (X2): the hub's teleports are tiles, not the $D5 objects: 39:8E47 (stage
config $064B = $1F) checks the tile under the player (type $10), its row picks the capsule $063D (0-7,
table 39:8ED2; page $063D + 9, entry x 39:8EC8; x $80 = the exit: $F0 = 1). A refight boss's death
(39:8EE7) leaves an item; taking it returns to the hub at $06A9 / $06AA and sets the capsule's 4 tiles
(39:8EDC + 0-3) in the map-change bitmap $0340-$035F (3E:DB94), i.e. bits in $0348-$034B; all four
$FF -> $034C = $FF (the exit, 39:8F74). CE58 (every new stage) clears the bitmap; a death (CD4C) keeps
it. No RAM byte with the flags.asm "rematch flags" was found. EXIT STAGE keeps $0348-$034B (mm6_exit.c).
Treat MM6's capsules as a reference, not a building block (see 3).

### Checkpoints / continue inside a castle
Same as any stage: mid-stage checkpoints set $0684-$0686; death ($F0 = 2) reloads at CD4C keeping them;
game over goes through F2B4 and (fortress) straight back into the same stage via the map; CD49 clears
them. MM6's password ($0692-$0696, 3F:F3CC) holds no fortress progress [? not decoded, but it is only
5 bytes of RM / item bits].

### What ends the game
Stage $0F's final fight leads to the ending; it never comes back through CD97 (INC $51 to $10 would
show the stage select). The ending's last screen waits for Start and `JMP RESET` at 3B:8B57-8B60.
[?] Exact entry into the ending from the Wily Capsule's defeat not traced.

## 2. How a crossover stage is played today

### Slot: MM6 stage 0 (Blizzard Man), $51 = 0 always
- `mm6_select.c:532-543` `on_choose` (hook 3F:F18A, `STA $51`): a crossover cell calls
  `mm6_crossover_choose(k)` and sets A = 0, so `$51 = 0`. MM6's own page: A == 0 plays the QA stage
  (`--mm2-stage`, `mm6_crossover_qa_stage()`), otherwise `choose(-1)` (stock).
- `mm6_crossover.c:1053-1069` `mm6_crossover_choose(k)`: replaces 39 bytes of stage 0's slot with
  qualified PRG read overrides (`cyc_mod_set_prg_read_override`), sets the MM4/MM5/MM1 TSA bank
  aliases (`tsa_game_aliases`), the object list / BG CHR / MM4 config read redirects
  (`set_list_window`, 1029-1048), the intro (`mm6_intro_choose`) and enemy banks
  (`mm6_enemies_choose`), then `s_current = k` (line 37: a C static, saved by the `mm6.crossover`
  savestate record, 1457-1472, one byte, 0xFF = stock; reapplied on load via choose()).
- The 39 slot bytes (`mm6_crossover.c:1273-1290`, filled per stage at 1296-1370): 0-6 stage tables
  3E:DF21-DF81 (map/TSA bank aliases, CHR set), 7-8 palette pointer 37:9015/9115, 9-11 object list
  3A:80BF/80CF/80DF, 12-13 intro text pointer 3C:8606/860E, 14-15 door cell Y 3E:D456/D488,
  16 boss type made after the intro 31:9D43, 17-18 boss palette set $64 37:9064/9164, 19 victory
  "wait for Y >= $B4" 3F:F9B1 (0 = none), 20-23 intro drop probes 31:9BAA-9BAD, 24 weapon-get
  stand-in 3F:F700, 25-32 weapon-get name 3D:A944-A94B, 33 teleport-in floor test Y 3F:E092
  (updated per page each frame by `mm4_beam`, 976-990), 34 tile remap row 3E:DAFF, 35-37 conveyor
  speeds 38:8A51/8A5E/8A63, 38 boss walk-in stop x 3F:FA3A (`boss_walk_x`, 993-1003).
- Crossover numbering (`k`, `mm6_bosses` mask bit): 0-7 MM2, 8-15 MM3, 16-23 MM4, 24-31 MM5, 32-37 MM1
  (`MM6X_STAGES` 38, `mm6_crossover.h`; `mm6x_game_of(k)` treats every k >= 32 as MM1).

### Boss room -> fight -> weapon -> back to the select
MM6's own flow with stage 0's numbers swapped (see `mm6_bosses.c:1-12`):
1. Boss door: MM6's door code with the converted door Y (slots 14-15); walk-in until x >= slot 38;
   checkpoint `$0684 = $57 - 1` (3F:FA1C).
2. Boss room scroll config $0A -> 3F:F946 runs the fight: intro object $93 in slot 8 (drop with slots
   20-23, then makes boss type slot 16 with palette slots 17-18; `mm6_enemies.c` runs the boss AIs).
3. Death -> `F523` (hook `mm6.boss.beaten`, `mm6_bosses.c:68-77`: answers from the crossover mask
   when `$51 == 0`), victory jingle, F9C6 walk skipped (`mm6.boss.victory-walk`, 95-99, slot 19 = 0),
   3F:F4E7 (`mm6.boss.record`, 53-65): sets bit k in `s_beaten`, grants the weapon(s), RTS (Blizzard
   Man's $0692 bit is never set).
4. Teleport out -> $F0 = 1 -> CD97: $51 = 0 has no bit 3 -> 3F:F6FB weapon get (`mm6.boss.weapon-get`,
   80-89: shows weapon `mm6_bosses_weapon(k)`) -> 3F:F2B4 password screen (`mm6.save.password-shown`:
   writes the save, `mm6_save.c:159`) -> continue menu -> $11 = 0: CD41 stage select (beaten cell
   shows Mega Man's face: `mm6_select.c:398-401`, 466-489); else CD49 same stage again.

`mm6_bosses_beaten()` (`mm6_bosses.c:101`) is a C static saved in the `mm6.bosses` savestate record
(5 bytes, 105-118; validator accepts 1-8). The progress file (`mm6_save.c`, version 8): $0692-$0696,
E-tanks, beaten bits 0-31 (file bytes 11-14), MM5 letters, W/M tanks, byte 18 = bits 32-37 + Magnet
Beam, collected tanks. Nothing about fortresses.

QA: `--mm2-stage NAME` (`mm6_crossover.c:143`) puts k in the Blizzard cell of MM6's page;
`--mm2-checkpoint F:PAGE` (103-110, applied in `mm6_crossover_frame` 115-140) pokes `$0684 = PAGE`,
$0685/$0686 = 0, lives 9 at frame F, so the next respawn starts on that page.

### The MM2 select page's centre cell today
`mm6_select.c`: `k_mm2_stage[4] = -1` (56), `draw_page` skips cell 4 (427), so MM6's own centre (Mega
Man's face sprites) shows on every page; `playable()` (491-496) is false for cell 4 except on MM6's
page, and `on_input` (516-530, hook 3F:F13A) strips A/Start there. Even if the press got through,
stock code would read $F22E+5 = $FF and, with MM6 bosses left (`$05C8 != 0`), ignore it; with all
MM6 bosses beaten it would start **Mr. X Fortress 1** ($51 = 8), so `on_choose` alone cannot catch it.

## 3. Where a fortress can hook in

### Option A: reuse MM6's fortress slots ($51 = 8-15) — not recommended
Pros: CD97's own chaining, map, no-refill, no weapon get. Cons: every crossover hook and override keys
on `$51 == 0` (`mm2_stage()` in `mm6_bosses.c:45`, the 39 slot bytes are stage 0's table entries,
`mm6_enemies.c`, intro, weapons); the select skip at F0F2 needs `$05C8 == 0` (all MM6 bosses beaten);
the castle map draws MM6's Mr. X / Wily castle and paths from `$51 & 7`; the stage tables are 16 wide
so only MM6's own 8 fortress ids exist; overriding them means a second set of 39 overrides per slot.

### Option B (recommended): own chain on stage 0's slot
Keep `$51 = 0`, add a fortress state (current Wily stage index, "in fortress" flag, refight done bits)
in a savestate record (e.g. extend `mm6.crossover` to 2-3 bytes, validator accepting the old 1-byte
form) or in spare NES RAM [? no free RAM byte identified; `mm6_weapons.c:10` notes $0688+ is full].
Hook points:
1. **Entry: centre cell of the MM2 page.** `playable()` true for (page 2, cell 4) when
   `(mm6_bosses_beaten() & 0xFF) == 0xFF`; make 3F:F17E return a non-negative stage for the centre,
   either a read override of 3F:F233 (= F22E + 5) to $00 while page 2 is shown, or a hook at 3F:F17E /
   F183; then `on_choose` (F18A) sees cell 4 and chooses the first Wily stage. Draw a Wily-castle
   picture in cell 4 (`draw_page` currently skips it).
2. **Skip the boss intro for fortress stages:** hook 3F:F193 / F1A8 (far call $03 = 3C:80C5) when a
   fortress stage is chosen; optionally show our own castle map there.
3. **Chaining: hook 3E:CD84 (`LDA $F0` after the play loop).** When in a fortress and `$F0 == 1`:
   `mm6_crossover_choose(next)`, do CD49's clears ourselves (ECE58 list above, including CE4A's
   $0340-$035F, which holds the crossover switch state), and set `$F0 = 2`: stock code then JMPs CD4C
   and loads the next stage with no weapon get / password / select (lives untouched: they are only
   decremented on death at 38:8E8A). Skipping CD49 also skips the weapon refill, as MM6's fortress
   does; refill or not explicitly per MM2's rule [? check MM2's Wily behaviour]. Hooks can only skip
   a body (return 1 = RTS) or edit registers / RAM, not set PC (`CycModRegs.pc` is read only,
   `nesrecomp/runner/cyc/cyc_mod.h:179-182`), hence the `$F0` trick. After the last stage: end
   sequence of our own (or MM2's), then e.g. `$F0 = 1` with the fortress flag cleared to fall back
   to the normal path.
4. **Game over inside:** F2B4 + menu; CONTINUE ($11 != 0) -> CD49 restarts the current fortress stage
   (s_current unchanged: right, as MM2). STAGE SELECT ($11 = 0) -> CD41 leaves the fortress; clear the
   fortress flag there (`mm6.save.select` already hooks CD41) or suppress the choice as MM6 does
   (3C:805F). Death with lives left ($F0 = 2) already works (same stage, checkpoint kept).
5. **Boss defeat in a Wily stage:** F523 / F4E7 hooks already handle any `s_current`; give Wily stages
   their own k (38-43 fit the 64-bit mask) with `mm6_bosses_weapon(k) == 0`, or skip `on_record` for
   them. New boss AIs (Mecha Dragon, Picopico-kun, Guts Tank, Boobeam Trap, Wily Machine 2, Alien) and
   their boss-room configs are the big work items; Boobeam needs Crash Bomber.

### Refight room (MM2 Wily 5)
MM6's capsules: 8 `$D5` objects on Wily 3 page 8, rooms on pages 9-$10, mechanism not traced [?];
their targets are MM6 rooms of MM6's own Wily 3 map, so they cannot point at a converted MM2 layout
without reimplementing them. Two workable designs:
- **In-stage hub (faithful):** convert MM2 Wily 5's teleporter room and boss rooms as pages of the
  Wily 5 crossover stage; a crossover object per teleporter (mm6_enemies framework) warps to room i by
  the same means as `--mm2-checkpoint` (set `$0684` and force a reload, or MM6's scroll exits) [?];
  per room, swap slot 16 (boss type), 17-18 (palette), 20-23 (probes) by page, the way `mm4_beam`
  rewrites slot 33 each frame (host policy, derived from the page, so savestate-safe); `on_record` must
  mark a refight bit instead of a weapon, and the boss death must not end the stage (38:9208 sets
  $F0 = 1: intercept it at CD84 and reload the hub page with the refight bit set).
- **Chain of mini-stages (simplest):** the hub is a crossover stage; each teleporter chains (hook 3) to
  RM stage k loaded at its boss page (`$0684` = boss page, as `--mm2-checkpoint` does) with a
  "refight" flag so `on_record` / weapon get are skipped and CD84 chains back to the hub page. Reuses
  every existing boss room, intro and AI unchanged; the rooms are the RMs' own, not MM2 Wily 5's.

## 4. Risks
- **`$51 == 0` everywhere:** `mm2_stage()` and the stage-0 overrides; keep fortress stages on stage 0.
- **Range checks on k:** ~300 comparisons like `k >= 32` (MM1), `k < 8` (MM2), `k >= 16` across
  `mm6_crossover*.c`, `mm6_enemies*.c`, `mm6_weapons.c`, `mm6_select.c`, `mm6_tanks.c`;
  `mm6x_game_of(k)` says MM1 for any k >= 32; arrays sized `MM6X_STAGES` (`s_tsa_copy` is 8 KB per
  stage). New k 38+ needs an audit or an explicit `is_mm2_wily(k)` path.
- **MM2 data:** Wily 1-5 share data banks with Heat..Quick (`stage & 7`, `mm2/DATA_REFERENCE.md`
  "Stage Data Format"); their rooms start around screen $16-$18 of the bank, while `mm2_rooms()`
  (`mm6_crossover.c:180`) walks from screen 0 to the first boss exit. MM6 pages max 32
  (`--mm2-checkpoint` rejects > 31).
- **8 fixed MM6 slots:** `$05C8` counts only MM6's 8 bosses ($0692 bits via F6AF/F6B7); F0F2's skip,
  F183's centre check, and 3B:BA3F's refill all assume MM6's ids; the weapon-get / password run only
  through CD97.
- **Save format:** version 8 has no fortress bits; "MM2 castle cleared" (or Wily boss bits 38-43)
  needs version 9 (`mm6_save.c`, file byte layout 17-27). MM6 itself saves no mid-castle progress.
- **Savestates / rewind / netplay:** chain index, refight bits and "in fortress" must be in NES RAM or
  a versioned savestate record (as `s_current` / `s_beaten` are), never a bare C static; read
  overrides changed mid-stage must be recomputed from saved state on load (`ss_set` -> choose()).
- **Hooks:** 171 `[[mod_function_hook]]` entries of the engine's 256; each new one needs addr +
  length + crc32 in `game.toml`. Mid-function hook semantics for `return 1` (RTS of the enclosing
  recompiled function) [? confirm before relying on it at CD84].
- **Stock regression:** all new hooks must be no-ops unless a crossover fortress is active
  (`tools/crossover/qa/stock_regress.sh`), and MM6's own centre cell must still start Mr. X.
