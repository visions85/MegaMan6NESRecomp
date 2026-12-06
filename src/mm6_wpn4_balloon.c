/* MM4's Balloon Adaptor (weapon 32; mm4_weapons.json "Balloon Adaptor",
 * special AI 3A:8BFB). A B press puts a balloon (sub $3E, cost 2, at most 3)
 * 24 px in front of Mega Man at his height:
 * - It rises 00.33 px per frame for 200 frames, flickering in the last 40,
 *   and pops (MM6's small explosion, sound $36) at the end of its life or on
 *   a ceiling.
 * - It is a one-way platform (the framework's platform object in an enemy
 *   slot, mm6_weapons_ai.h): landing on it makes it sag (sub $3F) 00.80 px
 *   per frame down for 8 frames, then it rises again with Mega Man on it. It
 *   shows sub $3F while ridden.
 * - It never hits anything; it goes off screen, when another weapon is
 *   selected or when the menu opens (MM4 clears slots 1-4).
 * The object's y is MM4's minus 13 (the frames are drawn 13 px lower,
 * gen_weapon_data.py), hitbox $4A. State: timer $0624 = life, $05DF = sag
 * frames left, $05F6 = ridden last frame. */
#include "mm6_weapons_ai.h"

enum { O_FLAGS = 0x03B7, O_XPAGE = 0x046F, O_X = 0x0486, O_YPAGE = 0x04B4, O_Y = 0x04CB, O_YSUB = 0x04E2,
       O_INBOX = 0x056C, O_HITBOX = 0x059A, O_SAG = 0x05DF, O_RIDDEN = 0x05F6, O_TIMER = 0x0624 };
enum { K_BALLOON = 0, K_SAG = 1 };
#define LIFE 200
#define DY 13
#define HITBOX 0x4A

static int fire(int k)
{
    if (!(wpn_buttons_new() & 0x40) || !wpn4_can_pay(k, 2) || !wpn_can_shoot() || wpn_plat_count(k) >= 3) return 0;
    int x, y, right = wpn_player_right();
    wpn_player_pos(&x, &y);
    int s = wpn_plat_spawn(k, x + (right ? 24 : -24), y - DY, right);
    if (s < 0) return 0;
    W(O_TIMER + s, LIFE); W(O_SAG + s, 0); W(O_RIDDEN + s, 0); W(O_HITBOX + s, HITBOX);
    wpn_plat_frame(s, k, K_BALLOON, -1);
    wpn_use(k, 2);
    return 1;
}

static void pop(int s, int x, int y)
{
    wpn_plat_kill(s);
    wpn_explosion_at(32, x, y + DY);
    SOUND(0x36);
}

static void platform(int s)
{
    int x = R(O_XPAGE + s) << 8 | R(O_X + s);
    int32_t y = (int32_t)((int8_t)R(O_YPAGE + s) * 65536 + (R(O_Y + s) << 8 | R(O_YSUB + s)));
    if (wpn_sel_k() != 32 || !wpn_on_screen_x(x, 16)) { wpn_plat_kill(s); return; }
    int px, py;
    wpn_player_pos(&px, &py);
    int top = (int)(y >> 8) - 4;
    int on = R(O_INBOX + s) == 0x20 && py < top;              /* stood on it in the last frame */
    W(O_INBOX + s, 0);
    int life = R(O_TIMER + s) - 1;
    if (life <= 0 || ((int)(y >> 8) < 8)) { pop(s, x, (int)(y >> 8)); return; }
    W(O_TIMER + s, life);
    int sag = R(O_SAG + s);
    if (on && !R(O_RIDDEN + s)) sag = 8;
    W(O_RIDDEN + s, on);
    int vy = sag ? 0x80 : -0x33;
    if (sag) W(O_SAG + s, sag - 1);
    if (vy < 0 && wpn_solid(x, (int)(y >> 8) - 8)) { pop(s, x, (int)(y >> 8)); return; }
    int32_t ny = y + vy;
    W(O_YPAGE + s, (uint8_t)(ny >> 16)); W(O_Y + s, (uint8_t)(ny >> 8)); W(O_YSUB + s, (uint8_t)ny);
    W(O_HITBOX + s, HITBOX);
    if (on && (ny >> 8) != (y >> 8)) wpn_plat_carry(s);
    wpn_plat_solid(s, 1);
    wpn_plat_frame(s, 32, on ? K_SAG : K_BALLOON, -1);
    if (life < 40 && (life & 1)) W(O_FLAGS + s, R(O_FLAGS + s) | 1);
}

static void shot(Shot *o) { o->fate = 2; }
static const WpnDef k_def = {fire, shot, 0, platform, 0};
const WpnDef *mm6_wpn4_balloon(void) { return &k_def; }
