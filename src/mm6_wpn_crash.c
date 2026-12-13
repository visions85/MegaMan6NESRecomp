/* MM2's Crash Bomber (fire_weapon_crash $DB7A, crash_bomber_ai $E016;
 * MM2_WEAPONS.md). New B press, one bomb at a time, needs 4 units and costs 4
 * (7 bombs from full). The bomb (kind 0, MM2 type $35) flies straight at 4.00
 * from x+16; each frame it probes (x +-6, y-8) and (x +-6, y+8) and sticks on
 * solid terrain (sound $2E, no damage, fuse 126). A target that would
 * deflect it (MM6 classes 2/6/8, class 3 from the front: MM2's shielded case)
 * makes it attach there with a 56-frame fuse. Hitting an enemy that survives
 * deletes it without exploding (MM6's 8FDF does that: shot byte piercing
 * rule), a kill lets it fly on. When the fuse runs out it goes blank and for
 * 57 frames sets off a burst every 8 frames (hp 56, 48 .. 0): 4 explosions
 * (kind 1, type $2F, 16x16, 12 frames) at MM2's scatter offsets, replacing
 * the previous burst like MM2's slots 6-3. */
#include "mm6_weapons_ai.h"
#include "mm6_proto.h"
#include "mm6_crossover.h"                                     /* [worker T] Crash Bomber walls */

enum { FLY = 0, STUCK = 1, BLAST = 2 };
enum { BOMB_SHOT = 0xE4, EXPL_SHOT = 0xE2 };
enum { O_TYPE = 0x03A0, O_FLAGS = 0x03B7, O_XPAGE = 0x046F, O_X = 0x0486, O_Y = 0x04CB,
       O_CLASS = 0x0583, O_HITBOX = 0x059A };

/* MM2 scatter_offset tables $E11F (y) / $E12F (x), group = hp >> 1 & $0C */
static const int8_t k_dy[16] = {-8, -16, 8, 0, -8, -8, 8, 0, -16, 0, 16, 16, -16, -8, 8, 8};
static const int8_t k_dx[16] = {-8, 8, 0, 16, -8, 16, -16, 8, 0, 0, -8, 16, -16, 16, -16, 8};

static int fire(int k)
{
    /* MM2: energy >= 4 units (MM6 value 3 = 4 units), slot 2 free = one bomb out */
    if (!(wpn_buttons_new() & 0x40) || wpn_energy(k) < 3 || !wpn_can_shoot() || wpn_count(k, -1) > 0) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_spawn(k, 0, x + (right ? 16 : -16), y, right, BOMB_SHOT, wpn_hitbox(16, 16), 1, 7);
    if (s < 0) return 0;
    wpn_set_speed(s, right ? 0x400 : -0x400, 0);
    wpn_use(k, 4);
    return 1;
}

/* would MM6's 8FDF deflect the bomb off an object in slots 8-$15 here? */
static int shielded(const Shot *s)
{
    int bx = wpx(s->x), by = wpx(s->y);
    int bw = mm6_controls_prg(0x3F, 0xF7DC + s->hitbox), bh = mm6_controls_prg(0x3F, 0xF845 + s->hitbox);
    for (int t = 8; t <= 0x15; ++t) {
        if (!R(O_TYPE + t)) continue;
        int c = R(O_CLASS + t) >> 4;
        int tx = R(O_XPAGE + t) << 8 | R(O_X + t), ty = R(O_Y + t);
        if (c == 3) {                                          /* shield in front only */
            int face_r = (R(O_FLAGS + t) & 0x40) != 0;
            if (face_r != (bx > tx)) continue;
        } else if (c != 2 && c != 6 && c != 8) continue;
        int h = R(O_HITBOX + t);
        if (h >= 0x69) continue;
        int w = mm6_controls_prg(0x3F, 0xF7DC + h) + bw + 1, v = mm6_controls_prg(0x3F, 0xF845 + h) + bh + 1;
        if (bx - tx < w && tx - bx < w && by - ty < v && ty - by < v) return 1;
    }
    return 0;
}

static void burst(Shot *s)
{
    for (int t = 1; t <= 7; ++t)                               /* MM2 overwrites slots 6-3 */
        if (t != s->slot && R(O_TYPE + t) && R(O_CLASS + t) == EXPL_SHOT && wpn_mine(t)) {   /* [B1b] its own side's */
            W(O_TYPE + t, 0); W(0x03FC + t, 0xFF);
        }
    int g = (s->timer >> 1) & 0x0C, bx = wpx(s->x), by = wpx(s->y);
    for (int i = 0; i < 4; ++i) {
        int y = by + k_dy[g + i];
        if (y < 0 || y > 0xEF) continue;
        /* [worker T] MM2 Crash Bomber walls ($57/$2D, Flash Man's stage): an explosion
         * (16x16) that overlaps a wall breaks it (mm6_crossover.c) */
        mm6_crossover_crash_blast(bx + k_dx[g + i] - 8, y - 8, bx + k_dx[g + i] + 8, y + 8);
        int e = wpn_spawn(s->k, 1, bx + k_dx[g + i], y, s->right, EXPL_SHOT, wpn_hitbox(16, 16), 1, 7);
        if (e < 0) break;
    }
}

static void bomb(Shot *s)
{
    switch (s->phase) {
    case FLY: {
        int px = wpx(s->x) + (s->right ? 6 : -6), py = wpx(s->y);
        if (wpn_solid(px, py - 8) || wpn_solid(px, py + 8)) {
            SOUND(0x2E);
            s->shot = 0; s->phase = STUCK; s->timer = 0x7E; s->aux = 0; s->anim = 1;
            return;
        }
        s->x += s->vx; s->y += s->vy;
        s->anim = 0;
        if (shielded(s)) {                                     /* MM2: attach, fuse $38 */
            s->shot = 0; s->phase = STUCK; s->timer = 0x38; s->aux = 0; s->anim = 1;
        }
        return;
    }
    case STUCK:
        s->shot = 0;
        s->aux++;                                              /* blink: anim 1 once, then 2/3 */
        s->anim = s->aux < 7 ? 1 : 2 + (s->aux - 7) / 7 % 2;
        if (--s->timer <= 0) { s->phase = BLAST; s->timer = 0x38; s->anim = 5; }
        return;
    default:
        s->shot = 0; s->anim = 5;
        if ((s->timer & 7) == 0) { SOUND(0x35); burst(s); }
        if (s->timer-- == 0) s->fate = 2;                      /* hp below 0: gone */
        return;
    }
}

static void explosion(Shot *s)
{
    if (s->timer >= 12) { s->fate = 2; return; }
    s->anim = s->timer++ / 3;                                  /* frames $39-$3C, 3 frames each */
}

static void shot(Shot *s)
{
    if (s->kind == 0) bomb(s); else explosion(s);
}

static const WpnDef k_def = {fire, shot, 0};
const WpnDef *mm6_wpn_crash(void) { return &k_def; }
