/* MM1's Hyper Bomb (weapon 46, MM1 id 3; MM1_WEAPONS.md 3.3: fire_hyper_bomb
 * 05:$A7A1, bomb_flight 05:$A465, shotcoll_bomb 05:$A2C7).
 * - New B press, no bomb out, 2 units left: cost 2, no throw sound. Record
 *   13: x +12, y -4, 1.80 forward and 3.00 up, gravity 00.40 a frame (terminal
 *   12 down).
 * - Terrain: landing (floor under it while falling) bounces it up at 3.03,
 *   2.02, 1.01, then 0 (3 bounces) and halves its x speed; a wall stops its x
 *   speed; a ceiling its rise. Lost off the screen. It cannot hit anything.
 * - Fuse: at $92 frames (146) it bursts (MM6's explosion sound) into 12
 *   flames (anim $5F) flying out at MM1's spread rows (F:$F88A-$F8BA: 2.00
 *   orthogonal, 1.60 diagonal, 0.C0 / 0.E0 slow). They hit until $A0 (14
 *   frames), each consumed by its first hit (MM1: flames do not pierce); shot
 *   byte $E3: MM1 enemies take MM1's Bomb table, others 3.
 * MM6 has 7 shot slots, MM1 used 12 for the flames: here the bomb's slot
 * carries the burst (Shot.phase 1) and the flames are positions computed from
 * the burst's age, drawn as extra sprites (draw) and hit-tested by the file.
 * State: Shot.timer = $61 (fuse), Shot.aux = bounces left; W_MISC 0-1 = the
 * flames still alive (bit i = row i). */
#include "mm6_weapons_ai.h"
#include "mm6_crossover.h"                                     /* MM2 Crash Bomber walls */

#define K 46
#define ALIVE W_MISC
enum { BOMB, BURST };
enum { BURST_AT = 0x92, CLEAN_AT = 0xA0 };

/* spread rows 0-11 (F:$F88A x, F:$F8A2 y with + = up, F:$F8BA bit 6 = right) */
static const int16_t k_vx[12] = {0, 0x200, 0, 0x200, 0x160, 0x160, 0x160, 0x160, 0, 0xC0, 0, 0xE0};
static const int16_t k_vy[12] = {0x200, 0, -0x200, 0, 0x160, -0x160, -0x160, 0x160, 0xC0, 0, -0xC0, 0};
static const uint8_t k_rt[12] = {0, 1, 0, 0, 1, 1, 0, 0, 0, 1, 0, 0};

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 1 || !wpn_can_shoot() || wpn_count(k, -1)) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 12 : -12), y - 4, right, 0, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x180 : -0x180, -0x300);
    W(0x060D + s, BOMB); W(0x0624 + s, 0); W(0x03E6 + s - 1, 3);    /* phase, fuse, bounces */
    wpn_use(k, 2);
    return 1;
}

/* flame i of a burst at (x, y) of age t (frames since the burst, from 1) */
static void flame_pos(int x, int y, int i, int t, int *fx, int *fy)
{
    *fx = x + (k_rt[i] ? 1 : -1) * (k_vx[i] * t >> 8);
    *fy = y - (k_vy[i] * t >> 8);
}

static void bomb(Shot *o)
{
    o->anim = 0; o->nohit = 1; o->shot = 0;
    int x = wpx(o->x), y = wpx(o->y);
    o->vy += 0x40;
    if (o->vy > 0xC00) o->vy = 0xC00;
    int nx = wpx(o->x + o->vx);
    if (wpn_solid(nx + (o->vx > 0 ? 8 : -8), y)) o->vx = 0;     /* side wall: x stops */
    o->x += o->vx;
    x = wpx(o->x);
    int ny = wpx(o->y + o->vy);
    if (o->vy > 0 && wpn_solid(x, ny + 8)) {                      /* landing: bounce */
        o->y = (int32_t)(((ny + 8) & ~15) - 8) << 8;
        int n = o->aux;
        o->vy = -0x101 * n;
        if (n) o->aux = n - 1;
        o->vx /= 2;
    } else if (o->vy < 0 && wpn_solid(x, ny - 8)) {
        o->vy = 0;
    } else o->y += o->vy;
    if (wpn1_off(o)) { o->fate = 2; return; }
    if (++o->timer >= BURST_AT) {                                  /* bomb_burst */
        o->phase = BURST; o->hidden = 1; o->vx = o->vy = 0;
        W(ALIVE, 0xFF); W(ALIVE + 1, 0x0F);
        SOUND(0x36);
        mm6_crossover_crash_blast(x - 12, y - 12, x + 12, y + 12);   /* MM2 Crash Bomber walls: any explosion */
    }
}

static void burst(Shot *o)
{
    o->nohit = 1; o->shot = 0; o->hidden = 1;
    int t = ++o->timer - BURST_AT;
    if (o->timer >= CLEAN_AT) { o->fate = 2; return; }
    int alive = R(ALIVE) | R(ALIVE + 1) << 8, x = wpx(o->x), y = wpx(o->y);
    for (int i = 0; i < 12; ++i) {
        if (!(alive >> i & 1)) continue;
        int fx, fy;
        flame_pos(x, y, i, t, &fx, &fy);
        int sx = fx - wpn_cam_x();
        if (sx < 0 || sx > 255 || fy < 0 || fy >= 0xF0) { alive &= ~(1 << i); continue; }
        mm6_crossover_crash_blast(fx - 4, fy - 4, fx + 4, fy + 4);
        int h = wpn_target_box(fx, fy, 8, 8, 0x15, 0);
        if (h >= 0) { wpn_hit(h, 0xE3); alive &= ~(1 << i); }   /* not piercing: consumed */
    }
    W(ALIVE, alive); W(ALIVE + 1, alive >> 8);
}

static void shot(Shot *o)
{
    if (o->kind != 0) { o->fate = 2; return; }
    if (o->phase == BOMB) bomb(o); else burst(o);
}

static void draw(void)
{
    int s = wpn_find(K, 0, BURST);
    if (s < 0) return;
    int t = R(0x0624 + s) - BURST_AT, alive = R(ALIVE) | R(ALIVE + 1) << 8;
    int x = R(0x046F + s) << 8 | R(0x0486 + s), y = R(0x04CB + s), n = wpn_frames(K, 1);
    for (int i = 0; i < 12; ++i) {
        if (!(alive >> i & 1)) continue;
        int fx, fy;
        flame_pos(x, y, i, t, &fx, &fy);
        wpn_draw_frame(K, 1, (1 + t) % n, fx, fy, 0);           /* anim $5F from frame 1 ($10) */
    }
}

static const WpnDef k_def = {fire, shot, 1, 0, draw};
const WpnDef *mm6_wpn1_bomb(void) { return &k_def; }
