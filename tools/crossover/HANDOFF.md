# Mega Man 6 Crossover: handoff for the next agent (2026-12-09, updated)

## What the project is
A recomp-only C mod of Mega Man 6 (`/home/david/code/mega-mega-man/MegaMan6NESRecomp`, branch
`crossover/mm2-mm4`). It puts the Robot Masters, stages, weapons and music of Mega Man 1-5 into MM6's engine,
alongside MM6's own eight. Everything from the other games is read at run time from the player's own ROMs
(`--mm-rom-dir DIR` or `--mmN-rom FILE`); the source holds only offsets and decoded numbers.

Crossover stage numbers (`Obj.stage`, `mm6_bosses` mask bits):
| range | game | stages |
|---|---|---|
| 0-7 | MM2 | Heat Air Wood Bubble Quick Flash Metal Crash |
| 8-15 | MM3 | Needle Magnet Gemini Hard Top Snake Spark Shadow |
| 16-23 | MM4 | Bright Toad Drill Pharaoh Ring Dust Dive Skull |
| 24-31 | MM5 | Gravity Wave Stone Gyro Star Charge Napalm Crystal |
| 32-37 | MM1 | Cut Ice Bomb Fire Elec Guts |

Every one of these stages is playable from the stage select (one 3x3 page per game, MM1-MM6), with its enemies,
gimmicks, music, boss intro, boss fight and weapon. The weakness chart (`src/mm6_weak.c`,
`tools/crossover/bosses/WEAKNESS_CHART.md`) makes every boss weak to one weapon of each game.

## Layout of the code
- Stage converters: `src/mm6_crossover.c` (MM2/MM3, the shared install / collision / ladder code),
  `mm6_crossover4.c` (MM4 + MM5 format), `mm6_crossover5.c` (MM5), `mm6_crossover1.c` (MM1, incl. its gimmick
  runtime and Elec Man's floor); `mm6_gimmick1.c` (MM1 appearing blocks, fire pillars, Guts lift).
- Enemies and bosses: framework `src/mm6_enemies.c` + `src/mm6_enemies_ai.h` (its top comment documents every
  game's conventions: read it first); generated kinds `src/mm6_enemies_data.h` from
  `tools/crossover/enemies/gen_enemy_data.py`; AIs `src/mm6_enemies<N>_<stage>.c`, bosses `src/mm6_boss<N>_<boss>.c`
  (MM2 ones have no digit). Notes: `tools/crossover/enemies/MM6_OBJECT_NOTES.md`.
- Weapons: `src/mm6_weapons.c` (+ `_data.h` from `tools/crossover/weapons/gen_weapon_data.py`), one file per
  weapon `src/mm6_wpn*_*.c`; notes `tools/crossover/weapons/MM6_WEAPON_NOTES.md`.
- Others: `mm6_music.c` (each game's own sound driver), `mm6_select.c`, `mm6_intro.c`, `mm6_save.c` (save v8),
  `mm6_tanks.c` (E/W/M tanks), `mm6_layer4.c` (split-screen BG layer), `mm6_gravity5.c`, `mm6_jetski5.c`,
  `mm6_train5.c`, `mm6_wname.c`, `mm6_host.c` (command-line options). Hooks into MM6's code are declared in
  `game.toml` (`[[mod_function_hook]]`, addr + length + crc32).
- Per-game research (from each game's code; exact numbers, offsets, no ROM bytes): `tools/crossover/mm1/`,
  `bosses/` (MM2), `mm3/`, `mm4/`, `mm5/`. Disassemblies (read-only, never build them into a ROM):
  `/home/david/code/mega-mega-man/{mm1-plasticsmoke,mm1-lsmmega,mm2,mm4,mm5-lsmmega,mm6-rl}`.
- Engine: `nesrecomp/` (branch `mod/crossover-engine`; the mod uses `cyc_mod_*` APIs: expanded PRG + bank aliases,
  PRG read overrides, `cyc_mod_io_write`, function hooks up to 256).
- Launcher/menu UI: `recomp-ui/` (branch `mod/crossover-assist-bindings`). Both submodules track the visions85 forks
  (`fork` remote; `origin` is upstream: mstan/nesrecomp, RetroPortingToolKit/recomp-ui). An engine or UI change is
  committed and pushed in the submodule first, then the submodule pointer in this repo.

## Build, run, test
```
cd /home/david/code/mega-mega-man/MegaMan6NESRecomp
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DNESRECOMP_ROM=/mnt/games/MiSTer/games/NES/1 US - G-Q/Mega Man 6 (USA).nes"
ninja -C build
build/MegaMan6Recomp "<MM6 ROM>" --mm-rom-dir "/mnt/games/MiSTer/games/NES/1 US - G-Q"
```
- `MM6_POS_LOG=1` prints the player every frame on a crossover stage (`[pos] frame xpage:x ypage:y hp ..
  pose .. flip .. pages N`, N = the stage's MM6 page count): the way to build and check routes (see
  `qa/routes/gravity-17-19.route`). `MM6X_LAYOUT=1` also lists stages whose boss walk-in stop was lowered.
- Headless QA: `--headless --frames N --input route.txt --screenshot out.png --shot-every K`,
  `--mem-frame F --mem-out mem.txt`, `--save-state F:file` / `--load-state file`, `--mm2-checkpoint 2440:PAGE`
  (+ route line `2450 POKE 03E5 80`) jumps to a page; `FRAME HOLD 03E5 1B` keeps HP full (start it after the POKE, or the jump never happens; `UNHOLD` ends it). Env:
  `MM6_ENEMY_TRACE=1`, `MM6_WPN_BEATEN=<hex 64-bit mask>` (all: `FFFFFFFFFFFF`), `MM6_WPN_MAGNET=1`, `MM6_WPN_EQUIP=<1-49>` (keep that weapon equipped),
  `--weapon-cycle on` (L/R cycle weapons).
- **Regression rule:** the stock MM6 stages must stay pixel-identical. Durable suite (2026-12-09):
  `tools/crossover/qa/stock_regress.sh NEW_BIN REF_BIN OUT_DIR` runs `tools/crossover/qa/routes/mm6-<stage>.route`
  (title -> select -> each of the 8 MM6 stages, then run/shoot/jump) for 4000 frames on both binaries and compares
  168 screenshots (~10 s). Reference binary: build commit `d4cf439` (or the last verified commit) in a
  `git worktree` with `nesrecomp`/`recomp-ui` symlinked to this checkout's (or `git submodule update --init`;
  configure it with the `-DNESRECOMP_ROM=...` above or cmake stops).
- **Crossover regression (2026-12-10):** `tools/crossover/qa/crossover_regress.py NEW_BIN REF_BIN OUT_DIR
  [--only stage,..] [--keep]` runs every `routes/x-*.route`: the 76 `x-<stage>-start` / `x-<stage>-boss` plus the hand-written
  set pieces and checks `x-charge-train10` / `-25`, `x-wave-jetski`, `x-wave-shaft`, `x-wave-bubbles`, `x-star-meteor`, `x-charge-bomb`,
  `x-crystal-bomb`, `x-gyro-lift`, `x-gravity-climbs` (each route's first line `# args:` holds its options) on
  both binaries, a screenshot every 250 frames, ~3 min on 12 cores; prints
  per differing route the first frame that differs and keeps only those screenshots (~8 MB a route; /tmp is a RAM
  disk). Same binary twice = all identical (deterministic). start: from the stage start, hp and lives held, run right
  shooting and jumping; boss: `--mm2-checkpoint` on the boss page (or the page before it: walks in through the
  door), turns and shoots both ways. `tools/crossover/qa/gen_crossover_routes.py [--only ..]` rewrites them and
  picks each boss page by trying the last 6 pages with `MM6_ENEMY_TRACE` until the boss takes a hit (~1 min);
  rerun it when a stage's layout or boss changes, then rebuild the reference from the same routes. A difference is
  not a failure by itself: check the screenshots and say which change explains it.
- macOS test build on the user's MacBook (ssh `macbook`): sync with
  `rsync -a --delete --exclude=/build --exclude=/build-mac --exclude=/shots --exclude=/build.log --exclude=/configure.log --exclude='.git' --exclude='*.o' ./ macbook:mm-build/MegaMan6NESRecomp/`
  then `ninja -C build-mac` there (Homebrew: `eval "$(/opt/homebrew/bin/brew shellenv zsh)"`). **Never drop
  `--exclude=/build-mac`.** `tools/crossover/package_macos.sh [--dmg]` (run on the Mac) makes a self-contained
  `~/Applications/Mega Man 6 Crossover.app` (+ `build-mac/Mega Man 6 Crossover.dmg`): the Homebrew dylibs
  (SDL2-compat + its dlopen'd SDL3, freetype, harfbuzz and deps) are copied into `Contents/Frameworks` and
  relinked to `@rpath`, ad-hoc signed. Nothing is written into the bundle: `src/mm6_macos.c` overrides
  `SDL_GetBasePath` with `MM6_BASE_DIR`, which the launcher sets to `~/Library/Application Support/Mega Man 6
  Crossover` (config, mods/state.toml, saves, diagnostics via `NESRECOMP_DIAGNOSTICS_DIR`, last-run.log;
  assets/ and mods/packages/ relinked into the bundle each launch). ROM folder: `MM6_ROM_DIR`, the remembered
  `rom-dir`, `ROMs/` there, `~/mm-roms`, else a one-time folder prompt. Limits: arm64 only, and the minimum
  macOS is whatever Homebrew's bottles were built for (27.2 on this Mac); not notarized (right-click > Open).
- CRT shaders (2026-12-09): `shaders/crt.glsl.in` (original, one pass) -> CMakeLists makes 5 variants (CRT Classic /
  Curved / Consumer TV / PVM, Scanlines) in `<build>/shader-presets`, staged as `assets/shaders` (launcher Shader list).
  The engine's shader path (`nesrecomp/runner/cyc/cyc_shader.c`) gained a GL 2.1 / GLSL 1.20 path (macOS's
  legacy context: no VAO / sampler objects) and sets libretro's `MVPMatrix`. Test a shader without a display:
  `xvfb-run -a build/MegaMan6Recomp ROM --config X.ini --window-input route --exit-after N --present-out out.png
  --present-every N-1` with `NESRECOMP_NO_LAUNCHER=1` and `Shader = assets/shaders/<name>.glsl` under `[Display]`.
- macOS engine/UI fixes (2026-12-09, in the forks):
  - Browse buttons hung with a beach ball: tinyfd's osascript dialog opened behind the game. `recomp-ui`
    `src/common/launcher_files.c` now uses NSOpenPanel / NSSavePanel / NSAlert via the ObjC runtime (dlsym).
  - The L3+R3 in-game menu was a blank half-size box on Retina: `nesrecomp/runner/cyc/cyc_ui_imgui.cpp` sets the
    render scale to `DisplayFramebufferScale` around `ImGui_ImplSDLRenderer2_RenderDrawData`.
  - Upstream PRs (opened 2026-12-09, each a branch off upstream master on the fork; watch for review):
    mstan/nesrecomp#186 (HiDPI menu, branch `macos-hidpi-ingame-menu`), mstan/nesrecomp#187 (GL 2.1 shaders,
    `macos-gl21-shader-path`), RetroPortingToolKit/recomp-ui#271 (pickers, `macos-native-file-pickers`).
    If they merge, the forks' crossover branches can later rebase onto upstream without conflicts there.
- Testing the Mac app from here: run the bundled binary over ssh with `NESRECOMP_NO_LAUNCHER=1 MM6_BASE_DIR=<Support>
  NESRECOMP_DIAGNOSTICS_DIR=<tmp>` (without the last one the engine writes `Contents/MacOS/diagnostics`, which breaks
  the signature) and `--present-out` / `--present-every`. A window opens on the user's screen. Open the menu with
  `--virtual-pad` (`900 leftstick+rightstick` / `930 -`) and the user's config (it binds the menu to L3+R3; it is
  fullscreen, which also gives the pad focus); the menu pauses the game, so `--exit-after` never ends: kill the
  process. The user's display renders 6400x3600 (captures ~69 MB): shrink with `sips -Z 1400` before copying.

## Rules the user set
- Commit only when asked; push only when asked (to the visions85 forks via the `fork` remote).
- Never put ROMs or ROM bytes in the repo or send them anywhere; read at run time, record offsets. Subagents often
  copy ROM tables into source: grep their output for long hex arrays before accepting it.
- Don't send Capcom art to external services. Don't run `find` over `/mnt/games` (ROMs:
  `/mnt/games/MiSTer/games/NES/1 US - G-Q/`). Building a disassembly into a ROM image was denied: don't retry.
- zsh: guard every `rm` with `"${VAR:?}"`, `setopt nullglob` before globs. `local-ask` only for skimming big logs.
- State that changes during play lives in NES RAM or versioned savestate records, never C statics (savestates,
  rewind, netplay). New hooks must also be declared in `game.toml`.
- The user often follows over Remote Control: end with a complete answer and an explicit question when something
  is pending. If a subagent was denied permission, tell the user; don't do it for the subagent.

## State of the tree
- Everything is committed and pushed: branch `crossover/mm2-mm4` is in sync with `fork/crossover/mm2-mm4`
  (submodules: `nesrecomp` `mod/crossover-engine`, `recomp-ui` `mod/crossover-assist-bindings`, both on the forks).
  Since `d4cf439`: `e189045` (Elec Man's floor, MM1 polish pass, MM5 child damage tables, Gyro blades behind the BG,
  QA suite), `076db60` (Ice Slasher hit, Super Arm at MM6 contact, `MM6_WPN_EQUIP`), `4e0aadf` (macOS app bundle and
  DMG), `d216997` / `e19b0ad` (macOS pickers, HiDPI menu), `12bf16f` (CRT shaders), then HANDOFF updates.
- Reference binary for `stock_regress.sh`: the newest commit you have verified (stock 168/168 was last checked
  against `d4cf439`).
- `shots/` is stray QA output: never commit it.

## Done (2026-12-09)
- **Elec Man's floor (e189045).** The floor's ladder cells (MM1 override record 18, type 1) are switch group
  `SW_ELEC_FLOOR` (8) in `src/mm6_crossover.c`: ladder for the climb-in, solid once `elec_room`
  (`src/mm6_crossover1.c`) has drawn the last door entry, back to ladder off the boss page. MM6's boss intro object
  `$93` waits in `on_object` (`src/mm6_enemies.c`) until `mm6x1_elec_floor_closed()`, with the pad cleared meanwhile
  (MM1's world freeze), so Elec Man drops in after the floor closes. The restart page after dying to Elec Man is
  checkpoint 2 (page 20), not the open ladder shaft (that softlocked). Test: `tools/crossover/qa/routes/elec-floor.route`.
- **Small MM1 gaps (076db60).** Ice Slasher's freeze also writes MM1's shot hit (`src/mm6_wpn1_ice.c`); Super Arm's
  `in_front` (`src/mm6_wpn1_arm.c`) also probes at x +-12 for MM6's wider body. Gabyoall passing a standing
  same-floor shot is MM1's own behaviour (checked against the MM1 oracle). Checked working: Sniper Joe's shield clank,
  Crazy Razy from the left.
- **MM1 polish pass, MM5 child damage tables, Gyro Man's blades behind the BG** (e189045): see the commit message.
- **macOS app** (4e0aadf and later): see "Build, run, test".

## What remains
1. **Known gaps:**
   - Fixed 2026-12-10: MM5 bosses have no contact damage while stunned (`src/mm6_enemies.c` after the AI:
     class 1 -> A, 6 -> 0 while `$0640`; checked on Gravity Man: overlap 5 hp unstunned, 0 stunned).
   - Fixed 2026-12-10: ladders while flipped (`src/mm6_gravity5.c`, hooks ladder-in/-no/-y, ltop/-off/-pose).
     This was a progression blocker: Gravity's screen 17 -> 18 shaft is an upside-down ladder (top cell
     under it) that MM5 climbs flipped; also screen 3. Checked with `MM6_GRAV5_QA=1 --mm2-checkpoint
     2440:17`, RIGHT then UP: climbs into screen 18, gets off on its ceiling. Full route with the stage's
     own zones: `tools/crossover/qa/routes/gravity-17-19.route` (expected frames in its header; zone flip on
     17, ladder, spike notch on 18, spike shaft and the $07 unflip on 19, reaches screen 20 at 3918).
   - Kept (MM5 does the same): no standing on objects or Rush while flipped.
   - Fixed 2026-12-10 (found by the crossover suite): Pharaoh Man never came when entered through the boss
     door. MM6 walks the player in (3F:FA2E, no jumping) until x >= $40 before the intro; Pharaoh's room has a
     step at x $40, so he stopped at $38 forever. New PRG slot 38 (3F:FA3A, `boss_walk_x` in
     `src/mm6_crossover.c`) lowers the stop to the first wall above the floor when the door is at floor level
     (only Pharaoh: $37; Quick Man's room has a step too but its high door drops him over it). Their boss
     routes walk in from the page before, which also tests this.
   - Fixed 2026-12-10: a respawn could beam the player into a block. The teleport's floor-test Y (slot 33,
     3F:E092: no floor test at x $80 above it) followed the restart page $0684, but on a reload MM6 may set
     $0684 to another page (respawning on a boss page: the door page) while he beams in on his own; Spark's
     and Pharaoh's x $80 pillars were then passed through, and MM6's crush check (38:8836) killed him (the
     death routine 38:8E62 waits 240 frames, then HP $FF). `mm4_beam` now follows the player's x page $046F,
     and MM3 stages get it too (`mm3_beam_start_y(s, page)`; before, page 0's value on every page).
   - Fixed 2026-12-10: Wave Man's pipe ride showed a black screen for the 120-frame scroll from page 3 to 4.
     The ride skips MM6's player routine, which holds the camera follow, so a trigger touched at x $79 left the
     camera at $F9 on page 2; MM6's down transition (3E:D7AF) then drew page 4 into the nametable that was mostly
     off screen (x scroll $F9, vertical mirroring). `mm6_ski5_pipe` (`src/mm6_jetski5.c`) now finishes the
     follow as MM6's clamp (3E:DCFE) would when the camera is within $10 of the entrance's page. The rest of
     the ride (second scroll to page 5, exit on the elbow) was right; `x-wave-start` stops there because its
     run-right input can't climb on.
   - Checked 2026-12-10 (the Dec 7 fixes, by route): Charge Man's train drops (`x-charge-train10` / `-25`:
     off the car at x $F0, fade, reappears on the next page) and Wave Man's jet-ski run (`x-wave-jetski`:
     both wrapping rooms, the mid-boss, the jump-off, boss room page $1F by ~10600). Expected frames are in
     each route's header; the crossover suite runs them too.
   - Fixed 2026-12-10, a progression blocker: Wave Man's bubble lifts (pages 8 -> 9 -> 10, MM5 screens 8-10) could
     not be ridden up, so the stage could not be finished from its start (the suite's routes started past it).
     MM5 scrolls up when the player is above y 8 on a platform ($37: either bubble kind; fixed $CD57) and keeps
     the ridden platform through the scroll ($CE97 / $CEE0); MM6 scrolls up only on a ladder (3E:D5CD / D60E:
     $94 = 4, y < $0B) and deletes every object. `src/mm6_jetski5.c` (hooks `mm6.ski5.up-left` / `-right` and
     `-end`) shows $94 = 4 for that test while he stands on a rising bubble above y 8, and after the scroll
     puts a bubble of the same kind (kind B keeps its pop countdown) under him at the old x
     (`mm6_wave_bubble_ridden` / `_lift` in `src/mm6_enemies5_wave.c`, stage RAM bytes 8-10). The page-9 and
     page-10 spikes make it a hopping climb, as in MM5: `routes/x-wave-bubbles.route` (header lists the hops)
     goes from page 8 to page $12. With `x-wave-shaft` (start -> pipe -> page 5's shaft -> page 8) and
     `x-wave-jetski` (page 13 on) the whole stage is now covered by routes.
   - **Up-exit audit (2026-12-10):** every scroll object's climb exit (MM6 kinds 2 / 4) checked against a ladder
     in the page's top row (temporary `MM6X_UPAUDIT` print, not kept). Kind 4 is a climb *back* to a page the
     player fell from, so only kind 2 can block progress; the kind 2 exits with no ladder are all in MM5:
     Gravity pages 3, 5, 18 (falling up in reversed gravity: `x-gravity-climbs` covers 1-6, `gravity-17-19`
     covers 18), Wave 8-9 (bubbles, fixed above) and Gyro 19-20 (lift B). Gyro needed no code change, but is
     tight: on screen 20 he must step out from under the low platform, hop left onto the spiked platform's
     top beside it and walk to MM5's centre gap (x 112-143); holding the right edge dies on row 3's spikes.
     `routes/x-gyro-lift.route` goes page 18 -> 21. All other stages' climbs have ladders.
   - **Starting abilities (checked 2026-12-10, no change needed):** in one stage per game (Cut, Heat, Needle,
     Pharaoh, Gravity) Mega Man has Rush Coil at full energy on entry (`owned_by` k 17), slides (Down+A, pose
     $03) and fires MM6's charged shot ($0B after a 100-frame hold); Rush Jet / Marine and the MM2 items stay
     tied to their bosses, as in their games (MM5's Rush Jet comes with Gyro Man).
   - MM5 Stone Man's M-tank is on a screen the converter drops (user said leave it).
2. **Deliberate limits (keep unless the user says otherwise):** the full charge does 3x the buster on every
   game's enemies; Guts Man's downward shake is shown as upward (MM6's mirroring blanks the screen otherwise).
   **Crossover balance (2026-12-10, user's call)** so the charge matters in MM1-MM3 as in MM4/MM5, in
   `src/mm6_enemies.c`: `k_buster_hits` makes some MM1/MM2 one-shot enemies take 2-3 plain shots (Mambu, Blasters,
   Pepe, Changkey, Watchers; Tanishi, Pierobot, Blocky 3, Pipi, Petit Goblin; fodder stays 1; MM3 already matched),
   and MM1-MM3 Robot Masters take 1 per plain shot (`BB`: 28 shots, 10 charged, as MM4/MM5). Weapons unchanged.
   `MM6_ENEMY_TRACE=1` now also logs every hit (shot byte, hp before/after). Checked: Heat Man 1/3 per plain/charged
   shot; Pepe, Blasters, Changkey, Tanishi two shots (QA trick: `POKE 056C+slot 11` drops a shot into a slot's
   inbox). Play-checked 2026-12-10 with `tools/crossover/qa/hit_probe.py`: every listed MM1/MM2 enemy takes
   its 2 (Blocky 3, one per reassembly) plain shots and dies to one full charge; MM1 bosses 28 plain shots;
   MM3 bosses 28 plain / 10 charged (Needle, Magnet, Gemini, Top, Shadow; Snake / Spark 1 per shot until the
   x $80 respawn dies; Hard's "page-24 respawn loop" was a QA error: the stage has pages 0-23, and
   `--mm2-checkpoint` now refuses a page past the last one instead of hanging on READY). **Fixed then:** MM3 bosses died one shot early (O_HP is
   MM3 hp - 1 for MM6's bar, but the death check was `<= 0`): now `< 0` like MM1/MM4/MM5, and Gemini's
   split `hp >= 14` (MM3: below 15); Gemini now splits after 14 hits, as in MM3.
3. **MM5 child damage tables** (`src/mm6_enemies5_shots.h`): play-checked 2026-12-10 (hit_probe sweep of all
   MM5 pages, buster and Napalm Bomb; `hits5` now logs "hit5" lines under `MM6_ENEMY_TRACE`). 12 of 16 child
   types were hit and match their own MM5 rows (e.g. Napalm bubble $25 hurt though spawner $24 is all 0;
   rider $11 takes 3 from Napalm, its carrier's row says 2). The other four were checked 2026-12-10 with
   targeted routes: $39 meteor (`x-star-meteor`), $1A bomb (`x-charge-bomb`), $14 bomb (`x-crystal-bomb`), each
   killed by one buster shot as their MM5 hp says; $65 turret shot by `x-wave-jetski`'s trace.
4. **Upstream PRs, open with no review yet (checked 2026-12-09):** mstan/nesrecomp#186 (HiDPI menu),
   mstan/nesrecomp#187 (GL 2.1 shaders), RetroPortingToolKit/recomp-ui#271 (native pickers). If they merge, rebase
   the forks' crossover branches onto upstream.
5. **Not started, possible next goals (ask the user):** Wily / fortress stages for MM1-MM5; growing
   `tools/crossover/qa/` (a route per crossover stage); older-macOS / Intel builds (libraries built from source with
   a deployment target).
