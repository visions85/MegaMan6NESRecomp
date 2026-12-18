# MM5 endgame in the crossover: design (2026-12-17, approved by the user)

Fifth and last castle, after MM2's (`../mm2/WILY_DESIGN.md`), MM3's (`../mm3/WILY3_DESIGN.md`), MM4's
(`../mm4/WILY4_DESIGN.md`, the closest pattern: MM5 runs MM4's engine and stage format) and MM1's.
Research: `MM5_ENDGAME_STAGES.md` (stages, flow, cutscenes, porting notes §6) and `MM5_ENDGAME_BOSSES.md`
(bosses, damage tables, proposed themed rows §6.1).
Scope: Dark Man's castle 1-4 and Wily Castle 1-4 with every cutscene, in MM5's order.
Standing rules from the earlier castles: every cutscene kept; continue resumes the stage reached; every
castle boss also weak to one themed weapon per other game (MM5's own weaknesses at MM5's damage); EXIT
STAGE everywhere; MM6 need not stay stock but every stock-check difference is explained.

## Corrections found by the research

- The castle bosses are the four Dark Men (DM1-DM4), Big Pets (W1), Circring Q9 (W2), the Wily Press
  (W3), Wily Machine 5 and the Wily Capsule (W4). There is no Mega Water S or Wily Tank.
- `MM5_BOSSES.md` calls types $91/$93/$96/$98 "fortress refights": they are Dark Man 1-4's own fights.
  Type $B9 is Dr. Light's cage; the Capsule is $AA. Fix those lines in `MM5_BOSSES.md` with step S5.
- The two docs disagreed on whether Wily 3's refight mask `$6B` is read: it is, by the hub loader (bank $0B
  $8000), which closes won pads and opens the exit at `$FF`. Pads themselves don't check it.

## Play order

1. 8 MM5 Robot Masters beaten → the MM5 select page's centre cell plays MM5's centre flash (17:L8AF1).
   The eight RM cells stay choosable (crossover rule).
2. Centre → Dark Man map → DM1 (Dark Man 1) → map → DM2 (Dark Man 2) → map → DM3 (Dark Man 3) → map →
   DM4 (spiked crusher, then the fake/real Proto Man scene, then Dark Man 4, then the aftermath, player state $14).
3. Wily reveal (three typed messages, saucer, castle scroll) → Wily map → W1 (Big Pets) → map → W2
   (Circring Q9) → map → W3 (approach, pad hub, 8 refights, exit pad, Wily Press) → map → W4 (Wily
   Machine 5 → Wily Capsule in the same room → Wily begs → Dr. Light's cage → lights out and collapse) →
   MM5 ending (desert scene, cast roll, staff crawl, "PRESENTED BY CAPCOM").
4. START (or ~10 s into the last ending screen) returns to the MM5 select page with the centre marked
   beaten; choosing it again replays from DM1, as the other castles do.

## Numbering

k 68-71 Dark Man 1-4 (MM5 stages $08-$0B), 72-75 Wily 1-4 ($0C-$0F). `MM6X_STAGES` 68 → 76; the rematch
room keeps k 67, so audit everything that assumes `MM6X_HUB` is the last stage. Helpers in
`mm6_crossover.h` like MM4's: `mm6x_is_dark5(k)`, `mm6x_is_wily5(k)`, `mm6x_is_mm5x(k)`, `mm6x_mm5_stage(k)`;
`mm6x_game_of` = 5. Audit every range test and every array sized by `MM6X_STAGES` or by `k - 24 < 8`
(`mm6_crossover5.c` `s_lay[8]`, `s_chr0[8]`, TSA / start-CHR bank ranges, music, weakness, select, save).

## Converter (`mm6_crossover5.c`, research §6.2)

- Accept MM5 stage ids $08-$0F. Grow the per-stage arrays to 16 (map k → 8-15), not a second set.
- **Two banks per stage:** blocks/TSA/CHR-set reads use bank27 = F:$D4C2[stage]; rooms, layouts, spawns
  stay on the stage bank. DM4 reads bank 8, W4 bank $0E. W3 arenas (screens 8-15) take blocks per screen
  from banks 0-7 (F:$D793).
- Section walk: W1 stops at room 15 (rooms 16-22 are junk); DM4 has one boss room and no corridor;
  W3 and W4 have no bit-7 rooms: hand-written page plans (`door_page -1`), as MM4's Wily 3/4.
- New converted banks for TSA/map and BG CHR past the current `MM6X_MM5_TSA_FIRST`/`STCHR_FIRST` ranges;
  check the static budget; prefer loading the current stage's pages on demand.
- Checkpoints from MM5's table; DM4, W3 (first) and W4 restart at the stage start, W3's second at the hub.

## Flow and saving

- `mm6_wily5.c` (pattern `mm6_wily4.c`): chains stage clears through the maps and scenes; resumes; continues.
- Energy: follow MM5's own rule at stage entry and continue (research §4); the return orb refills at most 10 hp.
- Death: MM5 checkpoints; W3 Press death restarts at the hub with the refight mask kept.
- Game over / CONTINUE: resume the castle stage reached. Unlike MM5 the refight mask is kept (user's save
  rule; MM5 clears `$6B`, as MM4 cleared `$AC`).
- Save v16: MM5 castle progress (`$6F`-equivalent: DM1-DM4 / W1-W4 bits) and the W3 refight mask. v1-v15 load.
- EXIT STAGE works in every new stage and keeps castle progress and the refight mask.

## Bosses (`MM5_ENDGAME_BOSSES.md`)

- MM5 sibling of `mm6_boss4w` (`mm6_boss5w.c/.h`): MM5 damage tables read from the ROM at run time,
  MM5's hit/invulnerability rules, slot-8 bar, input lock, BG body and second layer from `mm6_layer4.c`
  (IRQ modes 2/5/7 and mode 1 for the W1 ceiling).
- Dark Man 1-4: sprite bosses on the `mm6_boss5_*.c` pattern. DM3's bubble paralysis reuses the quake-stun
  path (`mm6_boss4_bright.c` / `mm6_boss4w_metall.c`). DM2/DM4 barrier pieces deflect the buster and Rush;
  every other game's weapons pass through them, as MM5's do (user, 2026-12-17).
- Big Pets (mode 7 two bands, shootable BG blocks; reuse `mm6_boss4w_square.c` bands), Circring Q9
  (mode 5, figure-8, armour boxes, two lifts), Wily Press (mode 5 head with a moving split, floor that
  rises 64 px in drawing and collision), Wily Machine 5 (mode 5, core-only hit test, lunge) → Wily Capsule
  (64x48 BG picture, palette fade hide/reappear) in the same slot, room kept loaded.
- Refights: the existing `mm6_boss5_*.c` RMs in W3's arenas, which are the same boss rooms the RM stages
  already build; the return orb ($B0) and pads ($AF) follow `mm6_wily4h.c`. W3 keeps its own pad hub (as
  MM3/MM4 did), separate from the shared rematch room.
- Themed rows: `MM5_ENDGAME_BOSSES.md` §6.1 → `mm6_weak.c` `k_mm5x` and WEAKNESS_CHART.md "MM5 Endgame"
  (approved by the user 2026-12-17); a pick that cannot reach its target in the room is swapped and reported.

## Set pieces (research §6.3)

DM1 appearing blocks over spikes ($4C, map to MM6's appearing blocks if timing fits), DM3 BG-tile platforms
($4A/$4B → sprite platforms), DM4 spiked crusher with breakable pillars ($49, second nametable + split:
needs its intended solution traced first), W1 descending ceiling ($0F, mode 1 split), W2 underwater pipes
and wheel mines ($9E).

## Cutscenes (all kept, re-implemented in C, assets read from the ROM at run time)

Centre flash, Dark Man map, DM4 Proto Man scene (in-stage), DM4 aftermath, Wily reveal (teletype, saucer,
castle scroll), Wily map, W1/W2 boss blackouts, pad transit, Capsule defeat → cage → collapse (in-stage,
second-nametable collapse layer), ending (bank $0E as pseudo-stage $10, ~10,000 frames). New files
`mm6_scene5.c`, `mm6_ending5.c`; the in-stage scenes belong to the boss workers that own the boss before them.

## Hooks

227 of 256 hooks are used. Dispatch from existing hooks wherever possible (MM4's endgame added almost none).
Budget: at most ~12 new hooks for all of MM5; each worker lists any it adds.

## Work split

1. **S5 stages + flow** (first): numbering, converter (two-bank reads, W3/W4 page plans), select centre
   cell, chaining via stub maps, save v16, EXIT STAGE, QA routes. Every stage playable start to boss room
   (W3: hub reachable). Build `MegaMan5NESRecomp` once as the reference for frame-by-frame checks.
2. **C5 scenes** (parallel with 1, own files): centre flash, both maps, Wily reveal, ending.
3. After 1, in parallel:
   - **D5a** shared base `mm6_boss5w.c/.h`, Dark Man 1, Dark Man 2;
   - **D5b** Dark Man 3, Dark Man 4 + the Proto Man scene and aftermath, DM4 crusher;
   - **W5a** Big Pets, Circring Q9, W1 ceiling, W2 mines;
   - **W5b** Wily Press, Wily Machine 5 → Capsule + the cage/collapse scene;
   - **H5** W3 hub, pads, return orb, refights; DM1 / DM3 set pieces.

## Decisions (user, 2026-12-17)

1. Themed weakness rows in `MM5_ENDGAME_BOSSES.md` §6.1 approved as proposed.
2. Dark Man 2 / 4 barrier pieces bounce only the buster and Rush; every other weapon passes through.
3. EXIT STAGE then the centre: energy stays as the player left it (no refill); game over + continue refills (user, 2026-12-17).
