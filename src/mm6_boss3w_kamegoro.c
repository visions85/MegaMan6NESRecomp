/* [W3a] Mega Man 3's Kamegoro Maker (Wily 1, MM3 stage $0C screen $10 = MM6 page 16). MM3: bank $12
 * kamegoro_maker_init $B664 (routine $F0: the Maker), $B7D8 (labelled kamegoro_maker_phase_init:
 * routine $F1, the turtle), $BA2F (kamegoro_room_block_*: $F2, the floating bomb), $BADB / $BC0A
 * (routines $F3 / $F4: the current spawner and its currents); MM3_ENDGAME_BOSSES.md 5.1. Tables are
 * read from the ROM (bank $12 addresses below).
 *
 * Objects (all MM3 kinds of mm6_enemies3x.c):
 *   - the Maker: type $5E, placed (x $50, y $2C); slot 8 once the camera locks on page 16. hitbox $AA
 *     (contact 8 + every shot bounces: class 6), speed from its spawn data. Its bar is the boss bar
 *     (MM3 boss_hp_display), not its hp: it never takes damage. Intro as every bank-$12 boss: input
 *     held, music $0D, bar +1 every 4th frame. Then: open ($4F) when its timer runs out, at anim state
 *     2 a turtle drops out (wave var2 = 1-5), closed again ($31); while the wave lives it stands and
 *     re-picks its timer / facing (rng & 3: [$40,$A0,$70,$D0] / [R,L,R,L]) every frame; once no turtle
 *     (dying ones count) is left the bar drops by kamegoro_maker_timer_table[var2] (2,3,5,8,10) and at
 *     0 MM3's boss death runs (b3w_boss_death, pieces $5B). Else it walks the ceiling 1 px/f (walls cfg $20/$21).
 *   - a turtle: type $5E spawned at the Maker + 24 px (role R_TURTLE): hitbox $C2 (contact 4,
 *     shootable), hp 3, row $F1 (buster 1, Hard / Top / Snake 6, Shadow 3, Spark freezes: see the
 *     gap below), swim speed both axes [0.5,1,1.5,2,3][wave], diagonal down-L/R ([6,5,5,6,5]).
 *     Swims with MM3's wall / floor probes ($0C/$0D, $0E/$0F); a wall turns it (and gives it "up" if
 *     it had no vertical direction), a floor / ceiling flips its vertical direction. Water surface y
 *     $45: below it the first time = splash ($67); back above = splash and a leap (launch speeds by
 *     wave, gravity with probe $0F / $10) that ends on any solid probe or falling above y $20, then
 *     its vertical direction flips. Its 120-frame timer: at 0 below y $68 it lets go a bomb and swims
 *     on with the "continuous" anims ($62 / $64) for good, else the timer restarts.
 *   - a bomb (R_BOMB): hitbox $CA, contact 4; rises 0.5 px/f for 50 frames, then bobs (2, then 4
 *     frames a way); 240 frames, then 242 more, blinking under 120; any weapon that touches it
 *     destroys it (the shot is used up: MM6's shot code); death anim $59.
 *   - a splash ($67, R_SPLASH): no hitbox, gone at its def 0.
 *   - the current spawner $5F (placed x $80, y $E8, invisible): after 60 frames one current every
 *     120 frames at a new place (rng: 0/1 a horizontal one from x $14 right / $EC left at y
 *     [16-entry table], 2/3 a vertical one from y $CC at x [table]), shown for the 60 frames before
 *     each (MM3 flags $90 / $94); a current ($5D horizontal / $5C vertical, CLS_DEFLECT: shots bounce,
 *     no contact) moves 2 px/f; a horizontal one within 24 px x / 20 px y pushes the player 2 px/f
 *     its way; it goes at a wall (horizontal) or above y $48 (vertical).
 * State (object RAM): the Maker phase = MM3 status (P_*), timer = ent_timer, aux = anim counter, vx =
 * var1 (wave alive), vy = var2 (waves sent); a turtle phase = role | wave << 3 | T_* bits, aux = bit 0
 * down, bit 1 moving right, bit 2 leap speeds set; a bomb phase = role | B_* bits, aux = lifetime
 * (var1), vx = anim counter; a splash / dying object: timer = anim counter. The spawner: phase S_*,
 * timer, aux = start delay (var3), vx = var1; a current: phase = C_CURRENT | direction, timer = anim.
 * Spark Shock freezes a turtle as MM3 (mm6_boss3w_spark_freezes). The death is the base's MM3 boss
 * death (b3w_boss_death: pieces, then MM3's victory wait). */
#include "mm6_boss3w.h"
#include "mm6_music.h"
#include "mm6_enemies3x.h"
#include "cyc_ring.h"
#include "mm6_boss2w.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 16, MAKER = 0x5E, SPAWNER = 0x5F };
enum { RT_MAKER = 0xF0, RT_TURTLE = 0xF1, RT_BOMB = 0xF2, RT_CURRENT = 0xF4 };
/* bank $12 tables (MM3_ENDGAME_BOSSES.md 5.1; label addresses of the disassembly) */
enum { T_POS = 0xB748, T_FACE = 0xB74C, T_BAR = 0xB750, T_SPAWN_FACE = 0xB7C6, T_SPD_SUB = 0xB7CC, T_SPD = 0xB7D2,
       T_LEAP_YSUB = 0xB932, T_LEAP_Y = 0xB938, T_LEAP_XSUB = 0xB93E, T_LEAP_X = 0xB944,
       T_CUR_X = 0xBB6D, T_CUR_FACE = 0xBB6F, T_CUR_Y = 0xBB71, T_CUR_VX = 0xBB81, T_CUR_DX = 0xBC08 };
static uint8_t rd(unsigned a) { return b3w_rd(0x12, a); }

/* ---- roles of the $5E kind outside slot 8 (phase bits 7-6) ---- */
enum { R_TURTLE = 0x00, R_BOMB = 0x40, R_SPLASH = 0x80, R_DYING = 0xC0 };
enum { T_INWATER = 0x01, T_INIT = 0x02, T_LEAP = 0x04 };          /* turtle phase bits; wave in bits 3-5 */
enum { A_DOWN = 0x01, A_RIGHT = 0x02, A_VAR3 = 0x04 };             /* turtle aux (A_VAR3: the leap's speeds set) */
enum { B_INIT = 0x01, B_BOB = 0x02, B_LATE = 0x04, B_HIDE = 0x08, B_DOWN = 0x10 };   /* bomb phase bits */

static void set_xy(int s, int32_t x, int32_t y)
{
    W(O_XPAGE + s, (uint8_t)(x >> 16)); W(O_X + s, (uint8_t)(x >> 8)); W(O_XSUB + s, (uint8_t)x);
    W(O_YPAGE + s, 0); W(O_Y + s, (uint8_t)(y >> 8)); W(O_YSUB + s, (uint8_t)y);
}
static int child(const Obj *o, uint8_t type, int32_t x, int32_t y, uint8_t phase, int right)
{
    int s = en_spawn(o->stage, type, px(x), px(y), right);
    if (s < 0) return -1;
    b3w_spawned(o, s);
    set_xy(s, x, y);
    W(O_PHASE + s, phase);
    return s;
}
static void splash(const Obj *t)
{
    child(t, MAKER, t->x, t->y - 0x0C00, R_SPLASH, t->right);     /* kamegoro_maker_effect_spawn: y - 12 */
}

/* ---- the Maker (slot 8) ---- */
enum { P_WAIT = 0x00, P_INTRO = 0x10, P_RUN = 0x11, P_IDLE = 0x12, P_OPEN = 0x20 };   /* (P_OPEN: anim $4F) */
static void pick(Obj *o)                                          /* kamegoro_maker_death_counter */
{
    /* lda $E4; adc $E5; sta $E5. Carry 1 from both callers: CMP #$9C that matched (bar full), or the
     * wave check (the slot scan's last CPY #$0F matched / the bar's SBC did not borrow) */
    int r = b3w_rng_adc(0, 1, 1, 1) & 3;
    o->timer = rd(T_POS + (unsigned)r);
    o->right = rd(T_FACE + (unsigned)r) == 1;
}
static int turtles_alive(void)
{
    int n = 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (s == 8 || R(O_TYPE + s) != R(O_TYPE + 8)) continue;
        int ph = R(O_PHASE + s);
        n += (ph & 0xC0) == R_TURTLE || ((ph & 0xC0) == R_DYING && (ph & 1));   /* (a dying turtle: bit 0) */
    }
    return n;
}
static void spawn_turtle(Obj *o)                                  /* kamegoro_maker_spawn_entity */
{
    int w = (int)o->vy;                                           /* var2 before the increment */
    int face = rd(T_SPAWN_FACE + (unsigned)w);
    int s = child(o, MAKER, o->x, o->y + 0x1800, (uint8_t)(R_TURTLE | w << 3), (face & 1) != 0);
    if (s < 0) return;
    int sp = rd(T_SPD + (unsigned)w) << 8 | rd(T_SPD_SUB + (unsigned)w);
    en_set_speed(s, sp, sp);
    W(O_AUX + s, (face & 4 ? A_DOWN : 0) | (face & 1 ? A_RIGHT : 0));
    W(O_HP + s, 3);
}
static void maker(Obj *o)
{
    W(O_INBOX + o->slot, 0);                                      /* (hitbox $AA: every shot bounces) */
    o->cls = 0x60 | (uint8_t)b3w_row(B3W_T_CONTACT, RT_MAKER);
    o->hitbox = (uint8_t)b3w_hitbox(0x0A);
    int id = o->phase & P_OPEN ? 0x4F : 0x31;
    if (o->phase == P_WAIT) {
        o->cls = 0; o->hidden = 0;
        if (!b2w_locked(PAGE)) { b3w_anim_show(o, 0x31, o->aux++); return; }
        memset(en_stage_ram(), 0, 8);
        o->slot = b3w_to_slot8(o->slot);
        b3w_start_bar(o);
        mm6_music_mm3(0x0D);   /* MM3 bank $12: MUSIC_BOSS $0D, started on MM3's driver: MM6's one-byte $DC request was lost to a sound the same frame */
        o->phase = P_INTRO; o->vx = o->vy = 0;
    }
    int st = o->phase & 0x1F;
    if (st == (P_INTRO & 0x1F)) {
        b3w_lock_input(1);
        if (b3w_fill_bar(o)) { pick(o); o->phase = P_RUN; st = P_RUN & 0x1F; }   /* (and on into the run this frame) */
    }
    if (st == (P_RUN & 0x1F)) {
        int move = 1;
        if (o->phase & P_OPEN) {
            if (b3w_anim_state(o, 0x4F, o->aux) != 2) move = 0;
            else {
                spawn_turtle(o);
                o->vy++;
                o->phase &= ~P_OPEN; o->aux = 0; id = 0x31;
                o->vx = 1;                                        /* (then it moves on this frame) */
            }
        } else if (o->vx) {                                       /* a wave lives: count the turtles */
            move = 0;
            if (!turtles_alive()) {
                o->vx = 0;
                int bar = o->hp + 1 - rd(T_BAR + (unsigned)o->vy);
                if (en_trace()) fprintf(stderr, "[kamegoro] wave %d cleared: bar %d\n", (int)o->vy, bar);
                if (bar <= 0) { o->hp = -1; b3w_boss_death(o, 0x5B); return; }   /* entity_ai_defeat */
                o->hp = bar - 1;
            }
            o->aux = 0; id = 0x31;                                /* reset_sprite_anim $31 */
            pick(o);
        } else if (o->vy >= 5) { o->phase = P_IDLE; move = 0; }
        else if (!o->timer) {
            o->phase |= P_OPEN; o->aux = 0; id = 0x4F;
            move = 0;                                             /* (state 0 now: nothing this frame) */
        }
        if (move) {
            if (b3w_move_x(o, o->right, b3w_type_speed(MAKER), o->right ? 0x20 : 0x21)) o->right = !o->right;
            o->timer = (o->timer - 1) & 0xFF;
        }
    }
    b3w_anim_show(o, id, o->aux);
    o->aux = (o->aux + 1) & 0xFF;
}

/* ---- a turtle ($F1) ---- */
static int wave_of(const Obj *o) { return (o->phase >> 3) & 7; }
static void swim_speed(Obj *o)
{
    int w = wave_of(o), sp = rd(T_SPD + (unsigned)w) << 8 | rd(T_SPD_SUB + (unsigned)w);
    o->vx = sp; o->vy = sp;
}
static void die(Obj *o, int turtle)
{
    o->phase = R_DYING | (turtle ? 1 : 0); o->timer = 0; o->cls = 0; o->hp = 0;
}
static void turtle(Obj *o)
{
    if (!(o->phase & T_INIT)) { o->phase = (uint8_t)((o->phase & ~T_INWATER) | T_INIT); o->timer = 0x78; o->hp = 3; }
    int down = o->aux & A_DOWN, dir = (o->aux & A_RIGHT) != 0, flip = o->right;
    if (o->phase & T_LEAP) {                                      /* kamegoro_maker_launched */
        if (!(o->aux & A_VAR3)) {
            int w = wave_of(o);
            o->vy = -(rd(T_LEAP_Y + (unsigned)w) << 8 | rd(T_LEAP_YSUB + (unsigned)w));   /* (MM3 y + = up) */
            o->vx = rd(T_LEAP_X + (unsigned)w) << 8 | rd(T_LEAP_XSUB + (unsigned)w);
            o->aux |= A_VAR3;
        }
        int end = 0;
        if (b3w_gravity_move(o, 0x0F)) end = 1;
        else {
            int hit = b3w_move_x(o, dir, o->vx, dir ? 0x0C : 0x0D);
            flip = !dir;
            if (hit || (o->vy > 0 && px(o->y) >= 0x20)) end = 1;  /* (or once falling, below y $20: CMP #$20 / BCS) */
        }
        if (end) { o->phase &= ~T_LEAP; o->aux &= ~A_VAR3; down = !down; swim_speed(o); }
    } else {
        int y = px(o->y);                                         /* kamegoro_maker_var1_spawn */
        if (!(o->phase & T_INWATER)) {
            if (y >= 0x45) { splash(o); swim_speed(o); o->phase |= T_INWATER; }
        } else if (y < 0x45) {                                    /* back at the surface: leap from the next frame */
            splash(o);
            o->phase &= ~T_INWATER; o->phase |= T_LEAP; o->aux &= ~A_VAR3;
        }
        int t = o->timer;
        if (!t) {
            if (y >= 0x68) {                                      /* (y before this frame's move) */
                child(o, MAKER, o->x, o->y, (uint8_t)(R_BOMB | (dir ? B_DOWN : 0)), dir && flip);
                t = 0xFF;
            } else t = 0x78 - 1;
        } else if (t != 0xFF) --t;
        o->timer = t;
        if (b3w_move_x(o, dir, o->vx, dir ? 0x0C : 0x0D)) {
            flip = dir; dir = !dir;                               /* (no vertical move on a wall frame) */
        } else if (down) {
            flip = dir;
            if (b3w_move_y(o, 1, o->vy, 0x0E)) down = 0;
        } else {
            flip = !dir;
            if (b3w_move_y(o, 0, o->vy, 0x0F)) down = 1;
        }
    }
    o->right = flip;
    o->aux = (uint8_t)((down ? A_DOWN : 0) | (dir ? A_RIGHT : 0) | (o->aux & A_VAR3));
    /* crawl down $5E / up $60, "continuous" $62 / $64 (looping: the phase is the frame counter's) */
    int cont = o->timer == 0xFF;
    b3w_anim_show(o, down ? (cont ? 0x62 : 0x5E) : (cont ? 0x64 : 0x60), R(0xF3));
    o->cls = 0x10 | (uint8_t)b3w_row(B3W_T_CONTACT, RT_TURTLE);
    o->hitbox = (uint8_t)b3w_hitbox(0x02);
    if (b3w_part_hits(o, RT_TURTLE, B3W_KAMEGORO) == B3W_KILLED) die(o, 1);
}

/* ---- a bomb ($F2) ---- */
static void bomb(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    o->cls = 0x10 | (uint8_t)b3w_row(B3W_T_CONTACT, RT_BOMB);
    o->hitbox = (uint8_t)b3w_hitbox(0x0A);
    if (!(o->phase & B_INIT)) { o->phase |= B_INIT; o->timer = 0x32; o->aux = 0xF0; o->vx = 0; }
    if (v && v != 0x20 && v != 0x30 && v != 0x40) { SOUND(0x35); die(o, 0); return; }   /* check_sprite_weapon_collision */
    if (!(o->phase & B_BOB)) {
        o->y -= 0x80;
        if (!--o->timer) { o->timer = 2; o->phase |= B_BOB; }
    } else {
        o->y += o->phase & B_DOWN ? 0x80 : -0x80;                 /* (yvel_sub $80 both ways) */
        if (!--o->timer) { o->phase ^= B_DOWN; o->timer = 4; }
        o->aux = (o->aux - 1) & 0xFF;
        if (!o->aux) { die(o, 0); return; }
        if (!(o->phase & B_LATE)) { if (o->aux < 2) { o->aux = 0xF2; o->phase |= B_LATE; } }
        else if (o->aux < 0x78) o->phase ^= B_HIDE;
    }
    b3w_anim_show(o, 0x66, (int)o->vx);
    o->vx = (o->vx + 1) & 0xFF;
    if (o->phase & B_HIDE) o->hidden = 1;
}

/* ---- splash, death ---- */
static void effect(Obj *o, int id)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!b3w_anim_show(o, id, o->timer)) { o->fate = 2; return; }
    o->timer = (o->timer + 1) & 0xFF;
}

static void ai_maker(Obj *o)
{
    if (b3w_dying(o) || b3w_new_child(o)) return;
    if (o->slot == 8 || (o->phase == P_WAIT && R(O_INDEX + o->slot) != 0xFF)) { maker(o); return; }
    switch (o->phase & 0xC0) {
    case R_TURTLE: turtle(o); break;
    case R_BOMB: bomb(o); break;
    case R_SPLASH: effect(o, 0x67); break;
    default: effect(o, 0x59); break;
    }
}

/* ---- the current spawner ($F3) and the currents ($F4) ---- */
enum { S_INIT = 0x01, S_ON = 0x02, S_SHOWN = 0x04, S_DIR = 0x30 };   /* spawner phase; S_DIR: 0 R, 1 L, 2 up */
enum { C_CURRENT = 0x80 };
/* kamegoro_spawner_timer_init. Carries at its ADCs as MM3 has them: the first one comes in from
 * the caller (carry_in); then CMP #$02 decides the path and is the second one's carry (0 for a
 * side current, 1 for a rising one: LDA / STA between leave it) */
static void spawner_place(Obj *o, int carry_in)
{
    o->timer = 0x78;
    int page = px(o->x) >> 8, r = b3w_rng_adc(0, 1, 1, carry_in) & 3, x, y, d;
    if (r < 2) {
        x = rd(T_CUR_X + (unsigned)r); d = rd(T_CUR_FACE + (unsigned)r) == 1 ? 0 : 1;
        y = rd(T_CUR_Y + (b3w_rng_adc(0, 1, 0, 0) & 0x0F));
    } else {
        y = 0xCC; x = rd(T_CUR_VX + (b3w_rng_adc(0, 1, 1, 1) & 0x0F)); d = 2;
    }
    o->x = (int32_t)(page << 8 | x) << 8; o->y = (int32_t)y << 8;
    o->phase = (o->phase & ~S_DIR) | d << 4;
}
/* kamegoro_spawner_spawn_entity; returns the carry it leaves: a side current's CLC / ADC of the x
 * offset (x px + offset > $FF), a rising one's SEC / SBC #$18 (1), no free slot (1) */
static int spawn_current(Obj *o)
{
    int d = (o->phase & S_DIR) >> 4, c = 1;
    int32_t x = o->x, y = o->y;
    if (d < 2) {
        uint8_t off = rd(T_CUR_DX + (d == 0));
        c = (px(o->x) & 0xFF) + off > 0xFF;
        x += (int32_t)(int8_t)off << 8;
    } else y -= 0x1800;
    if (child(o, SPAWNER, x, y, (uint8_t)(C_CURRENT | d), d == 0) < 0) c = 1;
    return c;
}
static void current(Obj *o)                                       /* kamegoro_room_current_dir_init */
{
    W(O_INBOX + o->slot, 0);
    o->cls = CLS_DEFLECT; o->hitbox = (uint8_t)b3w_hitbox(0);
    int d = o->phase & 3, gone = 0;
    if (d == 2) {
        b3w_move_y(o, 0, 0x200, 0x09);
        if (px(o->y) < 0x48) gone = 1;
    } else if (b3w_move_x(o, d == 0, 0x200, d == 0 ? 0x08 : 0x09)) gone = 1;
    if (gone) { o->fate = 2; return; }
    int x, y; en_player_pos(&x, &y);
    int dx = x - px(o->x), dy = y - px(o->y);
    if (d != 2 && (dx < 0 ? -dx : dx) < 0x18 && (dy < 0 ? -dy : dy) < 0x14) en_push_player(o->stage, d == 0 ? 0x200 : -0x200);
    o->right = d == 0;
    b3w_anim_show(o, d == 2 ? 0x5C : 0x5D, o->timer);
    o->timer = (o->timer + 1) & 0xFF;
}
static void ai_spawner(Obj *o)
{
    if (o->phase & C_CURRENT) { if (!b3w_new_child(o)) current(o); return; }
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    if (!(o->phase & S_INIT)) { spawner_place(o, 1); o->aux = 0x3C; o->phase |= S_INIT; o->vx = 0; }
    if (!(o->phase & S_ON)) {
        if (--o->aux > 0) goto show;
        o->phase |= S_ON;
    }
    o->timer = (o->timer - 1) & 0xFF;
    if (!o->timer) {
        spawner_place(o, spawn_current(o));
        o->phase &= ~S_SHOWN;
        o->vx = (o->vx - 1) & 0xFF;
    } else if (!o->vx && o->timer < 0x3C) { o->phase |= S_SHOWN; o->vx = 1; }
show:
    o->right = 0;
    if (o->phase & S_SHOWN) { int c = (int)o->vy; b3w_anim_show(o, b3w_rd(0, 0xA300u + SPAWNER), c); o->vy = (c + 1) & 0xFF; }
    else o->hidden = 1;
}

/* QA (MM6_B3W_SPAWNER=x,y,dir,timer,var1,shown in hex, applied with MM6_B3W_SEED on the bar-full
 * frame): the current spawner as MM3's is at the end of that frame (it was placed before the bar, from
 * an RNG the seed does not cover) */
void b3w_kamegoro_qa_sync(void)
{
    const char *e = getenv("MM6_B3W_SPAWNER");
    unsigned x, y, d, t, v, sh;
    if (!e || sscanf(e, "%x,%x,%x,%x,%x,%x", &x, &y, &d, &t, &v, &sh) != 6) return;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        if (s == 8 || !R(O_TYPE + s) || R(O_INDEX + s) == 0xFF || R(O_TYPE + s) == R(O_TYPE + 8)) continue;
        W(O_X + s, (uint8_t)x); W(O_XSUB + s, 0); W(O_Y + s, (uint8_t)y); W(O_YSUB + s, 0);
        W(O_TIMER + s, (uint8_t)t); W(O_VX + s, 0); W(O_VXSUB + s, (uint8_t)v);
        W(O_PHASE + s, (uint8_t)(S_INIT | S_ON | (sh ? S_SHOWN : 0) | d << 4));
        if (b3w_tracing()) fprintf(stderr, "[b3w] spawner synced in slot %02X\n", s);
    }
}

/* The MM3 routine of the object in slot (weapons' deflect test via mm6_boss3w_routine, QA trace), -1 = not
 * one of Wily 1's: the Maker (placed $5E) $F0, a turtle $F1, a bomb $F2, the spawner (placed $5F) $F3, a
 * current $F4. (A splash or a dying turtle: -1.) */
int b3w_kamegoro_rt(int s)
{
    if (s < FIRST_SLOT || s > LAST_SLOT || R(0x51) || mm6_crossover_current() != MM6X_WILY3_FIRST) return -1;
    int m = en_slot_kind(s);
    if (m == MAKER) {
        if (R(O_INDEX + s) != 0xFF || s == 8) return RT_MAKER;
        int r = R(O_PHASE + s) & 0xC0;
        return r == R_TURTLE ? RT_TURTLE : r == R_BOMB ? RT_BOMB : -1;
    }
    if (m == SPAWNER) return R(O_INDEX + s) != 0xFF ? 0xF3 : (R(O_PHASE + s) & C_CURRENT) ? RT_CURRENT : -1;
    return -1;
}

/* [W3a] Spark Shock on a turtle (mm6_wpn3_spark.c): MM3's Spark table has $58 (freeze) for routine
 * $F1, so the spark becomes the shock on it and MM6's freeze framework holds the turtle (no AI, no
 * hits, contact stays) for the shock's 256 frames, as MM3's process_sprites freeze loop. */
int mm6_boss3w_spark_freezes(int slot)
{
    if (slot <= 8 || slot > LAST_SLOT || !R(O_TYPE + 8) || R(O_TYPE + slot) != R(O_TYPE + 8)) return 0;
    if (R(O_INDEX + slot) != 0xFF || (R(O_PHASE + slot) & 0xC0) != R_TURTLE) return 0;
    if (R(0x51) != 0 || mm6_crossover_current() != MM6X_WILY3_FIRST) return 0;
    return b3w_row(B3W_T_SPARK, RT_TURTLE) == B3W_FREEZE_DMG;
}

/* ---- Wily 1 screen $0D: the appearing blocks (bank09 stage_clear_spawner, zone 4; 09:449) ----
 * MM3 runs it from its per-frame code while camera_screen is $0D (a one-screen room) and resets it
 * elsewhere; here an invisible spawner placed on that screen (MM6_EN3X_BLOCKS, mm6_enemies3x.c), its
 * blocks the same kind. Zone 4's cycle count ($83EE + 4), first data index ($83F3 + 4) and the groups
 * ([count - 1], then per block x $83F8 / screen $8430 / y $8468) read from the MM3 ROM (bank 9). Each
 * group: SFX $3B (MM6's id for MM3's debris sound, as mm6_enemies3_magnet.c), the next in 60 frames.
 * A block: routine 0 (no AI), anim $2C until MM3's renderer removes it, hitbox $17 (a solid box,
 * not shootable, no contact: MM6 class 5 as Magnet Man's stage's blocks).
 * Spawner: timer = $65, vx = $66 (data index), vy = $67 (cycle), aux 1 once the zone is entered. */
enum { BL_BLOCK = 0x80, BL_CYC = 0x83EE, BL_START = 0x83F3, BL_X = 0x83F8, BL_SCR = 0x8430, BL_Y = 0x8468 };
static int bl_rd(unsigned a) { return b3w_rd(0x09, a); }
static void blocks(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    if (o->phase & BL_BLOCK) {
        o->cls = 0x50; o->hitbox = (uint8_t)b3w_hitbox(0x17); o->hidden = 0;
        int life = b3w_anim_frames(o, 0x2C) * b3w_anim_dur(o, 0x2C);
        b3w_anim_show(o, 0x2C, o->timer);
        if (++o->timer >= life) o->fate = 2;
        return;
    }
    o->cls = 0; o->hidden = 1;                                    /* the spawner: b3w_blocks_frame */
}
/* Frame end on Wily 1 (mm6_boss3w_frame): the spawner's tick. MM3 runs it from its per-frame code in play,
 * so also through the beam-in (MM6 runs no object then): from the beam's first frame, MM6's READY being
 * slot 0 type 3 at 3B:8DE2-8E09 (the beam continues at 8E0A). */
void b3w_blocks_frame(void)
{
    int sl = -1;
    for (int s = FIRST_SLOT; s <= LAST_SLOT && sl < 0; ++s)
        if (en_slot_kind(s) == MM6_EN3X_BLOCKS && !(R(O_PHASE + s) & BL_BLOCK)) sl = s;
    if (sl < 0) return;
    Obj o0, *o = &o0;
    o->slot = sl; o->stage = MM6X_WILY3_FIRST;
    int timer = R(O_TIMER + sl), idx = R(O_VX + sl), cyc = R(O_VY + sl), on = R(O_AUX + sl);
    int cont = R(O_CONT_HI) << 8 | R(O_CONT_LO), ready = R(O_TYPE) == 0x03 && cont >= 0x8DE2 && cont < 0x8E0A;
    if ((CAM_X >> 8) != 0x0D || R(0x51) || ready) { W(O_AUX + sl, 0); return; }   /* stage_clear_reset */
    if (!on) { on = 1; timer = 0x3C; cyc = 0; idx = bl_rd(BL_START + 4); }
    if (--timer) { W(O_TIMER + sl, timer); W(O_VX + sl, idx); W(O_VY + sl, cyc); W(O_AUX + sl, on); return; }
    unsigned i = (unsigned)idx;
    int n = bl_rd(BL_X + i) + 1;
    ++i;
    for (int b = 0; b < n; ++b, ++i) {
        int s = en_spawn(o->stage, MM6_EN3X_BLOCKS, bl_rd(BL_SCR + i) << 8 | bl_rd(BL_X + i), bl_rd(BL_Y + i), 0);
        if (s >= 0) W(O_PHASE + s, BL_BLOCK);
    }
    SOUND(0x3B);
    if (en_trace()) fprintf(stderr, "[blocks] frame %u group %d (cycle %d)\n", (unsigned)cyc_ring_frame, idx, cyc);
    idx = (int)i; timer = 0x3C;
    if (++cyc == bl_rd(BL_CYC + 4)) { cyc = 0; idx = bl_rd(BL_START + 4); }
    W(O_TIMER + sl, timer); W(O_VX + sl, idx); W(O_VY + sl, cyc); W(O_AUX + sl, on);
}
AiFn b3w_blocks_ai(uint8_t type) { return type == MM6_EN3X_BLOCKS ? blocks : NULL; }

AiFn b3w_kamegoro_ai(uint8_t type)
{
    return type == MAKER ? ai_maker : type == SPAWNER ? ai_spawner : NULL;
}
