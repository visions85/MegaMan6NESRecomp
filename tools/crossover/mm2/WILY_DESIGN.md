# MM2 Wily Castle in the crossover: design (agreed 2026-12-10)

Pilot for the fortresses of MM1-MM5. Research: `MM2_WILY.md` (MM2 side, cutscenes included) and
`../FORTRESS_FLOW.md` (MM6 side, crossover hand-off). Decisions marked **[ask]** wait for the user.

## Play order (what the player sees)

1. All 8 MM2 Robot Masters beaten: the MM2 select page's centre cell (now MM6's Mega Man face) becomes
   selectable and shows Wily's castle mark.
2. Choosing it plays MM2's **castle intro** cutscene (bank $0D), then MM2's **Wily map** marking Wily 1.
3. Wily 1 (Mecha Dragon) -> victory teleport -> Wily map (Wily 2) -> Wily 2 (Picopico-kun) -> map ->
   Wily 3 (Guts-Dozer) -> map -> Wily 4 (Boobeam Trap) -> map -> Wily 5 (teleporter hub: 8 refights, then
   Wily Machine 2, its escape and fall) -> map -> Wily 6 (Alien, the Alien-to-Wily reveal) -> MM2 **ending**.
4. After the ending: back to the stage select with the castle cell marked beaten (MM2 cold-boots; we don't).

No weapon-get, password or stage-select screen between castle stages, as in both MM2 and MM6.

## Cutscenes (all retained)

| Scene | MM2 code | How we show it |
|---|---|---|
| Castle intro (after 8 bosses) | bank $0D, standalone | Re-implemented in C in MM6's map screen, MM2 assets and music |
| Wily map before each stage | bank $0D, standalone, input `current_stage` | Same, per Wily stage |
| Fortress victory teleport | inside the gameplay engine | Re-implemented in the mod after each Wily boss |
| Wily Machine escape and fall | gameplay engine | Re-implemented (Wily 5) |
| Alien-to-Wily reveal | gameplay engine | Re-implemented (Wily 6) |
| Ending (needs START) | standalone with the fixed bank | Re-implemented the same way; returns to our select instead of cold boot |

**How (decided 2026-12-10 after reading the isolation API):** running MM2's own scene code is not practical.
An isolated call (`cyc_mod_isolate_begin` / `cyc_mod_call`) restores the whole machine afterwards, so a scene
that owns its frame loop and waits for vblank cannot carry state across frames. MM2's fixed-bank helpers
would also have to sit at $E000-$FFFF, where MM6's fixed bank is. So, as with the MM2 boss intros
(`mm6_intro.c`), every scene is **re-implemented in C**. The logic and timings are transcribed from the asm
(MM2_WILY.md §5). The assets (CHR group pages, the castle nametable at bank $03 $AC00, palettes, the
route/marker OAM records) are read from the user's MM2 ROM at run time.

Scenes play inside **MM6's own castle-map screen** (3B:BA9D / BB06), which has its own frame loop and NMI
(OAM from $0200, palette buffer, PPU write queue). A hook takes the screen over and holds MM6 in its frame
wait (3E:C5F6) until the scene ends. Each frame the scene draws into MM6's buffers; the first full screen is
written with `cyc_mod_io_write` while rendering is off. The ending uses the same host, or MM6's ending
screen. Scene state (scene id, frame counter, entity positions) lives in NES RAM or a savestate record, so a
savestate taken mid-scene works.

## Stages

- New crossover stages 38-43 = Wily 1-6 (`MM6X_STAGES` 44). Audit every `k < 8` / `k >= 32` range test
  (~300; FORTRESS_FLOW risks) so they mean "MM2" / "MM1" by game, not by number (`mm6x_game_of`).
- Converter: `mm2_rooms()` starts at checkpoint slot 3 (first room $BB30+3, first screen $BB06+3) and rebases
  pages; Wily 6 starts at screen $16. CHR list $BD00, palette block $BF00, checkpoint slots 3-5, six new
  `k_class23` rows (Wily 3 water, Wily 4 not), all-$FF overlay record = upload nothing.
- Wily 5 = MM2's own hub room converted, with 8 teleporters; each refight loads that Robot Master's boss
  page with its boss-room sprites (as MM2 streams them); a win gives large health and the return capsule.
  Progress bitmask in NES RAM: kept across deaths, cleared on continue (MM2's rule).

## Set pieces and new objects

Dragon controller + drifting blocks ($63/$64, camera lock, block conveyor), Big Fish $71, drippers/drips
$72-$74, the directly placed Sniper Joe, Wily 4 rail paths; bosses: Mecha Dragon, Picopico-kun,
Guts-Dozer, Boobeam Trap, Wily Machine 2 (refills once between forms), Alien. MM2 draws the Dragon,
Guts-Dozer and Wily Machine into the BG and moves the whole BG by a camera offset; we use the split-screen
layer (`mm6_layer4.c`) the MM4/MM5 set pieces already use.

## Flow and saving

- Entry: centre cell made selectable (override 3F:F233 while the MM2 page shows, or hook 3F:F17E).
- Chaining: hook 3E:CD84 on a castle stage clear: play the map, choose the next Wily stage, clear what CD49
  clears, set $F0 = 2 so MM6 reloads straight into it.
- Game over in the castle: CONTINUE restarts the current Wily stage; STAGE SELECT leaves the castle.
- Ammo: refilled only before Wily 1 and on continue (MM2 and MM6 agree).
- Save v9: the castle cleared flag and the Wily stage reached.

## Decided by the user (2026-12-10)

1. Fortress bosses keep MM2's rules exactly: Boobeam Trap takes only Crash Bomber, the Alien only Bubble Lead
   (every other weapon refills its health); no themed picks from other games.
2. CONTINUE from the title resumes at the Wily stage reached (save v9 stores it).
3. Every MM2 cutscene before and between the Wily stages is kept.
