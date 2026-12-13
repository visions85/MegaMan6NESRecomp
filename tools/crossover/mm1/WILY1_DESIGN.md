# MM1 Wily Castle in the crossover: design (2026-12-12)

Fourth fortress after MM2's, MM3's and MM4's (`../mm4/WILY4_DESIGN.md`, the closest pattern). Research:
`MM1_WILY_STAGES.md` (stages, flow, cutscenes) and `MM1_WILY_BOSSES.md` (bosses, damage rows, themed rows §6.1).
User decisions (2026-12-12): themed picks approved, Wily Machine phase-2 picks do 2; Copy Robot copies EVERY
weapon the player selects, from any game (MM1_WILY_BOSSES.md §2.2.7); MM1's pause trick dropped. Standing rules:
every cutscene kept; continue resumes the stage reached; EXIT STAGE everywhere; MM6 need not stay stock but every
stock-check difference is explained.

## Play order

1. 6 MM1 Robot Masters beaten → the MM1 select page shows MM1's Wily box in the centre cell.
2. Centre → Dr. Wily intro (406 f) → saucer pick-up (680 f) → Wily 1 (Yellow Devil) → Wily 2 (Cut Man and Elec Man
   refights mid-stage, Copy Robot) → Wily 3 (the long pushed room, CWU-01P) → Wily 4 (Bomb, Fire, Ice, Guts refights
   in four one-screen arenas joined by warps; Wily Machine assembly, phase 1, phase change, phase 2) → Wily begs →
   MM1 ending (text pages, walk home with cameos and credits, "PRESENTED BY") → START → MM1 select page with the
   centre marked beaten; choosing it again replays from Wily 1.
3. MM1 has no castle map: stages chain directly as MM1 does.

## Numbering

k 63-66 = Wily 1-4 (MM1 stages 6-9, banks 0-3). `MM6X_STAGES` 67. Helpers `mm6x_is_wily1(k)`,
`mm6x_mm1_stage(k)`; `mm6x_game_of` = 1. Audit every `k >= 32` MM1 test and every array sized for 6 MM1 stages.
Bank budget: raise the bank limit as the research says (~20 more).

## Converter (`mm6_crossover1.c`)

Wily room starts from `05:$93A0[stage]`, screens from `$C2EB[stage]`, overrides / palette / CHR lists per the
research; W1-W3 have no boss doors; Wily 4's arenas and warps; checkpoints as MM1.

## Flow and saving

- `mm6_wily1.c` (pattern `mm6_wily4.c`). MM1 rules: weapon energy carries over between Wily stages; HP refilled at
  each stage start; death restarts at MM1's checkpoint (Wily 4: back to the first refight, as MM1).
- Score and the stage-end tally: dropped, as on the crossover's MM1 Robot Master stages (the score has no MM6
  counterpart, MM1_FRAMEWORK.md). The pause between stages keeps MM1's length.
- Continue resumes the Wily stage reached. Save v14: MM1 Wily stage reached (+ Wily 2 / Wily 4 refight bits if
  MM1 keeps them across deaths); v1-v13 still load. EXIT STAGE keeps progress.

## Bosses

- MM1 castle-boss base `mm6_boss1w.c/.h` (sibling of `mm6_boss4w`/`mm6_boss3w`): MM1 damage rows read from the ROM,
  MM1 hit rules ("0 damage still counts as a hit", the Yellow Devil's one hit per eye opening), MM1 death, slot-8
  bar, BG canvas for the Yellow Devil and the Wily Machine.
- Yellow Devil (reuse `mm6_boss3w_devil.c`), CWU-01P (Boobeam pattern), Wily Machine 1 (two phases,
  `mm6_boss2w_machine.c` pattern), Copy Robot (Elec Man's engine, `mm6_boss1_elec.c`) firing hostile copies of the
  crossover weapons through a generic hostile-owner path in the weapon framework.
- Refights: the existing `mm6_boss1_*.c` RMs in MM1's arenas with MM1's refight rules.
- Themed rows → `mm6_weak.c` `k_mm1x` and WEAKNESS_CHART.md "MM1 Wily Castle".

## Cutscenes (all kept, re-implemented in C, assets read from the ROM at run time)

Wily box on the select page, Dr. Wily intro, saucer pick-up, Wily Machine assembly and phase change (boss worker),
Wily begs (boss worker, in-stage), ending. New files `mm6_scene1.c`, `mm6_ending1.c`.

## Hooks

About 217 of 256 used; MM5's endgame still has to fit. Dispatch from existing hooks; at most ~6 new for MM1.

## Work split

1. **S1 stages + flow** (first): numbering, converter, select centre, chaining, save v14, EXIT STAGE, routes.
2. **C1 scenes** (parallel with 1): Wily box, intro, saucer, ending.
3. After 1, in parallel: **B1a** base + Yellow Devil + CWU-01P; **B1b** Copy Robot + hostile weapon copies;
   **B1c** Wily Machine (assembly, phases, begging scene) + Wily 2 / Wily 4 refights + set pieces (Wily 3 push,
   flame columns, Guts blocks, Foot Holders, $2F/$30 set pieces, castle-only enemies).
