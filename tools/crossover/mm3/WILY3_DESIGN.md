# MM3 endgame in the crossover: design (2026-12-12)

Second fortress after MM2's (`../mm2/WILY_DESIGN.md`, the pattern to follow). Research:
`MM3_ENDGAME_STAGES.md` (stages, flow, cutscenes) and `MM3_ENDGAME_BOSSES.md` (bosses, damage rows).
User decisions: include the Doc Robot stages and Break Man (2026-12-12); standing rules from the MM2
castle apply (every cutscene kept; continue resumes the stage reached; every castle boss also weak to
one themed weapon per other game; EXIT STAGE everywhere; MM6 need not stay stock but every stock-check
difference is explained).

## Play order

1. 8 MM3 Robot Masters beaten -> after the 8th weapon get, the MM3 select page plays MM3's switch to the
   Doc tier (240-frame wait, Doc palette, Doc Robot faces in the four corners). Corners = Doc Needle
   (TR), Doc Gemini (BL), Doc Spark (TL), Doc Shadow (BR), as MM3. The four other cells stay the beaten
   RM stages (choosable, crossover rule). Doc stages stay choosable once beaten.
2. Each Doc stage: two Doc Robots; the first one (screen < 24) does not end the stage, the second does
   (weapon-get screen is skipped: nothing new to give; save written as after a RM).
3. All four Docs beaten -> centre cell shows MM3's Wily face; it starts the Break Man stage (Hard bank
   room 13). READY, 180-frame whistle (music $11), fight (buster only, 24 hp, no bar), Break Man flies
   off, Mega Man beams out, all ammo refilled.
4. Gamma cutscene (3 phases) -> Wily map -> Wily 1 (Kamegoro Maker) -> map -> Wily 2 (Yellow Devil
   MK-II) -> map -> Wily 3 (Holograph Mega Man; conveyor strips) -> map -> Wily 4 (teleporter hub, 8
   refights in MM3's own arenas, exit pod) -> map -> Wily 5 (Wily Machine 3, then the auto-walk scene)
   -> map -> Wily 6 (Gamma, then the debris scene and "WHERE'S DR. WILEY?") -> MM3 ending + credits.
5. After the ending: back to the MM3 select page, centre cell marked beaten (castle replayable from
   Wily 1, as MM2's).

## Numbering

k 44-47 Doc Needle / Gemini / Spark / Shadow (MM3 stages $08-$0B), 48 Break Man ($03 room 13 only),
49-54 Wily 1-6 ($0C-$11). `MM6X_STAGES` 55. Helpers in `mm6_crossover.h` like the MM2 Wily ones:
`mm6x_is_doc3(k)`, `mm6x_is_break3(k)`, `mm6x_is_wily3(k)`, `mm6x_mm3_stage(k)`; `mm6x_game_of` = 3 for
all of them. Audit every range test and every array sized by `MM6X_STAGES` (MM2 Wily did the same).

## Converter (`mm6_crossover.c` MM3 path)

- Room walk: fortress configs end in $FF; don't trim real vertical one-screen rooms (Wily 1/5 boss
  rooms, Wily 4, Break Man arena); start-room parameter for Break Man (room 13, screen 24).
- Split banks: Wily 3 and Wily 5 read tables from their own bank, geometry ($AF00/$B700/$BF00, CHR) from
  bank $0D.
- Doc Gemini needs Gemini's breakable blocks and split (keyed on stage $02 today); Doc stages use their
  RM's CHR pages but their own metatiles: none of the RM-stage switch tables apply.
- Checkpoints from $AAF8/$AAF0/$ABC0.

## Flow and saving

- Same mechanism as MM2's castle (`mm6_wily2.c`): a `mm6_wily3.c` module chains stage clears through
  the Wily map scene, resumes, handles continues. Ammo is not refilled between Wily stages (MM3), HP is.
- Death: checkpoints as MM3; Break Man restarts the fight.
- Game over / CONTINUE in the castle: resume the Wily stage reached (user's MM2 rule; MM3 itself
  restarts at the Gamma cutscene). Game over at Break Man: the fight again.
- Save v12: MM3 tier (RM / Doc / Break Man pending / castle), Doc Robot beaten bits (8), Wily stage
  reached, Wily 4 refight mask ($6E). v1-v11 still load.
- EXIT STAGE works in every new stage, keeps the Wily stage and the refight mask.

## Bosses

- Doc Robots ($68-$6F): reuse the MM2 boss AIs where the research says so (Air, Heat, Bubble with
  parameters; Metal partly) and write the rest from MM3's code; the descending mini-figure intro.
  Damage = MM3 bank $0A rows; themed picks: the mimicked MM2 RM's chart row with the MM2 column swapped
  for MM3's best (MM3_ENDGAME_BOSSES.md §6.1).
- Break Man ($53): Proto Man AI from `mm6_enemies3_magnet.c`, $53 variant, buster only, no chart row.
- Castle bosses: an MM3 sibling of `mm6_boss2w` (`mm6_boss3w*.c`) on the same framework (slot-8 bar,
  input lock, BG canvas, mod-written splits, fixed object tables). MM3 rules: no invulnerability window
  on Wily 1-3/5/6 (every hit counts, Top Spin every overlapping frame), 28-frame window on refights.
  Themed rows from MM3_ENDGAME_BOSSES.md §6.1 go into `mm6_weak.c` and WEAKNESS_CHART.md "MM3 Wily
  Castle".
- Refights: `mm6_boss3_*.c` as is in MM3's Wily 4 arenas; hub pods, warp, return orb, exit pod new.

## Cutscenes (all kept, re-implemented in C, assets read from the ROM at run time)

Doc tier switch (select page), Break Man whistle / exit, Gamma cutscene (3 phases, strings 8-9), Wily
map (each stage), Wily 5 auto-walk, post-Gamma debris + string 10, ending (EPILOGUE, cliff text 11-13,
robot list, credits, roll call). New files `mm6_scene3.c`, `mm6_ending3.c`.

## Work split

1. **S3 stages + flow** (first): numbering, converter, select tiers and centre cell, chaining via a
   stub map, save v12, EXIT STAGE, QA routes. Every new stage playable start to boss room.
2. **C3 scenes** (parallel with 1, own files): Gamma cutscene, Wily map, ending; then the two in-stage
   scenes once stages exist.
3. After 1: **D3 Doc Robots**, **W3a** Kamegoro / Yellow Devil / Holograph, **W3b** Wily Machine 3 /
   Gamma, **H3** Wily 4 hub + Break Man fight + set pieces (Wily 3 conveyors, Giant Met).
