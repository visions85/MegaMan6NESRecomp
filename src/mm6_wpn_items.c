/* MM2's Items 1-3 (weapons 20-22; MM2_WEAPONS.md "Item-1/2/3", bank0F
 * fire_weapon_item1 $DC58 / item1_platform_ai $E190, fire_weapon_item2 $DC7D /
 * item2_jet_ai $E210, fire_weapon_item3 $DC9D / item3_climber_ai $E2DD;
 * player side bank0E check_platform_collision $8CF4).
 *
 * Each item is a platform object of the weapon framework (mm6_weapons_ai.h):
 * a one-way MM6 solid (wpn_plat_solid) in an enemy slot, driven every frame
 * by platform(). MM2's positions, speeds (+ = up, 8.8), states and counters
 * are kept as in MM2:
 *   phase $060D = ent_state, timer $0624 = ent_hp, $03CE = anim id * 4 +
 *   tick (MM2 anims: 3 frames each), x speed $05C8.$05B1, y speed
 *   $05F6.$05DF (+ = up); Item-3's ent_weapon_type in W_PLAT+2.
 * The MM6 object's y is MM2's y minus DY (1, 2, 5) and the sprites are drawn
 * DY lower (gen_weapon_data.py), so that MM6's rest height on the hitbox
 * (12 + half-height - 1) puts Mega Man at MM2's top - 12 (top = y-4 for
 * Items 1-2, y-8 for Item-3). Hitboxes: $4A 12 x 4 (Items 1, 3: MM2 half-width
 * $14 = 8 + 12) and $25 16 x 3 (Item-2: $18 = 8 + 16).
 *
 * Riding: MM2 lands Mega Man on the platform each frame (top - 12) and adds
 * the platform's x speed to his (conveyor style, with his wall collision).
 * Here a platform that Mega Man stood on last frame (inbox $20, him above)
 * moves him by its own y step (as MM6's carriers do) and gives its x speed to
 * MM6's push $069A/$069B, which 38:86FB adds to his move before his terrain
 * collision.
 *
 * - Item-1 (Heat Man): new press, at most 3, 2 units each (14 platforms), at
 *   x +-32, Mega Man's y; rises at 00.41 for $BB frames (propeller anim 0-1),
 *   then $3E more frames flickering (anim 3-6); a solid tile 29 px above ends
 *   it early (stops it). End: poof (anim 8-11), then deleted.
 * - Item-2 (Air Man): one at a time, at x +-32; 62 frames still, then flies
 *   forward accelerating 00.08 per frame to 02.00, 1 unit per 19 frames from
 *   then (empty: poof); a wall 16 px ahead or a solid tile 32 px above at x
 *   +-16 ends it (poof, anim 5-8).
 * - Item-3 (Flash Man): one at a time, at Mega Man; hops forward (x 01.27, y
 *   03.76, gravity 00.40; a floor landing re-launches it) until a wall 11 px
 *   ahead, then climbs it at 00.62. When the wall ends it stops and poofs
 *   after 62 frames. Ridden, it climbs (while the wall lasts); left alone it
 *   sinks at 00.62 and poofs on the floor; a ceiling (33 px above) or floor
 *   (8 below) in its way ends it. 1 unit per 31 frames from the start (empty:
 *   poof).
 * - All: throw pose, no sound; deleted off screen (MM2: x outside 8..$F7 of
 *   the screen, y >= $F0). They never hit enemies. MM2 doesn't open the menu
 *   while one is out (mm6_weapons.c). */
#include "mm6_weapons_ai.h"
#include <stdint.h>

int mm6_rush_tile(int x, int y);

enum {
    O_FLAGS = 0x03B7, O_ANIM = 0x03CE, O_XPAGE = 0x046F, O_X = 0x0486, O_XSUB = 0x049D, O_YPAGE = 0x04B4, O_Y = 0x04CB,
    O_YSUB = 0x04E2, O_INBOX = 0x056C, O_HITBOX = 0x059A, O_VXSUB = 0x05B1, O_VX = 0x05C8, O_VYSUB = 0x05DF,
    O_VY = 0x05F6, O_PHASE = 0x060D, O_TIMER = 0x0624,
};
#define WTYPE (W_PLAT + 2)                 /* Item-3's ent_weapon_type */
static const int k_dy[3] = {1, 2, 5};      /* MM6 object y = MM2 y - DY */
static const int k_hitbox[3] = {0x4A, 0x25, 0x4A};

/* MM2's solid tiles for objects (tile_solid_lookup_tbl: ground, spikes, conveyors) */
static int solid(int x, int y)
{
    int t = mm6_rush_tile(x, y);
    return t == 1 || t == 5 || t == 15;
}

/* ---- one item object ---------------------------------------------------------- */
typedef struct {
    int s, i, k;                           /* slot, item 0-2, weapon */
    int32_t x, y;                          /* MM2 position, world 8.8 */
    int vx, vy;                            /* 8.8, vy + = up */
    int state, hp, anim, tick;
    int right, gravity, plat, dead;
} Item;

static void load(Item *o, int s)
{
    o->s = s; o->k = R(0x03E5 + s); o->i = o->k - 20;
    o->x = (int32_t)(R(O_XPAGE + s) << 16 | R(O_X + s) << 8 | R(O_XSUB + s));
    o->y = (int32_t)((int8_t)R(O_YPAGE + s) * 65536 + (R(O_Y + s) << 8 | R(O_YSUB + s))) + (k_dy[o->i] << 8);
    o->vx = (int16_t)(R(O_VX + s) << 8 | R(O_VXSUB + s));
    o->vy = (int16_t)(R(O_VY + s) << 8 | R(O_VYSUB + s));
    o->state = R(O_PHASE + s); o->hp = R(O_TIMER + s);
    o->anim = R(O_ANIM + s) >> 2; o->tick = R(O_ANIM + s) & 3;
    o->right = (R(O_FLAGS + s) & 0x40) != 0;
    o->gravity = o->i == 2 && o->state == 0;     /* MM2's flag bit 2: only Item-3's hops */
    o->plat = 0; o->dead = 0;
}
static int px_of(int32_t v) { return (int)(v >> 8); }

/* entity_physics_core: y -= vy (deleted at y >= $F0), gravity, x by facing
 * (deleted outside the screen's 8..$F7) */
static void physics(Item *o)
{
    o->y -= o->vy;
    int y = px_of(o->y);
    if (y < 0 || y >= 0xF0) { o->dead = 1; return; }
    if (o->gravity) o->vy -= 0x40;
    o->x += o->right ? o->vx : -o->vx;
    int rel = px_of(o->x) - (R(0x57) << 8 | R(0x56));
    if (rel < 0 || rel > 255 || (o->right ? rel >= 0xF8 : rel < 8)) o->dead = 1;
}
/* the MM2 animation clock: anim id + 1 every 3 frames */
static void animate(Item *o)
{
    if (++o->tick >= 3) { o->tick = 0; ++o->anim; }
}
static void use(Item *o) { wpn_use(o->k, 1); }

static void store(Item *o, int on)
{
    int s = o->s;
    int32_t oy = o->y - (k_dy[o->i] << 8), old = (int32_t)((int8_t)R(O_YPAGE + s) * 65536 + (R(O_Y + s) << 8 | R(O_YSUB + s)));
    W(O_XPAGE + s, (uint8_t)(o->x >> 16)); W(O_X + s, (uint8_t)(o->x >> 8)); W(O_XSUB + s, (uint8_t)o->x);
    W(O_YPAGE + s, (uint8_t)(oy >> 16)); W(O_Y + s, (uint8_t)(oy >> 8)); W(O_YSUB + s, (uint8_t)oy);
    W(O_VX + s, o->vx >> 8); W(O_VXSUB + s, o->vx); W(O_VY + s, o->vy >> 8); W(O_VYSUB + s, o->vy);
    W(O_PHASE + s, o->state); W(O_TIMER + s, o->hp);
    W(O_ANIM + s, (o->anim & 0x3F) << 2 | (o->tick & 3));
    W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (o->right ? 0x40 : 0));
    W(O_HITBOX + s, k_hitbox[o->i]);
    if (on && o->plat) {                                      /* carry Mega Man */
        if ((oy >> 8) != (old >> 8)) wpn_plat_carry(s);       /* onto the moved top (MM6's own snap keeps him there) */
        int push = o->right ? o->vx : -o->vx;
        if (push) { W(0x069A, push); W(0x069B, push >> 8); }
    }
    wpn_plat_solid(s, o->plat);
    wpn_plat_frame(s, o->k, 0, o->anim);
}

/* ---- Item-1 (item1_platform_ai) ------------------------------------------------ */
static void item1(Item *o)
{
    if (o->state == 0) {
        if (++o->hp == 0xBB) { o->hp = 0x3E; o->state = 1; }
        else if (o->anim == 2) o->anim = 0;
    } else if (o->state == 1) {
        if (o->anim == 7) o->anim = 3;
        if (--o->hp == 0) goto end;
    } else { physics(o); return; }
    o->plat = 1;                                              /* top y-4, half-width $14 */
    if (solid(px_of(o->x), px_of(o->y) - 0x1D)) { o->vy = 0; goto end; }   /* ceiling 29 px above (rising) */
    physics(o);
    return;
end:
    o->state = 2; o->anim = 8; o->tick = 0; o->plat = 0;
    physics(o);
}

/* ---- Item-2 (item2_jet_ai) ------------------------------------------------------ */
static void item2_stop(Item *o)
{
    o->anim = 5; o->tick = 0; o->vx = 0; o->state = 0xFF; o->plat = 0;   /* flags $80: no special AI any more */
}
static void item2(Item *o)
{
    if (o->state == 0xFF) { physics(o); return; }
    int delay = 0;
    if (o->state) delay = --o->state != 0;
    if (!delay) {
        if (--o->hp == 0) {
            o->hp = 0x13;
            use(o);
            if (wpn_energy(o->k) < 0) { item2_stop(o); physics(o); return; }
        }
        if (o->vx != 0x200) { o->vx += 8; if (o->vx > 0x200) o->vx = 0x200; }
    }
    int x = px_of(o->x), y = px_of(o->y);
    if (solid(x - 15, y - 8) || solid(x + 15, y - 8)) {      /* check_vert_tile_collision: pushed down */
        y += 16 - ((y - 8) & 15);
        o->y = (int32_t)y << 8;
    }
    if (solid(x + (o->right ? 16 : -16), y) || solid(x - 16, y - 0x20) || solid(x + 16, y - 0x20)) {
        item2_stop(o); physics(o); return;
    }
    o->plat = 1;                                              /* top y-4, half-width $18 */
    if (o->anim == 4) o->anim = 0;
    physics(o);
}

/* ---- Item-3 (item3_climber_ai) -------------------------------------------------- */
static void item3_finish(Item *o)
{
    o->anim = 0x0A; o->tick = 0; o->vy = 0; o->plat = 0; o->gravity = 0; o->state = 0xFF;
}
/* the shared tail: item3_step / item3_dec_timer */
static void item3_step(Item *o, int reset_type)
{
    if (reset_type) { W(WTYPE, 0); if (o->anim == 4) o->anim = 0; }
    if (--o->hp == 0) {
        o->hp = 0x1F;
        use(o);
        if (wpn_energy(o->k) < 0) { item3_finish(o); return; }
    }
    physics(o);
}
static void item3(Item *o, int ridden)
{
    if (o->state == 0xFF) { physics(o); return; }
    int x = px_of(o->x), y = px_of(o->y);
    if (o->state == 0) {
        int falling = o->vy < 0;
        /* check_horiz_tile_collision ($0A ahead at y; snaps x to the wall) */
        int hx = x + (o->right ? 11 : -11), wall = solid(hx, y);
        if (wall) { x = o->right ? x - (hx & 15) : x + 16 - (hx & 15); o->x = (int32_t)x << 8 | (o->x & 0xFF); }
        /* check_vert_tile_collision (x +-10, y +8 falling / -8 rising; snaps y) */
        int vy = falling ? y + 8 : y - 8, hit = solid(x - 10, vy) || solid(x + 10, vy);
        if (hit) {
            y = falling ? y - (vy & 15) : y + 16 - (vy & 15);
            o->y = (int32_t)y << 8;
            o->vy = -0x40;                                    /* gravity objects: speed reset (FF.C0) */
        }
        if (wall) { o->vy = 0x62; o->vx = 0; o->gravity = 0; o->state = 1; }
        else if (falling && hit) o->vy = 0x376;               /* hop */
        item3_step(o, 1);
        return;
    }
    o->plat = 1;                                              /* top y-8, half-width $14 */
    int wall = solid(x + (o->right ? 12 : -12), y - 8);
    int block = o->vy < 0 ? solid(x, y + 8) : solid(x, y - 0x21);
    if ((o->state & 0x0F) >= 2) {                             /* item3_alt_state */
        if (ridden) { o->state = 2; o->vy = 0x62; }
        else {
            if (o->vy < 0 && block) { item3_finish(o); return; }
            o->vy = -0x62;                                    /* FF.9E */
        }
    } else if (ridden) o->state = 2;                          /* $81 -> $82 */
    if (block) { item3_finish(o); return; }                   /* item3_check_done */
    if (wall) { item3_step(o, 1); return; }
    o->vy = 0;
    if (o->anim == 9) o->anim = 5;
    int t = R(WTYPE) + 1;
    W(WTYPE, t);
    if (t >= 0x3E) { item3_finish(o); return; }
    item3_step(o, 0);
}

/* platform() of the three items */
static void platform(int s)
{
    Item o;
    load(&o, s);
    if (o.i < 0 || o.i > 2 || R(0x0699) != 0x27 + o.k) { wpn_plat_kill(s); return; }
    int px, py;
    wpn_player_pos(&px, &py);
    int top = px_of(o.y) - (o.i == 2 ? 8 : 4);
    int on = R(O_INBOX + s) == 0x20 && py < top;              /* stood on it in the last frame */
    W(O_INBOX + s, 0);
    switch (o.i) {
    case 0: item1(&o); break;
    case 1: item2(&o); break;
    default: item3(&o, on); break;
    }
    animate(&o);
    static const uint8_t k_end[3] = {12, 9, 14};             /* the poof's last anim + 1 */
    if (o.dead || o.anim >= k_end[o.i]) { wpn_plat_kill(s); return; }
    store(&o, on);
}

/* ---- firing ------------------------------------------------------------------------- */
static int spawn(int k, int dx, int vx, int vy, int state, int hp)
{
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int i = k - 20, s = wpn_plat_spawn(k, x + (right ? dx : -dx), y - k_dy[i], right);
    if (s < 0) return 0;
    W(O_VX + s, vx >> 8); W(O_VXSUB + s, vx); W(O_VY + s, vy >> 8); W(O_VYSUB + s, vy);
    W(O_PHASE + s, state); W(O_TIMER + s, hp); W(O_ANIM + s, 0);
    W(O_HITBOX + s, k_hitbox[i]);
    wpn_plat_frame(s, k, 0, 0);
    return 1;
}
static int can_fire(int k)
{
    return (wpn_buttons_new() & 0x40) && wpn_energy(k) >= 0 && wpn_can_shoot();
}
static int fire1(int k)
{
    if (!can_fire(k) || wpn_plat_count(k) >= 3 || !spawn(k, 32, 0, 0x41, 0, 0)) return 0;
    wpn_use(k, 2);
    return 1;
}
static int fire2(int k)
{
    if (!can_fire(k) || wpn_plat_count(k)) return 0;
    return spawn(k, 32, 0, 0, 0x3E, 0x13);
}
static int fire3(int k)
{
    if (!can_fire(k) || wpn_plat_count(k)) return 0;
    if (!spawn(k, 0, 0x127, 0x376, 0, 0x1F)) return 0;
    W(WTYPE, 0);
    return 1;
}
static void shot(Shot *o) { o->fate = 2; }
static const WpnDef k_def1 = {fire1, shot, 1, platform};
static const WpnDef k_def2 = {fire2, shot, 1, platform};
static const WpnDef k_def3 = {fire3, shot, 1, platform};
const WpnDef *mm6_wpn_item1(void) { return &k_def1; }
const WpnDef *mm6_wpn_item2(void) { return &k_def2; }
const WpnDef *mm6_wpn_item3(void) { return &k_def3; }
