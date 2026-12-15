# Mega Man 6 Crossover: handoff for the next agent (2026-12-11)

## What the project is
A recomp-only C mod of Mega Man 6 (`/home/david/code/mega-mega-man/MegaMan6NESRecomp`, branch
`crossover/mm2-mm4`). It puts the Robot Masters, stages, weapons and music of Mega Man 1-5 into MM6's engine,
alongside MM6's own eight. Everything from the other games is read at run time from the player's own ROMs
(`--mm-rom-dir DIR` or `--mmN-rom FILE`); the source holds only offsets and decoded numbers.
All six ROMs are required (user, 2026-12-14): `require_all_games` in `src/mm6_host.c` exits with status 1 at
power-on, listing what is missing (stderr `[remix]` + a message box in a window); the Mac launcher then forgets
its remembered folder. The select opens on MM1's page; page order MM1-MM6, then BOSS REMATCH.

Crossover stage numbers (`Obj.stage`, `mm6_bosses` mask bits):
| range | game | stages |
|---|---|---|
| 0-7 | MM2 | Heat Air Wood Bubble Quick Flash Metal Crash |
| 8-15 | MM3 | Needle Magnet Gemini Hard Top Snake Spark Shadow |
| 16-23 | MM4 | Bright Toad Drill Pharaoh Ring Dust Dive Skull |
| 24-31 | MM5 | Gravity Wave Stone Gyro Star Charge Napalm Crystal |
| 32-37 | MM1 | Cut Ice Bomb Fire Elec Guts |
| 38-43 | MM2 Wily | Wily 1-6 (MM2 stages 8-13; `mm6x_is_wily2(k)`, `MM6X_STAGES` = 44) |

Every one of these stages is playable from the stage select (one 3x3 page per game, MM1-MM6), with its enemies,
gimmicks, music, boss intro, boss fight and weapon. The weakness chart (`src/mm6_weak.c`,
`tools/crossover/bosses/WEAKNESS_CHART.md`) makes every boss weak to one weapon of each game, the MM2 fortress
bosses included (their own table in `mm6_weak.c`, indexed by MM2 boss_id 8-13). MM2's Wily Castle is playable
from the MM2 page's centre cell once its eight bosses are beaten (design: `tools/crossover/mm2/WILY_DESIGN.md`,
research `MM2_WILY.md`, flow `tools/crossover/FORTRESS_FLOW.md`).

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
- MM2 Wily Castle: `mm6_wily2.c` (unlock, chaining on clear, continue, Wily 5 hub capsules / gate / Machine
  rooms, `MM6_WILY2_CLEAR` / `_HUB` / `_TRACE` QA env), `mm6_scene2.c` (castle intro + Wily map, re-implemented
  in C inside MM6's castle-map screen 3B:BB4C), `mm6_ending2.c` (MM2's ending, frame-identical to MM2),
  fortress bosses `mm6_boss2w.c` (shared kinds, damage `b2w_hits` + themed picks, bar, BG canvas/layer, input
  lock `b2w_lock_input`) and `mm6_boss2w_{dragon,pico,guts,boobeam,machine,alien}.c`, `mm6_enemies2w*.c` (Big
  Fish, drippers). `mm6_exit.c`: the pause menu's EXIT STAGE (every stage, MM6's too) and fortress resume.
- Others: `mm6_music.c` (each game's own sound driver), `mm6_select.c`, `mm6_intro.c`, `mm6_save.c` (save v10),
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
build/MegaManNESRemix "<MM6 ROM>" --mm-rom-dir "/mnt/games/MiSTer/games/NES/1 US - G-Q"
```
- `MM6_POS_LOG=1` prints the player every frame on a crossover stage (`[pos] frame xpage:x ypage:y hp ..
  pose .. flip .. pages N`, N = the stage's MM6 page count): the way to build and check routes (see
  `qa/routes/gravity-17-19.route`). `MM6X_LAYOUT=1` also lists stages whose boss walk-in stop was lowered.
- Headless QA: `--headless --frames N --input route.txt --screenshot out.png --shot-every K`,
  `--mem-frame F --mem-out mem.txt`, `--save-state F:file` / `--load-state file`, `--mm2-checkpoint 2440:PAGE`
  (+ route line `2450 POKE 03E5 80`) jumps to a page; `FRAME HOLD 03E5 1B` keeps HP full (start it after the POKE, or the jump never happens; `UNHOLD` ends it). Env:
  `MM6_ENEMY_TRACE=1`, `MM6_WPN_BEATEN=<hex 64-bit mask>` (all: `FFFFFFFFFFFF`), `MM6_WPN_MAGNET=1`, `MM6_WPN_EQUIP=<1-49>` (keep that weapon equipped),
  `--weapon-cycle on` (L/R cycle weapons).
- **Regression rule:** MM6's own stages need not stay stock (user, 2026-12-11): mod features may change them,
  but every stock difference must be explained. Durable suite (2026-12-09):
  `tools/crossover/qa/stock_regress.sh NEW_BIN REF_BIN OUT_DIR` runs `tools/crossover/qa/routes/mm6-<stage>.route`
  (title -> select -> each of the 8 MM6 stages, then run/shoot/jump) for 4000 frames on both binaries and compares
  168 screenshots (~10 s). Reference binary: the last verified commit, e.g. `git archive HEAD | tar -x -C
  build-head/src`, symlink `nesrecomp`/`recomp-ui` to this checkout's, configure with the `-DNESRECOMP_ROM=...`
  above (or cmake stops) and `ninja -C build-head/b`. The stock routes play 4000 frames from each stage start, so
  they don't see the pause menu or Flame Man's late W-tank.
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
  `xvfb-run -a build/MegaManNESRemix ROM --config X.ini --window-input route --exit-after N --present-out out.png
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
  The latest big commit adds the castle endgames: MM2 Wily Castle, MM3 Gamma/Wily fortress, MM4 Cossack Citadel and
  Wily Castle, MM1 Wily Castle (see the "Done" sections below). `nesrecomp` `51d1b59` raises the savestate record cap
  from 32 to 64, which those endgames need.
- Hook budget: game.toml has about 218 of 256 hooks in use; about 38 are left for MM5's endgame.
- Reference binary for `stock_regress.sh`: the newest commit you have verified (stock 168/168 was last checked
  against `c1699a6` with the endgames commit applied).
- `shots/` is stray QA output: never commit it.

## Fixed (2026-12-13): widescreen jerk
- In widescreen the picture jumped sideways every few frames while scrolling (all stages; worst on crossover
  stages). Two causes in `src/mm6_world.c`: (1) drawing gave up whenever `$60` (MM6's pending column upload,
  set after every 8 px of scroll) was set, so those frames fell back to the centred 4:3 picture; drawing now
  ignores it (`mm6_world_geometry`, used by the wide spawn/cull hooks, still checks it). (2) stage data was read
  from the host's stock ROM copy, so crossover stages got slot 0's stock room bounds and no margin terrain; it now
  reads through new engine call `cyc_mod_prg_bank_read` (nesrecomp `cyc_mod.c/.h`: alias banks, read redirects,
  overrides). Checked: per-frame shift of presented 16:9 frames on Wood/Heat/Air/Flame; stock 168/168 identical.

## Done (2026-12-14): water bubble / splash tiles, weapon-get body colours (not committed)
- **Water effects** (`src/mm6_water.c`, hooks `mm6.water.pass` 3F:E1E1, `.obj` E2A9, `.done` E27A, `.full` E283):
  MM6's air bubble ($40) and splash ($72) draw tiles $B0-$BF from sprite bank $20, which only MM6's own water
  stages load (gfx set 8 = PRG bank 4 $8B00..). On crossover stages those tiles are enemy CHR, so they showed
  enemy pieces. Now each frame their OAM entries (noted per object at E2A9) get free tile ids in $A0-$FF (unused
  by other sprites this frame and the 2 before) loaded with MM6's tiles; ids go back after 3 frames unless a room
  upload rewrote them. Savestate record `mm6.water`. Checked: Bubble Man rings (page 12), splash (page 16,
  route = x-bubble-start's prefix + checkpoint 16 + RIGHT+A every 60 frames) matches stock Centaur Man's.
- **Weapon-get screen** (`src/mm6_weapons.c` apply_get_palette): after the flash the big Mega Man is BG tiles in
  BG palette 1, set by `$F7 + $0699` (sets $F8-$FF = 0F light dark darker). The crossover runs the screen with
  $0699 = 0 (set $F7 writes only sprite palette 3), so the body was black and only the face sprites showed. Now
  A = $F7 with W_GET set writes 0F + the crossover weapon's colours (dark - $10 as the darker). Checked on Bubble
  Lead; stock Blizzard Man's screen reached with `--mm2-checkpoint 2440:24` (no `--mm2-stage`) for comparison.
  All 49 weapons' resulting colours listed and non-black; screens played for Rolling Cutter (MM1; boss hp poked
  via `POKE 03E5+slot 01` on all slots, then the next hit kills), Bubble Lead, Needle Cannon, Flash Stopper, Gravity Hold.
  Crossover regression vs the old build: 196/207 identical, the 11 others are the water stages (Bubble, Dive, Star,
  Doc Bubble/Gemini, MM3 Wily 1, MM4 refights) where only the bubble / splash sprites changed; stock 168/168.

## Done (2026-12-13, HUB): the boss rematch room (not committed)
- **What**: crossover stage 67 (`MM6X_HUB`, banks 700-703), a four-floor, two-page-wide hall of 47 capsules
  (46 Robot Masters of all six games in a fixed shuffle, plus an exit), each in its own cubicle; reached from
  a 7th select page, BOSS REMATCH (between MM5 and MM6 in the page cycle). Design, decisions and QA:
  `tools/crossover/hub/BOSSROOM_DESIGN.md`.
- **Code**: `src/mm6_hub.c/.h` (layout from MM6's Wily 3 art, capsules, flow, record `mm6.hub`); converter
  `convert_hub` + hub branches (`mm6_crossover.c`: tsa bank, CHR window, list block, slot bytes, corridor page
  `s_corr`, `mm6_crossover_switch_id`); flow through `mm6_exit.c`'s CD84 / CDC3 hooks; `mm6_bosses.c` F523
  answers "not beaten" in a rematch; `mm6_select.c` page 7; `mm6_save.c` version 15 (bytes 33-39).
- **New hook**: `mm6.hub.boss-show` (3C:80C5). **Tested headless**: select page 7 -> hall; capsule -> Snake Man
  at page 24 -> fight -> win -> back, capsule dark; death -> back; all 8 MM6 stages load at their boss corridor;
  floor shafts up and down; the exit with all won -> select page 7.

## Done (2026-12-12, E4): MM4's castle-only enemies ($13 $43 $78 $B5 $B9 $C7 $CA $CE)

- **File** `src/mm6_enemies4x_ai.c` (lookup `mm6_ai4x_enemies`, ahead of S4's stand-in in `ai4_for`): $13 spring
  walker (3A:$91DF/$921E), $43 Eddie + $44 item (3B:$A2CD/$A3D5; the item becomes MM6's large life / weapon,
  1-UP or E-tank when it lands or is touched), $78 crawler (3B:$AF35), $B5 blinking blocks (3B:$B977; solid,
  their touch hurts through a one-frame contact child), $B9 hatch + $BA critter + $80 puff (3B:$B7C5/$B860),
  $C7/$CA ladder jaws (3B:$BA92), $CE spawner + $BE flier (3B:$B8C4/$B94E). Header comment has the details.
  MM4's anim counters are emulated per object (fixed $DCB7) and the frame held, so the pose is MM4's. Tables
  read from the MM4 PRG at run time. Children are spawned as the parent's kind (phase `(p & $C3) == $C1`) and
  take damage with their own MM4 type's tables (`hits_as`). No C statics (only the QA trace flag), no new hooks.
- **Shared-file edits** (small, tagged [E4]): `mm6_enemies.c` ai4_for (+1 entry); `mm6_enemies4x.c` weak
  `e4x_anim_n` (decode more phases than the descriptor says: $13 sub $13 -> 24, $B5 sub $86 -> 9, MM4 reads
  the bytes after them); `mm6_boss4w_capsule.c` `mm6_boss4x_anim_id` falls back to weak `e4x_anim_id` ($BE's
  sub $1C clashes with $CE's own $1C: renamed $F0); `mm6_boss4x_stub.c` dispatcher + `b4w_e4_anims` (extra
  anims); CMakeLists.txt.
- **Checked against the MM4 recomp** (`--mm4-qa-entry` + `--frame-log`, per-frame x / y / sub / phase):
  $13 (C1 start), $C7/$CA (C2 screen 1: 600 frames incl. the 90/90/60/60 legs), $78 (C4 screen 4, 600
  frames from the spawn), $B5 (C2 screen 7, 4 blocks): identical. $B9/$BA (C2 3): the hatch's 180-frame
  cycle identical; the critter's fall / hop differ by a sub-pixel (MM4 never clears a new slot's y_sub, it
  keeps the last occupant's), walk and lifetime the same. $BE (C1 $0D): speeds, 30-frame legs, 13-frame anim
  identical; x / y sub-pixels start at 0 (MM4: leftovers). $43: MM4's qa-entry drops him in a pit, so only
  the idle (11 x 9 frames) is compared; rear / toss / wait 80 / fly checked against the code in ours.
- **Routes** `x-cossack4-1-enemies`, `-2-`, `-3-`, `-4-`, `x-wily4-2-enemies` (MM6_WILY4_PAGE reloads; where
  the reload drops the player into a pit a `POKE 0486 xx` after the teleport starts puts him on a ledge).
  `MM6_E4_TRACE=1` prints `[e4t] type slot x,y anim phase` per object per frame (the MM4 frame log's fields).
- **Follow-up (E4)**: scanned every placed type of the 8 castle lists against all MM4 lookups. Only $28
  (Drill Bomb block, C2 $0D / C4 2, 6, $0E, $15) and $93 (Cossack Catcher part, K4b's) still fell to S4's
  stand-in. $28 is now in `mm6_enemies4x_ai.c` (`dblock`): MM4 has no behaviour for it (3B:$8824 RTS), it is
  a solid block (flags $92) that only Drill Bomb (MM4 table 1; other games' weapons by their own damage)
  breaks; MM6 has no solid + shootable class, so a hidden contact-free class-1 child takes the hits and the
  block goes with it (S4's kind has hp $7F; the child hits with hp 0). Route `x-cossack4-2-drillblock`.
  $BD (C1 / C2 3) is not a stand-in: `mm6_enemies4_skull.c`'s generator runs it (same 3B:$B8C4 routine as
  $CE; its $BE fliers show on C2 3).
- **Eddie's items checked** against MM4's collect handlers (3B:$BBDE: handler $BC8C/$BC92 + sub, refill
  units $BC87 + sub): $1A = 10 units of health, $1C = 10 of weapon energy, $1E = 1-UP (lives, max 9), $1F =
  E-tank (max 9). Ours map them to MM6 $39 large life, $4A large weapon, $37 1-UP, $1D E-tank, the same as
  `mm6_enemies.c` mm6_item() (MM4 $C1 pickups) and `mm6_enemies4_ring.c`'s Eddie. No change needed.
- **Gaps**: sub-pixel leftovers above; on reload pages where the player falls forever, enemies stop (MM6's
  death handling, not these AIs); a 0-damage shot on the $28 block is taken in (MM4 tinks it).

## Done (2026-12-12, K4a): MM4 fortress-boss base, Mothraya (Cossack 1), Square Machine (Cossack 2)
- **Files:** `src/mm6_boss4w.c/.h` (the shared base: freeze, boss music, slot-8 move, bar fill, hits per
  weapon via `k_mm4x`, whiteout / sprite-row colours, BG fade, MM4's generic boss death -> fanfare -> teleport
  -> Cossack map; `MM6_B4W_SEED`), `src/mm6_boss4w_mothraya.c` ($87 + spike $88 / plate $89, orb $8A,
  debris $3B / $8F), `src/mm6_boss4w_square.c` ($95 core, lifts $96, shots $97, solids $99), `k_mm4x` in
  `src/mm6_weak.c/.h` + "MM4 Endgame" in `WEAKNESS_CHART.md` (all nine rows, MM4_ENDGAME_BOSSES.md 6.1).
  One-line hooks ([K4a] tags): `mm6_enemies.c` (ai4 lookup), `mm6_crossover.c` (frame hook),
  `mm6_boss4x_stub.c` (weak `b4w_k4a_anims`), CMakeLists.txt. **No new game.toml hooks.**
- **Base rule (from W4a's finding):** `b4w_to_slot8` moves the boss into slot 8, and MM6's descending loop
  runs it again there the same frame. Start an AI with `if (b4w_moved_now(o)) return;` to run once a frame,
  or count the extra run on purpose (Mothraya / Square set timer = $FF at the move: the slot-8 run is MM4's
  tick 0). `MM6_B4W_SEED` = MM4's $E4-$E7 at the end of the frame BEFORE its bar-full frame (MM6 steps the
  LFSR before the objects, MM4 after). MM4's whiteout table $DD5E is 0 for stages $08 $09 $0B $0C $0D (read from the ROM).
- **State:** object fields; Mothraya's floor-hole bitmap ($0696-$0699 in MM4) in the core's vx / vy bytes;
  Square: `en_stage_ram()` 0-15 (saved BG rows / SP colours for the whiteout), strip offset / page / laps in
  the core's vx / aux / vy. Only frame-local C statics (slot caches, the move frame).
- **Mothraya:** body = screen $12's BG in the split layer (y from the core), MM4's freeze (player standing,
  not READY), 16-frame redraw, BG fade every 16, bar, walk ($B218 incl. carries), crouch, slam (shake,
  drop, 5 debris, hole stamped into the floor nametable + collision), lift; target pick L_B4C4 / L_B588 with
  MM4's RNG; aimed orb; MM4's L_DDFB pole clip done as an OAM pass. Verified: with `MM6_B4W_SEED=723adeab`
  the MM6 trace equals MM4's frame log (x, y, leg, timers, angle, dir) for 712 frames (MM4 lag frames
  removed) through the first slam; screenshots of body / spike / holes / debris match MM4.
- **Square Machine:** three bands of the 512 px strip (top / bottom at o, middle at -o) as a ring canvas in
  the layer with 3 splits; MM4's 8 solid $99 boxes are the layer's probe rule (the box the player is pinned in
  is air: MM6 kills a player found inside a wall), push-out per L_BC41, contact damage only from the four small
  blocks; lifts $96 are MM6 platforms; at offset 256 with no laps left the core opens for 255 f (backdrop
  flash, aimed $97 shots), then the strip runs back. Verified: with `MM6_SQ_SEED=3b0b7d6b` (MM4's $E4-$E7 the
  frame before setup) every strip offset / dir / laps / window state equals MM4's log for 1022 deduped frames
  (freeze 2929, setup +18, fight +224, window, RNG equal at the window's start).
- **Routes:** `x-mothraya-fight` (buster pokes, killed 4750, Cossack map -> stage 56),
  `x-squaremachine-fight` (charged-shot pokes: tink outside windows, 3 a hit inside; killed 4650 in the 2nd
  window, Cossack map -> stage 57). QA: `MM6_B4W_TRACE=1` ([b4w] / [mothraya] / [square]).
- **Gaps:** MM4 lag frames (Mothraya's debris burst, Square's window) step MM4's RNG without the objects
  moving: MM6 runs full speed, so later RNG picks differ from a given MM4 run (inherent). Square's setup pick
  carry (1) and lift ride were checked by trace / screenshots only; themed weapon rows not route-tested.
  `build-ref3` has no MM4 castle stages, so routes x-cossack4-* / x-wily4-* have no reference there.

## Done (2026-12-12, H4): MM4 Wily 3's hub and refights, Cossack 1 / 3 and Wily 1 set pieces

- **Wily 3 hub** (`src/mm6_wily4h.c/.h`, model `mm6_wily3h.c`): pads (35:$A7E7: the hub's eight minus the beaten
  bits of S4's refight mask = MM4's `$AC`, bit = pad; the exit pad once `$FF`; the list's screen-5 pad; the return
  pad at ($20, $B4) after a win) touched as MM4's $B3 (grounded, shape $1C box) -> MM6 teleport out, CD84 reloads
  Wily 3 at the destination page (3C:$8B8D / $8BA3 / $8BB9 / $8BC7, hub arrival $8BD5 / $8BDD), HP kept, lands
  without READY. Arenas: pad -> boss 35:$A8D4, the Robot Master as a guest (`mm6_wily4h_guest()`:
  `mm6_enemies.c` stage_now / page_now / en4_coll, `mm6_crossover_mm2_tile`), **the $C0-$CF enemy bank aliases
  switched to the MM4 set while he is out** (`mm6_enemies_choose`; MM4X and the MM4 stages share them), MM6's
  intro object at the shell's x ($D8), MM4 music $11 on landing. Win: mask bit, large health, return pad. All
  eight: the alcove (3C:$8BE5 packets into CIRAM) and the bridge cells (fixed $D696; switch group 6 via
  `mm4_switch_kind` s 14) and the exit pad -> page 14 (W4b's machine room). Pad lights (sub $73: tiles $7D / $6F
  copied to sprite tiles $FE / $FF, 9 frames each) and the behind-BG points (3C:$8C28-$8C3E) at 3F:E27A.
  Palettes after a warp: the destination section's set (L_CEE1) — S4's W3 sections for screens $0D / $0E were
  not MM4's, so `mm6x4_frame` asks `mm6_wily4h_section()` for pages from the hub on. The mask is cleared by the
  W3 clear (MM4 too), kept on game over / EXIT. Record `mm6.wily4h`. QA: `MM6_WILY4_REFIGHT_HP=n`,
  `MM6_WILY4_TRACE=1`. Route `x-wily4-refights` (all eight, the exit pad, the machine room; ~21600 frames).
- **Set pieces** (`src/mm6_set4.c/.h`): Cossack 3 autoscroll (fixed L_C98F: 1 px every odd frame once the
  camera left the section start, push to cam+$10 / cam+$F0; through `mm6_jetski5.c`'s 38:8C09 / 8EF7 hooks,
  route `x-cossack4-autoscroll`); Cossack 1 snowfield (route `x-cossack4-wind`): `mm6_crossover.c` now maps
  C1's $C0 deep snow as air and $B0 mounds as solid (MM4's bit-4 rule; he stands at y $94 as in MM4), snow line
  $90 on screens 0-5 (sprites behind the BG), 0.5 px/f in deep snow (2 sliding), the mound momentum of 3C
  L_93DB / L_938F / L_946E (record `mm6.set4`); Wily 1 beam platforms $C3 (35:$B3FD script, beams = anim $11 of
  type $60 as an extra anim of the $C3 kind, 124 frames, class 5; route `x-wily4-beams`); Cossack 3 float
  platform $5D (35:$B383, route `x-cossack4-float`).
- Follow-up (H4, checked against the MM4 recomp):
  - **C1 "wind"** = MM4's names for the two things above: $C0 under him with the snow split on -> x speed 0.5
    px/f (L_92E7, 2 sliding) and the $B0 mound momentum ($A3-$A8). L_92CF's real pushes (outdoor wind, sewer
    currents) are stage $01 only; no lateral wind on Cossack 1. Mound trace vs MM4 (walk from rest: $A5/$A7 =
    2/$01, 9/$24, $0F/$69 at +1/+20/+40 frames; release from $1A/$14C: $15/$D4 after 20) identical; the cap and
    landing value are now MM4's walk speed $014C (was MM6's $0160).
  - **$5D float**: as MM4 (entry 10,9,2,2,2,0 + a poke onto a sleeping float): folded and held at anim phase 0
    while asleep (was looping), unfolds from phase 0 when he comes within $60 (34 frames to phase $0B), sinks
    0.5 px/f with him $15 above it. MM6 has no 32x20 box: 24x20 keeps the $15 standing height and loses 4 px of
    reach a side. Wily 1 beams: 16x18 (he stands $14 above, MM4's $74 over a beam at $88; was $13).
  - **Return pad**: MM4 warps at once — kill (type $77) at f, $B3 at f+1, transit at f+3, the large energy left
    on the floor. Ours now shows the pad 2 frames after the body is gone (S.wait, record version 2). With
    `MM6_WILY4_REFIGHT_HP=1` MM6's bar needs a second hit (0 is still alive), not a delay of ours.
  - **Teleport timing** (pad touch -> landing): to an arena MM4 ~85 frames, ours ~73; back to the hub MM4 ~97,
    ours ~76; landing -> fight ~290 (MM4) / ~270 (ours). The old "~300 slower" figure predates the rise
    shortcut and the READY-less landing; nothing left to cut.
  - **Breakable blocks / `$0680`**: readers are fixed L_D1C5 / L_D599 / L_D5E6 (stage $04 only), L_D5DA (stage
    $08: a solid $10 cell is passable when its bit is set). Writers: L_E4DD from `$0140`/`$0141`, set only by
    3A:L_884B when a shot meets a $90 cell; the tile bridges $20-$23 (bank $3D, placed only on stage $04);
    stage init / bank $39 clear it. Collision nibble 9 ($90) occurs only on stage $05 (Pharaoh); stages 8-15
    have none, so no endgame stage can set a bit and C1's L_D5DA override is inert. Nothing to port. (`$0680`
    is also MM4's attribute buffer; whether L_D5DA can ever see such bytes mid-frame is unchecked.)
- Not done: the castle enemies $13 $43 $78 $B5 $B9 $C7 $CA $CE (E4 is porting them).
- Hooks: none added. Shared edits: `mm6_wily4.c` (dispatch, mask comment), `mm6_crossover4.c` (on_split ->
  `mm6_set4_sprites` for 55-62; W3 palette sections), `mm6_crossover.c` (guest terrain, bridge cells, C1 types),
  `mm6_enemies.c` (guest, en4_coll, ai4_for), `mm6_jetski5.c` (camera hook dispatch), `mm6_boss4x_stub.c`
  (`b4w_h4_anims`), `CMakeLists.txt`.

## Done (2026-12-12, K4b): Cockroach Twin (Cossack 3), Cossack Catcher + the rescue scene (Cossack 4)
- **Files:** `src/mm6_boss4w_roach.c` ($9E / $A2 + shots $9F / $A0, fireballs $2E, all children of the $9E kind;
  the $45 collapsing floors), `src/mm6_boss4w_catcher.c` ($92 base in slot 8; claw $93 / body $01 / shots $94 /
  Proto Man $A4 / Kalinka $A3 / Wily $A5 / spawner $3C / multi-explosion $3B / debris $80 sub $62 are children
  of the $92 kind: the list's own $93 / $01 are removed on sight). Built on K4a's `mm6_boss4w` base. One-line
  hooks ([K4b] tags): lookups in `mm6_boss4w.c/.h` (`b4w_roach_ai/_frame`, `b4w_catcher_ai/_frame`), anim
  listers in `mm6_boss4x_stub.c`'s dispatcher, the two sources in CMakeLists.txt. **No new hooks.** Every
  table, palette, nametable record, text and screen is read from the MM4 ROM at run time.
- **State:** `en_stage_ram()` 0-15 on Cossack 3 / 4 while the boss lives (SR_* in each file), object fields;
  the text box lives in the layer nametable (CIRAM). No C statics.
- **Cockroach Twin:** walk-in (pad held right, x snapped to $40), MM4's gate, bar, hole rows into the wall
  every 4 entity_ticks (L_BC71 / L_BCDA via `en_put_cell`), march, $9E fight (fans, aimed shots), hp 0 (bar
  14) -> $49 -> $A2 (hp 14, the wall circuit, turns, attacks), $A2 down -> $4A (music stop, 16 fireballs,
  fanfare once the room is empty and the player stands) -> teleport -> Cossack map. $45: cracks when the
  player lands, stamps 35:$B480 into the nametable, falls (puff $80 sub $62). entity_tick checked against an
  MM4 frame log: first notch spawn+8, bar full gate+216 (MM4 +222 with its 2-frame walk-in: same relation).
- **Cossack Catcher:** freeze (player standing) -> screen $13's rows 0-17 (the machine) + screen $14's rows
  18-29 (the cable) into the layer; 17 frames later MM4's mode 6: the layer above line 144 at x $C0-X,
  y $2F-Y (descending: the cable rows wrap in above, a mod split at line d), the room's rows from 144; BG 2-3
  fade ($BA60, 4 x 16 ticks), bar, first hover 240 f, climb / patrol / dive / three $94 shots / the grab (player
  parked at 39:8003 and pinned under the claw, carried to $2F, 60 f, dropped: 6 damage on landing as a one-
  frame contact object). hp floor 2 (o->hp >= 1); at bar 2 with the player free: bar off, flee to ($C0,$2F),
  split off, player walks to x $2C (pad), 60 f, Proto Man drops in, Kalinka walks to $88, text box = mode 8
  (split at 184, layer rows 23-29 = MM4's B rows 0-6), 1 char a frame from 3C:$95F2/$95F5, $FD newline,
  $FE waits for A/B (blinking $2F), end actions 0-2 as MM4; the stage ends with $F0 = 1 at once (MM4's state
  $08 with transition timer 1) -> mm6_wily4.c's saucer scene -> Wily 1. MM4's whiteout on hits (stage $0B's
  $DD5E entry is 0). **Verified against MM4 frame logs** (MM4 entered at screen $12 via
  `--mm4-qa-entry 11,18,9,81,0,0`, walked through the door): freeze -> mode 6 17 f, bar on +65, bar full +224,
  first move +240, positions and $E4-$E7 identical for 326 frames from bar-full with `MM6_B4W_SEED=6F558B20`
  (MM4's behaviours see the RNG before the frame's LFSR step: `rnd()` undoes and redoes the framework's step;
  carries per site measured); scene: Proto Man lands +33, Kalinka +42, dialogue +165, with A at the same
  offsets: Cossack jumps +417, msg 1 +457, Wily +777, msg 2 +827, stage end +957 (all identical to MM4).
- **Routes:** `x-cockroachtwin-fight` (hp poked, buster kills $A2, Cossack map), `x-cossackcatcher-fight` (bar
  poked to 2, the scene with A presses, saucer). QA: `MM6_B4W_TRACE=1` ([roach] / [catcher] events).
- **Grab, follow-up:** MM4's player stands at y $A4 like MM6's (the room conversion is right); the miss was
  the dive's check, which keeps the base's own shape (bank $38 $829F[code of type $92] = $EC: extents h $2C /
  w $28; L_B83D forces shape 0 only in the patrol). The grabbed player stays parked in MM6's jump anim ($B6D9,
  = MM4 sub 7), pinned from the frame after the grab (sub-pixels kept), and after the claw opens falls by
  MM4's state $0C (entity_player_collide, probe 0 = y+$0C at x -7/0/+7, yvel 4.00 down, +$40/f): he lands
  on the step at y $84 on MM4's frame (rel 473), then MM6's own hurt (6 damage) knocks him off. Checked
  against MM4 for 590 frames from bar-full (seed 6F558B20): Catcher and $E4-$E7 identical, both grabs at
  MM4's frames; the player differs by 1 px during the fall (MM6's standing y sub-pixel) and MM6's knockback
  ends 2 px further left.
- **Fight end:** the player's meters are taken off the OAM page at frame end from the hp floor on (MM4
  $0130/$0131 = 0); mode 8 (the text box at 184) is kept 17 frames after $F0 = 1 (MM4's stage-end fade).
- **Themed rows, played** (jump + fire routes, weapon held with MM6_WPN_EQUIP / $0699): every pick hits.
  Cockroach (roach 1 / $A2): Thunder, Metal, Snake (roach 1 when fired facing left), Ring, Crystal,
  Tomahawk. Catcher: Thunder, Metal (with UP), Magnet, Dust (on a dive or a low hover only: its box is
  32 px half-height around y $2F-$5F), Stone, Knight. No swaps.
- **Gaps:** MM4's dialogue clear costs one frame_wait (the whole game pauses a frame): not emulated. The
  roach fight after the breach was checked by screenshots only.

## Done (2026-12-12, W4a): Metall Daddy (Wily 1) and Tako Trash (Wily 2)
- **Files:** `mm6_boss4w_metall.c` (`$A6` + the upper box `$67`; Mets `$AA`, launch dust, the quake freeze are
  children of the `$A6` kind), `mm6_boss4w_tako.c` (core `$AB`, boxes `$AC`, circuit platforms `$AF`; ram `$AE`,
  bomb `$AD`, burst `$3B` are children of `$AB`). Lookups in `mm6_boss4w.h/.c` ([W4a] lines; `b4w_tako_frame`
  = Wily 2's entity_tick), extra anims via `b4w_metall_anims` / `b4w_tako_anims` (weak, `mm6_boss4x_stub.c`'s
  dispatcher). No new hooks. Every table (rise stages, strips $A38C, fade $A41E / $A6EB, hop classes $A37B..,
  Met sets $A35F.., platform waypoints $A70F / $A717 and paths $A71F / $A759) is read from the ROM at run time.
- **Metall Daddy:** waits for the camera lock + a standing player, then MM4's freeze: screen $15 drawn into
  the layer nametable (CIRAM $400, `mm6_layer4.h`, screen -1), setup 18 f later (scroll_y 8, split $C0, bar),
  BG 1-2 fade (4 x 8 f), bar, the 5-stage rise (rows 25-29 rewritten per stage), random 60/120 f delay, the
  hop (layer x = $B8 - x, scroll_y = $D9 - y; upper box 38 px above), landing: split shake $BE/$C0 for 60 f,
  a standing player frozen 90 f (helper as `mm6_boss4_bright.c`), 4 Mets, sink, 180/240 f buried. Shootable
  only out of the ground (shape bit 6), else class 6 (bounces); upper box always class 6. MM4's BG + sprite
  whiteout on hit (stage $0C's $DD5E entry is 0). **Verified frame by frame** against an MM4 frame log
  (RNG seeded with `MM6_B4W_SEED` = MM4's $E4-$E7 of the frame before bar-full): 1323 frames from the setup
  identical (x, y, ent_hp, var5, var6, scroll_y, $69, split line), Mets checked by screenshots.
- **Tako Trash:** the machine is the room's own BG, faded in by BG 1-3 = $A6EB/$A6F7/$A703 (3 x 8 f from the
  freeze), then core + platforms + bar; an attack every 80 f (coin $E6 = $E4 + $E6): ram (148,108) 2 px/f, or
  bomb (172,36) yvel 4 up, x speed |dx|/58 (40 if the player is high), burst on the floor. Verified against
  MM4's log: fade end freeze+23, bar full +247, first ram +326, bomb +406, burst 58 f later at (128,192).
  Boxes $AC: contact 8, every weapon deflects but Drill (destroys a box, MM4's quirk).
- **Routes:** `x-metalldaddy-fight` (killed ~5300, Wily map, Wily 2 starts), `x-takotrash-fight` (killed ~5030,
  Wily map, Wily 3 starts). Both drop buster shots into the boss inbox. QA: `MM6_W4A_TRACE=1` (per-frame state).
- **Notes:** the MM4 reference via `--mm4-qa-entry ...,66,...` puts bank $28 visual set $42 in sprite CHR (that
  argument is `$47`, not a section): wrong sprite tiles/palettes there, so sprite looks were judged against the
  walk-in CHR chain (S4's, which MM6 shows: the helmet's cross is tile $F2 from 0x6320). The "10 W2 tiles":
  the core's bomb / ram / burst anims were never listed for the room; now listed (wily4-2 284 -> 312 tiles,
  0 sprites without a tile). Gaps: platform motion not compared frame by frame with MM4 (spawn timing differs);
  riding them only checked by eye; themed picks not route-tested.

## Done (2026-12-12, W4b): Wily Machine 4 (Wily 3), the Wily Capsule and the final scene (Wily 4)
- **Wily Machine 4** (`src/mm6_boss4w_wm4.c`, MM4 35:$AA52-$AFD3): the list's $BB base goes to slot 8 (the bar;
  class 6, contact 6), the $BC stays in its higher slot as controller / hit target ($BC -> $C0 -> $27 -> pod),
  thrusters $01 drawn by two $BC-kind children (the $01 kind is the RM stages' one, no sub $A0). The BG body:
  screen $0C in mm6_layer4.c's layer, top y = MM4 scroll_y ($AF - base y, -16 on borrow), x = $69, a split back to
  the stage nametable where the picture ends (MM4 wraps from $2800 into $2000) and one at line 192 (floor rows).
  Gate on MM6's standing loop 38:8055, 16-frame redraw, 320-frame descent, bar fill, bob + volleys ($AEDC), parts
  shown on upward legs; phase change: MM4's two strips ($AEDF) into the layer's CIRAM (layer screen -1 from then on),
  $3C/$3B/$80 explosion chains, freeze + refill, patrol (legs $AF8A via $E7 = $E4 + $E7 + C), straight / aimed
  shots; defeat: sink 0.2 px/f with spawners, pod + 16-way burst, fanfare, 255-frame pose, MM6 teleport -> Wily map.
  Whiteout on hits: BG rows 1-3 from the ROM's palette set, sprite rows 2-3 via b4w_spr_white (kept in slot 8's
  spare fields). Stage RAM bytes 0-13 on Wily 3 (header). Timings vs the MM4 recomp: redraw 17 f, descent 320 f,
  fill 216 f, sink 120 f, pod climb 136 f, pose 256 f: match (MM4 lags in the burst, MM6 does not).
- **Wily Capsule + final scene** (`src/mm6_boss4w_capsule.c`, 35:$B4EB-$B88F): capsule in slot 8; spots /
  formations / orbs / core shot from the ROM; hittable only while shown (the buster tinks: MM4's row). $CB: burst
  (double speed), Wily climbs off, the room empties, the pad walks him to x $3C, screen 7 shown in place (layer,
  whole screen), palette $B924 faded in 4 x 16 f, program $AD, Wily falls in with 5 beams, begs (jingle $46,
  512 f), kneels, leaves, the DANGER siren 150 f, MM6 teleport -> mm6_wily4.c -> the ending. Stage RAM 0-12 on W4.
- **Shared edits** (marked [W4b]): `mm6_boss4x_stub.c` the one strong `mm6_boss4x_anims` dispatching to
  per-file listers (W4a/K4b add lines there); `mm6_enemies4x.c` weak `mm6_boss4x_anim_id` (renames $2E's sub $19
  to $E9 in the capsule's kind, beside $CB's $19; decode_anim takes the id); `mm6_crossover4.c`
  `mm6x4_bg_col0 / _bg_palette / _bg_prog`; lookups in `mm6_boss4w.c/.h`; CMakeLists; `mm6_crossover.c`
  (`b4w_bar_register`); `game.toml` one hook (MM4 budget): `mm6.boss4w.bar` at MM6 3E:$CF66 (the boss bar's
  JSR $CFCA): MM6 draws the bar with sprite row 3 and its tiles use colour 1 for gaps / the empty part; these
  rooms' row 3 (MM4's section record) has colour 1 $20 (WM4) / $16 (capsule, used by its sprites), so the bar was a
  solid white / red block. MM4 draws its boss bar with row 2 (colour 1 $0F here): with slot 8 = $BB on Wily 3 or
  $C4 on Wily 4 and row 3 colour 1 != $0F, $04 (attr) = 2. Stateless.
- **Routes:** `x-wilymachine4-fight` (QA pokes the controller's hp at $03FA), `x-wilycapsule-fight`
  (`MM6_CAPSULE_KILL=N`: the capsule dies when shown from frame N on). Trace: `MM6_B4W_TRACE=1` ([wm4] / [capsule]).
- **Checked against the MM4 recomp** (capsule room via `--mm4-qa-entry 15,6,2,3,0,0`, frame logs): the capsule
  is tangible only while MM4's flag bit 2 ($0528) is clear: sub $16 for ~5 f, then sub $30 for ~54 f; sub $30 is one
  sprite, tile $6F, which is blank: invisible but hittable, as here. The buster does nothing in MM4: plain shots
  touching it are deflected (type 2 -> 3), hp stays 28 (its row: 0 for buster levels 0-3; only weapons 8 (1) and
  11 (2) hurt it). The crossover rule "MM1-MM3 RMs take 1 per plain shot" is for those RMs only (`k_buster_hits`),
  so it stays buster-proof; the chart's picks do 1 (28 hits). QA kills it with `MM6_CAPSULE_KILL`.
- **Savestates:** no C statics in either file (state in slot 8's spare fields and stage RAM); the scene palette
  and program $AD are in crossover4's `s_rt`, which is the `mm6.crossover4` savestate record. Verified: states
  taken at 3720 (fade), 3900 (program $AD, Wily falling), 4600 (siren) of `x-wilycapsule-fight` reload in a fresh
  process and every frame to 4700 is pixel-identical to the continuous run.
- **Open:** MM4's LFSR entry carries approximated (patrol legs, capsule spots); weapon picks not played one by one
  (chart note); MM6's HD HUD (`mm6_hud.c`) still reads the bar colours from row 3.

## Done (2026-12-13, B1b): the Copy Robot (Wily 2) and the weapons' hostile owner
- **Files:**
  - New: `src/mm6_boss1w_copy.c` (the copy, its intro, buster pellet, proxy). `src/mm6_wpnfoe1.c/.h` is MM1's own Copy
    Robot mimics. `src/mm6_wpnfoe6.c/.h` holds C ports of MM6's native weapons, used only by a foe.
  - Hooks, one line each: `mm6_boss1w.h` (`b1w_copy_ai`, `b1w_copy_anims`), `mm6_boss1w.c` (lookup + anims), `CMakeLists.txt`
    (3 files).
  - `mm6_enemies1x.c` [B1b]: the copy kind also decodes MM1 types $33-$37, and its anim id list grows 16 -> 40.
  - Shared weapon code, all tagged `[B1b]`: `mm6_weapons.c/.h` and `mm6_weapons_ai.h`. Small guards in `mm6_wpn_heat.c`,
    `_crash.c`, `mm6_wpn3_magnet.c`, `_hard.c`, `_spark.c`, `mm6_wpn4_dive.c`, `_rain.c`, `mm6_wpn5_gravity.c`, `_beat.c`,
    `mm6_wpn1_ice.c` and `_thunder.c`.
  - No new hooks.
- **Hostile owner (the weapon framework, `mm6_weapons.h` "foe"):**
  - API: `mm6_weapons_foe_set(owner, proxy, dmg)`, `_foe_can(k)`, `_foe_fire(k, pad_new, pad_held)`, `_foe_shots(k)`,
    `_foe_energy(k)`.
  - A foe shot is an ordinary weapon shot (slots 1-7, the weapon's own fire()/shot()/draw()/art) run in a "foe call":
    - wpn_player_pos/_right give the owner's slot, and wpn_buttons_* the owner's pad.
    - The weapon-wide RAM $06F2-$06FF is swapped with a private bank.
    - wpn_count/wpn_find see only that side's shots (`wpn_mine`).
    - wpn_use spends nothing, and wpn_set_frozen does nothing.
    - The only target is Mega Man, as "slot 0".
  - A foe shot never hits enemies. When its live shot byte touches Mega Man, it arms the owner's proxy for 2 frames.
    The proxy is an enemy slot on him with class $D0|dmg, so MM6's own contact check hurts him.
  - A foe shot goes when it leaves the screen, when its owner is gone, or when the player selects another weapon.
- **The player's shot limits stay exactly as before:**
  - In the player's fire() (`on_fire`), foe shots are hidden, so his checks and slot choice see what they saw without the
    foe. A player shot that takes a hidden slot replaces the foe shot.
  - Player-side `wpn_spawn` (e.g. split shots) also takes foe slots as free.
  - When the player has an MM6 native weapon selected, every foe shot in slots 1-7 is removed, so MM6's own fire code
    never sees one.
  - The MM6 and MM1 mimics and the buster pellet live in enemy slots.
  - Checked with a temporary trace over ~1500 player B presses with Air (2), Quick (5), Needle (9), MM4 24, MM5 33/40 while
    the copy fired the same weapon: no press failed while foe shots were out and he had none of his own.
- **RAM:**
  - Savestate record `mm6.wpnfoe` (20 bytes).
  - en_stage_ram bytes 0-11 on Wily 2.
  - Children keep their state in their own object RAM.
  - Copy body uses the B1 layout of `mm6_boss1_shots.h`.
- **The copy:**
  - Elec Man's engine with MM1's player anims, MM1 hp/iframes, contact 4, and death via `b1w_boss_death`.
  - Intro as `copy_robot_intro`, ending with MM1's SP3 palette patch (7:$F069 -> $037D-$037F).
  - The silhouettes ($79) and risers ($77) were checked against MM1 screenshots and match. The old "scrambled" note was
    wrong: only Mega Man's spot differs, because it depends on the route.
  - MM1's gate: the Cutter and the Bomb fire one at a time, by `mm6_wpnfoe1_live`. The copy fires only when the player has
    energy for the weapon, and never spends it.
  - A hit reacts on the next frame (MM1 tests hits after the AI). `$06A1` (MM1's slot-1 freeze timer) is only set by
    MM1's global pauses (refill / teleport `short_frozen`). Ice Slasher skips bosses, so it never changes the fight;
    MM6's own pauses stop the AI anyway. Not ported.
- **What the copy does per selected weapon:**
  - **Buster** ($0699 0): MM1's buster mimic.
  - **MM1 Cutter 43, Ice 45, Bomb 46, Fire 47, Thunder 48:** MM1's own mimics, in `mm6_wpnfoe1.c`: types $33/$34/$35 (+ ring
    $28)/$36+$37, and records 7-$0B + $0E/$0F.
  - **MM6 Yamato, Wind, Blizzard, Flame, Plant, Knight, Tomahawk, Beat** ($0699 1-7, 9): `mm6_wpnfoe6.c`, C ports of MM6's
    shot code with MM6's art and limits. Every table is read from the ROM.
  - **Centaur** (8): a flash plus one hit.
  - **Generic foe path:** MM2 1-5, 7, 8; MM3 9-12, 14-16; MM4 24-30; MM5 33-37, 39, 40, 42; and Super Arrow 41 (the arrow
    flies and sticks, as the player's).
  - **Special moves:** Time / Flash Stopper (6, 23) freeze Mega Man for 64 frames. Top Spin / Charge Kick (13, 38) make the
    copy dash at him.
  - **Walk and jump only:** Super Arm 44 (no blocks in this room), Magnet Beam 49, Rush 17-19, items 20-22, Wire 31,
    Balloon 32.
- **QA routes:**
  - `x-copyrobot-fight`: buster; the copy is killed and Wily 3 starts.
  - `x-copyrobot-weapons`: R cycles every owned weapon.
  - `x-copyrobot-mm6`: all nine MM6 weapons owned; R every 300 frames.
  - `MM6_B1W_TRACE=1` prints `[copy] selected / fire`.
- **MM1 comparison:**
  - Setup, MM1 recomp: Wily 2 via `POKE 31 07`, the pit checkpoint, the ladder down.
  - Setup, MM6: `x-copyrobot-fight`'s run, `POKE 0486 28` before the lock, `MM6_COPY_SUB=2080` (MM1's leftover
    subpixels), `MM6_COPY_LOG=1` for the `[copylog]` lines, Mega Man's x poked to MM1's every frame.
  - Frame mapping: MM1 frame 3878 = MM6 frame 4669. Lag frames are skipped on both sides.
  - Over 2000 logic frames, the copy's seq/x/y/anim/$43/$3F are identical with the buster and all five MM1 weapons
    (Cutter included now).
  - The mimics' positions are frame-exact (per `mm6_wpnfoe1.c`'s check). The only exception is the Bomb's 12 ring shots:
    1-2 px in some frames, from MM1's stale slot subpixels.
  - Counter-jump and hit reaction: player B presses and hits, Mega Man's x/y poked to MM1's, and MM1's rng fed through
    `MM6_B1W_RNG_AT` at each leap. The copy is identical for 696 frames, with 6 leaps (counter-jumps) and 4 hit reactions. It then
    differs only because MM6's buster hit the copy one frame later than MM1's did.
- **Regression (re-run after these changes, vs build-ref4):** 165/206 crossover routes identical, every weapon / MM2-MM5 stage route
  included; differing as before: MM2 castle/Wily routes corner-only (rows 0-4 x cols 0-7, C1's scene1.mask), x-scene1-* and
  x-wily1-flow (C1's scenes / the MM1 select), 15 MM1-Wily / copy routes ref4 cannot run. stock_regress vs build-head:
  168/168 identical.
- **Known gaps:**
  - MM6's knockback pushes Mega Man much farther than MM1's (this is MM6's rule).
  - MM1's every-other-frame contact parity is not reproduced for the mimics.
  - The mimics' shield ball uses the copy kind's palette.
  - About 60 frames after a weapon is selected, the weapon-name display covers its tiles (player's and copy's shots alike).

## Done (2026-12-13, B1a): MM1 castle-boss base, Yellow Devil (Wily 1), CWU-01P (Wily 3)

- **Base** `src/mm6_boss1w.c/.h` (API in the header; B1b / B1c use it): MM1 damage per weapon (`b1w_shot_dmg` /
  `b1w_enemy_dmg`: F:$FDEE + mode*8 rows / the type tables, the themed picks of `k_mm1x` in `src/mm6_weak.c`),
  hit windows on `$0640` (MM1 iframes C994; `b1w_pin_window`), MM1 sound $1B, castle boss music (MM1 track $0B),
  the slot-8 bar (`b1w_start_bar` / `b1w_fill_bar`: +1 on MM1's even frames, sound $18 every 8; returns 1 the
  frame AFTER it is full, as MM1's boss_hp_fill loop: **B1b / B1c note**), input lock, the Wily BG palette flash
  (stage palette block $8CD0 +$20, 8 frames; the boss file decides when it starts), BG rows (`b1w_bg_row` via
  S1's new `mm6x1_bg_color`), CHR upload / NT cells into CIRAM, MM1's aim (`b1w_aim`), MM1's death
  (`b1w_boss_death`: 32-frame hold, spawn_death_orbs 12 ticks: 3 orbs + the 12-way ring, sounds $12 $FF $12,
  then `mm6_wily1_boss_down` so S1's 32+255 hold lands on MM1's tally frame; `B1W_DF_PALETTE` = Wily 1's grey
  body from F:$CB00; `B1W_DF_NOORBS` = CWU: $F0 = 1 at once). Dispatch: `mm6_boss1w()` in mm6_enemies.c's MM1
  lookup (before S1's stub), `mm6_boss1w_frame()` from mm6_crossover.c (Wily 1 stages), `mm6_boss1x_anims`.
- **Yellow Devil** `src/mm6_boss1w_devil.c` (MM1 devil_handler 7:$E6F4, pieces 05:$BCF4, columns 05:$BD83): eye
  = S1's $86 moved to slot 8; pieces $38 and body columns $39 (added as $86 children in mm6_enemies1x.c), the
  body as a 38-bit mask in stage RAM 0-4 drawn into CIRAM at frame end (chunk records 7:$E989, wide cells
  7:$EA21); MM1 CHR bank 3 $B000 -> BG $1800 over 64 frames; one hit per eye opening (the pin); eye shot $2D
  aimed 7.00 (S1's common AI). **Checked against the MM1 recomp** (boss room reached with `POKE 26 03`,
  `HOLD 0460 27` 1805-2035, `POKE 31 06`, walk right + one jump): from the bar-full frame (MM1 2855 = MM6
  3852), 2144 frames: MM1's seq / $44 / $3F identical every frame, every flying piece's x / y identical every
  frame, and with `MM6_B1W_RNG_AT` set to MM1's rng before each roll the eye's spot / y / anim identical (249
  frames shown). **Kill and flash checked against MM1** (MM1: `POKE 06C1 01` / `0A` at 3400, `POKE 46 04` at 3477,
  a right tap + jump + B at the peak from x $5B: the same jump hits roll 4's eye at y $6C): a hit's BG flash shown
  hit+2 .. +8 in both (screenshots); death: eye anim frozen 32 frames then stepping, orbs at kill+32/36/40
  (one anim cycle each) and the 12-way ring at kill+44, every orb's x / y identical for 322 frames (1133 orb
  frames), eye hidden and the grey body (F:$CB00) shown on kill+45 in both, stage end kill+299 (MM1's tally).
- **CWU-01P** `src/mm6_boss1w_cwu.c` (cwu_handler 7:$EC4F): invisible controller $88 in slot 8; bubbles $3A
  (child of $88) one at a time: rolls 1 of 3 starts ($F50A/$F50D), clockwise turns, shot every 32 frames
  below $60 (type-0 simple shot, anim $7C, 2.00 aimed), kill: bar -4, bubble colour $F50F[k] ($037A), next
  bubble 126 frames later; bar 0 -> stage clear at once. **Checked against the MM1 recomp** (w3f reference):
  spawn on bar-full+63 as MM1, the first bubble's x / y / anim_ctrl identical for 182 frames (down, the turn,
  across, up, two shots fired), the reference ends where MM1's player leaves the room.
- **Picks played** (each once, scratch routes: jump + fire, MM6_WPN_EQUIP / $0699 hold): Devil: Thunder 4
  (MM1), Crash 3, Hard 3, Dust 3, Stone 3, Knight ($0699 = 6) 3. CWU bubbles: Super Arm 20 (MM1: lift a
  block of the room's stack, throw it), Metal / Needle / Ring / Gyro / Yamato ($0699 = 1) 10. No swaps.
- Other edits: `mm6_wpn1_ice.c` (no Ice Slasher freeze in MM1 castle fights: MM1 freezes only outside them),
  `mm6_crossover1.c` (`mm6x1_bg_color`), `mm6_enemies1x.c` (4 child kinds), `mm6_enemies.c`, `mm6_crossover.c`,
  CMakeLists, `mm6_weak.c/.h` (`k_mm1x`), WEAKNESS_CHART.md (MM1 Wily Castle). Hooks: none added.
- RAM: stage RAM 0-4 the Devil's body mask, 12 the flash timer, 13 the death clock; `$0640` the window;
  object fields (header comments). No C statics hold play state (only a frame-local "moved to slot 8" mark).
- QA: routes `x-yellowdevil1-played` (beaten in play: Thunder fired from jumps, the player walked to the open
  side before each opening; a hit on all 7 openings in a row, kill 8232, Wily 2; without the walks the pieces
  push him to the far wall and about half the openings miss), `x-yellowdevil1-fight` (Thunder equipped, a
  Thunder byte into the eye's inbox every 8 frames: 7 openings, the kill at 8236, death, Wily 2), `x-cwu01p-fight` (buster played from where the player lands,
  7 bubbles, Wily 4 at 6325). `MM6_B1W_TRACE=1` ([b1w] / [devil] / [cwu] events, per-frame [devil-e] [devil-p]
  [cwu-b] lines in MM1's fields for diffing against an MM1 frame log), `MM6_B1W_RNG_AT=frame:hex,...`
  (MM1's rng before a roll), `MM6_B1W_RNG` (rng at bar full). stock_regress vs build-head/b: 168/168.
- Base death fixes from that check: the first orb on kill+32 (was +33), the 3 stationary orbs live one anim
  cycle (MM1 flags $08), orbs drawn on their spawn frame, the Devil's body columns removed at the kill so
  MM6's 14 slots hold the whole ring.
- Gaps: MM1's rng itself is not reproduced across frames (its input is MM1's temp_0D), so rolls only match
  when seeded.

## Done (2026-12-13, B1c): MM1 Wily Machine (Wily 4) and the MM1 refights (Wily 2, Wily 4)
- Files: `src/mm6_boss1w_machine.c` (modes 9 / $0A): the controller is in slot 8 (the bar), and the parts and shots are children of type $89 in slots $10+, each with a role in O_PHASE.
  - Intro, timed against the MM1 recomp: entry wait 184, then the CHR upload (56+16 chunks), BG black, 12 strings, the treads, the 128-frame flash and the bar fill.
  - Phase 1: the drive bounces at x $6C/$EC, and the scroll lock holds the machine at screen $AC. Then the 32-frame hold and orbs.
  - The 106-frame phase change: refill, strings, debris, cockpit.
  - Phase 2: the carrier plus the orbiter pair. The orbit uses 05:$A4FA/$A502/$A50A, read at run time.
  - Death: the orbs and the 12-way ring, then the dark room (128 frames), then Wily ($4A) falls and kneels.
  - Begging: MM1's tally length, less S1's clear hold and the 25 frames from the clear to the ending, so C1's ending opens on MM1's frame. Then `mm6_wily1_boss_down`.
  - The body is the stage's BG canvas (`b2w_canvas_*` + `mm6x4_layer_frame`), moved by scroll.
  - `src/mm6_boss1w_refight.c`: MM1's refight rules (music, hp 28, no weapon get, the 32-frame hold plus 12-tick orbs; exported `b1w_orbs_at` / `b1w_orb_run`, which the machine uses too).
    - Wily 2: Cut Man ($1C) and Elec Man ($20); after the win, the hidden floor gap opens.
    - Wily 4: arenas $1D-$20. The warp item $43 appears at (page*256+8, $B0) 44 frames after the kill, and touching it at x $10 starts MM6's teleport. Its end ($F0 = 1) is turned into S1's `mm6_wily1_warp` to the next page.
    - Landing: MM1's walk-out timing (shown at T+138, next trigger at T+150).
- Never use fate 4 here: MM6's 31:9A24 boss death leads to the stage clear and the password screen. The refights and the machine use their own orbs.
- Shared edits, all marked [B1c]:
  - `mm6_enemies1x.c`:
    - The sprite key index is now uint16 (`s_spr_ki`). The old uint8 `.chr` slot truncated it on stages with more than 256 keys (W2 has 272, W4 424), which garbled Guts in Wily 4.
    - MAXOFF 640.
    - Refight kinds get anim $5F.
    - The machine's type-path sprites are $48/$4A.
  - `mm6_layer4.c`: the stage gate excludes Wily 1.
  - `mm6_boss1_kit.h`: K_* stage RAM moved to bytes 8-11.
  - `mm6_boss1_shots.h`: contact indexed by mode.
  - `mm6_boss1_guts.c`: F836 indexed by MM1 stage.
  - `mm6_enemies.c`: refight stage remap in `en_boss_hits`.
  - Also `mm6_boss1x_stub.c`, `mm6_boss1w.c/.h` (dispatch) and `CMakeLists.txt`.
  - No new hooks.
- Routes:
  - `x-wily1-refights`: Wily 2's two refights, the chain through Wily 3, Wily 4's four, warps and landings.
  - `x-wilymachine1-fight`: both phases (bar poked to 0, then a real buster kill), the death, the begging and the ending.
- QA env:
  - `MM6_WM1_TRACE=1`: every controller frame.
  - `MM6_WM1_KILL=N`: kill each phase after N frames.
- Themed picks, checked by single runs with MM6_WPN_EQUIP: Fire Storm 4 (MM1's own row), Atomic Fire, Spark Shock, Pharaoh Shot and Power Stone 3 in phase 1 and 1 in phase 2. Metal Blade, Magnet Missile, Dive Missile and Gyro Attack: 1 in phase 1, 2 in phase 2.
- MM6's own weapons are selected by holding $0699 plus their energy byte $0688+v = $1C (bit 7 set means not owned): Flame Blast ($0699 4) does 3 in phase 1; Knight Crusher ($0699 6) does 1 in phase 1 and 2 in phase 2.
- Intro offsets fixed: the treads move once in their spawn frame (pin at +102, as MM1), and the flash starts in the pin frame. The fill's end can still be off by one frame against MM1: the fill steps on even frames, and our parity comes from MM6's $F3, not MM1's frame counter.
- HP: O_HP = MM1 hp - 1. MM6's framework kills at hp < 0 where MM1 kills at 0, so the bar's full value 27 is MM1's 28 and takes the same number of hits.
- A W4 refight death (scratch route: die in Fire's arena) goes back to page 9, the first refight ("Wily 4: back to the first refight", S1's reload). Bomb Man triggers again, and both bars are full.
- Refight kills never reach MM6's stage clear or password screen: the boss is deleted (fate 2, never fate 4), `won()` sets no $F0, and the teleport's $F0 = 1 is turned into S1's warp. Runs show no clear except the route's poked W2 / W3 chains.

## Done (2026-12-13, H1): MM1 Wily set pieces (Wily 3's push, Wily 1's Foot Holder pair)

- **Wily 3 wall breaker $2F / teleport service $30** (`src/mm6_set1.c/.h`, called from `mm6_gimmick1.c`
  `ai_lift_on` / `ai_lift_off` on the Wily stages; stage 5's sound-only branch unchanged). MM1 05:$BA6E /
  05:$BAD0. Breaker (record on page 5 = screen $1D): sound $30 on its first tick; one attribute byte $AA per
  tick (clock 0-$1F, even page then odd page) written into MM6's single wrapping nametable where that column
  is shown (column k belongs to page cam+1 once fine x > 32k), a frame after the tick as MM1's NMI; at clock
  $0A four splashes (anim $7B, its own kind: `mm6_enemies1x.c` decodes anim $7B for $2F) 16 px/f, gone
  past the screen; from clock $10 +1.80 px/f added to the player each frame (`en_push_player`, walls
  tested); never culled (kept on the camera screen, hidden). Clocks wait while the player teleports in.
  Gone after the player's first move in the boss room. Service ($30, page 22): BG palette 5-7 <- 05:$BAF6;
  with the restart page set ($0684) it becomes a pusher at clock $20 (standing push 1.5 px/f), unless a
  breaker is still live (MM1 stores the push, so a second one adds nothing); else it goes.
  Verified vs MM1 recomp (state at screen $1C, walk right): first tick, splashes, first pushed move within
  1 frame (MM1 3588/3597/3604), x within 1 px over the first 30 frames, repaint front side by side; the
  checkpoint case pushes 1.5 px/f from 16:80 into the boss room.
- **Wily 1 Foot Holder pair** (`mm6_set1_foot_pair`, called from B1c's `mm6_boss1w_refight.c` trigger and
  S1's `mm6_boss1x_stub.c`, whichever owns $3B): B5 6708 trigger_barriers: one $13 at the record (x $E4)
  facing right, one at x $4C facing left, velocity row $CC, clocks 0 (both turn and fire on the first tick).
- **>96 sprite tiles**: the three rooms (W2 room 3, W4 rooms 4-5) were over only because `close_children`
  added $3B's Foot Holder children ($13 + $2D, 16 tiles) to refight rooms; `$3B -> $13` now applies on
  Wily 1 only. No room is over 96 now (log line gone).
- Checked, no change needed: Wily 1 flame columns (page 6, three animate, generic `ai_pillar` + key list)
  and Guts blocks (page 5, Super Arm lifts / throws / breaks them).
- Hooks: none added (savestate record `mm6.set1` only). RAM: object fields; the arrival flag in `mm6.set1`.
- Routes: `x-wily1-push` (W3 page 4 walk + push into the boss room, then page 22 checkpoint push into it),
  `x-wily1-1-setpieces` (Foot Holder pair).
- **Boss-room arrival** (W3): MM6 deletes every object as the scroll into $2F starts, so the pusher's last
  frame is played from a flag (savestate record `mm6.set1`, 2 bytes, versioned; registered in
  `mm6_crossover.c`): set while a pusher pushes, cleared on a death / beam-in or when no pusher is left before
  the last screen; in the boss room, once MM6's scroll has stopped moving him (its boss-intro hold $0441 = $39,
  or one frame), x = $18.70 + 1.80 = $19.F0 as MM1. Walk-in (from $1D) and checkpoint cases both land at
  17:19.F0 (MM1 2F:19.F0); the $30 leaves when a breaker is live (no double push). The arrival timing is
  MM6's scroll (~66 frames vs MM1's ~34). The rest of the walk-in drifts from MM1, from MM6's player rules
  (kept by the crossover), not the push or the Pepe AI: MM6's walk is 1.30 px/f (MM1 1.375), and the Pepe
  ($07) hits every pass (~90 frames) where MM1 hits every other pass (~165). Traced in both: the Pepe flies
  the same (row $40, 1.125 px/f left in the world, back at camera + $F8 at once), one pass ~90-105 frames;
  MM1's invulnerability after a hit ($55 from $6F, ~111 frames) outlasts the next pass, MM6's does not.
- **Behind-BG zones** (`mm6_set1_sprites`, called at the end of MM6's object pass from `mm6_crossover4.c`
  `on_split` for MM1 stages): MM1 fixed_render zone_priority_override: Wily 2 screens $1B/$1C/$1F/$20 at
  y >= $B9 (the refight rooms' floor gaps: he sinks behind the floor) and Fire Man screens 8-9, y $4C-$68.
  Each object-pass sprite goes with the nearest drawn object (slot 0-$16) within 32 px; MM1 decides per
  entity, so a sprite of one object near another can be misassigned.
  Fire Man (verified against the MM1 recomp, both restarted at the screen-8 checkpoint, standing, frame
  logs with OAM): the Changkey fireballs crossing y $4C-$68 are drawn behind the BG in both (MM1 476 of 494
  nearby sprite entries behind, MM6 888 of 936); the rest are the band's edge frames (y $68 in both, y $4C
  in MM6 only: one frame between position and sprite). The flame pillars are behind in both by their own
  sprite attributes, not this rule.
- **$45 full refill** (MM1 $C8B0, called "Yashichi" here): HP and every owned weapon (MM6's nine and the
  crossover's) to full, sound $1A (`mm6_set1_full_refill`, from `mm6_boss1x_stub.c`).
- `mm6_enemies.c` `en_offscreen`: game-1 $2F / $30 are not culled (MM1 never culls them).

## Done (2026-12-13, C1): MM1's endgame cutscenes (WILY1_DESIGN.md work item 2)
- Files: `src/mm6_scene1.c` (MM1 machine model: RAM copy, PPU model with vertical mirroring + CHR RAM, NMI
  D4A8 incl. nt-buffer strips / attribute RMW / palette tick / VRAM buffer / shake / sound queue drained
  last-first; draw_entity D16E, draw_sprite_record B776, hide_sprites; scripts: select_start_pressed for
  stage 6 (drop-in, landing, pose + the saucer CHR stream, DR.WILY letter rows, name spell, hold) and
  wily_map_scene (saucer pick-up), select_exit; host on_map/on_wait/on_select; the select centre),
  `src/mm6_scene1_int.h`, `src/mm6_ending1.c` (stage $0B load: CHR list 05:$8D20, palette 05:$8CD0, aux
  05:$8E9F, draw_full_screen; ending_main $AB00 with run_frame_for_bank6 = move_left / wall probe /
  camera_update / scroll_draw_left / redraw_metatile / override_search / render_entities, teleport_descent,
  the cast list $AE4B, chr_stream_tile, text $AEBB, card $B0AB, START wait). `src/mm6_scene1.h` is S1's.
  Every asset is read from the MM1 ROM at run time (addresses in the sources).
- Shared edits: `mm6_scene2.c` (on_map/on_wait/active/enable ask scene1 after scene4), `mm6_ending2.c`
  (on_select), `mm6_crossover.c` (scene1 frame + enable with `mm6_crossover_has_mm1`), `mm6_music.c/.h`
  (`mm6_music_mm1_scene`: MM1 driver, like the MM4 one), CMakeLists.txt. S1's `mm6_wily1.c` / `mm6_select.c`
  call begin / centre_draw / centre_sprites.
- Hook added (1 of the MM1 budget): `mm6.scene1.mask` at 3E:C081 (game.toml), in MM6's NMI right after its
  PPUMASK store ($FD & $F9 clips the left 8 px). While a crossover scene runs (MM1's; `mm6_scene2_active`:
  MM2's castle intro / Wily map, MM2's ending, MM3's, MM4's) it writes PPUMASK = $FD (the mask the scene set;
  0 for MM1's screen-off frame after select_exit), so it holds from line 0 instead of ~5 lines down. No-op
  otherwise (always enabled). MM3 / MM4 scenes use $18 (left clip, as those games): unchanged.
  MM2: MM2 itself shows the left 8 px (its NMI ORs $1E into PPUMASK; MM2 recomp frame log: $F8 = $1E and
  non-backdrop pixels in columns 0-7 in every castle-intro frame). x-wily-unlock against the MM2 recomp (MM2
  route: `1 HOLD 9A FF`, START at 300/600/900/1200; offset 721): MM2 frames 901-2505 (castle intro + map)
  now all pixel-identical (before: 40 px corner in each, 136-480 px in the first 10). Changed frames vs
  build-ref4: x-wily-unlock 1627-3227, x-wily-ending 6208-6864 (corner only where the ending draws there;
  6863-6864 the full left column, which the old frame-wait write missed), and every MM2 Wily route's map
  screenshots (86 screenshots, all differing only in rows 0-4 / cols 0-7). The MM2 ending was not frame-
  compared to MM2 (no MM2 ending reference run); the MM2 code above shows the column on every frame.
  Pre-existing, unchanged: MM2's map ends one frame earlier than the scene's (MM2 2506 off, MM6 3227 shown).
- RAM: none in NES RAM; savestate record `mm6.scene1` (whole model, script fingerprint). Checked: a state
  saved mid-ending (frame 4000) and loaded gives identical screenshots at 4100-4600.
- Centre (MM1 page, six MM1 RMs beaten): the 4x4 face tiles inside MM1's Wily box (stage_select_main's box 6,
  pattern $BE3F, its attributes and select palette $BDAB/$BDDB, common CHR) fitted to the page palettes as
  C4's; open and cleared show the same face (MM1 has no cleared picture); closed returns 0 (MM1 shows nothing).
  MM6's centre face sprites hidden; MM6 page afterwards pixel-identical to a run that never opened the box.
- Centre tile ids (fix, also for C4's MM4 pictures): MM6's centre art uses ids $4C + $10*row + col except
  row 3 cols 1-2, which are tile $00, the blank of the empty cells; the pictures were drawn into $00, so the
  MM1 page's two empty cells showed picture bits (and MM4's face had one tile twice). `mm6_select_centre_ids`
  (mm6_scene1.c, used by mm6_scene1.c and mm6_scene4.c) moves any centre id used elsewhere on the screen to
  its art-block id ($7D / $7E, unused on the screen); mm6_select.c puts MM6's centre ids back from its saved
  nametable on the other pages. Checked: MM1 page closed / Wily box / cleared (x-wily1-flow end), paging
  MM1 -> 2 -> ... -> 6 -> 1 with MM1 + MM4 open and with all beaten, MM4 reveal face then all pages: empty
  cells black, faces complete, MM6's centre back. Against the previous merged build: only the MM1 middle
  column (cells) and 30 px of MM4's face differ; x-scene3 routes identical.
- QA: `MM6_SCENE1=intro|saucer|ending`, `MM6_SCENE1_AT` (2400), `MM6_SCENE1_FC` (MM1 frame_counter at START:
  spell length; default MM6's $92), `MM6_SCENE1_XSUB=a,b,c,d,e` (MM1's leftover x subpixels of slots 0-4 for
  the ending; default 0), `MM6_SCENE1_DEBUG`, `MM6_SCENE1_OFF`. Routes x-scene1-{box,intro,saucer,ending}.
- Verified against the MM1 recomp (frame logs; reference: select with $5D=$FE held, Wily box START at 450;
  ending = same + `POKE 31 0B` + `POKE BB FF` at 1450): intro+saucer MM1 451-1538 (incl. the two black
  screen-off frames), saucer alone 858-1538, ending 1548-7699 (to START): every frame pixel-identical. Needs
  FC=0x31 and XSUB=20,20,0,0,0 (what the reference had); other values give MM1's other, equally valid, spell
  lengths / 1-px camera steps. Sound ids reach the MM1 driver in MM1's order ($02/$1C, $21 ticks, $11, $FE/$FF).
- stock_regress 168/168 identical; crossover_regress vs build-ref4: differences only in the new x-scene1-* /
  S1's x-wily1-* routes and the MM2 scene corner above (x-wily-*, x-wily1..6-*: rows 0-4, cols 0-7 only).
- Gaps: the leftover subpixels after Wily 4 are not carried over from S1's stage (start at 0).

## Done (2026-12-12, C4): MM4's endgame cutscenes (WILY4_DESIGN.md work item 2)

MM4's scenes re-implemented in C against a model of MM4's RAM/PPU (`Q4`, like C3's `M`), played in MM6's
castle-map screen through C3's dispatch (no new hooks); all art, text, palettes and sound ids read from the
MM4 ROM at run time (offsets in comments). Entry points in `src/mm6_scene4.h` (S4's names + host ones).
- Files: `src/mm6_scene4.c` (engine: stage_init_visuals DA05, column streamer CFB1, NMI model, fades, entity
  render DB3A/DC67, sound ring -> `mm6_music_mm4_scene`; scripts: Cossack map first visit L_8107 and return
  L_833C, Wily map L_83E8 incl. the final-approach skull, saucer L_90C7 into the Wily 1 map; the select
  centre reveal and Cossack's face), `src/mm6_scene4_int.h`, `src/mm6_ending4.c/.h` (bank $1B $8003: launch,
  credits flight with the IRQ split at line $60, sunrise, boss recap, staff crawl, finale; exits on START from
  the finale or 600 frames after the fireworks start, then the MM4 select page).
- Shared edits: `mm6_scene2.c` (on_map/on_wait/active/enable ask scene4 after scene3), `mm6_ending2.c`
  (on_select), `mm6_crossover.c` (frame + enable), `mm6_music.c/.h` (`mm6_music_mm4_scene`, MM4 driver),
  `mm6_layer4.c/.h` (`mm6x4_layer_ext3`, a third outside split owner), `mm6_select.c` (weak
  `mm6_scene4_centre_sprites`; centre_draw(0) for the closed MM4 centre, (-1) on other pages), CMakeLists.txt.
- RAM: none in NES RAM; savestate record `mm6.scene4` (the whole model; script fingerprint checked).
- MM4's lost frames while it copies CHR with rendering off are modelled (`m4_visual_lag`, fitted).
- Select centre (MM4 page): MM4's pictures built from its select screen at run time (visual set $884E[2],
  the 32 streamed columns, palette $872E+64): the "Dr." emblem while closed and during the reveal's flash
  (its colour-0 pixels flash with the backdrop, $889F, 40 frames), then Cossack's face ($887D nametable patch
  + $88D7 sprites) 4 frames later; cleared state shows the face too (MM4 has no later picture). Drawn into
  MM6's centre tile ids, each 16x16 block fitted to one of the page's BG palettes (fitted to the 8 RMs, no
  yellow: the emblem's gold comes out orange/white), MM4 colour 0 kept as colour 0 (MM6's backdrop is $0F as
  MM4's). MM6's centre face sprites are hidden on the MM4 page; other pages get MM6's centre tiles (bank $11
  gfx) and attribute bytes back (select.c calls centre_draw(-1)).
- QA (`MM6_SCENE4=cmap1|cmap:N|saucer|wmap:N|ending`, `MM6_SCENE4_AT`, `MM6_SCENE4_DEBUG`, `MM6_SCENE4_OFF`);
  routes x-scene4-{reveal,cmap,saucer,wmap,ending}. Verified against the MM4 Rev 1 recomp, every frame:
  cmap1, cmap:1, wmap:0, wmap:3, saucer(+Wily map) pixel-identical from fade-in to the scene's end; ending
  identical except scanline 96 in the credits flight (MM4 writes fine X mid-line). Reveal: timing only (the
  pages differ). stock_regress 168/168 identical.
- Gaps: the saucer's rise parity depends on entity_tick left by Cossack 4 (fixed odd, as the reference run);
  music/sfx ids queued as MM4 but not listened to; face colours are a palette fit, not MM4's exact colours.

## Done (2026-12-13, S1): MM1's Wily stages + flow (WILY1_DESIGN.md work item 1)
- **Numbering** (`mm6_crossover.h`): k 63-66 = Wily 1-4 (MM1 stages 6-9), `MM6X_STAGES` 67; helpers `mm6x_is_wily1`,
  `mm6x_is_mm1` (32-37, 63-66), `mm6x_mm1_stage(k)` (-> 0-9), `mm6x_mm1_k(s)`; alias set `MM6X_SET_WILY1` 10; banks
  680-698 (TSA 680+2j, enemies 688+2j, lists 696, CHR 697-698; `MM6X_TOTAL_BANKS` 700). Names `wily1-1`..`wily1-4`.
  Every MM1 `k - 32` / `32-38` site now goes through the helpers (crossover, crossover1, enemies, gimmick1,
  enemies1_fire, wpn1_arm, wpn1_ice, music). MM2's `wily1` name is unchanged.
- **Converter** (`mm6_crossover1.c`, `NST` 10, all per-stage arrays by MM1 stage 0-9): Wily data from bank s-6
  (`BK(s)`): rooms 05:$93A0[s], first screen $C2EB[s] (MM6 page = screen - `s_sc0[s]`; overrides, checkpoints,
  Guts blocks, lifts convert), palette $8CD0, CHR list $8D20, overrides $8EA0; no boss palette. W1-W3: no MM6
  doors (door 3 = 0, `nodoor4` path); W4: its lone door (screen $22) is MM6 door A. Wily 4's warp rooms ($1C-$20)
  get no exit objects. Refight rooms (W2 $1C/$20, W4 $1D-$20): their solid record is switch group `SW_MM1_GONE`
  (11), opened by `mm6x1_refight_won(page)`. New API: `mm6x1_spawn_record`, `_screen0`, `_boss_page`,
  `_refight_record`, `_refight_won`. Music: MM1's 05:$9394[s] (`mm6_music.c`).
- **Enemies** (`mm6_enemies1x.c/.h`, built at install from the ROM): rooms = MM1 rooms split at CHR streams
  (pages: CHR list + column record from the 2nd room + streams; this reading reproduces the generated RM rooms
  tile for tile); objects from 06:$A452 + one boss object (pseudo type $86 YD, $87 Copy, $88 CWU, $89 Wily
  Machine) at x/y $80 in the boss room; kinds decoded from MM1's anim-$FF path (bosses: anim-id path, weak
  `mm6_boss1x_anims` adds anims); refights copy the generated RM kind ($80+mode). Bases K $700 / F $7000 /
  S $14000 / A $7000 / T $B000. Rooms > 96 tiles re-upload when drawn (`show_tiles1`).
- **Stand-ins** (`mm6_boss1x_stub.c`, last in `ai1_for`; `mm6_boss1x_refight` first): Wily bosses (first anim,
  MM1 hits, death -> `mm6_wily1_boss_down` -> clear after 32+255 frames); $3B (W1: two $13 Foot Holders; W2/W4:
  the refight RM as a stand-in, x $40 facing right on W2; won -> record opens, W4 drops a $43); $43 warp (touch ->
  `mm6_wily1_warp`: reload at the next page, no life lost); $45 Yashichi (HP full). $2F/$30 on Wily: inert.
- **Flow** (`mm6_wily1.c/.h`, record `mm6.wily1`, **no new hooks**: called from `mm6_exit.c`'s CD84 / CDC3
  hooks): MM1 page centre (C1's `mm6_scene1_centre_draw`, else text) opens with the 6 MM1 RMs; START -> stage
  reached; Wily 1 from its start plays C1's intro + saucer ($51 = $0C, put back at CDC3). Clears chain W1->W4
  at once ($F0 = 2: weapon energy carries, HP full); W4 -> castle cleared -> C1's ending -> MM1 page. Death in
  W4's refight chain restarts at $1D. EXIT STAGE keeps stage reached and energy (`kept()`). Save v14: byte 32 =
  stage reached (bits 0-1) | $80 cleared; v1-v13 load. QA: `MM6_WILY1_CLEAR`, `MM6_WILY1_PAGE=P[@F],...`,
  `MM6_WILY1_TRACE`.
- **Routes:** `x-wily1-{1..4}-start` (start, then page jump to the boss room), `x-wily1-flow` (centre -> intro
  -> W1..W4 -> ending -> MM1 page, 13600 f, save byte 32 = $80), `x-wily1-exit`.
- **Gaps:** all Wily bosses and refights are stand-ins (no boss bar, intro, music $0B, or MM1 refight rules);
  W3's wall breaker push / palette service, W1's Foot Holder pair placement [?], W4 hub warp lands at the next
  page's beam-in (not MM1's x $10 walk-out); Copy Robot / Wily Machine stub anims use the room's pages (wrong
  tiles until the boss workers load their CHR).

## Done (2026-12-12, S4): MM4's endgame stages + flow (WILY4_DESIGN.md work item 1)
- **Numbering** (`mm6_crossover.h`): k 55-58 Cossack 1-4, 59-62 Wily 1-4 (MM4 stages $08-$0F), `MM6X_STAGES` 63;
  helpers `mm6x_is_cossack4 / is_wily4 / is_mm4x`, `mm6x_mm4_stage(k)` (16-23 -> 0-7, 55-62 -> 8-15); alias set 9;
  banks 640-676 (TSA 640+2j, enemies 656+2j, lists 672, CHR 673+; `MM6X_TOTAL_BANKS` 680). Names `cossack1`..
  `cossack4`, `wily4-1`..`wily4-4` (`--mm2-stage`; MM2's `wily4` is unchanged).
- **Converter** (`mm6_crossover4.c`, castle only: the RM stages' paths are untouched): $00 ends the section walk;
  sections after it are placed by a warp (sect -> dest screen) or follow a placed one (C4's $15-$16 detour); the
  boss door pair rule as RM stages (C1-C4, W1, W2: MM6 doors A/B, door 3 = 0, the boss is a list object); W3 and
  W4 have no door (boss = the lone $10 section; W4 = the capsule room). Wily 3's page plan: approach 0-8, hub 9,
  arenas $0A / $0D / $0E-$0F, Wily Machine $0B last (parent table in `sections()`). Up to 16 CHR variants (heap).
  Checkpoints: MM4's (one per stage; W3's at the hub; none in W4). Music: ROM table $3E:$C85B (`mm6_music.c`).
- **Enemies** (`mm6_enemies4x.c`, built at run time from the ROM): MM4 spawn lists of the converted sections; a
  type placed on an RM stage reuses that generated kind (and its AI); others are decoded from MM4's anim data (hp,
  hitbox, contact, buster from MM4's tables; sub-type 0 draws nothing). Index bases KBASE $600 / FBASE $6000 /
  SBASE $10000 (so `Mm2Frame.spr` is 32-bit now) / ABASE $6000 / TBASE $A000. Stand-ins `mm6_boss4x_stub.c`
  (last in `ai4_for`): bosses + parts by MM4 type (list in its header), castle-only enemies, set pieces (inert;
  C3's $45 floors solid). A stage boss's death -> `mm6_wily4_boss_down` -> the clear 90 frames later.
- **Flow** (`mm6_wily4.c`, hooks `mm6.wily4.result` CD84 / `new-stage` CE58 / `loaded` CE29 = 3 new hooks,
  record `mm6.wily4`): MM4 page centre opens with the 8 MM4 RMs (reveal via `mm6_scene4_reveal_frame` once,
  `mm6_scene4_centre_draw`, else text DR.COSSACK CASTLE / CLEAR); START -> the stage reached via C4's Cossack /
  Wily map (`mm6_scene4_begin`); C1-C3 -> Cossack map -> next; C4 -> saucer -> W1; W1-W3 -> Wily map -> next;
  W4 -> castle cleared -> ending (C4) -> MM4 page. Without a scene the next stage loads at once ($F0 = 2).
  MM4's energy rule: every entry refills (nothing kept). EXIT STAGE / game over keep the stage reached and the
  refight mask. Save v13: bytes 29-31 = stages cleared ($AA bits), flags (stage reached 0-2, reveal 6, cleared 7),
  Wily 3 refights ($AC); v1-v12 load. QA: `MM6_WILY4_CLEAR=N` (clear N frames after the stage starts),
  `MM6_WILY4_PAGE=P[@F][,...]` (reload at page P at frame F; hub = Wily 3 page 9), `MM6_WILY4_TRACE=1`.
- **Routes:** `x-cossack4-{1..4}-start`, `x-wily4-{1..4}-start` (stage start, then a page jump into the boss
  room), `x-wily4-hub`, `x-wily4-flow` (centre -> C1 ... W4 -> ending -> MM4 page, 31500 frames), `x-wily4-exit`.
- **Gaps:** every castle boss/part is a stand-in (spawn anim, takes hits); Wily 3's pads/refights (H4); the
  castle-only enemies ($13 $43 $5D $78 $B5 $B9 $C7 $CA $CE) have no AI (generic shootable stand-in); C3's
  autoscroll, W1's $C3 beam platforms, C3's collapsing floors (solid, never fall); castle boss music (RM's $11).

## Done (2026-12-12, D3): the 8 Doc Robots ($68-$6F) on the four Doc stages
- Files: `src/mm6_boss3d.h/.c` (framework: the descending mini figure ($61) and morph, MM3 CHR uploaded
  to sprite tiles $A0-$FF + SP3 from bank $1D tables, bank-$15 anim emulation, MM3 face / homing / div,
  Flash's time stop = player parked at 39:8003 + 27 star sprites, Air's wind push, death, first-Doc exit),
  `src/mm6_boss3d_a.c` (Flash, Wood, Crash, Metal + children), `src/mm6_boss3d_b.c` (Heat, Bubble, Quick,
  Air + children). Written from MM3's bank $04 / $05 code; every table read from the MM3 ROM by address.
  Built on W3a's `mm6_boss3w` (damage rows, 28-frame window, bar, lock, RNG, probe movement, end fight).
- Flow: no boss intro before a Doc stage (MM3 shows none: hook at 3C:80C5). Death = W3a's MM3 boss death
  (`b3w_boss_death`, pieces $5B: decoded from bank $1A for the Doc kinds, tile $CD from the Doc's own
  CHR as in MM3). First Doc (camera screen < $18): the frame after the last piece the player is free and
  the stage music plays again; second: $38, 254 frames, the teleport, stage beaten ($F0 = 1, mm6_wily3.c).
  Shutters (`src/mm6_boss3d_door.c`, all MM3 shutters of the Doc stages: first Doc room in / out, the
  corridor and the second Doc room in; no MM6 doors there): the cells are solid switch cells (`SW_SHUT3`,
  ids shared per picture). At x >= $E5 (MM3 camera_room_transition_right; not out of the first Doc's room
  while a Doc is there) the game freezes (hooks `mm6.boss3d.door-freeze` 3F:E41C, `-anim` 3F:E221) for
  MM3's opening: bank $10 $8000's 4 metatiles (tables $80D3+Y, Y from $AA31/$AA39, tiles $BB00-$BE00 of
  the stage), one per 4 frames; then air, player x $F0, MM6's own scroll; on arrival x >= $18 (MM3's) and
  MM3's closing (bank $10 $8003, $82B0+Y, right tile column), kept drawn. MM6 sound $30 (MM3 $1D).
  Measured in the MM3 recomp (Doc Gemini 16 -> 17, $F8 = 0 before: with 2 load_room maps another bank and
  no event runs): writes at T, +4, +8, +12, scroll T+16..T+79, closing T+80..T+92, free T+97. MM6: the
  same 16 frames each side; its scroll is 128 frames (2 px/f), so free at T+162. Savestate record
  `mm6.boss3d.door`. `MM6_SHUT_TRACE=1`.
  The second Doc is a list object (S3 left him out); the last room has no MM6 door 3 / boss room.
- Buster: 1 a plain shot (HANDOFF "Crossover balance"; `b3w_shot_dmg`), charged as for RMs.
- Weapons deflect test (`mm6_weapons.c` mm2_deflect) asks `mm6_boss3w_routine(slot)` first: the live
  MM3 routine of an endgame boss (Docs: `mm6_boss3d_routine`). It used the kind's spawn routine ($61,
  the intro, Needle row 0), so Needle Cannon was deflected by the first Doc. W3a: add the castle
  bosses there if their live routine differs from the spawn routine.
- Shared edits: `mm6_boss3w.c/.h` (lookup, `mm6_boss3w_routine`, Doc buster), `mm6_boss3x_stub.c`,
  `mm6_enemies3x.c` (second Doc placed; Doc kinds decode bank-$15 anims with MM3's own tile ids + $5B),
  `mm6_enemies.c/.h` (`mm6_enemies_mm3_kind_type`; `en_offscreen` leaves Docs and children to MM3's
  culling), `mm6_weapons.c`, `mm6_crossover.c` (no MM6 doors on Doc stages, their shutters = `SW_SHUT3` cells, v[19]=0 for
  all 3x, frame / register / enable), `mm6_crossover.h` (`SW_SHUT3`), `game.toml` (two door hooks), `CMakeLists.txt`, `mm6_weak.c` k_mm3x rows 0-7, WEAKNESS_CHART.md "Doc Robots".
  Hooks: `mm6.boss3d.boss-show` (0x80C5), `mm6.boss3d.sprites` (0xE1E1).
- RAM: object RAM + stage RAM bytes 0-15 (D3_SR_*; 12-14 are W3a's death bytes once a Doc dies).
- QA: routes `x-doc-<name>-fight` (env `MM6_DOC3_HP=4`). `MM6_ENEMY_TRACE=1`: `[boss3d] ...`.
  Frame compare with the MM3 recomp: `MM6_B3W_TRACE=1 MM6_B3W_SEED=<MM3 $E4-$E7 at bar-full>` +
  `tools/crossover/mm3/m3cmp.py`. MM3 entry: from the stage select POKE $22 stage, $6F, $3C=1 (respawn),
  then $2B room, $2C/$2D 0, $2A $20, $29/$F9/$0380 screen before the Doc, $9E/$9F spawn index, walk
  right (Metal: also $0360=$20, $03C0=$94). Doc spawn index / screen: Flash 35/17, Bubble 61/30, Air 20/10,
  Crash 62/30, Metal 19/11, Quick 36/25, Wood 32/15, Heat 53/25 (stage $AB00 table).
  Result (player standing, invincible): all 8 bodies and all children identical in x, y, anim, state,
  timer, vars, hitbox, facing for 1087-1140 frames from bar-full. What made it so: the routine's entry
  carry (process_sprites' `cpy prg_bank`: `d3_entry_carry`, Quick/Air/Metal RNG), spawns keep the slot's
  old sub-pixels, MM3's renderer culling (x screen / y >= $F0; above the top: kept, Quick's boomerang
  ends after its y move), Heat's fire gone the frame its def 0 shows, Air's landing keeps its x sub.
- Known differences: the mini figure is drawn from the frame after the intro starts (MM6 runs a new
  object next frame; position the same); the bar's 4-frame tick phase is MM6's frame counter ($F3),
  not MM3's $95 (up to 3 frames between landing and the first tick). Wood's shield shows routine $3C
  one frame late in the trace only (MM6 runs it before the body; motion identical). Pieces: 13 of 16
  (W3a); the missing three ($1B/$1D/$1F) are short-lived, so the last-piece frame matches
  (checked by simulation against MM3's run: kill to free 159 frames MM3, 153 MM6 for its kill spot,
  both = last piece + 1). Shutters: MM6's room scroll (128 frames) instead of MM3's 64.

## Done (2026-12-12, W3b): Wily Machine 3 (Wily 5), Gamma (Wily 6) and the in-stage scenes after them
- Files: `src/mm6_boss3w_machine.c` (WM3: controller $82 in slot 8 = the bar, form-1 target $83, legs
  $85/$86/$88/$89, feet poles $84 (behind the BG), body part $87; children as $82 by O_PHASE role: ball $E4,
  bomb $E6, pellets, explosions, the turret's contact box (hitbox $18 at y+24), the scene's figure $EE). The
  512-px BG body (screen $1A of geometry bank $0D) is redrawn each frame into CIRAM $400 as a ring of the 33
  visible columns; layer = 3 bands (stage / line $5E: page row 58 at x = offset / line 174: stage row 22).
  Move handlers h0-h9, firing, form-1 NT patch (`wily_machine_b_nt_data`), refill, form 2, crouch, death
  (BG pals 1-3 black, explosions, colour-0 flash), then the 5.7 auto-walk (pad injection: $40/$42 and the
  derived $99/$9A, slot 8 runs before the player) with the figure, jump, `$F0 = 1` -> Wily map.
  `src/mm6_boss3w_gamma.c` (Gamma $7A in slot 8, one hp; parts $79/$7C/$7D, box $7B, floor objects
  $7E/$7F/$80): BG CHR $6C/$6E written into CHR-RAM $0000 while SR_CHR, the intro fade (bank $12 $AE81 /
  $AE8D), phase 1 (bomb $0C by |dx|, shot pairs $51), hp < 15 -> explosion ring (fixed $D7E9.. velocities,
  as many as MM6's slots hold), the 27-frame slide (top band = screen $04 of bank $11 at y = scroll_y),
  phase 2 (fist $50 at 4.00 every $B5, the $6A floor scroll, head sprite $6B; bands: layer top / line 83
  stage row 83 px / line 160 the hand + spike strip as a ring at x = $6A: each band shows page row = line, as
  MM3 measured line by line; the old 82/158 split drew row 156-157 twice = the stray line), kill zones = MM6 death
  (O_HP = $80, as the Dust press), platform $7F carries (en_push_player by the $6A step); death, Wily falls
  ($EF), the 5.8 debris scene ($7C debris x E0/30/B0/68 every $C0 f, the player parked + hidden under #3,
  fragments, $7D object, string 10 in a text window from line $D0 = layer page rows 26-29 with the font
  tiles of CHR $66/$72 put in tile numbers the stage rows do not use), `$F0 = 1` -> MM3's ending (C3).
- Shared edits (small): `mm6_boss3w.c/.h` (anim lists for $79-$89, `b3w_machine_ai` / `b3w_gamma_ai` in
  the lookup, the two frame calls), `mm6_layer4.c` (layer allowed on MM3 Wily stages), `CMakeLists.txt`
  (2 sources), `mm6_enemies3x.c/.h` + `mm6_enemies.c` (S3 gap 5: rooms over 96 sprite tiles share ids
  and `show_tiles3` writes a drawn frame's tiles again from the MM3 ROM, as MM4/MM5's show_tiles; only
  in such rooms: wily3-5 room 1 (101), wily3-6 room 2 (105)). No new hooks.
- RAM: object RAM; stage RAM 16 bytes on Wily 5 and on Wily 6 (SR_* in each file). Frame hooks run only
  in a frame whose boss AI ran (the stage RAM is the stage's then; a stale byte had put Gamma's CHR into
  Wily 6's first room after a Wily 5 clear).
- Deaths (check_weapon_hit_boss_death): music stop, pieces from the fixed bank's $D7E1/$D7F1/$D801/$D811
  (+ slot; outer ring 3.00, inner 1.50, x/y += speed, gone off 0-255) in MM3's slot priority (13 of 16 fit);
  WM3's entry 0 = the Wily figure $6D rising; Gamma: Wily $EF (4.A3 up, lands K+47 at x $AF). The waits
  (pieces gone -> victory music $38 / $37, 255 f -> scene) count MM3's virtual pieces from the kill point
  (`pieces_time`), not MM6's drawn ones (MM6 lags ~10 %). Gamma keeps the head band (drills) until then.
- Scene timings vs MM3 recomp (Megaman3NESRecomp/build-C3, routes in build-W3b/qa/m3, gdb s_no_flicker=0):
  WM3 kill -> music K+137 at the route's kill point (64,111: turret crouched, +$20) vs K+121 at MM3's
  ($80,$4F); origin = the hit turret's x/y in both (MM3 copies ent_x/ent_y of the boss slot). +16 frames:
  MM6 lag while 13-14 objects are up (MM3 recomp: 0 lag frames there); the waits count logic frames; +256 scene,
  walk, figure, 120 / 80 / 60, jump landing 41 f, 120 -> teleport: all equal. Gamma: music K+129 (MM3 K+129),
  blocks every 64 f after 255, #3 lands +37 (36), $7D +60, reveal +120, text 1 tile / f, launch, teleport: within
  3 f (MM6 lag). Walk length differs with the player's x at the kill.
- QA: `x-wily3-5-fight`, `x-wily3-6-fight` (checkpoint restart in the boss room, player hp held; boss hp
  poked down to shorten them: WM3 target 0 at 3300 + one shot, turret 2 at 4000, 0 at 4600 + jump-shots;
  Gamma 13 at 3600, then phase 2 is killed by real Top Spin contact (env MM6_WPN_BEATEN=1000
  MM6_WPN_EQUIP=13, player placed under the head at 4170: 7 contact hits of 2). Search Snake on the head:
  2 (MM3 row $E9) -- it was deflected before: `mm6_boss3w_routine` now also answers WM3 / Gamma hit boxes
  (b3w_machine_rt / b3w_gamma_rt) for the weapons' deflect test. stock_regress vs build-head/b: 168/168. Traces (`MM6_ENEMY_TRACE=1`): `[wm3]`, `[gamma]`.
- WM3 ring: with an even first column the 33rd column shares its 16-px attribute cell with the first visible
  one; the cell with more non-blank pixels keeps its palette (one free CIRAM page; MM3 has two).
- Gaps: flash phase (MM6 $F3 vs MM3 $95) can be opposite; kill SFX $17 plays on the MM3 driver (as W3a); MM6's own
  walk anim / jump arc / teleport-out are used for the scenes (x forced 1 px/f, landing time equal).

## Done (2026-12-12, W3a): MM3 castle-boss base + Wily 1-3 bosses
- Files: `src/mm6_boss3w.c/.h` (shared base, API published for W3b / D3: MM3 damage rows of bank $0A by
  routine, MM3 window rule, slot-8 bar + fill, input lock, `b3w_end_fight` = rings + MM6's boss-room ending
  3F:F95A, MM3 RNG $E4-$E7 stepped once a frame on 44-54, MM3 probe-config movement, MM3 anim-state helpers),
  `src/mm6_boss3w_kamegoro.c` (Wily 1: Maker $5E in slot 8, turtles / bombs / splashes as $5E children,
  current spawner + currents $5F), `src/mm6_boss3w_devil.c` (Wily 2: eye $81 in slot 8, flying / column
  pieces, eye shot, body contact child; the BG body = two 24-bit masks in stage RAM, one block write a frame
  = MM3's busy-buffer retry, redrawn into CIRAM at frame end by `b3w_devil_frame`), `src/mm6_boss3w_holograph.c`
  (Wily 3: real one $33 in slot 8 + 2 copies + shots). All tables read from the MM3 ROM by bank-$12 label
  address (`tools/crossover/mm3/labels.py` prints them from the disassembly, checks .byte lines vs the ROM).
  Themed rows: `mm6_weak.c` k_mm3x (rows 8-13; 0-7 = Docs, D3), WEAKNESS_CHART.md "MM3 Endgame".
- Shared edits: `CMakeLists.txt` (4 sources), `mm6_enemies.c` (`mm6_boss3w` first in ai3_for's lookup),
  `mm6_enemies3x.c` (`mm6_boss3w_anims`: the fortress kinds' anim ids, bank $15 flag), `mm6_crossover.c`
  (`mm6_boss3w_frame` at frame end on 44-54), `mm6_weak.c/.h`. No new hooks.
- RAM: object RAM only, plus stage RAM bytes 0-7 on Wily 1 / Wily 2 (Wily 2: 0-5 body masks, 6 busy, 7 the
  kind's MM6 type). Note: `init_obj` rewrites O_HP of a child on its first frame (kind hp), so a child's
  data set at spawn must not live in O_HP.
- QA: routes `x-wily3-1-fight` / `-2-fight` / `-3-fight` (boss room restart, hp held, buster bytes poked
  into inboxes; each ends with `[wily3] Wily N clear -> map` and the next Wily stage running).
  `MM6_ENEMY_TRACE=1` prints `[kamegoro] wave N cleared`, `[devil] block ...`, `[boss3w] ...` hits.
- Follow-up (W3a, frame by frame vs the MM3 recomp, build-C3 under gdb `s_no_flicker=0` AND `--widescreen off`:
  its default widescreen keeps entities alive in the margins, so pieces / shots outlive the NES screen):
  - Tools: `MM6_B3W_TRACE=1` (MM3-shaped entity lines + `[b3w] -- bar rng px py fr` frame ends),
    `MM6_B3W_SEED` (MM3's $E4-$E7 on the bar-full frame), `MM6_B3W_SPAWNER` (Wily 1's current spawner, placed
    before the bar from an RNG the seed misses), `tools/crossover/mm3/m3cmp.py MM3.flog MM6.txt --rt .. --keys ..`
    (aligns on the first bar-full frame; compares entity sets slot-free + the RNG).
  - Kamegoro (player held, hp held): routines F0-F4 x/y and the RNG identical for 1543 frames (all 5 waves).
    Fixed: the bar-full frame runs into state 1 (MM3 falls through); a leaping turtle ends its leap once falling
    below y $20 (was inverted); currents spawned into lower slots skip their first run (`b3w_spawned` /
    `b3w_new_child`); carries per §RNG (b3w_rng_adc).
  - Devil: eye / flying / column pieces identical for 1570 frames; shots: x identical, y +-1 (below). Fixed:
    bar-full fall-through, eye anim ticks only while drawn, the eye's timer counts down on a shot frame,
    a child's anim gets the tick MM3's spawn-frame draw gives, the shot aims with b3w_homing (bit-exact).
  - Holograph: figures and shots identical (x, y, shown; incl. warps, RNG) for 2050 frames from the bar.
    MM6 has 14 slots, MM3 16, and MM3's shots aimed above the top live on (y screen -1), so MM6 used to run
    out at 923 frames. Now the shots live in a model of MM3's slots $10-$1F (mm6_boss3w_holograph.c, record
    `mm6.boss3w.holo`, `b3w_holo_register()` from mm6_crossover.c): highest free slot for copies and shots,
    MM3's run order (drive(): each shot in its slot's turn, figures through en_run_now; a shot off the screen
    frees its slot after the frame), sub-pixels left in a slot reused. A shot on the screen is drawn / touched
    by a proxy MM6 object (phase $90, timer = MM3 slot - $10, routine $8F for the deflect test); above the
    top it has none. QA: `MM6_B3W_HOLOSUB` = MM3's $350-$35F + $3B0-$3BF at the restart (32 hex bytes; without
    it the shots start from other sub-pixels: +-1 px, then parts).
  - Deflect test (`mm6_boss3w_routine`): Kamegoro F0-F4, Devil E0/E1/E2/8F, Holograph F5/8F, from live state
    (`en_slot_kind()` in mm6_enemies.c). Checked on the aim routes with MM6_WPN_EQUIP=k, MM6_WPN_BEATEN=bit k-1
    (Needle 100 ... Shadow 8000) and `MM6_WPN_FULL=1` (new QA env, mm6_weapons.c: owned weapons kept full; without
    it Hard's 14 fists are gone at 4707, before the Devil's eye first opens at 5110, so it "never hits"):
    Devil: Hard 6x5 kills, Needle 28 kills, Shadow 10x3 kills, Magnet / Gemini 1 per hit, Top / Snake bounce;
    turtles: Hard 6, Snake 6, Shadow 3, Needle / Magnet / Gemini 1, Spark freezes; Holograph: Snake 4x7 kills,
    Hard 4, Needle / Gemini 1, Shadow 2. Top Spin is contact only (no hits on aim routes).
  - Death (all three, in the base: `b3w_boss_death(o, anim)` + `b3w_dying(o)`): MM3's pieces ($5B, Holograph
    $7A) from the fixed-bank velocity tables, music stop + SFX $17, victory music $38 the frame after the last
    piece is gone, 254 frames, teleport. Holograph killed at MM3's kill frame / position: death 2720, music 2868,
    teleport 3122 in both. W3b's bosses can use it (mm6_boss3w.h).
  - Left as is (explained): shot y +-1 = MM3's stale y_sub of a reused slot (init_child_entity keeps it);
    MM6 drops objects at screen x < 4 (en_offscreen), MM3 keeps them to 0; MM3 draws a lower-slot child in its
    spawn frame, MM6 from the next (the trace sees it at once, the screen one frame later).
  - Holograph hittability: MM3 DOES test visibility (check_sprite_weapon_collision $FB7B and the player
    contact test skip ent_flags bit 2), so hidden figures take no hits and do no contact damage: kept.
  - Spark Shock freezes turtles as MM3's routine $F1 row ($58): `mm6_boss3w_spark_freezes` (mm6_wpn3_spark.c).
  - Wily 1 screen 13: the appearing blocks (bank09 stage_clear_spawner zone 4): pseudo kind `MM6_EN3X_BLOCKS`
    ($D4, placed on page 13 by mm6_enemies3x.c), spawner + blocks in mm6_boss3w_kamegoro.c, tables from bank 9.
    The spawner ticks at frame end (`b3w_blocks_frame`; MM3 runs it in the beam-in, MM6 runs no AI then) and
    resets on READY / the beam (continuation 3B:8DE2-8E09): first group 59 frames after the first beam frame
    in both (MM6 3760 -> 3819, MM3 2527 -> 2586). MM6 spawns at frame end, so a block shows a frame later.
  - Routes `x-wily3-1-aim` / `-2-aim` / `-3-aim`: real buster shots (player position held, B every 8 frames).

## Done (2026-12-12, H3): Wily 4's hub and refights, Break Man's fight, Wily 3's conveyors

- **Wily 4 hub** (`src/mm6_wily3h.c/.h`, model: `mm6_wily2.c`'s Wily 5): MM3's pods ($8A) on pages 6 / 7 / 9
  and the hub's eight (bank $09 $8500 / $8508, skipping beaten bits of the refight mask = S3's save byte 28)
  are drawn as MM3's anim $67 light (sprites at 3F:E1E1) and touched as `teleporter_collision`; a touch
  teleports out (MM6 beam) and reloads Wily 4 at `warp_screen_table` $DE5E's page (`$F0 = 2` trick, HP kept,
  lands without READY). Arenas run the Robot Master as a guest (`mm6_wily3h_guest()`: `mm6_enemies.c`
  `stage_now` / `page_now`, his stage's ticks off; `mm6_crossover_mm2_tile` reads Wily 4's terrain), MM6's
  intro object $93 at his list x, MM3 music $0C. Win: mask bit, music off, large health ($39), the return pod
  at the arrival point -> back to the hub at that pod. Hub exit to page 9 held at x $E8 until all eight;
  dest 2 (page 9) is S3's Wily 4 clear; a death restarts at the hub. Record `mm6.wily3h`. QA:
  `MM6_WILY3_REFIGHT_HP=n`, `MM6_WILY3_TRACE=1`. Route `x-wily3-refights` (all eight, then the clear).
- **Break Man** ($53 variant of the Proto Man AI in `mm6_enemies3_magnet.c`, pseudo type `MM6_EN3X_BREAK`):
  24 hp, buster only (`break_guard`), his anims ($8A/$8C/$8F/$73, MM3's tya quirk kept: wall jump $86, shot
  $85), whistle from the beam (player stunned once standing), music $0C after it, defeat = rise off the top, then Mega Man beams out
  -> S3's Gamma flow. The centre cell now loads him straight from the select (`mm6_wily3_enter` returns 0;
  hook `mm6.wily3h.boss-show` skips 3C:80C5 for him); he starts at x $30. Route `x-break3-fight`
  (death at 2400 restarts the fight; the win -> Gamma -> Wily 1).
- **Wily 3 conveyors** (`src/mm6_set3.c/.h`): pushers $8B-$8D as invisible MM6 solid boxes moving 1 px/f
  (wrapping in their screen, kept on screen by `en_offscreen`), carrying the rider; the three BG strips as a
  second outside owner of `mm6_layer4.c` (`mm6x4_layer_ext2`, up to `MM6X4_EXT_SPLITS` 8; the terrain probe
  skips Blizzard's offset while such splits are armed), scrolled by the pushers' own travel. Route
  `x-wily3-conveyor` (rides a bottom-row platform into the spike wall, as in MM3).
- Hooks: `mm6.wily3h.sprites` (3F:E1E1), `mm6.wily3h.boss-show` (3C:80C5). Shared edits: `mm6_wily3.c`
  (calls into wily3h; Break Man's $51), `mm6_enemies.c` (guest, ticks, `mm6_set3_ai`, pusher off-screen
  rule), `mm6_crossover.c` (guest terrain), `mm6_layer4.c/.h`, `mm6_enemies3x.c` (Break Man anims),
  `CMakeLists.txt`, `game.toml`.
- **Doc Needle's Giant Met** ($57, routine $FC, 12:2136, `mm6_set3.c`): on MM3 screens $15 / $1A the
  object waits for its page, then 65 frames of MM3's progressive fill, then layout $1F of bank $08 is drawn
  into the CIRAM $400 canvas (`mm6_boss2w.h` b2w_canvas_*) and shown by `mm6x4_layer` (doc3 stages now
  accepted; `mm6x4_layer_frame` called from `mm6_set3_frame` for Doc Needle) as MM3's bands: canvas from
  line y - $21, the stage again from line $B0. AI per giant_met_init: up / down 0.5 px/f in y $48-$80,
  timers 240 / [$1E,$3C,$3C,$5A], RNG $E4-$E6 as MM3 (b3w_rng_adc), pellet spread ($6F, routine $0F) or
  three Mets ($1D, routine $6D: fall, bounce facing the player, walk), 30-frame stand. Shots hit only a
  shape-0 box at its x/y (a child object, routine $FC's damage row, hp 10); the body is contact $98
  (shots pass). Death: art gone, three explosions, giant_met_pal_table's 16 colours. State in object RAM
  and `en_stage_ram` 10-12 (no statics). `mm6_enemies3x.c` decodes anims $1D/$6F/$71 for $57. QA
  `MM6_GMET_HP=n`; route `x-docneedle-giantmet` (hp 1: hit at ~3846, death). Explosions play MM3's $71
  once.
- Follow-ups: Break Man shows no boss bar ($0642 stays 0, as MM3: he is no boss slot there); his whistle
  starts at the beam (MM3's cutscene_init runs while the player state is non-zero; MM6 runs no objects
  during the beam, so its 34 frames are counted): he appears 180 frames after Mega Man, as in the MM3
  recomp (was 34 late). Refight arenas now use Wily 4's room BG palette (`mm6_enemies.c` room load; was
  the Robot Master's own stage colours), matching the MM3 recomp shot. `mm6_set3.c`'s armed flag is
  `en_stage_ram()[9]` (saved), no C statics. The pushers' late spawn after a page-9 checkpoint start did
  not reproduce on the current tree (spawned first life, both with and without the off-screen rule); the
  route now plays the first life.
- Checked against the MM3 recomp (2nd pass): Wily 3 strips move 1 px/f each way as MM3's; riding a bottom
  pusher he stands at MM3's height (boxes raised 1 px for it) and reaches the spike wall at the same x;
  MM6's spike check kills 2 frames later (its own wall probe). Break Man: hit -> beam -> gone 40 frames as
  MM3. Mega Man's beam-out is MM6's teleport (38:923A), 10 frames shorter than MM3's warp, and at its end
  MM6 marks the player gone (hp $FF), so his bar shows empty for the ~5 frames before the fade (MM3 keeps
  it). Savestates taken mid-split (Wily 3 at 3330, Giant Met at 3500) reload to identical frames.

## Done (2026-12-12, C3): MM3's endgame cutscenes in MM6's castle-map screen

- Files: `src/mm6_scene3.c/.h` (model of MM3's machine: its RAM, sprite renderer, fades, metatile fill,
  bank $0E text streamer, sound queue, NMI; the Gamma cutscene and the Wily map scripts; the host),
  `src/mm6_scene3_int.h` (engine, protothread `M3_YIELD`), `src/mm6_ending3.c/.h` (the ending, bank $0C).
  Assets read from the MM3 ROM at run time (labels and addresses in the files). API for the castle flow:
  `mm6_scene3_begin(scene, arg)` (1 Gamma, which runs on into the map for Wily 1; 2 map, arg 0-5;
  3 ending, then MM6's select on the MM3 page) and MM6 `$F0 = 4`, as `mm6_ending2_begin`.
- No new hooks: `mm6_scene2.c`'s 3B:BB4C / 3E:C5F6 and `mm6_ending2.c`'s 3E:CDC0 ask scene3 first (enabled
  when MM3 is present). State: savestate record `mm6.scene3` (whole model, fingerprinted by build:
  savestates mid-scene restore and continue pixel-identically).
- MM3's IRQ splits: mode $11 text window = one composite BG pattern table (font tiles renumbered into free
  tile numbers below the line); results scroller ($0F) and wipe ($10) = new outside-owner chain in
  `mm6_layer4.c` (`mm6x4_layer_ext`, splits on MM6's handler $03 like [S]) plus the composite CHR.
- Shared edits: `mm6_music.c/.h` `mm6_music_mm3_scene(id)` (MM3 driver, ids as MM3's queue);
  `mm6_crossover.c` (enable, `mm6_scene3_frame` at frame_end); `CMakeLists.txt`; `nesrecomp`
  `runner/src/mod_savestate.c`: `NES_MOD_MAX_SAVESTATE_HOOKS` 32 -> 64 (the crossover registers 35+
  records: the ones past 32 were silently not saved, `mm6.scene3` among them).
- QA: `MM6_SCENE3=map:N|gamma|ending` (`MM6_SCENE3_AT`, default 2400), routes `x-scene3-map/-gamma/-ending`.
  Verified per frame against the MM3 recomp (`Megaman3NESRecomp/build-C3`, route pokes `$75`/`$74` from
  Needle's stage): maps 0, 3, 5, the whole Gamma cutscene and the ending (EPILOGUE to the last roll call)
  are pixel-identical from the scene's fade-in, except line 64 of the results scroller (MM3 writes its x
  mid-line; ours lands in hblank) and the staff roll's robot-master sprite (the MM3 recomp draws none; ours
  draws it per MM3's code; open). `MM6_SCENE3_OFF=1` disables the module (crossover_regress against the
  same binary with it set: only x-scene3-* and x-wily3-* differ, the scenes playing).
- Gaps: the scene starts from black (MM3 fades the last stage picture: here MM6 did); MM3's 180-frame hold
  before the ending is skipped; the ending ends with a fade where MM3 runs its password screen (bank $0F).
  Not done (5.7 / 5.8, in-stage): Wily 5's auto-walk (player state $14, Break Man slot $1F anims $6C-$6E)
  and the post-Gamma debris scene (state $15, debris $7C/$78/$7D, string 10 in a mode $11 text window):
  both are scripts in the stage arena, not castle-map scenes; the engine here (text, sprites, mode $11
  composite) can be reused for the text window.

## Done (2026-12-12, S3): MM3's endgame foundation (WILY3_DESIGN.md work item 1)
- **Numbering** (`mm6_crossover.h`): k 44-47 Doc Needle / Gemini / Spark / Shadow (MM3 stages $08-$0B), 48 Break
  Man (Hard Man's table bank $03 from room 13 = screen 24 only), 49-54 Wily 1-6 ($0C-$11); `MM6X_STAGES` 55;
  helpers `mm6x_is_doc3 / is_break3 / is_wily3 / is_mm3x`, `mm6x_mm3_stage(k)`, `mm6x_doc3_rm(k)`; alias sets 7
  (44-48) and 8 (49-54); banks 586-639 (TSA 586+2i, enemies 608+2i, lists 630, CHR 632+). Names `docneedle`,
  `docgemini`, `docspark`, `docshadow`, `break3`, `wily3-1`..`wily3-6` (`--mm2-stage`).
- **Converter:** `mm3_rooms()` stops at $FF or a later $00 and starts at `mm3_r0(k)` (Break Man 13); the
  vertical-room trim is for k 8-15 only. Table bank = MM3 stage, geometry bank from the fixed bank's table at
  PRG 0x3C8B9 (Wily 3 and 5 -> $0D). Mid-stage shutters: the last page's column 15 of an exit-$20 room with a
  door pattern is air. Doc Gemini's blocks (switch kind 2, shared like MM4's), Doc Gemini's door A under water,
  Doc Shadow's 3-cell door A. Music: ROM table at PRG 0x3CD0C (`mm6_music.c`). Checkpoints: MM3's $AAF8 list
  moves $0684 (`mm6_wily3_frame`).
- **Enemies** (`mm6_enemies3x.c`, built at run time from the ROM, like MM2 Wily): MM3's spawn lists with the
  existing MM3 AIs; anim/tile ids from `mm6_enemies3x_types.h` (`tools/crossover/mm3/gen_mm3x_types.py`, ids and
  names only). Stub AI `mm6_boss3x_stub.c` (loops its first anim, takes hits) for every endgame boss; a stage
  boss's death (Break Man, Wily 1-6 bosses) ends the stage via `mm6_wily3_boss_down`. Doc stages: the first Doc
  Robot is placed (stub, does not end the stage); the second is recorded (`mm6_en3x_stage_boss`) but not placed:
  MM6's stock boss (Blizzard Man) fights in his room.
- **Flow** (`mm6_wily3.c`, hooks `mm6.wily3.result` CD84 / `new-stage` CE58 / `loaded` CE29, record `mm6.wily3`):
  MM3 page tiers (`mm6_wily3_tier`): all 8 MM3 RMs -> Doc faces in the corners (CHR $74, palette bank $18
  $9D36, read at run time); 4 Docs -> centre BREAK MAN (via MM6's castle map); Break Man -> centre DR.WILY
  CASTLE. Break Man's win: bit 48, all ammo refilled, C3's Gamma scene, Wily 1. Wily clears chain through C3's
  Wily map (ammo kept, HP full); Wily 6 -> ending -> MM3 page. EXIT STAGE keeps the stage reached. Save v12
  (bytes 26-28: Docs + Break bits, Wily stage reached + cleared bit, refights); v1-v11 load. QA:
  `MM6_WILY3_CLEAR=N` forces the clear N frames after any MM3 endgame stage loads; `MM6_WILY3_TRACE=1`.
- **Routes:** `x-doc{needle,gemini,spark,shadow}-{start,boss}`, `x-break3`, `x-wily3-{1..6}-start`
  (gen_crossover_routes.py), `x-wily3-flow` (Docs -> Break Man -> Gamma -> Wily 1), `x-wily3-exit`.
- **Gaps:** every endgame boss is a stub (Docs $68-$6F, Break Man, Yellow Devil, Clone, Kamegoro, Holograph,
  Gamma $79-$89); Wily 4's teleporters ($8A) and refights; Wily 3's conveyors ($8B-$8D); no fortress-approach
  scene before Break Man and no Doc-tier switch scene; a Doc stage's intro is its Robot Master's.

## Done (2026-12-11): MM2's Wily Castle, EXIT STAGE, MM6 W-tank
- **Wily 1-6** converted at run time like the Robot Master stages (TSA 558+2w, map 559+2w, enemies 570+2w, BG
  CHR 582-584, lists 585; banks 586-639 free), MM2's checkpoints, music and enemies. Unlock: all eight MM2
  bosses beaten (PRG override at 3F:F233 opens the centre cell). Flow hooks at 3E:CD84 / CE58 / CE29: a clear
  goes to the Wily map ($F0 = 4 -> CDBD) then straight into the next stage; ammo carries over, refilled only on
  castle entry and on CONTINUE; CONTINUE resumes the stage reached (save byte 19).
- **Scenes:** castle intro and Wily map (pixel-identical to MM2), MM2's ending after Wily 6 (12302/12304 frames
  hash-identical to MM2), which returns to the MM2 select page with "DR. WILY CLEAR" (hook 3E:CDC0).
- **Bosses:** Mecha Dragon (drifting blocks, layer-drawn dragon), Picopico-kun, Guts-Dozer (palette cycling as
  MM2), Boobeam Trap (Crash Bomber; others do nothing), Wily Machine 2 (both forms, refill, shield rules, death
  scene with the fall into Wily 6), Alien (Bubble Lead; others and Time Stopper refill it) with the hologram
  reveal; Big Fish and Wily 6's drippers. **Themed picks** (user, 2026-12-11) on top: one weapon per other game,
  table in WEAKNESS_CHART.md "MM2 Wily Castle"; Boobeam turrets take 2 themed hits, the Alien 1 per themed hit.
  The intro/bar-fill input lock is one helper that parks Mega Man on 39:8000 (savestate record
  `mm6.boss2w.lock`).
- **Wily 5 hub:** 8 capsules with MM2's blinking lights (hook 3F:E1E1), the gate room and the Machine room.
  Wily 5 is 5 pages: 0 hub, 1 gate room ($28), 2 Machine room ($29), 3 ($2A, unused), 4 MM2's shared refight
  arena (screen $19, room $13; user, 2026-12-11). Refights as MM2 (`mm6_wily2.c`): capsule contact by MM2's
  ranges, no READY, the boss drops while he beams in (+15 frames vs MM2's +14), music $0B; the Robot Master is a
  "guest" (`mm6_wily2_guest()`: its kinds, AI and sprite CHR, terrain queries read the arena; Metal's belt off);
  BG colours 9-11 from MM2's palette_color_data (X=2 for Bubble: blue). Bubble's refight is water as MM2's
  player_ground_collision (boss_id 3): the arena's air reads as water during his fight only. Win: death rings,
  MM6's large life item (+10, 250 frames as MM2), the $7D return capsule; back to the won capsule in 10 frames
  (rows/CHR uploads applied at once: hooks `mm6.wily2.rows` / `flush` / `chr` / `beam-pose`). A Wily 1-5 clear
  without a teleport goes black at once (hook 3E:CA3D) as MM2. `x-wily-refights` fights all eight.
- **EXIT STAGE** (user, 2026-12-11): bottom-middle box of the pause menu in every stage, A then "EXIT? PUSH A"
  and A again. Leaves to that game's select page with no death / lives lost; save written. Keeps the Wily
  stage reached, the hub capsules (save v10 byte 20), MM6's own fortress stage (byte 21; MM6 used to skip the
  select while $51 bit 3 was set) and weapon energy (savestate snapshot). MM6's ending (3E:D1F3) clears byte 21:
  checked in a run by `x-mm6-ending` (Wily 4 via EXIT STAGE with $51 = $0F, Wily Machine 6 / Capsule killed by
  poking slot 8's HP $03ED to 1 once per form and shooting, the ending, RESET, CONTINUE -> Mr. X Fortress 1).
  MM6's Wily 3 refight capsules too (save v11 bytes 22-25): MM6 keeps them as map-change bits $0348-$034B
  (39:8F42 after a refight win, 4 bits per capsule; $034C = $FF opens the exit once all are set), which CE58
  clears on every new stage. Taken on leaving Wily 3, put back once when it loads again (also from the save);
  a death keeps MM6's own (CD4C), a game over clears them as in MM6; the ending / a new game forget them.
  `x-exit-mm6-caps` (Blizzard's refight, EXIT, Wily 3 again: his capsule stays closed).
- **MM6 W-tank:** Flame Man ($51 = 3), object 50, page 18, past the oil pit (`k_w_mm6` in `src/mm6_tanks.c`).
- Routes: `x-wily{1..6}-start`, `x-wily{1,2,3,4,6}-boss`, `x-wily4-themed`, `x-wily5-machine`, `x-wily-unlock`,
  `-chain`, `-continue`, `-hub`, `-hub-machine`, `-ending`, `-exit`, `x-exit-stage`, `x-exit-mm6`, `x-mm6-wtank`,
  `x-mm6-ending`, `x-exit-mm6-caps` (second line `# env: ...` sets env for a route; `{save}` in `# args:` is a fresh progress file
  per run, for routes that CONTINUE from the save).
- Checked against MM2's own run (B2, 2026-12-11): the Dragon's phases, bob, aim and breath stream match frame
  by frame (`MM6_B2W_TRACE=1`); Guts-Dozer's Mets use MM2's Wily 3 branch of the $34 AI (`b2w_guts_met`);
  Picopico's erased wall cells stay solid in MM2 too (collision is read from the ROM map).
  The breaths live in a pool outside MM6's slots (state record `mm6.boss2w.dragon`, hooks
  `mm6.boss2w.dragon` / `-full` at 3F:E27A / E283, one hidden $68 proxy object for MM6's contact test), up
  to MM2's 16 slots less the room's other entities (10 in MM2's run, was 7); MM2's lag in the stream is
  modelled from its cycle counts (`overran()`, MM2_WILY.md §3.1) and copied as a frame where nothing
  runs (hook `mm6.boss2w.dragon-lag` skips the object loop 3F:E41C, `-anim` holds the draw pass's anim
  timers at E221; that frame's presses stay new; not while the player is down), so the stream builds one breath every 3 frames as in MM2 and the
  refills land +194 / +313 / +431 frames after the first breath (MM2: +195..198 / +312..315 / +431..432). The dragon and Picopico's robots aim at
  the player's y after his move (`b2w_player_y_now`: MM2 moves him before its enemies). The bar fill is
  frame-counter phased in both games (MM2: 110-113 frames by its phase; MM6: by $F3).
- Wily Machine 2's death scene matches MM2 frame by frame (M2, 2026-12-11): 16-slot explosion pool with MM2's
  RNG and sprite cycling (hooks `mm6.boss2w.machine` / `-full` at E27A / E283), no lag, contact damage and input
  off after the kill as MM2's boss_defeated_sequence, saucer drawn from the kill frame (`en_run_now`). Also fixed:
  the Machine's art (CHR to tile $5C, attributes $27D3+8r: MM2's NMI copiers add $20 / 8 to the address).
- Remaining known differences: the Dragon's lag frames follow MM2's cycle budget but not its sound
  driver's per-note cost (that knife edge is taken every other time); Bubble's refight boss lands at ~+18 (intro floor check under water).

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
5. **Not started, possible next goals (ask the user):** Wily / fortress stages for MM1, MM3-MM5 (MM2's is done:
   reuse `mm6_wily2.c` / `mm6_scene2.c` / `mm6_boss2w.c` as the pattern); growing
   `tools/crossover/qa/` (a route per crossover stage); older-macOS / Intel builds (libraries built from source with
   a deployment target).
