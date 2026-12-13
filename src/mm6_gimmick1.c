/* Mega Man 1 stage gimmicks that are objects (MM1 AI types; crossover stages
 * 32-37 = MM1 stage 0-5: cut ice bomb fire elec guts). The framework
 * (mm6_enemies.c) runs them through mm6_ai1_gimmick(type) like any MM1 kind;
 * the terrain side (switch cells, block lives, Guts blocks, Ice's sea) is in
 * mm6_crossover1.c. Numbers from the MM1 code (bank 5 AIs, fixed bank 7);
 * tables are read from the MM1 PRG at run time (mm6_crossover_mm1()).
 *
 * State is the object's RAM (Obj.phase / timer / aux / speeds) and, for the
 * block lives, the "mm6.crossover1" savestate record. Sprites: the kind's
 * frames in MM1 anim-list order (frame i = anim slot i, MM1's anim_frame >> 4),
 * shown with en_hold.
 *
 * - $10 appearing-block generator (05:$B3F9; Ice screens 10 / 11, Elec 5 / 6):
 *   invisible. Its counter starts at the type's 6:$A40C value ($BB) and counts
 *   down; at 0 it takes the next (delay, record * 6) pair of its program
 *   (pointers 05:$B486: Ice camera screen $0A / other, Elec screen 5 / other;
 *   delay $FF = restart with $3F), turns that override record solid for $70
 *   frames (mm6x1_block_on) and spawns a $27 at the record's x1 | 8, y1 | $0B,
 *   sound $2C. Phase 0 = not started; aux = program step.
 * - $27 appearing block (05:$B4C2): the picture only (MM1 flags 0: no contact;
 *   the record is the solid part). Anim slots 0-4, then holds slot 5; deleted
 *   after $70 frames (timer, set by the generator).
 * - $0F flame pillar (05:$B59B; Fire): dormant (invisible) for the type's
 *   6:$A40C count ($10), rises 2 px/f for $20 frames, holds $20, sinks 2 px/f
 *   $20, dormant $18. Visible = contact (MM1 3). Any weapon hit while the Ice
 *   Slasher (weapon 45) is selected freezes it for 255 frames (MM1 ent_timer
 *   $FF; W's mm6_weapons_mm1_frozen, else our own aux timer; MM1's flame AI runs
 *   while frozen, so the framework must call this one then too): y snaps to the 16-px grid (the phase counter adjusted by the trimmed
 *   px / 2), frozen pose (slot 3), no contact, and it is solid ground: MM1
 *   rewrites its override record to y1 = y - $20 (a column down to the
 *   record's y2); here a second, invisible $0F object (phase $40, aux = the
 *   pillar's slot) is a solid platform (class 5, MM6 hitbox 12 x 44) 10 px
 *   higher, so its top is y - $20. At timer 1 the platform goes, at 0 the
 *   cycle resumes. The Ice Slasher sets the pillar's own freeze timer (aux).
 *   phase 0 = not started, 1 dormant, 2 visible, | $80 = snapped (frozen);
 *   timer = MM1 anim_ctrl; aux = own freeze timer; vy = 0 / -2 / +2 px/f (+ = down).
 * - $2C Guts lift (05:$B921; Guts screens 2-4): the list record (screen 0, y
 *   $FF) spawns the three lifts from fixed $DAE6 (7-byte records x, screen, y,
 *   ctrl, leg, path, -) as children (aux bit 7) and goes. A lift moves 1.0 px/f
 *   (ctrl bit 6 = right, 05:$BA2C), turns at its path bounds (05:$BA32: path p
 *   left $BA32 + 4p, right $BA34 + 4p, screen:x), and steps its leg counter at
 *   the waypoints of its path (pointers 05:$BA42, entries screen:x, $FF ends):
 *   passing an even waypoint (a gap in the rail) starts the tilt (slot 1,
 *   then held open at slot 2), an odd one closes it (slot 3, then flat 0).
 *   Rideable only flat and with its x in the camera's $10-$F7 (else hidden):
 *   class 5, 40x16 (MM1: top y - 8, |dx| <= 20), carrying the rider. aux =
 *   bit 7 lift, bit 6 right, bits 0-1 path; phase = leg; timer = anim slot << 4
 *   | tick (3 frames a slot, MM1 rate 2). The framework must not delete a lift
 *   off screen (MM1 keeps them for the whole room).
 * - $2F / $30 lift sound on / off (05:$BA6E / $BAD0): MM1 sound $23 / $FE, gone.
 */
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include "mm6_music.h"
#include "mm6_weapons.h"
#include "mm6_enemies.h"
#include "mm6_set1.h"

static const uint8_t *m1(void) { return mm6_crossover_mm1(); }
/* MM1 PRG byte: 16 KB bank b at $8000-$BFFF, fixed bank 7 at $C000 */
static uint8_t rd(unsigned b, unsigned a)
{
    const uint8_t *p = m1();
    return !p ? 0 : a >= 0xC000 ? p[7u * 0x4000u + (a & 0x3FFFu)] : p[b * 0x4000u + (a & 0x3FFFu)];
}
static uint8_t init_ctrl(uint8_t type) { return rd(6, 0xA40Cu + type); }   /* 6:$A40C: per-type counter seed */
static void sfx(uint8_t id) { mm6_music_mm1_sfx(id); }

/* ---- $10 / $27 appearing blocks ------------------------------------------- */
static void ai_block_gen(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (!o->phase) { o->phase = 1; o->timer = init_ctrl(0x10); o->aux = 0; }
    if (--o->timer > 0) return;
    int s = mm6x_mm1_stage(o->stage), screen = R(0x57);   /* [S1] (Robot Master stages only: Ice / Elec) */
    int list = s == 1 ? (screen == 0x0A ? 0 : 1) : (screen == 5 ? 2 : 3);
    unsigned base = rd(5, 0xB486u + 2u * (unsigned)list) | (unsigned)rd(5, 0xB487u + 2u * (unsigned)list) << 8;
    unsigned at = base + 2u * (unsigned)(o->aux & 0x3F);
    uint8_t delay = rd(5, at), rec = rd(5, at + 1);
    o->aux = (o->aux & 0x3F) + 1;
    if (delay == 0xFF) { o->aux = 0; delay = 0x3F; }
    o->timer = delay;
    int x, y;
    if (!mm6x1_block_on(rec / 6, 0x70, &x, &y)) return;
    int k = en_spawn(o->stage, 0x27, x, y, 0);
    if (k >= 0) { W(O_TIMER + k, 0x70); W(O_AUX + k, rec / 6); }
    sfx(0x2C);
}
static void ai_block(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    if (o->timer <= 0 || o->timer > 0x70) o->timer = 0x70;          /* (a list-placed one: MM1 never places them) */
    int t = 0x70 - o->timer, slot = t / 5;
    en_hold(o, slot > 5 ? 5 : slot);
    if (!--o->timer) o->fate = 2;
}

/* ---- $0F flame pillar -------------------------------------------------------- */
/* Frozen (`left` frames to go): pillar_frozen snaps y to the 16-px grid once (the
 * phase counter adjusted by the trimmed px / 2). MM1's platform is its override
 * record from y - $20 down: MM6's nearest 16-wide hitbox is 12 x 44 (top y - 22),
 * so the platform is a second $0F object (phase PLAT, aux = the pillar's slot)
 * 10 px higher, invisible, class 5 (top y - $20 as MM1's), while the frozen
 * pillar itself shows the frozen pose without contact. RAM only: also run from
 * mm6x1_pillars_frozen for the frames W's freeze keeps the framework from
 * calling the AI. */
enum { PLAT = 0x40, PLAT_DY = 10 };
static int pillar_left(int slot)
{
    int wf = mm6_weapons_mm1_frozen(slot), own = R(O_AUX + slot);
    return wf > own ? wf : own;
}
static void pillar_platform(int slot)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (mm6_enemies_mm1_type(s) == 0x0F && R(O_PHASE + s) == PLAT && R(O_AUX + s) == slot) return;
    int st = mm6_crossover_current();
    int k = !mm6x_is_game(st, 1) ? -1 : en_spawn(st, 0x0F, R(O_XPAGE + slot) << 8 | R(O_X + slot), R(O_Y + slot) - PLAT_DY, 0);
    if (k < 0) return;
    W(O_PHASE + k, PLAT); W(O_AUX + k, slot);
    W(O_CLASS + k, 0x50); W(O_HITBOX + k, en_hitbox(16, 44));
}
static void pillar_frozen(int slot, int left)
{
    uint8_t ph = R(O_PHASE + slot);
    if (!(ph & 0x80)) {
        int y = R(O_Y + slot), lo = y & 0x0F, t = R(O_TIMER + slot), vy = (int8_t)R(O_VY + slot);
        if (vy <= 0) { y &= 0xF0; t -= lo >> 1; }                   /* rising / holding */
        else if (lo) { y = (y & 0xF0) + 0x10; t -= (0x10 - lo) >> 1; }
        W(O_Y + slot, y); W(O_YSUB + slot, 0);
        W(O_TIMER + slot, t < 1 ? 1 : t);
        W(O_PHASE + slot, ph | 0x80);
    }
    W(O_CLASS + slot, 0);
    if (left > 1) pillar_platform(slot);
}
void mm6x1_pillars_frozen(void)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) {
        int f;
        if (mm6_enemies_mm1_type(s) == 0x0F && R(O_PHASE + s) != PLAT && (f = mm6_weapons_mm1_frozen(s)) > 0) pillar_frozen(s, f);
    }
}
/* the frozen pillar's platform: solid while its pillar is frozen with frames left (MM1 restores
 * the record at timer 1), then gone */
static void ai_pillar_platform(Obj *o)
{
    int p = o->aux;
    W(O_INBOX + o->slot, 0);
    o->hidden = 1;
    if (p < FIRST_SLOT || p > LAST_SLOT || p == o->slot || mm6_enemies_mm1_type(p) != 0x0F ||
        !(R(O_PHASE + p) & 0x80) || pillar_left(p) <= 1) { o->fate = 2; o->cls = 0; return; }
    o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(16, 44);
}
static void ai_pillar(Obj *o)
{
    if (o->phase == PLAT) { ai_pillar_platform(o); return; }
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!(o->phase & 0x7F)) { o->phase = 1; o->timer = init_ctrl(0x0F); o->vy = 0; o->aux = 0; }
    int hit = (o->phase & 0x7F) == 2 && v && v != 0x20 && v != 0x30 && v != 0x40;
    if (hit) sfx(0x1B);
    /* frozen: W's Ice Slasher freeze (mm6_weapons_mm1_freeze), or our own timer: the Ice
     * Slasher's touch (mm6_wpn1_ice.c) or a hit with it selected (MM1: any hit while weapon 2 is out) */
    int wf = mm6_weapons_mm1_frozen(o->slot);
    if (hit && mm6_weapons_selected() == 45 && !wf && !o->aux) o->aux = 0xFF;
    int left = wf > o->aux ? wf : o->aux;
    if (left) {
        pillar_frozen(o->slot, left);
        o->phase = R(O_PHASE + o->slot); o->timer = R(O_TIMER + o->slot); o->y = en_get_y(o->slot);
        o->cls = 0;
        o->hidden = 0;
        en_hold(o, 3);                                              /* the frozen pose (MM1 frame $19) */
        if (o->aux) --o->aux;
        return;
    }
    o->phase &= 0x7F;
    if (o->phase == 1) {                                            /* dormant */
        o->hidden = 1; o->cls = 0;
        if (--o->timer <= 0) { o->phase = 2; o->vy = -0x200; o->timer = 0x20; }
    } else if (--o->timer <= 0) {
        if (o->vy == 0) { o->vy = 0x200; o->timer = 0x20; }                    /* hold -> sink */
        else if (o->vy < 0) { o->vy = 0; o->timer = 0x20; }                     /* rise -> hold */
        else { o->vy = 0; o->phase = 1; o->timer = 0x18; }                      /* sink -> dormant */
    }
    o->y += o->vy;
    if (o->phase == 2) {
        o->hidden = 0;
        o->cls = (uint8_t)(0x10 | (o->kd->contact & 0x0F));
        o->hitbox = (uint8_t)en_hitbox(12, 60);
        en_hold(o, (R(0xF3) / 5) % 3);
    } else { o->hidden = 1; o->cls = 0; }
}

/* ---- $2C Guts lift ------------------------------------------------------------- */
static unsigned word_at(unsigned a) { return (unsigned)rd(5, a) << 8 | rd(5, a + 1); }   /* screen:x */
/* [S1] world px of MM1's screen:x positions (Wily stages: MM6 page = MM1 screen - fixed $C2EB[stage]) */
static int sx0(const Obj *o) { return mm6x1_screen0(mm6x_mm1_stage(o->stage)) * 256; }
static void ai_lift(Obj *o)
{
    if (!(o->aux & 0x80)) {                                         /* the list record: spawn the lifts */
        int first = o->stage == 37 ? 0 : 0x15, n = o->stage == 37 ? 3 : 1;   /* fixed $DAA0: stage 5 three, else record 3 */
        /* MM1 marks the records spawned (weapon_energy[$DAEC]); here: not while lifts live */
        for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
            if (s != o->slot && mm6_enemies_mm1_type(s) == 0x2C && (R(O_AUX + s) & 0x80)) n = 0;
        for (int i = 0; i < n; ++i) {
            unsigned r = 0xDAE6u + (unsigned)(first + 7 * i);
            int k = en_spawn(o->stage, 0x2C, rd(7, r + 1) * 256 + rd(7, r) - sx0(o), rd(7, r + 2), (rd(7, r + 3) & 0x40) != 0);
            if (k < 0) continue;
            W(O_AUX + k, 0x80 | (rd(7, r + 3) & 0x40) | (rd(7, r + 5) & 3));
            W(O_PHASE + k, rd(7, r + 4));
            W(O_TIMER + k, 0);
        }
        o->fate = 2; o->hidden = 1; o->cls = 0;
        W(O_INBOX + o->slot, 0);
        return;
    }
    int right = (o->aux & 0x40) != 0, path = o->aux & 3, anim = o->timer & 0xFF;
    int32_t x0 = o->x, y0 = o->y;
    o->x += right ? 0x100 : -0x100;
    int x = px(o->x), sx = x - CAM_X, xs = x + sx0(o);   /* xs: MM1's screen:x */
    int visible = sx >= 0x10 && sx < 0xF8;
    unsigned list = rd(5, 0xBA42u + 2u * (unsigned)path) | (unsigned)rd(5, 0xBA43u + 2u * (unsigned)path) << 8;
    if (!right) {
        if (o->phase) {
            unsigned wp = word_at(list + 2u * (unsigned)(o->phase - 1));
            if ((int)wp >= xs) { anim = (o->phase & 1) ? 0x30 : 0x10; --o->phase; }
        }
        unsigned bound = rd(5, 0xBA32u + 4u * (unsigned)path) | (unsigned)rd(5, 0xBA33u + 4u * (unsigned)path) << 8;
        if ((int)bound >= xs) o->aux ^= 0x40;
    } else {
        unsigned wp = word_at(list + 2u * (unsigned)o->phase);
        if ((int)wp < xs) { anim = (o->phase & 1) ? 0x30 : 0x10; ++o->phase; }
        unsigned bound = rd(5, 0xBA34u + 4u * (unsigned)path) | (unsigned)rd(5, 0xBA35u + 4u * (unsigned)path) << 8;
        if ((int)bound < xs) o->aux ^= 0x40;
    }
    if (!(anim & 0x10)) anim &= 0xF0;                               /* slots 0 / 2 hold */
    int flat = !(anim & 0xF0);
    o->right = 0;                                                   /* MM1 rewrites its flags: never mirrored */
    o->hidden = !visible;
    en_hold(o, anim >> 4);
    if (flat && visible) { o->cls = 0x50; o->hitbox = (uint8_t)en_hitbox(40, 16); }
    else o->cls = 0;
    en_carry(o, flat && visible && en_rider(o), x0, y0);
    W(O_INBOX + o->slot, 0);
    /* MM1's renderer: the tick counts to the rate (2), then the next slot (4 slots) */
    if ((anim & 0x0F) >= 2) anim = ((anim & 0xF0) + 0x10) & 0x30;
    else ++anim;
    o->timer = anim;
}

/* ---- $2F / $30 lift sound ------------------------------------------------------- */
/* [S1] on the Wily stages these are Wily 3's set pieces (MM1_WILY_STAGES.md 2.3: wall breaker, palette
 * service; phase 2's): inert there, no sound */
/* [H1] on the Wily stages: Wily 3's wall breaker / teleport-room service (mm6_set1.c) */
static void ai_lift_on(Obj *o) { if (mm6x_is_wily1(o->stage)) { mm6_set1_breaker(o); return; } sfx(0x23); o->fate = 2; o->hidden = 1; o->cls = 0; }
static void ai_lift_off(Obj *o) { if (mm6x_is_wily1(o->stage)) { mm6_set1_service(o); return; } sfx(0xFE); o->fate = 2; o->hidden = 1; o->cls = 0; }

AiFn mm6_ai1_gimmick(uint8_t type)
{
    switch (type) {
    case 0x0F: return ai_pillar;
    case 0x10: return ai_block_gen;
    case 0x27: return ai_block;
    case 0x2C: return ai_lift;
    case 0x2F: return ai_lift_on;
    case 0x30: return ai_lift_off;
    default: return NULL;
    }
}
