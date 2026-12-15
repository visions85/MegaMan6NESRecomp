# The boss rematch room ([HUB], `src/mm6_hub.c`)

A tall hall of teleporter capsules, one per Robot Master of all six games (46: MM1 6, MM2-MM6 8 each),
reached from a 7th stage select page, BOSS REMATCH.

## What the user asked for (2026-12-13)
- Entry: a new select page whose centre opens the room.
- One huge room with a lot of vertical space, also scrolling one screen sideways; the Robot Masters in a
  shuffled order (not grouped by game).
- Each capsule can be reached without passing another one, and no names: the player does not know who is
  behind a capsule.
- The fight is in the Robot Master's own boss room, then back to the hall.
- Castle-style rules: a won capsule goes dark; clearing them all gives the clear.

## Decisions taken without asking (open to change)
- The room opens once every Robot Master that has a stage (ROM present) is beaten (MM6's own eight by
  their `$0692` bits). QA: `MM6_HUB_OPEN=1`.
- A capsule is entered by walking into it (standing on its floor, |dx| <= 6), as MM3's and MM6's.
- A rematch starts in the corridor before the boss door (crossover: door B's room, `s_corr`; MM6's own:
  `k_mm6_corr`, the page MM6 itself restarts from after a death in the boss room), weapons refilled; MM6's
  load gives full energy. No weapon-get screen after a win.
- A win refills the weapons and saves. A death goes back to the hall (no life refunded); a game over
  goes to MM6's menu, and CONTINUE restarts the hall.
- The exit capsule (top floor, upper right) stays dark until all are won; touching it sets the
  "cleared" flag, clears the won capsules (the room can be run again) and returns to the BOSS REMATCH page,
  which then reads CLEAR.

## Layout
Four floors, each two MM6 pages wide (floor f = pages 2f and 2f + 1, scroll objects: left page x $40
flags 1, right page x $C0 flags 2). Per floor (global columns 0-31, rows 0-15):
- row 0 ceiling; rows 1-3 upper cubicles, row 4 their floor; rows 5-7 the corridor, row 8 its floor;
  rows 9-11 lower cubicles, row 12 their floor; rows 13-15 ground.
- Cubicle j (0-6) per row: ladder column 4j + 1, capsule 4j + 2..3, a pillar at 4j + 4. The ladder
  joins the cubicle to the corridor only, so no capsule lies on the way to another.
- Way up: a ladder at column 29 (right page, local 13) through the ceiling into the next floor's left
  page column 13, whose lower cubicle 3 is that shaft (exit kind 2 / back kind 3).
- 56 cubicles minus 3 shafts minus 6 filled solid = 47: 46 Robot Masters + the exit.
- The beam lands on the corridor (slot byte 33 = 102); returns land under / over the capsule.

Art: MM6's own Wily 3 capsule hall (TSA bank $2A, BG CHR at PRG $33000), palette of our own. The won
capsule's glass: four switch cells per capsule (the converter's `$0340` mechanism, 188 ids), alternate
tiles = the glass with its light removed (copies made in free CHR slots), set at each hall load (3E:CDC3).

## Slot order
`k_order` in `mm6_hub.c` (slot -> Robot Master: 0-37 crossover k, 38-45 MM6 `$51` 0-7), generated once
with no two neighbours of a row from the same game. Slots are numbered floor by floor, lower row first.

## Flow (all through existing hooks)
- Select (`mm6_select.c`): page 7 comes last, after MM6 (MM1 MM2 MM3 MM4 MM5 MM6 REMATCH, then back to MM1; the select opens on MM1 since 2026-12-14);
  its centre chooses `MM6X_HUB`, `$51 = 0`. MM6's boss intro screen is skipped (`mm6.hub.boss-show`,
  3C:80C5: the only new hook).
- Capsule touched: MM6's teleport out (`beam_out`, as `mm6_wily3h.c`), `$F0 = 1`.
- 3E:CD84 (`mm6_exit.c` on_result -> `mm6_hub_result`): load the Robot Master's stage at its corridor
  with CE58's clears, `$F0 = 2`; after the rematch, back to the hall at the capsule's page (`$F0 = 2`).
- Boss room: MM6's beaten test (3F:F523 from F950) answers "not beaten" while `mm6_hub_rematch()`
  (`mm6_bosses.c`), so the fight runs for crossover and MM6 bosses alike.
- EXIT STAGE from the hall or a rematch returns to the BOSS REMATCH page.

## Save and state
- Progress file version 15: file bytes 33-39 = won mask (46 bits) + flags (bit 0 cleared).
- Savestate record `mm6.hub` (version 1): won mask, flags, the rematch running, landing, teleport.

## QA
- `MM6_HUB_OPEN=1` opens the room; `MM6_HUB_WON=<hex>` sets the won mask at the first hall load;
  `MM6_HUB_GO=<rm>` beams into that Robot Master's capsule (46 = the exit); `MM6_HUB_TRACE=1` traces.
- `--mm2-stage hub` starts the room from MM6's Blizzard cell.
- Routes: `qa/routes/hub-rematch.route` (capsule -> Snake Man -> win -> dark capsule),
  `qa/routes/hub-select.route` (select page 7 -> hall). They are not `x-*` routes: the crossover
  regression compares builds that both have the room.
- Boss hp for quick wins: object slot 8, `$03ED`.
