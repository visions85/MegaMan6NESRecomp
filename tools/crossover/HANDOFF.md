# Mega Man 6 Crossover: handoff for the next agent (2026-12-09)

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
- Headless QA: `--headless --frames N --input route.txt --screenshot out.png --shot-every K`,
  `--mem-frame F --mem-out mem.txt`, `--save-state F:file` / `--load-state file`, `--mm2-checkpoint 2440:PAGE`
  (+ route line `2450 POKE 03E5 80`) jumps to a page; `FRAME HOLD 03E5 1B` keeps HP full (start it after the POKE, or the jump never happens; `UNHOLD` ends it). Env:
  `MM6_ENEMY_TRACE=1`, `MM6_WPN_BEATEN=<hex 64-bit mask>` (all: `FFFFFFFFFFFF`), `MM6_WPN_MAGNET=1`, `MM6_WPN_EQUIP=<1-49>` (keep that weapon equipped),
  `--weapon-cycle on` (L/R cycle weapons).
- **Regression rule:** the stock MM6 stages must stay pixel-identical. Durable suite (2026-12-09):
  `tools/crossover/qa/stock_regress.sh NEW_BIN REF_BIN OUT_DIR` runs `tools/crossover/qa/routes/mm6-<stage>.route`
  (title -> select -> each of the 8 MM6 stages, then run/shoot/jump) for 4000 frames on both binaries and compares
  168 screenshots (~10 s). Reference binary: build commit `d4cf439` (or the last verified commit) in a
  `git worktree` with `nesrecomp`/`recomp-ui` symlinked to this checkout's.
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
- Committed: `d4cf439` "Mega Man 1 Robot Masters, weakness chart, MM5 set pieces" (local only, not pushed).
- **Uncommitted, verified by the last session** (combined build: stock MM6 168/168 identical, all 38 stages start,
  all six MM1 bosses end with the right weapon, Cut Man beaten with Super Arm blocks):
  the MM1 polish pass. Crazy Razy's grenade `$1A` and MM1's damaging explosion `$1B` as real kinds; MM1 closed
  shields use the shot up (`en1_clank`); the teleport-in freeze; MM1's per-type freeze rules; Elec Man's floor closing
  as MM1 does it, with the climb-in; Guts Man's horizontal shake and stun hop; Elec Man's beam scatter quirk; and
  `tools/crossover/mm1/MM1_DAMAGE_CHECK.md` (every MM1 enemy and boss takes MM1's damage from every MM1 weapon).
  Files: `src/mm6_boss1_{elec,guts}.c`, `mm6_crossover1.{c,h}`, `mm6_enemies.c`, `mm6_enemies_ai.h`,
  `mm6_enemies_data.h`, `mm6_enemies1_{bomb,common,elec,guts,ice}.c`, `gen_enemy_data.py`.
- **Uncommitted, checked 2026-12-09** (made by another session): MM5 child damage tables (`hits5` / `hits_self`
  moved from `mm6_enemies5_charge.c` into `src/mm6_enemies5_shots.h`, used across `src/mm6_enemies5_*.c`), Gyro Man's
  blades behind the BG (`mm6_boss5_gyro.c`, `$03B7` bit 5), `tools/crossover/package_macos.sh`. Code reviewed (no ROM
  tables), stock 168/168, all 8 MM5 stages identical to `d4cf439` over 8000 frames of a run-right route (which hits
  none of the changed children: their new damage is not route-tested). The packaging script has not been run.
- `shots/` is stray QA output: never commit it.

## What remains
2. **Elec Man's floor: done 2026-12-09 (e189045).** The floor's ladder cells (MM1 override record 18, type 1)
   are switch group `SW_ELEC_FLOOR` (8) in `src/mm6_crossover.c`: ladder for the climb-in, solid once
   `elec_room` (`src/mm6_crossover1.c`) has drawn the last door entry, back to ladder off the boss page.
   `mm6x1_door3_input` and the put-back hack are gone. MM6's boss intro object `$93` waits in `on_object`
   (`src/mm6_enemies.c`) until `mm6x1_elec_floor_closed()`, with the pad cleared meanwhile (MM1's world freeze),
   so Elec Man drops in after the floor closes. Also fixed: MM6 set the restart page to the open ladder shaft
   (boss page - 1), where the respawn beam fell forever (softlock after dying to Elec Man); it is now
   checkpoint 2 (page 20). Test: `tools/crossover/qa/routes/elec-floor.route` (args in its header).
4. **Small MM1 gaps: done 2026-12-09 (076db60).** Ice Slasher's freeze now also writes MM1's
   shot hit (parity frames, `wpn_hit`), so the hit sound $1B / pending-damage step run (`src/mm6_wpn1_ice.c`).
   Super Arm missed Elec Man's room blocks because MM6's wider body stops 12 px from them: `in_front`
   (`src/mm6_wpn1_arm.c`) also probes at x +-12; lift and throw checked. Gabyoall is not a gap: the MM1 oracle shows
   a standing same-floor buster shot passing through it there too (shot y 180, Gabyoall y 188). Checked working:
   Sniper Joe's shield clank (Bomb page 19, from his step), Crazy Razy with the player on his left (legs walk in,
   turn to $29 and release the body, heads shot down with drops). Left as a deliberate limit: Guts Man's
   downward shake is shown as upward (MM6's mirroring blanks the screen otherwise). New QA env `MM6_WPN_EQUIP=k`
   keeps weapon k equipped (routes cannot press L / R; pair it with `MM6_WPN_BEATEN`).
5. **Older known gaps:** boss contact damage during stun (MM5 has none); limits of the inverted gravity (no standing on objects, Rush or ladders while flipped); MM5 Stone Man's
   M-tank is on a screen the converter drops; the charged MM6 buster does 3x MM1's buster damage on MM1 enemies
   (a deliberate crossover choice, keep unless the user says otherwise).
6. **Not started, possible next goals** (ask the user): Wily / fortress stages for the other games; pushing the
   branches; (macOS app: done 2026-12-09, see above; older-macOS / Intel builds would need the libraries built
   from source with a deployment target); growing `tools/crossover/qa/` (routes per crossover stage).
