/* [W3a] Mega Man 3's Holograph Mega Man (Wily 3, MM3 stage $0E screen $0C = MM6 page 12). MM3: bank $12
 * holograph_boss_init $BC7D (routine $F5, shared by the real one and its copies); MM3_ENDGAME_BOSSES.md
 * 5.3. Tables read from the ROM (bank $12 label addresses below).
 *
 * Three figures stand at x $80 on the rows y $24 / $74 / $C4: the real one (the placed $33, MM3 spawn
 * id $2C; slot 8 here, hp = the bar) and two copies (children: contact only, shots pass through).
 * MM3 does not set boss_active for it, so its anims are the bank $1A/$1B ones (Mega Man look-alikes:
 * $13 beam-in, $04 stand, $05 shoot, $01 warp pose, $73 shot).
 *   0 (real only) intro: invisible, bar fill with the input held, music $0D; when full: 2 copies from
 *     pair 0 (y $74 L, y $C4 R), timer 60, var1 54, facing R -> 1.
 *   1 appear: invisible until timer runs out, then at anim $13 state 4: anim $04, timer 60 -> 2.
 *   2 walk 1 px/f; var1 runs out -> turn, var1 108, var2++; after 2 turns, once var1 < 54 (back at
 *     x $80) -> 3: var3 30, hitbox $A1 (shots bounce), anim $01. Shooting: timer runs out -> anim $05,
 *     a shot ($8F, anim $73, hitbox $8B, contact 2) from x -/+ 18 aimed once at 4.19
 *     (calc_homing_velocity), timer = [30,60,30,60][rng & 3]; anim $04 again at anim state 3.
 *   3 warp: var3 runs out -> anim $13, var3 60; at its anim state 4 (once): the real one takes row p
 *     = rng & 7 (y / facing from the _alt tables, hitbox $C1) and makes 2 copies from pair 2p; a copy
 *     deletes itself; the figure turns invisible. var3 runs out -> x $80, timer 6, var1 54, var2 0,
 *     anim $13 -> 1.
 * Hits (row $F5, no window on Wily 3): the real one while its hitbox is $C1 and it is shown: MM3's
 * check_sprite_weapon_collision ($FB7B, movement.asm "lda ent_flags,x / bpl / and #$04 / bne") skips
 * an invisible target, and check_player_collision the same for contact. Copies only hurt. Anims tick only while shown (MM3's renderer skips an
 * invisible sprite). Carries at the RNG ADCs as MM3 has them (shot timer: calc_homing_velocity's
 * last quotient bit; warp row: 1 from CMP #$2C).
 * State: phase = state (bits 0-1) | H_* bits | anim (bits 4-5), timer = ent_timer, aux = anim counter,
 * vx = var1 | var2 << 8, vy = var3 | facing-right << 8 (o->right = the drawn hflip, cleared by MM3's
 * flags = $94). A shot: phase H_SHOT, speed in vx / vy. */
#include "mm6_boss3w.h"
#include "mm6_music.h"
#include "mm6_boss2w.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PAGE = 12, HOLO = 0x33, RT_HOLO = 0xF5, RT_SHOT = 0x8F };
enum { T_TIMER = 0xBDDE, T_Y = 0xBE4C, T_FACE = 0xBE5C, T_YALT = 0xBEA0, T_FALT = 0xBEA8, T_POFF = 0xBEB0,
       T_SHOTDX = 0xBF15 };
static uint8_t rd(unsigned a) { return b3w_rd(0x12, a); }

enum { H_NEW = 0x01, H_ABOVE = 0x02, H_INVIS = 0x04, H_REFLECT = 0x08, H_ANIM = 0x30, H_LIVE = 0x40, H_SHOT = 0x80 };
static const uint8_t k_anim[4] = {0x13, 0x04, 0x05, 0x01};
static int anim_id(const Obj *o) { return k_anim[(o->phase & H_ANIM) >> 4]; }
static void set_anim(Obj *o, int id)
{
    int i = 0;
    while (i < 3 && k_anim[i] != id) ++i;
    o->phase = (o->phase & ~H_ANIM) | i << 4; o->aux = 0;
}
static int astate(const Obj *o) { return b3w_anim_state(o, anim_id(o), o->aux); }
static int var1(const Obj *o) { return o->vx & 0xFF; }
static int var2(const Obj *o) { return (o->vx >> 8) & 0xFF; }
static void set_vars(Obj *o, int v1, int v2) { o->vx = (v2 & 0xFF) << 8 | (v1 & 0xFF); }
/* var3 = vy bits 0-7; ent_facing bit 0 (right) = vy bit 8 (o->right is the drawn hflip, ent_flags bit 6) */
static int var3(const Obj *o) { return o->vy & 0xFF; }
static void set_var3(Obj *o, int v) { o->vy = (o->vy & 0x100) | (v & 0xFF); }
static int facing_r(const Obj *o) { return (o->vy >> 8) & 1; }
static void set_facing(Obj *o, int right) { o->vy = (o->vy & 0xFF) | (right ? 0x100 : 0); }

static void trace(Obj *o, int real)                              /* MM3's state at the frame end (anim after the tick) */
{
    if (!b3w_tracing()) return;
    int st = o->phase & 3;
    b3w_trace(o, RT_HOLO, (real ? 0x80 | (st ? 0x40 : 0) : 0x80) | st, anim_id(o), astate(o), o->timer, var1(o), var2(o), var3(o),
              o->phase & H_REFLECT ? 0xA1 : real ? 0xC1 : 0x81, facing_r(o) ? 1 : 2);
}
static void trace_new(const Obj *o, int s, int real)                            /* a child as MM3 shows it in the frame it is made */
{
    if (!b3w_tracing() || s < 0) return;
    Obj c; memset(&c, 0, sizeof c);
    c.slot = s; c.kd = o->kd; c.stage = o->stage; c.x = R(O_XPAGE + s) << 16 | R(O_X + s) << 8; c.y = R(O_Y + s) << 8;
    c.phase = R(O_PHASE + s); c.timer = R(O_TIMER + s); c.vx = R(O_VXSUB + s) | R(O_VX + s) << 8; c.vy = R(O_VYSUB + s) | R(O_VY + s) << 8;
    c.hidden = (c.phase & H_INVIS) != 0;
    if (c.phase & H_SHOT) b3w_trace(&c, RT_SHOT, 0x80, 0x73, 0, 0, 0, 0, 0, 0x8B, R(O_AUX + s));
    else trace(&c, real);
}
/* ---- MM3's 16 enemy slots ($10-$1F) for the shots --------------------------------------------------
 * MM3 has 16 enemy slots, MM6 14: with the figures and the shots MM3 lets climb above the top for ever,
 * MM6 ran out where MM3 did not. So the shots live here (state record mm6.boss3w.holo), in a model of
 * MM3's slots: the real one in $1F, a copy in the highest slot free when it is made (find_enemy_freeslot_y),
 * a shot too (none free: carry 1, no shot). A slot keeps its x / y sub-pixels when freed, and
 * init_child_entity does not clear them: a new shot starts with the last one's (MM3's +-1 px). Shots move
 * in MM3's slot order before the figures (they are in lower slots): once a frame, from the first
 * Holograph object that runs. A shot on the screen is shown by a proxy MM6 object (phase H_SHOT | H_PROXY,
 * timer = its MM3 slot - $10): sprite, contact (MM6's own test), the deflect test's routine $8F. */
enum { H_PROXY = 0x10, NSL = 16, P_VER = 2 };
enum { E_FREE = 0, E_SHOT = 1, E_FIG = 2, E_GONE = 3 };   /* E_GONE: off the screen, freed by the draw pass */
typedef struct {
    uint8_t kind, mm6, x, xsub, y, ysub, above, vxl, vxh, vyl, vyh, face;
} PEnt;
typedef struct { uint8_t ver, on, fc, cur, run; PEnt e[NSL]; } Pool;   /* cur: the next MM3 slot - $10 to run; run: the MM6 slot the driver runs */
static Pool s_pool;
static void pool_clear(void) { memset(&s_pool, 0, sizeof s_pool); s_pool.ver = P_VER; }
static int pool_alloc(void)                                       /* find_enemy_freeslot_y: from $1F down */
{
    for (int i = NSL - 1; i >= 0; --i) if (s_pool.e[i].kind == E_FREE) return i;
    return -1;
}
static void fig_free(int mm6)
{
    for (int i = 0; i < NSL; ++i) if (s_pool.e[i].kind == E_FIG && s_pool.e[i].mm6 == mm6) s_pool.e[i].kind = E_FREE;
}
static int is_proxy(int s, int i)
{
    return s >= FIRST_SLOT && s <= LAST_SLOT && en_slot_kind(s) == HOLO && (R(O_PHASE + s) & (H_SHOT | H_PROXY)) == (H_SHOT | H_PROXY)
           && R(O_TIMER + s) == i;
}
static void proxy_put(int stage, int i)                           /* show shot i (a proxy object, made if needed) */
{
    PEnt *e = &s_pool.e[i];
    int s = e->mm6;
    if (!is_proxy(s, i)) {
        s = en_spawn(stage, HOLO, PAGE * 256 + e->x, e->y, 0);
        if (s < 0) { e->mm6 = 0; return; }                        /* (no MM6 slot: not shown this frame) */
        W(O_PHASE + s, H_SHOT | H_PROXY); W(O_TIMER + s, (uint8_t)i);
        e->mm6 = (uint8_t)s;
        W(O_XPAGE + s, PAGE); W(O_X + s, e->x); W(O_XSUB + s, e->xsub); W(O_Y + s, e->y); W(O_YSUB + s, e->ysub);
        en_run_now(s);
        return;
    }
    W(O_XPAGE + s, PAGE); W(O_X + s, e->x); W(O_XSUB + s, e->xsub); W(O_Y + s, e->y); W(O_YSUB + s, e->ysub);
}
static void proxy_drop(int i)
{
    PEnt *e = &s_pool.e[i];
    if (is_proxy(e->mm6, i)) { W(O_TYPE + e->mm6, 0); W(O_INDEX + e->mm6, 0xFF); }
    e->mm6 = 0;
}
static void trace_shot(const Obj *o, int i)
{
    if (!b3w_tracing()) return;
    const PEnt *e = &s_pool.e[i];
    Obj c; memset(&c, 0, sizeof c);
    c.slot = 0x10 + i; c.kd = o->kd; c.stage = o->stage; c.x = PAGE << 16 | e->x << 8 | e->xsub; c.y = e->y << 8 | e->ysub;
    c.hidden = 0;                                                 /* (MM3: above the top = y screen -1, its flags unchanged) */
    b3w_trace(&c, RT_SHOT, 0x80, 0x73, 0, 0, 0, 0, 0, 0x8B, e->face);
}
/* routine $8F (big snakey segment's mover): move_sprite_left/right/up/down by its speed. Above the top
 * MM3 wraps y into the screen with ent_y_scr -1: the shot lives on, not drawn and not touching
 * (process_entity_display keeps a negative y screen; collision wants the drawn flag), and as it only
 * climbs it stays so until it leaves sideways. Past the bottom (y screen +1) or sideways it goes. */
static void pool_begin(void)                                      /* the frame's first Holograph object */
{
    if (s_pool.fc == R(0xF3)) return;
    s_pool.fc = R(0xF3); s_pool.cur = 0;
    for (int i = 0; i < NSL; ++i) {                               /* figures gone (a copy deleted itself) */
        PEnt *e = &s_pool.e[i];
        if (e->kind == E_FIG && (en_slot_kind(e->mm6) != HOLO || (R(O_PHASE + e->mm6) & H_SHOT))) e->kind = E_FREE;
    }
}
static void pool_step(const Obj *o, int upto)                     /* MM3 runs the shots in slots cur .. upto - 1 */
{
    for (int i = s_pool.cur; i < upto && i < NSL; ++i) {
        PEnt *e = &s_pool.e[i];
        if (e->kind != E_SHOT) continue;
        int32_t x = PAGE << 16 | e->x << 8 | e->xsub, y = e->y << 8 | e->ysub;
        x += (int16_t)(e->vxh << 8 | e->vxl); y += (int16_t)(e->vyh << 8 | e->vyl);
        int sx = px(x) - CAM_X;
        if (px(y) < 0) { y += 0xF0 << 8; e->above = 1; }
        e->x = (uint8_t)(x >> 8); e->xsub = (uint8_t)x; e->y = (uint8_t)(y >> 8); e->ysub = (uint8_t)y;
        if (px(y) >= 0xF0 || sx < 0 || sx > 255) {               /* (MM3's display pass drops it: after every slot ran) */
            e->kind = E_GONE; proxy_drop(i); continue;
        }
        trace_shot(o, i);
        if (e->above) proxy_drop(i); else proxy_put(o->stage, i);
    }
    if (upto > s_pool.cur) s_pool.cur = (uint8_t)upto;
}
static void proxy(Obj *o)
{
    int i = o->timer;
    if (i >= NSL || s_pool.e[i].kind != E_SHOT || s_pool.e[i].above || s_pool.e[i].mm6 != o->slot) { o->fate = 2; return; }
    o->x = R(O_XPAGE + o->slot) << 16 | R(O_X + o->slot) << 8 | R(O_XSUB + o->slot);   /* (the pool moved it) */
    o->y = R(O_Y + o->slot) << 8 | R(O_YSUB + o->slot);
    W(O_INBOX + o->slot, 0);
    o->cls = (uint8_t)(0xD0 | b3w_row(B3W_T_CONTACT, RT_SHOT));
    o->hitbox = (uint8_t)b3w_hitbox(0x0B);
    o->hidden = 0;
    b3w_anim_show(o, 0x73, R(0xF3));
}
/* holograph_tentacle_spawn: copy 0 then 1, each into the highest free MM3 slot (the second one lower:
 * it runs first, drive()). */
static void spawn_copies(Obj *o, int pair)
{
    for (int i = 0; i < 2; ++i) {
        unsigned k = (unsigned)(pair + i);
        int y = rd(T_Y + k), right = rd(T_FACE + k) & 1;
        int pi = pool_alloc();                                    /* (MM3: no slot, no copy) */
        int s = pi < 0 ? -1 : en_spawn(o->stage, HOLO, PAGE * 256 + 0x80, y, 0);   /* flags $94: no hflip */
        if (s < 0) return;
        s_pool.e[pi].kind = E_FIG; s_pool.e[pi].mm6 = (uint8_t)s;
        W(O_XSUB + s, 0); W(O_YSUB + s, 0);
        W(O_PHASE + s, H_LIVE | H_INVIS | 1);                     /* status $81, flags $94, anim $13 */
        W(O_TIMER + s, 0x3C); W(O_VXSUB + s, 0x36); W(O_VX + s, 0);
        W(O_VYSUB + s, 0); W(O_VY + s, right ? 1 : 0);
        trace_new(o, s, 0);
    }
}
/* holograph_tentacle_entity; returns the carry MM3 has after it (find_enemy_freeslot_y failing: 1) */
static int shoot(Obj *o)
{
    int x0 = (px(o->x) & ~0xFF) | ((px(o->x) + (int8_t)rd(T_SHOTDX + (unsigned)facing_r(o))) & 0xFF), y0 = px(o->y);
    int i = pool_alloc();
    if (i < 0) return 1;
    PEnt *e = &s_pool.e[i];
    e->kind = E_SHOT; e->x = (uint8_t)x0; e->y = (uint8_t)y0; e->above = 0; e->mm6 = 0;   /* (sub-pixels: the slot's) */
    int vx, vy, f = b3w_homing(x0, y0, 0x419, &vx, &vy);          /* calc_homing_velocity at $04.19 */
    e->vxl = (uint8_t)vx; e->vxh = (uint8_t)(vx >> 8); e->vyl = (uint8_t)vy; e->vyh = (uint8_t)(vy >> 8);
    e->face = (uint8_t)(f & 0x0F);
    if (i < s_pool.cur) trace_shot(o, i);                         /* (above the shooter's slot: it moves this frame, traced then) */
    proxy_put(o->stage, i);                                       /* drawn now */
    return f >> 4 & 1;
}
static int pool_get(uint8_t *out, int cap)
{
    if (!s_pool.on) return 0;
    if (cap < (int)sizeof s_pool) return -1;
    memcpy(out, &s_pool, sizeof s_pool);
    return (int)sizeof s_pool;
}
static int pool_valid(const uint8_t *in, int len) { return !len || (in && len == (int)sizeof s_pool && in[0] == P_VER); }
static int pool_set(const uint8_t *in, int len)
{
    if (!pool_valid(in, len)) return 0;
    pool_clear();
    if (len) memcpy(&s_pool, in, sizeof s_pool);
    return 1;
}
void b3w_holo_register(void)
{
    pool_clear();
    nes_mod_register_savestate_hook("mm6.boss3w.holo", pool_get, pool_set);
    nes_mod_register_savestate_validator("mm6.boss3w.holo", pool_valid);
}

static void figure(Obj *o, int real)
{
    int st = o->phase & 3;
    if (real && !(o->phase & H_LIVE)) {                           /* placed, waiting for the camera */
        W(O_INBOX + o->slot, 0);
        o->cls = 0; o->hidden = 1;
        if (!b2w_locked(PAGE)) return;
        o->slot = b3w_to_slot8(o->slot);
        b3w_start_bar(o);
        mm6_music_mm3(0x0D);   /* MM3 bank $12: MUSIC_BOSS $0D, started on MM3's driver: MM6's one-byte $DC request was lost to a sound the same frame */
        o->phase = H_LIVE | H_INVIS; o->aux = 0; o->right = 0; o->vy = 0;
        pool_clear(); s_pool.on = 1; s_pool.fc = R(0xF3);
        s_pool.e[NSL - 1].kind = E_FIG; s_pool.e[NSL - 1].mm6 = 8;   /* the real one: MM3's slot $1F */
        const char *q = getenv("MM6_B3W_HOLOSUB");               /* QA: MM3's left-over x / y sub-pixels of $10-$1F */
        for (int i = 0; q && i < 2 * NSL && q[2 * i] && q[2 * i + 1]; ++i) {
            char h[3] = {q[2 * i], q[2 * i + 1], 0};
            uint8_t v = (uint8_t)strtoul(h, NULL, 16);
            if (i < NSL) s_pool.e[i].xsub = v; else s_pool.e[i - NSL].ysub = v;
        }
        return;                                                   /* (MM3's first frame: bar $80, nothing else) */
    }
    int done = 0;
    if (st == 0) {
        b3w_lock_input(1);
        if (!b3w_fill_bar(o)) done = 1;
        else {                                                    /* status |= $40, copies, -> 1 (same frame) */
            spawn_copies(o, 0);
            o->timer = 0x3C; set_vars(o, 0x36, var2(o)); set_facing(o, 1);
            o->phase = (o->phase & ~3) | 1; st = 1;
        }
    }
    if (done) ;
    else if (st == 1) {
        int go = 1;
        if (o->phase & H_INVIS) {
            o->timer = (o->timer - 1) & 0xFF;
            if (o->timer) go = 0; else o->phase &= ~H_INVIS;
        }
        if (go && astate(o) == 4) {
            set_anim(o, 0x04); o->timer = 0x3C;
            o->phase = (o->phase & ~3) | 2;
        }
    } else if (st == 2) {
        o->right = facing_r(o);                                   /* hflip from facing, then move 1 px */
        o->x += o->right ? 0x100 : -0x100;
        int v1 = (var1(o) - 1) & 0xFF, v2 = var2(o);
        if (!v1) { set_facing(o, !facing_r(o)); v1 = 0x6C; v2 = (v2 + 1) & 0xFF; }
        set_vars(o, v1, v2);
        if (v2 >= 2 && v1 < 0x36) {
            o->phase = (o->phase & ~3) | 3 | H_REFLECT;           /* hitbox $A1 */
            set_var3(o, 0x1E);
            set_anim(o, 0x01);
        } else {
            o->timer = (o->timer - 1) & 0xFF;
            if (!o->timer) {
                set_anim(o, 0x05);
                int c = shoot(o);
                if (b3w_tracing()) fprintf(stderr, "[b3w] shot from %02X,%02X: E4 %02X E5 %02X carry %d\n", px(o->x) & 0xFF, px(o->y) & 0xFF, b3w_rng(0), b3w_rng(1), c);
                o->timer = rd(T_TIMER + (b3w_rng_adc(0, 1, 0, c) & 3));
            }
            if (anim_id(o) != 0x04 && astate(o) == 3) set_anim(o, 0x04);
        }
    } else {                                                      /* 3: warp */
        if (anim_id(o) != 0x13) {
            set_var3(o, var3(o) - 1);
            if (!var3(o)) { set_anim(o, 0x13); set_var3(o, 0x3C); }
        } else {
            int run = 1;
            if (!(o->phase & H_INVIS)) {
                if (astate(o) != 4) run = 0;
                else {
                    if (!real) { fig_free(o->slot); o->fate = 2; return; }   /* spawn id not $2C: status 0 */
                    unsigned p = b3w_rng_adc(0, 1, 0, 1) & 7;     /* (carry: CMP #$2C matched) */
                    o->y = (o->y & ~0xFFFF) | (int32_t)rd(T_YALT + p) << 8;
                    set_facing(o, rd(T_FALT + p) & 1);
                    o->phase &= ~H_REFLECT;                       /* hitbox $C1 */
                    spawn_copies(o, rd(T_POFF + p));
                    o->phase |= H_INVIS;
                }
            }
            if (run) {
                set_var3(o, var3(o) - 1);
                if (!var3(o)) {
                    o->timer = 6; set_vars(o, 0x36, 0); set_var3(o, 0);
                    set_anim(o, 0x13);
                    o->phase = (o->phase & ~3) | 1 | H_INVIS;     /* flags $94 (no hflip), status $C1 */
                    o->right = 0;
                    o->x = (o->x & ~0xFFFF) | 0x8000;
                }
            }
        }
    }
    /* collision as MM3: check_sprite_weapon_collision ($FB7B) and check_player_collision skip a target
     * whose ent_flags has bit 2 (invisible) set, so a hidden figure is neither hit nor hurts;
     * shown: $C1 = shootable + contact (the real one), $A1 = shots bounce + contact (warping),
     * $81 = contact only (copies: check_weapon_hit wants hitbox & $60) */
    int contact = b3w_row(B3W_T_CONTACT, RT_HOLO), seen = !(o->phase & H_INVIS);
    o->hitbox = (uint8_t)b3w_hitbox(1);
    int shootable = real && seen && !(o->phase & H_REFLECT);
    if (!seen) o->cls = 0;
    else if (o->phase & H_REFLECT) o->cls = (uint8_t)(0x60 | contact);
    else if (shootable) o->cls = (uint8_t)(0x10 | contact);
    else o->cls = (uint8_t)(0xD0 | contact);
    if (shootable) {
        if (b3w_hits(o, RT_HOLO, B3W_HOLOGRAPH) == B3W_KILLED) {
            pool_clear();                                         /* (the death clears every other slot) */
            b3w_boss_death(o, 0x7A); return;                      /* (no boss_active: $7A) */
        }
    } else W(O_INBOX + o->slot, 0);
    int shown = !(o->phase & H_INVIS);
    o->hidden = !shown;
    if (shown) {                                                  /* MM3 ticks a sprite's anim only when drawn */
        b3w_anim_show(o, anim_id(o), o->aux);
        o->aux = (o->aux + 1) & 0xFF;
    }
    trace(o, real);
}
static int is_placed(int slot) { return slot == 8 || R(O_INDEX + slot) != 0xFF; }
/* MM3 runs its slots upwards: the figures in their MM3 slots' order, each shot in its slot's turn. MM6 runs
 * its own slots downwards, so the frame's first Holograph object runs all of them here, in MM3's order
 * (the others through en_run_now; their own turns later do nothing). */
static void drive(Obj *caller)
{
    pool_begin();
    for (int i = 0; i < NSL && s_pool.on; ++i) {
        if (s_pool.e[i].kind != E_FIG) continue;
        pool_step(caller, i);
        int s = s_pool.e[i].mm6;
        if (s == caller->slot) figure(caller, is_placed(s));
        else { s_pool.run = (uint8_t)s; en_run_now(s); s_pool.run = 0; }
    }
    if (s_pool.on) pool_step(caller, NSL);
    for (int i = 0; i < NSL; ++i) if (s_pool.e[i].kind == E_GONE) s_pool.e[i].kind = E_FREE;
}
static void ai(Obj *o)
{
    if (b3w_dying(o)) return;
    int placed = is_placed(o->slot);
    if (placed && !(o->phase & H_LIVE)) { s_pool.on = 0; figure(o, 1); return; }   /* (a restart: the old shots are gone) */
    if (!s_pool.on) { if (o->phase & H_SHOT) o->fate = 2; else figure(o, placed); return; }
    if (s_pool.run == o->slot) { figure(o, placed); return; }     /* (the driver's call) */
    /* (a figure drives: the drive may drop a proxy and give its slot to a new copy, so never from a proxy;
     * a proxy only sets up its sprite / contact, its position is the pool's) */
    if (s_pool.fc != R(0xF3) && !(o->phase & H_SHOT)) drive(o);
    if ((o->phase & H_SHOT) && !placed && s_pool.on) proxy(o);
}
/* The MM3 routine of the object in slot (deflect test via mm6_boss3w_routine): a figure $F5, a shot $8F */
int b3w_holograph_rt(int s)
{
    if (s < FIRST_SLOT || s > LAST_SLOT || R(0x51) || mm6_crossover_current() != MM6X_WILY3_FIRST + 2) return -1;
    if (en_slot_kind(s) != HOLO) return -1;
    return (R(O_PHASE + s) & H_SHOT) && s != 8 && R(O_INDEX + s) == 0xFF ? RT_SHOT : RT_HOLO;
}
AiFn b3w_holograph_ai(uint8_t type) { return type == HOLO ? ai : NULL; }
