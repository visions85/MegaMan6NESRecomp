/* Shared by the MM2 enemy AI files (mm6_enemies_<stage>.c) and the framework
 * (mm6_enemies.c). How it works:
 *
 * - Every frame MM6's object loop reaches each of our objects; the framework
 *   loads its slot into an Obj, calls the kind's AI, then writes it back
 *   (store) and deletes it when it left the screen (en_offscreen, as 3F:E485).
 * - All state lives in MM6's object RAM (savestates, rewind and netplay need
 *   nothing else): Obj.phase ($060D), timer ($0624), aux ($03CE), the speeds
 *   ($05B1/$05C8 x, $05DF/$05F6 y; 8.8 signed, + = right / down), hp ($03E5).
 *   Never keep per-object state in C statics. Everything is 8-bit in RAM:
 *   phase/timer/aux are stored as bytes (0-255), speeds as 16-bit.
 * - Coordinates: world pixels, x = page * 256 + pixel; MM6 page = MM2 screen.
 *   Obj.x/y are in 1/256 px (px() converts). y is the object's origin, the
 *   same as MM2's; MM2 sprite offsets are relative to it.
 * - First frame: the framework set class/contact, hitbox, hp, sprite bank and
 *   anim 0; phase/timer/aux/speeds are 0 for list-spawned objects, or what
 *   the parent wrote (en_spawn + en_set_speed / W(O_TIMER + slot, ...)).
 * - Collision with the player is MM6's: Obj.cls = class << 4 | contact damage.
 *   Classes: 0 none, 1 hurts, 3 hurts + shield in front (shots from the front
 *   bounce), 6 hurts + shield on every side (every shot bounces, whatever its
 *   direction: MM2's ent_flags bit 3 "shield", MM3's "reflects shots"; set it
 *   with en_shield()), 5 solid platform (player stands on it; R(O_INBOX + slot)
 *   == $20 while he does, from the previous frame), 7 pickup. Weapon hits land
 *   in the inbox; call en_take_hits() once per frame in every shootable AI (it
 *   ignores the hits a class-6 shield bounced).
 * - Death: en_take_hits sets fate 1 (MM6 explosion + its random item drop).
 *   fate 2 = vanish, 3 = MM6's big explosion ($25) without drop, 4 = Robot
 *   Master death (MM6's rings, then its victory / teleport / stage clear),
 *   5 = the small explosion without drop (MM2's death explosion $06, MM3's
 *   anim $71: the kind's own $71 when it has one, else MM6's enemy-death burst
 *   of type $17; harmless), 6 = as 5, but it keeps touching the player for 0
 *   damage with the object's hitbox (MM3 routine $00 with the hitbox kept:
 *   Copipi, Komasaburo's tops).
 * - Kinds placed in MM2's secondary ("BG") list that MM2 lets weapons hit
 *   (Anko) keep their hp per list entry when they leave the screen and come
 *   back (MM2's ent_child_hp); the framework does it, until the stage restarts.
 * - Robot Masters (mm6_boss_<stage>.c): the body is kind $80+stage, one kind
 *   for all its MM2 sprite types (anim id = BOSS_<NAME>_<TYPE> + MM2 anim id);
 *   projectile j is kind $90+4*stage+j. MM6's boss room runs the intro (drop,
 *   pose, bar fill: the AI starts after it, in slot 8, hp = bar) and the
 *   victory. Call en_boss_hits() every frame instead of en_take_hits(); the
 *   framework never deletes the body as offscreen. k_mm2_boss[stage] has its
 *   numbers. $0640 is the hit timer. Class 6 (cls $6x) = hurts, every
 *   shot bounces off: a shield (en_boss_hits then does no damage); class $D
 *   = hurts, shots pass through (projectiles that cannot be shot).
 * - Sprites: en_hold(o, anim id) shows one MM2 anim id (frames as MM2 draws
 *   them, facing left; Obj.right mirrors); en_cycle() steps through ids on a
 *   counter; en_loop_all() lets MM6 loop every id with MM2's durations.
 *   Obj.hidden = 1 draws nothing this frame.
 * - Terrain is MM2's own collision: en_tile() (0 air, 1 solid, 4 ladder,
 *   5 ice, 8 water, 15 spikes / lava), en_solid().
 * - Sound: SOUND(id) uses MM6's sound ids ($35 enemy hit, $3B appearing block).
 * - Other engine calls available here (cyc_mod.h): cyc_mod_ciram_upload(off,
 *   bytes, n) writes the nametables (offset 0 = PPU $2000), cyc_mod_chr_poke;
 *   BG palette buffer $0360-$036F and sprite $0370-$037F, then W(0x46, 1).
 *   en_mm2() is the MM2 PRG (256 KB, no header) for reading MM2 data.
 *
 * MM3 Robot Masters (mm6_boss3_<stage>.c, k_mm2_boss[8 + stage]): the body is the
 *   MM3 kind $47+stage, holding every boss anim by MM3 id (body, projectiles, and
 *   $59 impact / $5A dust / $5B debris where they fit the room's 96 tiles: check
 *   en_anim_frames). Projectiles are spawned as the same type (en_spawn(o->stage,
 *   $47+stage, ...)) and marked in RAM (e.g. phase | $80) by their first frame,
 *   with their own cls / hitbox / hp. MM6 runs the intro as for MM2 (drop with
 *   MM3's floor probe, MM3's intro anim held at its pose state, bar fill); the
 *   body's AI starts after it in slot 8 at MM3's "morph" (state 0 of its state
 *   machine), on the floor, hp = the bar. Call en_boss_hits() every frame: it
 *   applies MM3's buster damage, the MM6 weakness (k_mm2_boss[].weak, MM3's best
 *   damage), MM2 weapons by look-alike, ~28 frames of invulnerability, and
 *   fate 4 at hp 0 (MM6's death rings and victory). Class $6x = MM3's "reflects
 *   shots" (tink). MM3's y velocities are + = up: negate them.
 *
 * MM3 stages (Obj.stage 8-15 = MM3 stage 0-7; mm6_enemies3_<stage>.c):
 * - Kinds are per stage and MM3 type (o->kd->type = MM3 global id, game 3).
 *   A child (projectile, helper) is spawned as its PARENT's type with
 *   en_spawn(o->stage, parent type, ...) and its own anim; mark it in RAM
 *   (e.g. aux or phase) so the AI knows which role it has, and set its own
 *   cls / hitbox / hp on its first frame. Kinds with no spawn list entry
 *   (magnet blocks $A2, Gemini block bugs $A1) are spawned by the stage
 *   tick mm6_tick3_<stage>(), which runs once per frame in that stage
 *   (only while the stage is in play: a scroll object or the player loaded).
 *   Stage-wide state of a tick goes in en_stage_ram(): EN_STAGE_RAM bytes,
 *   zero when the stage is entered, kept in savestates (not C statics).
 * - Sprites: the kind holds every MM3 animation it (and its children) use,
 *   by MM3 anim id: en_anim(o, id, t, loop) shows animation id at t frames
 *   since its start with MM3's frame durations; en_anim_hold(o, id, i)
 *   holds its frame i; en_anim_frames / en_anim_len give its frame count
 *   and total length. Frames face LEFT as stored; Obj.right mirrors.
 * - hp is MM3's (the kind's kd->hp; $7F = cannot be hurt). en_take_hits does
 *   MM3's buster damage (kd->buster per shot power unit; 0 = the shot does
 *   nothing). For phases where MM3 deflects shots, use class 3 (shield in
 *   front) or 6 (every shot bounces) in Obj.cls, or skip en_take_hits.
 * - MM3 numbers: y speeds in MM3 gravity movers are + = up; ours + = down.
 *   MM3 entity gravity: en_gravity3() (0x55/256 per frame, cap 7 px/f).
 *   Random numbers: MM6's RNG is not to be disturbed; derive from RAM state
 *   (e.g. the frame counter R(0xF3) or the object's own counters).
 * - Terrain: en_tile() works for MM3 stages too (MM3's collision mapped to
 *   the same codes; 3 = ladder top, counts as solid in en_solid);
 *   en_tile_here(o, dx, dy) = the tile at the object's position + (dx, dy).
 *   Gemini's breakable blocks are handled by the framework (a buster shot
 *   breaks one and spawns a $A1 bug at the cell's centre, phase 0, at most 3).
 * - en_mm3() is the MM3 ROM without header (256 KB PRG, then 128 KB CHR).
 *
 * MM4 stages (Obj.stage 16-23 = MM4 stage 0-7: bright toad drill pharaoh ring
 * dust dive skull; mm6_enemies4_<stage>.c, mm6_boss4_<stage>.c). As MM3, with:
 * - Kinds are per stage and MM4 type (o->kd->type = MM4 type, game 4); the
 *   anims of every descendant are merged into the placed root kind (en_anim by
 *   MM4 anim id = MM4 sub-type; a child listing several roots in "parents"
 *   joins each, and effects / forms the research left out come from
 *   tools/crossover/enemies/mm4_extra_anims.json). Children are spawned as the parent's type
 *   (en_spawn(o->stage, o->kd->type, ...)) and told apart by RAM (phase | $80).
 *   Owners of shared types: tools/crossover/enemies/MM6_OBJECT_NOTES.md.
 *   Kinds without an AI are not spawned (MM6_MM4_IDLE=1: shown standing, QA).
 * - MM4 anim phase = (ticks + 1) frames: phase i of anim id runs frames
 *   [i*d, (i+1)*d) with d = en_anim_len / en_anim_frames; MM4's "step moment"
 *   (var3 == ticks) is frame (i+1)*d - 1. See the Met in mm6_enemies4_drill.c.
 * - Movement: en_fall4(o, foot, head, xs, n) (entity_player_collide, gravity
 *   $40/256 cap 7, probe v$NN), en_walk4(o, hx, ys, n) (entity_horiz_dispatch,
 *   probe h$NN), en_move_free; MM4 yvel + = up: negate it. Their probes use
 *   MM4's solid bit (walls, spikes, shutters, Dust / Drill cells; not ladder
 *   tops, water or quicksand); a switched cell reads as MM6's map has it.
 * - Damage: en_take_hits: MM4 hp (kd->hp, $7F immune; the framework sets it on
 *   the first frame, the Robot Master's body keeps the bar), buster x shot power
 *   (charged 3), MM4 weapons by mm6_weapons_mm4_damage (W's table), no
 *   invulnerability. Shape bit6 clear (not shootable) = class $D or no
 *   en_take_hits; MM4's "shots bounce" = class 6.
 * - Robot Masters: the body is MM4's routine type (k_mm2_boss[16 + s].body),
 *   one kind with every anim of the fight (projectiles too; ids from
 *   mm4_bosses.json sprite_types). The reference is mm6_boss4_toad.c; the
 *   body runs in slot 8, en_boss_hits every frame (MM4 weapon row dmg4, 48
 *   frames of invulnerability, fate 4 = MM6's death / victory / stage end).
 *   Only slot 8 (the body the intro made) starts with phase / timer / aux /
 *   speeds cleared; a child keeps what the body wrote after en_spawn.
 * - Random numbers: MM4's own RNG, the 32-bit LFSR $E4-$E7 (fixed $C4D9: once
 *   a frame the feedback bit1($E4) ^ bit1($E5) is rotated in at $E4 bit 7, the
 *   four bytes shifting right as one; seed $88). Its bytes live in NES RAM that
 *   MM6 leaves unused in play (EN_RNG4_E4.._E7) and step once a frame in an MM4
 *   stage (the object loop start, 3F:E41C). en_rng4(i) reads MM4's $E4 + i;
 *   en_rng4_mix(a, b, st) is MM4's "LDA $E4+a / ADC $E4+b (carry 0) [/ STA
 *   $E4+st]" (st < 0: no store). Use them where MM4 reads $E4-$E7, with MM4's
 *   operands, store and mask (that keeps each site's probabilities). MM2 / MM3
 *   AIs keep their own mixes (MM6's RNG $DF-$E2 is never touched).
 * - Sprite tiles are read from the MM4 PRG at room load and re-uploaded per
 *   frame when a room's kinds need more than 96 tiles (show_tiles): nothing
 *   to do in the AIs.
 * - Terrain (the stage step left these gimmicks to the AIs):
 *   en_tile() is MM6's collision; en4_coll(stage, x, y) the raw MM4 collision
 *   nibble at a world px ($6 water, $8/$A Toad currents, $9 Dust blocks,
 *   $C Toad downdraft / Pharaoh quicksand, $5 boss shutter), -1 outside;
 *   en4_metatile(stage, MM4 screen, x16, y16, tiles, &pal) reads any MM4
 *   screen's metatile (also screens not in the layout, e.g. Escaroo's $1C);
 *   en_put_cell(x, y, tiles, pal) draws a 16x16 cell at a world px into the
 *   nametable that shows it now (tiles + attribute quadrant; graphics only:
 *   the collision stays the stage's); en_push_player(stage, dx) pushes the
 *   player by dx (8.8) with wall checks; en4_placers_on(stage) wakes the
 *   inert placers: $80 sub $37 (Toad) become solid, the other placed $80s
 *   (Dive's arena parts) appear with their sub-type's anim. Switchable cells:
 *   mm6_crossover_switch_at / _switch / _switch_group (mm6_crossover.h; MM4
 *   group 2 = Dust's blocks, 4 = Drill's flood cells; one way: a switched
 *   cell stays switched until the stage is entered again).
 *
 * MM5 stages (Obj.stage 24-31 = MM5 stage 0-7: gravity wave stone gyro star
 * charge napalm crystal; mm6_enemies5_<stage>.c, mm6_boss5_<stage>.c). MM5 runs
 * MM4's engine, so everything in the MM4 section applies (kd->game == 5), with:
 * - Kinds per stage and placed MM5 type (o->kd->type = MM5 type id); every
 *   descendant's anims (research "parent" / "parents") are merged into the placed
 *   root kind by MM5 anim id (= MM5 sub-type; ids are per anim bank, so a child
 *   whose id clashes with the parent's keeps the parent's: the generator says
 *   which). Children: en_spawn(o->stage, o->kd->type, ...), marked in RAM.
 *   Owners of shared types: MM6_OBJECT_NOTES.md section 11. Kinds without an AI
 *   are not spawned (MM6_MM5_IDLE=1: shown standing, QA).
 * - Sprites are MM5's CHR-ROM tiles (en_mm5(): PRG then CHR, no header), copied
 *   per room into $A0-$FF; in rooms that need more than 96, ids are shared by
 *   anims / frames never shown together and re-uploaded when shown (automatic).
 *   Sprite rows 2-3 are MM5's room palette records (mm6_crossover5.c); row 1 is
 *   MM6's (MM5's SP1 is white / skin: the same use).
 * - Movement: en_fall4 / en_walk4 (MM5's probes have MM4's format and the same
 *   solid rule: collision nibble bit 0), en_fall5 for the gravity flip (below).
 *   MM5 yvel + = up: negate it. Terrain nibbles (en4_coll): 1 wall, 2 ladder,
 *   4 ladder top, 5 / 7 conveyor right / left, 6 foreground, 8 water, F spikes.
 *   en4_metatile reads MM5 screens (0-95) too.
 * - Damage: en_take_hits does MM5's rules: buster table nonzero (kd->buster) = 1,
 *   a full charge 3, 0 = tink; MM5 weapons by mm6_weapons_mm5_damage (W): table
 *   & $7F, bit 7 with Water Wave / Star Crash = deleted outright; after a hit 8
 *   frames of stun (MM5 $05B8 = 8; here O_FLAGS bits 2-3) in which hits do
 *   nothing. hp: kd->hp (MM5 hp; $7F immune), set by the framework.
 * - Robot Masters: the body is the routine type (k_mm2_boss[24 + s].body), one
 *   kind holding body and projectile anims; reference mm6_boss5_charge.c. The
 *   body runs in slot 8 after MM6's intro (MM5's intro anim held at its pose
 *   phase, the bar filled), en_boss_hits every frame: buster 1 / 3, MM5 weapons
 *   by dmg5[MM5 weapon id], 48 frames of stun, O_HP = MM5 hp - 1 (bar 28 = $1B),
 *   death when negative (fate 4: MM6's death rings, victory, the weapon get
 *   when W's boss_weapon(k) is set, stage end).
 * - Random numbers: MM5's RNG is MM4's LFSR (fixed $DB49, seed $88 at power-on):
 *   en_rng4 / en_rng4_mix exactly as in MM4 stages. MM5's SBC mixes ("$E6 - $E4"):
 *   (uint8_t)(en_rng4(2) - en_rng4(0)) (carry taken as set).
 * - Set pieces: see "MM5 set-piece API" below and MM6_OBJECT_NOTES.md section 11.
 *
 * MM1 stages (Obj.stage 32-37 = MM1 stage 0-5: cut ice bomb fire elec guts;
 * mm6_enemies1_<stage>.c, mm6_boss1_<stage>.c, shared types in mm6_enemies1_common.c,
 * stage gimmick objects in CS's mm6_gimmick1.c via mm6_ai1_gimmick). The template is the
 * Met ($01) in mm6_enemies1_guts.c. Numbers: tools/crossover/mm1/MM1_ENEMIES_*.md section 1
 * and the types' JSON; read MM1 tables at run time with en1_rd (never copy ROM bytes).
 * - Kinds per stage and MM1 type (o->kd->type = MM1 AI type $06E0, game 1). MM1 children
 *   are real MM1 types and so their own kinds: spawn them with en_spawn(o->stage, child
 *   type, x, y, right) (MM1 spawn_entity_of_type F:$F663: they start with hp 20, counters 0,
 *   the parent's facing, contact only); set their speeds / timer after en_spawn. Each kind
 *   has one MM1 anim: id = its type, frame i = MM1 anim slot i (MM1's anim_frame >> 4):
 *   en_hold(o, slot), or en_anim(o, o->kd->type, t, loop) with MM1's per-slot durations.
 *   Frames face LEFT; Obj.right mirrors (MM1 flags bit6).
 * - RAM mapping (MM1 -> Obj): anim_ctrl $0640 (the AI clock) = Obj.timer; $0580+slot (the
 *   per-enemy scratch / one-hit guard) = Obj.aux; Obj.phase is free for the AI's states.
 *   MM1 flags $0420: bit6 facing = Obj.right; bit3 "activated" = EN1_ACT in O_FLAGS
 *   (en1_activated / en1_set_activated; kept by the framework); bit5 invisible = Obj.hidden
 *   with Obj.cls 0; bit4 gravity / bit0 tile collision are the flags the AI passes to
 *   en1_motion (EN1_F_GRAVITY / EN1_F_TILE); bits 2 / 1 (shootable / contact) = Obj.cls
 *   (both: $10 | contact, contact only: $D0 | contact, neither: 0).
 * - First frame (list spawn, MM1 spawn_from_record F:$D9AD): the framework sets the class
 *   from the type's spawn flags (06:$A380 = kd->sflags), the speeds from its velocity row
 *   (06:$A3C6), Obj.timer = its anim_ctrl (06:$A40C), the facing from flags bit6, hp 20.
 * - Speeds: Obj.vy = -(MM1 yvel) (+ = down, MM6's sign; MM1's yvel + = up). Obj.vx = MM1's
 *   xvel: a MAGNITUDE (8.8), the direction is Obj.right (MM1 move_right / move_left), as
 *   en1_motion moves. en1_row(o, row) loads MM1's velocity row (F:$F54C + row: ysub ypx xsub
 *   xpx) the same way; en1_row_raw gives MM1's raw values. en_move_free / en_move_terrain
 *   are NOT for MM1 kinds (they take a signed vx).
 * - Movement: en1_motion(o, flags, hw, hh) is MM1's motion_tick (05:$BE49) after the damage
 *   step: x by xvel along the facing (EN1_F_TILE: the wall probe at the leading edge, rows
 *   y - hh and y + hh - 1, class 1, pushed out: EN1_WALL); then y: the screen edges ($E8-$FB,
 *   < 4) despawn (fate 2, EN1_GONE); a floater (neither flag) moves y only; EN1_F_TILE:
 *   vertical_collision (05:$9BC4: the head probe when MM1's yvel >= 0, else the feet, at x
 *   +- (hw - 1), classes 1 and 4; a hit snaps to the tile, yvel = FF.40 (vy = +0.75):
 *   EN1_LANDED, + EN1_CEILING for the head); EN1_F_GRAVITY: yvel -= 0.25 a frame, terminal
 *   -12 (en1_gravity). hw / hh 0 = the kind's half-size (MM1 $FB38 / $FC06). The
 *   horizontal despawn (x screen != the camera's) is the framework's (en_offscreen).
 * - Terrain: en1_class(stage, x, y) = MM1's sample_tile class (0 air, 1 solid, 2 ladder, 3
 *   spikes, 4 solid snow top, 5 Ice's class 5, 6 Fire's class 6), override records and
 *   switched cells (appearing blocks on, Guts blocks lifted) included.
 * - Damage: en_take_hits = MM1's apply_weapon_damage: hp -= the type's entry (kd->dmg1 by
 *   MM1 weapon id $5F; W's mm6_weapons_mm1_damage for MM1 weapons), plain subtraction, 20
 *   hp, a 0 entry is still a hit (shot used up, no damage); the buster dmg1[0] per power
 *   unit; MM6 / MM2-MM5 weapons in buster-shot units. MM1 has no generic clank: closed
 *   poses that clank call en1_clank(o) instead of en_take_hits (05:$AFA3: the shot is used
 *   up, sound $1D; the class stays 1: MM1 has no shield, the shot is spent as on any hit
 *   and a piercing MM1 weapon passes on). Death: fate 7 (MM6's small burst, then MM1's drop
 *   roll 05:$BEE9: no bonus pearls / score, the energy items and the 1-UP as MM6 items).
 *   Ice Slasher's freeze is W's (mm6_weapons_mm1_freeze); as in MM1 the AI still runs while
 *   frozen (en1_frozen: no motion, no anim step; frozen_check AIs only take hits).
 * - Random numbers: MM1's RNG (NMI: ((t ^ rng) + frame) >> 1, 0-127) steps once a frame in
 *   an MM1 stage: en1_rng(), en1_random(n) = MM1's random_mod (rng mod n, F:$C5A0).
 * - Sounds: MM1's own (mm6_music.h mm6_music_mm1_sfx(id), MM1 ids $11-$32).
 * - Stage ticks mm6_tick1_<stage>() run once a frame in play (as MM3's); the stage RAM
 *   en_stage_ram() bytes 0-13 are theirs (14-15: EN1_RAM_DROP, EN1_RAM_RNG).
 * - $FE activate records are the framework's (they set EN1_ACT on the live objects of the
 *   record's type; $1F / $09 also get yvel 4.0 up, $09 timer $40). Multi-spawner records
 *   (y $FF) are placed as their type with Mm2Obj.secondary $FF, at y 255: the AI of such a
 *   type must check its spawn y (R(O_Y + slot) == $FF on the first frame) and run the
 *   spawner (05 $DB02, F:$DB53 / $DB57 lists). CHR stream records are the framework's
 *   (the room tiles). The $42 Magnet Beam pickup is the framework's.
 * - Robot Masters (mm6_boss1_<stage>.c): the body is pseudo type $80 + stage
 *   (k_mm2_boss[32 + s].body), one kind with every anim of the fight by MM1 anim id
 *   (mm1_bosses.json sprite_types, projectile_sprite_types, common $19 / $5F): en_anim(o,
 *   anim id, t, loop). Projectiles are spawned as the same type and marked in RAM (phase
 *   | $80). MM6 runs the intro (MM1's one-shot intro anim held at its pose state; MM1 has
 *   no drop: the body appears on the floor, probe = its half-size) and fills the bar in
 *   MM1's 56 frames; the AI starts after it in slot 8 at MM1's seq_step 5, hp = the bar.
 *   en_boss_hits every frame: dmg1 by MM1 weapon id, the buster dmg1[0], a 0 entry still
 *   counts (iframes, sound), MM1's iframes (k_mm2_boss[].iframes: 30 / 63; MM1 $56; O $0640
 *   here), O_HP = MM1 hp - 1, fate 4 at death. Until a boss has an AI the body made after
 *   the intro goes at once (an empty room, no stock boss).
 */
#ifndef MM6_ENEMIES_AI_H
#define MM6_ENEMIES_AI_H
#include "mm6_enemies_data.h"
#include "cyc_mod.h"
#include <stdint.h>

/* ---- MM6 RAM ------------------------------------------------------------ */
enum {
    O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_AUX = 0x03CE, O_HP = 0x03E5, O_INDEX = 0x03FC,
    O_CONT_HI = 0x0413, O_CONT_LO = 0x042A, O_BANK = 0x0441, O_SPRBANK = 0x0458,
    O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D, O_YPAGE = 0x04B4, O_Y = 0x04CB, O_YSUB = 0x04E2,
    O_ANIM_LEN = 0x04F9, O_ANIM_PAIR = 0x0510, O_ANIM_HI = 0x0527, O_ANIM_LO = 0x053E, O_ANIM_TIMER = 0x0555,
    O_INBOX = 0x056C, O_CLASS = 0x0583, O_HITBOX = 0x059A,
    O_VXSUB = 0x05B1, O_VX = 0x05C8, O_VYSUB = 0x05DF, O_VY = 0x05F6, O_PHASE = 0x060D, O_TIMER = 0x0624,
};
#define R(a) cyc_mod_peek((uint16_t)(a))
#define W(a, v) cyc_mod_poke((uint16_t)(a), (uint8_t)(v))
#define SOUND(id) W(0xDC, id)
#define CAM_X ((int)R(0x57) << 8 | R(0x56))
#define FIRST_SLOT 0x08
#define LAST_SLOT 0x15
#define SCROLL_SLOT 0x16
/* MM6 player: feet are this far below its Y (hitbox $00 is 8x12 half-size) */
#define PLAYER_FEET 12

typedef struct {
    int slot, stage, local;
    const Mm2Kind *kd;
    int32_t x, y;                     /* world, 1/256 px */
    int vx, vy;                       /* 1/256 px per frame, + = right / down */
    int phase, timer, aux, hp;
    int right, hidden;                /* facing right; not drawn this frame */
    uint8_t cls, hitbox;
    int fs;                           /* frameset to show (-1 = keep) */
    int fate;                         /* 0 live, 1 explode with drop, 2 delete, 3 big explosion no drop,
                                         4 boss death, 5 small explosion no drop, 6 = 5 with a 0-damage touch,
                                         7 = 5, then MM1's drop roll (MM1 deaths) */
    int flash;                        /* hit this frame: blink */
    int up;                           /* MM5 gravity flip: upside down (O_FLAGS bit 7, MM6 draws it vflipped) */
} Obj;

static inline int px(int32_t v) { return (int)(v >> 8); }
typedef void (*AiFn)(Obj *);

int32_t en_get_x(int slot);
int32_t en_get_y(int slot);
void en_player_pos(int *x, int *y);           /* player's world position in px */
/* 0 while MM6 has not placed the player yet (a checkpoint restart spawns the page's
 * objects first): MM4 objects do not start until it is 1 (the framework waits) */
int en_player_placed(void);
void en_face_player(Obj *o);
/* shield on every side (class 6), keeping the contact damage */
static inline void en_shield(Obj *o) { o->cls = (uint8_t)(0x60 | (o->cls & 0x0F)); }
void en_hold(Obj *o, int anim);
void en_loop_all(Obj *o);
void en_cycle(Obj *o, int first, int last, int counter);
int en_tile(int stage, int x, int y);         /* MM2 collision at world px */
int en_solid(int tile);
/* move by the speeds; walls stop x, floors/ceilings stop y (MM2's
 * check_horiz_tile_collision with half-sizes hx, hy); 1 = landed */
int en_move_terrain(Obj *o, int hx, int hy);
void en_move_free(Obj *o);
void en_gravity(Obj *o);                      /* MM2: +0.254 px/f down, cap 7 */
void en_gravity3(Obj *o);                     /* MM3: +0.332 px/f down, cap 7 */
void en_gravity4(Obj *o);                     /* MM4: +0.25 px/f down ($99 = $40), cap 7 */
/* MM4 entity_player_collide (the gravity move, probe v$NN = y offset foot / head, x points):
 * 1 landed (vy = +1.00, MM4's FF.00), 2 ceiling, 0 in the air (gravity applied) */
int en_fall4(Obj *o, int foot, int head, const int8_t *xs, int n);
/* MM4 entity_horiz_dispatch: x by vx, wall probe h$NN at x +- hx, rows ys; 1 = wall */
int en_walk4(Obj *o, int hx, const int8_t *ys, int n);
/* MM4 terrain hooks (see the MM4 section above) */
int en4_coll(int stage, int x, int y);
int en4_metatile(int stage, int screen, int x16, int y16, uint8_t tiles[4], uint8_t *pal);
void en_put_cell(int x, int y, const uint8_t tiles[4], int pal);
void en_push_player(int stage, int dx);
void en4_placers_on(int stage);
int en_offscreen(const Obj *o);
int en_trace(void);                    /* MM6_ENEMY_TRACE=1 is set */
int en_take_hits(Obj *o);                     /* 0 none, 1 hurt, 2 killed */
int en_boss_hits(Obj *o);                     /* Robot Master body: 0 none, 1 hurt, 2 killed (fate 4) */
int en_hitbox(int w, int h);                  /* the MM6 hitbox id nearest a w x h px box */
int en_count(int stage, uint8_t mm2);         /* live objects of an MM2 kind */
int en_slot_kind(int slot);                  /* [W3a] the kind type running in slot (children too), -1 none */
int en_mm2_screen(int stage, int page);       /* MM2's screen of an MM6 page (Wily stages start later) */
int en_spawn(int stage, uint8_t mm2, int x, int y, int right);   /* slot or -1 */
int en_run_now(int slot);                    /* its update now (first frame: drawn this frame); 1 ran */
void en_set_speed(int slot, int vx, int vy);
const uint8_t *en_mm2(void);
const uint8_t *en_mm3(void);
const uint8_t *en_mm4(void);                  /* MM4 PRG, 512 KB, no header (MM4 has no CHR-ROM) */
const uint8_t *en_mm5(void);                  /* MM5 PRG (256 KB) then CHR-ROM (256 KB), no header */
#define EN_STAGE_RAM 16
/* MM5 stages: byte 15 of the stage RAM is the framework's gravity-flip flag (en5_flipped); the MM5
 * stage ticks use bytes 0-14 */
#define EN5_RAM_FLIP 15
uint8_t *en_stage_ram(void);
/* MM4's LFSR $E4-$E7 (see the MM4 section above). NES RAM no stock MM6 instruction
 * uses in play: $0670 and $0683 are never referenced; $067E / $067F are the attract
 * demo's input timer / index, used only while the demo flag $067D is set (3E:C73F,
 * set up again by 3E:CF0C when a demo starts). */
enum { EN_RNG4_E4 = 0x0670, EN_RNG4_E5 = 0x0683, EN_RNG4_E6 = 0x067E, EN_RNG4_E7 = 0x067F };
uint8_t en_rng4(int i);                       /* MM4's $E4 + i, i 0-3 */
uint8_t en_rng4_mix(int a, int b, int st);    /* ($E4+a + $E4+b) & $FF, stored to $E4+st if st >= 0 */
int en_tile_here(const Obj *o, int dx, int dy);
/* One-way platform (MM2 platforms, MM3 flags bit0): Obj.cls = CLS_ONEWAY is
 * class 5 that the player only stands on: while he is not rising and his
 * centre is above the object's, landing from above (pushed up at most 8 px a
 * frame, MM3's snap); he passes it from below and from the sides (hook
 * 38:8F96, mm6.enemy.oneway). Shots pass through it, as class 5. en_oneway()
 * sets the class and returns 1 while he stands on it (the inbox $20 of the
 * previous frame, his centre above the object's). Any object (Rush too) may
 * use the class byte. */
#define CLS_ONEWAY 0x5F
int en_oneway(Obj *o);
/* Obj.cls = CLS_DEFLECT: every shot bounces off it and the player passes through it
 * (no damage, no push: Skull Man's barrier, MM4 shape $94). Class 2, which MM6's shots
 * (and mm6_weapons.c's) deflect, with the solid handler that class 2 would get skipped
 * (hook 38:8F96, mm6.enemy.oneway). en_take_hits / en_boss_hits ignore what it bounced. */
#define CLS_DEFLECT 0x2F
/* Proto Man has left (MM3 proto_man_flag): his wall / floor opening on this
 * stage's page becomes air and is blanked (Magnet page 5, Hard 19, Shadow 5). */
void en_open_proto_walls(int stage);
void en_anim(Obj *o, int id, int t, int loop);
void en_anim_hold(Obj *o, int id, int i);
int en_anim_frames(const Obj *o, int id);
int en_anim_len(const Obj *o, int id);

/* Per-file lookups: the AI of an MM2 kind, or NULL. */
AiFn mm6_ai_heat(uint8_t mm2);
AiFn mm6_ai_air(uint8_t mm2);
AiFn mm6_ai_wood(uint8_t mm2);
AiFn mm6_ai_bubble(uint8_t mm2);
AiFn mm6_ai_quick(uint8_t mm2);
AiFn mm6_ai_metal(uint8_t mm2);
AiFn mm6_ai3_needle(uint8_t mm3);
AiFn mm6_ai3_magnet(uint8_t mm3);
AiFn mm6_ai3_gemini(uint8_t mm3);
AiFn mm6_ai3_hard(uint8_t mm3);
AiFn mm6_ai3_top(uint8_t mm3);
AiFn mm6_ai3_snake(uint8_t mm3);
AiFn mm6_ai3_spark(uint8_t mm3);
AiFn mm6_ai3_shadow(uint8_t mm3);
void mm6_tick3_needle(void);
void mm6_tick3_magnet(void);
void mm6_tick3_gemini(void);
void mm6_tick3_hard(void);
void mm6_tick3_top(void);
void mm6_tick3_snake(void);
void mm6_tick3_spark(void);
void mm6_tick3_shadow(void);
/* MM4 (mm6_enemies4_<stage>.c, mm6_boss4_<stage>.c): lookups by MM4 type (bosses: the
 * routine type, e.g. $8D Toad Man); the stage tick runs once per frame in play */
AiFn mm6_ai4_bright(uint8_t mm4);
AiFn mm6_ai4_toad(uint8_t mm4);
AiFn mm6_ai4_drill(uint8_t mm4);
AiFn mm6_ai4_pharaoh(uint8_t mm4);
AiFn mm6_ai4_ring(uint8_t mm4);
AiFn mm6_ai4_dust(uint8_t mm4);
AiFn mm6_ai4_dive(uint8_t mm4);
AiFn mm6_ai4_skull(uint8_t mm4);
void mm6_tick4_bright(void);
void mm6_tick4_toad(void);
void mm6_tick4_drill(void);
void mm6_tick4_pharaoh(void);
void mm6_tick4_ring(void);
void mm6_tick4_dust(void);
void mm6_tick4_dive(void);
void mm6_tick4_skull(void);
AiFn mm6_boss4_bright(uint8_t mm4);
AiFn mm6_boss4_toad(uint8_t mm4);
AiFn mm6_boss4_drill(uint8_t mm4);
AiFn mm6_boss4_pharaoh(uint8_t mm4);
AiFn mm6_boss4_ring(uint8_t mm4);
AiFn mm6_boss4_dust(uint8_t mm4);
AiFn mm6_boss4_dive(uint8_t mm4);
AiFn mm6_boss4_skull(uint8_t mm4);
/* MM5 (mm6_enemies5_<stage>.c, mm6_boss5_<stage>.c): lookups by MM5 type (bosses: the
 * routine type, e.g. $6B Charge Man); the stage tick runs once per frame in play */
AiFn mm6_ai5_gravity(uint8_t mm5);
AiFn mm6_ai5_wave(uint8_t mm5);
AiFn mm6_ai5_stone(uint8_t mm5);
AiFn mm6_ai5_gyro(uint8_t mm5);
AiFn mm6_ai5_star(uint8_t mm5);
AiFn mm6_ai5_charge(uint8_t mm5);
AiFn mm6_ai5_napalm(uint8_t mm5);
AiFn mm6_ai5_crystal(uint8_t mm5);
void mm6_tick5_gravity(void);
void mm6_tick5_wave(void);
void mm6_tick5_stone(void);
void mm6_tick5_gyro(void);
void mm6_tick5_star(void);
void mm6_tick5_charge(void);
void mm6_tick5_napalm(void);
void mm6_tick5_crystal(void);
AiFn mm6_boss5_gravity(uint8_t mm5);
AiFn mm6_boss5_wave(uint8_t mm5);
AiFn mm6_boss5_stone(uint8_t mm5);
AiFn mm6_boss5_gyro(uint8_t mm5);
AiFn mm6_boss5_star(uint8_t mm5);
AiFn mm6_boss5_charge(uint8_t mm5);
AiFn mm6_boss5_napalm(uint8_t mm5);
AiFn mm6_boss5_crystal(uint8_t mm5);
/* ---- MM1 (see the MM1 section above) ---------------------------------------- */
AiFn mm6_ai1_common(uint8_t mm1);            /* types shared by several MM1 stages (bullets) */
AiFn mm6_ai1_cut(uint8_t mm1);
AiFn mm6_ai1_ice(uint8_t mm1);
AiFn mm6_ai1_bomb(uint8_t mm1);
AiFn mm6_ai1_fire(uint8_t mm1);
AiFn mm6_ai1_elec(uint8_t mm1);
AiFn mm6_ai1_guts(uint8_t mm1);
AiFn mm6_ai1_gimmick(uint8_t mm1);           /* CS (mm6_gimmick1.c): lifts, appearing blocks, pillars */
AiFn mm6_boss1_cut(uint8_t type);            /* the Robot Master: pseudo type $80 + stage */
AiFn mm6_boss1_ice(uint8_t type);
AiFn mm6_boss1_bomb(uint8_t type);
AiFn mm6_boss1_fire(uint8_t type);
AiFn mm6_boss1_elec(uint8_t type);
AiFn mm6_boss1_guts(uint8_t type);
void mm6_tick1_cut(void);
void mm6_tick1_ice(void);
void mm6_tick1_bomb(void);
void mm6_tick1_fire(void);
void mm6_tick1_elec(void);
void mm6_tick1_guts(void);
const uint8_t *en_mm1(void);                  /* MM1 PRG, 128 KB, no header (CHR-RAM game) */
uint8_t en1_rd(unsigned bank, unsigned addr); /* MM1 PRG byte: 16 KB bank 0-6 at $8000, fixed bank 7 at $C000 */
#define EN1_ACT 0x08                          /* O_FLAGS bit 3: activated by a $FE record (MM1 flags bit 3) */
enum { EN1_RAM_DROP = 14, EN1_RAM_RNG = 15 }; /* en_stage_ram() bytes the MM1 framework uses */
enum { EN1_F_TILE = 0x01, EN1_F_GRAVITY = 0x10 };                     /* MM1 flags bits for en1_motion */
enum { EN1_LANDED = 1, EN1_WALL = 2, EN1_CEILING = 4, EN1_GONE = 8 };  /* en1_motion results */
uint8_t en1_rng(void);                        /* MM1's rng (0-127) */
int en1_random(int n);                        /* random_mod: rng mod n */
void en1_row_raw(int row, int *yvel, int *xvel);   /* velocity row F:$F54C + row: MM1's values (8.8, y + = up) */
void en1_row(Obj *o, int row);                /* the same into vy (negated) / vx (magnitude) */
void en1_gravity(Obj *o);                     /* MM1: yvel -= $40 / 256, terminal -12 (vy += $40, cap +12) */
int en1_class(int stage, int x, int y);       /* MM1 collision class at a world px */
int en1_motion(Obj *o, int flags, int hw, int hh);   /* motion_tick: EN1_* bits */
int en1_clank(Obj *o);                        /* guarded_hit_clank: 1 when a shot was used up */
/* 1 while the Ice Slasher holds it (MM1 ent_timer != 0). MM1 keeps running a frozen enemy's
 * AI (the framework calls it): en1_motion then neither moves it nor reports contacts, and its
 * anim must not advance (MM1's renderer). An AI that starts with MM1's frozen_check (05:$B2FB)
 * does only its damage step and motion: if (en1_frozen(o)) { en_take_hits(o); ...; return; } */
int en1_frozen(const Obj *o);
int en1_activated(const Obj *o);
void en1_set_activated(Obj *o, int on);
/* ---- MM5 set-piece API (see MM6_OBJECT_NOTES.md section 11) ----------------
 * MM5's 8-frame hit stun of ordinary enemies: O_FLAGS bits 2-3 (MM6 ignores them) */
#define EN5_STUN 0x0C
/* Phase value the framework reserves on MM5 stages: an enemy Gravity Hold killed (W's
 * mm6_weapons_mm5_gravity_kill) is given it by en_take_hits (which returns 2) and from then on
 * falls up off the screen without its AI being called. AIs never use phase $FF. */
#define EN5_FALL_UP 0xFF
/* Riding: 1 while the player stands on this class-5 (or CLS_ONEWAY) object (MM6 inbox $20
 * from his last pass, his centre above the object's); call before en_take_hits / en_oneway
 * clear the inbox. en_carry moves him by the object's move since (x0, y0) (1/256 px) when
 * on != 0, with MM6's wall check on x (lifts, bobbing platforms, the train). */
int en_rider(const Obj *o);
void en_carry(const Obj *o, int on, int32_t x0, int32_t y0);
/* Gravity Man's flip (MM5 $AF; the stage's switch zones $06-$08 and Gravity Man set it):
 * en5_flipped() / en5_set_flipped(f) read / write the stage-wide flag (kept in
 * en_stage_ram()[EN5_RAM_FLIP], cleared on stage entry and on a restart), and en_fall5 is MM5's E7B7 / E9E1:
 * as en_fall4 when !o->up; when o->up gravity pulls up (yvel += $40 toward the ceiling, cap
 * 7) and the object "lands" on the ceiling (its head probe). Obj.up sets MM6's O_FLAGS bit 7:
 * MM6's sprite builder (3F:E391, y = y - 8 - dy) then mirrors the whole frame vertically, as
 * MM5's $F8 - dy does, so tall sprites need no special framesets. Returns 1 landed, 2 hit the
 * other side, 0 in the air. The PLAYER's inverted physics are src/mm6_gravity5.c (B1). */
int en5_flipped(void);
void en5_set_flipped(int f);
int en_fall5(Obj *o, int foot, int head, const int8_t *xs, int n);
AiFn mm6_boss_heat(uint8_t kind);
AiFn mm6_boss_air(uint8_t kind);
AiFn mm6_boss_wood(uint8_t kind);
AiFn mm6_boss_bubble(uint8_t kind);
AiFn mm6_boss_quick(uint8_t kind);
AiFn mm6_boss_flash(uint8_t kind);
AiFn mm6_boss_metal(uint8_t kind);
AiFn mm6_boss_crash(uint8_t kind);
/* MM3 Robot Masters (mm6_boss3_<stage>.c): lookup by MM3 type ($47+stage = the body;
 * its projectiles are spawned as the same type, marked in RAM). */
AiFn mm6_boss3_needle(uint8_t mm3);
AiFn mm6_boss3_magnet(uint8_t mm3);
AiFn mm6_boss3_gemini(uint8_t mm3);
AiFn mm6_boss3_hard(uint8_t mm3);
AiFn mm6_boss3_top(uint8_t mm3);
AiFn mm6_boss3_snake(uint8_t mm3);
AiFn mm6_boss3_spark(uint8_t mm3);
AiFn mm6_boss3_shadow(uint8_t mm3);
/* [S3] MM3 endgame bosses without an AI (mm6_boss3x_stub.c): Doc Robots $68-$6F, Kamegoro Maker $5E / $5F,
 * Holograph $33, Yellow Devil $81, Wily Machine 3 $82-$89, Gamma $79-$80, Break Man (MM6_EN3X_BREAK) */
AiFn mm6_boss3x_stub(uint8_t mm3);
/* [S4] MM4 endgame bosses, set pieces and castle-only enemies without an AI (mm6_boss4x_stub.c: the type list
 * there); a real AI's lookup goes before it in mm6_enemies.c ai4_for */
AiFn mm6_boss4x_stub(uint8_t mm4);
#endif
