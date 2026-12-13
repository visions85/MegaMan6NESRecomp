# MM4 endgame in the crossover: design (2026-12-12)

Third fortress after MM2's (`../mm2/WILY_DESIGN.md`) and MM3's (`../mm3/WILY3_DESIGN.md`, the closest
pattern). Research: `MM4_ENDGAME_STAGES.md` (stages, flow, cutscenes) and `MM4_ENDGAME_BOSSES.md`
(bosses, damage tables, proposed themed rows §6.1).
Scope (2026-12-12): Cossack's Citadel 1-4 and Wily's Castle 1-4 with every cutscene, in MM4's order.
Standing rules from the earlier castles: every cutscene kept; continue resumes the stage reached; every
castle boss also weak to one themed weapon per other game (MM4's own weaknesses at MM4's damage); EXIT
STAGE everywhere; MM6 need not stay stock but every stock-check difference is explained.

## Play order

1. 8 MM4 Robot Masters beaten → on the MM4 select page the centre cell plays MM4's reveal (40-frame
   flash, then Cossack's face). The eight RM cells stay choosable (crossover rule).
2. Centre → Cossack map, first visit with the storm (MM4 L_8107) → Cossack 1 (Mothraya) → map (return
   version) → Cossack 2 (Square Machine) → map → Cossack 3 (Cockroach Twin; autoscroll) → map →
   Cossack 4 (detour screens $15-$16; Cossack Catcher → in-stage rescue scene: Proto Man brings Kalinka,
   three dialogue messages, Wily drops in, teleport out).
3. Wily's saucer escape scene → Wily map → Wily 1 (Metall Daddy; appearing beam platforms) → map →
   Wily 2 (Tako Trash) → map → Wily 3 (approach shaft, teleporter hub, 8 refights, bridge, exit pad, Wily
   Machine 4, pod flies off) → map (final-approach sprites) → Wily 4 (Wily Capsule → final scene in the
   lab: Wily begs, kneels, escapes with the siren) → MM4 ending (castle explosion, credits ride, boss
   recap, staff crawl, "PRESENTED BY CAPCOM" fireworks).
4. MM4's finale loops forever; in the crossover START (or ~10 s after the fireworks begin) returns to the
   MM4 select page with the centre cell marked beaten; choosing it again replays from Cossack 1 (as the
   MM2/MM3 castles replay from Wily 1).

## Numbering

k 55-58 Cossack 1-4 (MM4 stages $08-$0B, banks $28-$2B), 59-62 Wily 1-4 ($0C-$0F, banks $2C-$2F).
`MM6X_STAGES` 63. Helpers in `mm6_crossover.h` like the MM3 ones: `mm6x_is_cossack4(k)`,
`mm6x_is_wily4(k)`, `mm6x_is_mm4x(k)`, `mm6x_mm4_stage(k)`; `mm6x_game_of` = 4. Audit every range test
and every array sized by `MM6X_STAGES` or by `k - 16 < 8` (`mm6_crossover4.c` `s_lay[8]`, `s_chr`,
`mm6_layer4.c` `s_probe[16]`, music, weakness, select, save).

## Converter (`mm6_crossover4.c`)

- Accept MM4 stage ids $08-$0F (same bank format as $00-$07). CHR: check the static budget before
  growing `s_chr` by 256 KB; prefer loading the current stage's pages on demand.
- `sections()`: a $00 descriptor ends the walk; warp-only sections take their first screen from the warp
  record (Cossack 4 detour = screens $15-$16, not 20-21). Boss door pair rule holds for C1-C4, W1, W2;
  W4's capsule room is a lone $30 section.
- Wily 3 is not reachable by the section walk: hand-written page plan (approach shaft, hub screen 9,
  arenas, machine room $0B), like MM3's Wily 4 hub (`mm6_wily3h.c`).
- Checkpoints from MM4's per-stage checkpoint table.

## Flow and saving

- `mm6_wily4.c` (pattern `mm6_wily3.c`): chains stage clears through the Cossack map, the rescue/saucer
  scenes and the Wily map; resumes; continues.
- Energy: MM4 refills HP and every owned weapon at each stage entry and on continue — keep MM4's rule.
- Death: MM4 checkpoints; Wily 3 restarts at the hub (refights kept), Wily 4 at screen 0.
- Game over / CONTINUE: resume the castle stage reached (MM4 does the same). Unlike MM4, the refight mask
  is kept (user's save rule; MM4 clears `$AC`).
- Save v13: MM4 castle progress (`$AA`-equivalent: C1-C4 / W1-W4 bits) and the Wily 3 refight mask.
  v1-v12 still load.
- EXIT STAGE works in every new stage and keeps castle progress and the refight mask.

## Bosses

- MM4 sibling of `mm6_boss3w` (`mm6_boss4w.c/.h`): MM4 damage tables read from the ROM at run time
  (MM4_ENDGAME_BOSSES.md §1 gives the addresses), MM4's hit/invulnerability rules, slot-8 bar, input
  lock, BG canvas and second layer from `mm6_layer4.c` (IRQ modes 3/6/7/8/9 per the research table),
  fixed object tables.
- Cossack: Mothraya ($87), Square Machine ($95: three scrolling bands, moving solids), Cockroach Twin
  ($9E → $A2, one bar, collapsing floors over spikes), Cossack Catcher ($92: grabs the player, hp floor 2,
  ends in the rescue scene).
- Wily: Metall Daddy ($A6), Tako Trash ($AB), Wily Machine 4 ($BC → $C0, two phases, nametable patch),
  Wily Capsule ($C4).
- Refights: the existing `mm6_boss4_*.c` RMs in MM4's Wily 3 arenas; MM4's refight rules.
- Themed rows: MM4_ENDGAME_BOSSES.md §6.1 → `mm6_weak.c` `k_mm4x` and WEAKNESS_CHART.md "MM4 Endgame"
  (approved by the user 2026-12-12; a pick that cannot reach its target in the room is swapped and reported).

## Cutscenes (all kept, re-implemented in C, assets read from the ROM at run time)

Centre reveal (select page), Cossack map (storm first visit / return), Cossack 4 rescue scene (in-stage,
dialogue text box split), saucer escape, Wily map (normal / final-approach), Wily Machine 4 pod exit,
Capsule final scene (in-stage), ending (5 parts). New files `mm6_scene4.c`, `mm6_ending4.c`; the two
in-stage scenes belong to the boss workers that own the boss before them.

## Hooks

213 of 256 hooks are used and MM5's endgame still has to fit. Dispatch from existing hooks wherever
possible (the MM3 workers added none for scenes by dispatching from `mm6_scene2`/`mm6_ending2`).
Budget for MM4: at most ~12 new hooks in total; each worker lists any it adds.

## Work split

1. **S4 stages + flow** (first): numbering, converter, select centre cell, chaining via stub maps,
   save v13, EXIT STAGE, QA routes. Every new stage playable start to boss room (Wily 3: hub reachable).
2. **C4 scenes** (parallel with 1, own files): Cossack map, saucer escape, Wily map, ending.
3. After 1, in parallel:
   - **K4a** Mothraya, Square Machine, and the shared base `mm6_boss4w.c/.h`;
   - **K4b** Cockroach Twin, Cossack Catcher + the rescue scene;
   - **W4a** Metall Daddy, Tako Trash;
   - **W4b** Wily Machine 4 + pod exit, Wily Capsule + final scene;
   - **H4** Wily 3 hub + refights, set pieces (C1 snow split / wind / breakable blocks, C3 autoscroll,
     W1 beam platforms).
