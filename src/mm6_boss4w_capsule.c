/* [W4b] Mega Man 4's Wily Capsule (Wily 4 = crossover 62, MM4 stage $0F, capsule room = MM4 screen 6) and the
 * in-stage final scene after it, on the MM4 fortress base (mm6_boss4w.h). Research:
 * tools/crossover/mm4/MM4_ENDGAME_BOSSES.md 3.5, MM4_ENDGAME_STAGES.md 5.7. MM4 code: bank $35 $B4EB ($C4),
 * $B529 (teleport), $B5EF (hold), $B615 ($C5 core shot), $B0F4 ($4D path orbs), $B697-$B88F ($CB: the defeat
 * and the final scene), $AE7C (16-way burst, doubled on stage $0F). Tables (spots $B890, formations $B8A0 /
 * $B8AA / $B8BA, orb records $B8C2, times $B912 / $B914, variants $B916, beams $B91A / $B91F, the scene
 * palette $B924, orb paths $B188 / $B213, burst velocities) are read from the player's MM4 ROM at run time.
 *
 * The list's $C4 [MM4 slot $17] goes to slot 8 (MM6's bar) and is the capsule, then ($CB) Wily of the final
 * scene. Children are $C4-kind objects with a role in O_PHASE: the $C5 core shot, the four $4D orbs, the $2E
 * fireballs, the five $60 teleport beams.
 * Fight: bar fill (music $45), then: a random spot ($E4 = $E4 + $E5 + C), a formation ($E5 = $E4 + $E6),
 * the $C5 at the formation centre and 4 orbs flying their scripted paths into it; once nothing but the capsule
 * and the shot is left the shot aims at the player (4.0 px/f), the backdrop flashes white for one frame, the
 * capsule shows (sub $16, $30 at 16 frames left) and can be hit while shown (60 / 90 frames), then hides
 * (60 / 150 frames) and teleports again.
 * Defeat ($CB): 16-way burst (doubled speed), Wily (sub $19) climbs off the top at 4 px/f; once the room is
 * empty and the player stands: MM4 player state $12 (here the pad walks him to x $3C), the bar off; at x $3C
 * screen 7 is shown in place (mm6_layer4.c's layer, the whole screen) with the scene palette $B924 faded in
 * (4 steps of 16 frames, mm6_crossover4.c's [W4b] palette calls), palette program $AD on row 0; Wily falls in
 * at ($C0, 0) with 5 teleport beams, lands -> sub $1A + jingle $46 for 512 frames, 60 frames, kneels ($1B)
 * until anim phase $0C, gone 60 frames, the escape craft (sub $1E at ($80, $27)) with the siren (sound $36
 * every 8 frames, backdrop red / black every 16) for 150 frames; then MM4's state $13 = MM6's teleport out
 * ($F0 = 1: mm6_wily4.c runs the ending scene).
 * QA: MM6_CAPSULE_KILL=N: the capsule dies the first frame it is shown from frame N on (the buster tinks).
 * Deviations: the $C5 / capsule entry carries of MM4's LFSR are approximated (C = 1 while a child of the boss
 * lives); the player's walk in the scene is MM6's walk (MM6's speed), snapped to x $3C.
 *
 * State: Obj fields, and en_stage_ram() bytes 0-12 on Wily 4 while the capsule lives (SR_*; nothing else on
 * Wily 4 uses the stage RAM). The scene's palette is mm6_crossover4.c's runtime palette. */
#include "mm6_boss4w.h"
#include "mm6_boss2w.h"
#include "mm6_layer4.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include "mod_function_hooks.h"
#include <stdio.h>
#include <stdlib.h>

#define W4 (MM6X_MM4X_FIRST + 7)
enum { T_C4 = 0xC4, T_C5 = 0xC5, T_4D = 0x4D, T_CB = 0xCB, T_60 = 0x60, T_2E = 0x2E };
enum { ID_FIRE = 0xE9 };                                          /* $2E sub $19, renamed next to $CB's sub $19 */
enum { C_GATE, C_FILL, C_TELE, C_HOLD, C_DEAD, C_WAIT, C_WALK, C_FALL, C_BEG, C_HOLD60, C_KNEEL, C_GONE, C_SIREN, C_OUT };
enum { R_SHOT = 0x80, R_ORB = 0x90, R_FIRE = 0xA0, R_BEAM = 0xB0 };
enum { SR_FL, SR_ST, SR_TICK, SR_VIS, SR_HID, SR_PAGE, SR_Y, SR_YSCR, SR_LVL, SR_HP, SR_SUB, SR_ACLK, SR_SHOWN };
enum { FL_SCENE = 1, FL_INIT = 0x80 };

#define TRACE(...) do { if (b4w_tracing() || en_trace()) fprintf(stderr, __VA_ARGS__); } while (0)

void mm6x4_bg_col0(int k, uint8_t c);                             /* mm6_crossover4.c [W4b] */
void mm6x4_bg_palette(int k, const uint8_t pal16[16]);
void mm6x4_bg_prog(int k, int row, uint8_t prog);

static uint8_t r35(unsigned a) { return b4w_rd(0x35, a); }
static uint8_t *sr(void) { return en_stage_ram(); }
static void sfx(uint8_t id) { mm6_music_mm4_scene(id); }
static int live(void) { return (sr()[SR_FL] & FL_INIT) != 0; }
static int page_x(void) { return sr()[SR_PAGE] * 256; }
static int idle(void) { return R(O_BANK) == 0x38 && R(O_CONT_HI) == 0x80 && R(O_CONT_LO) == 0x55; }   /* 38:8055 */
static int player_x(void) { int x, y; en_player_pos(&x, &y); return x; }
static void pad(uint8_t held, uint8_t pressed)                   /* as mm6_boss3w_machine.c */
{
    W(0x40, held); W(0x42, pressed); W(0x41, 0); W(0x43, 0);
    W(0x99, held & 0x0F); W(0x9A, pressed & 0x80); W(0x9E, 0);
}
static void beam_out(void)                                        /* MM6's teleport on slot 0 (as mm6_boss4w.c) */
{
    int air = R(0x05C8) != 0 || R(0x05B1) != 0 || R(0x94) > 2;
    W(0x060D, 0); W(0x0624, 0);
    W(0x05DF, 0); W(0x05F6, 0); W(0x05B1, 0); W(0x05C8, 0);
    W(O_CONT_HI, 0x92); W(O_CONT_LO, air ? 0x08 : 0x3A);
}
static int others(int self, int also)                             /* any object in the enemy slots but these */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (s != self && s != also && R(O_TYPE + s)) return 1;
    return 0;
}
static int child(int k, int role, int x, int y)
{
    int s = en_spawn(k, T_C4, page_x() + (x & 0xFF), y < 0 ? 0 : y > 0xEF ? 0xEF : y, 0);
    if (s < 0) return -1;
    W(O_PHASE + s, role); W(O_TIMER + s, 0); W(O_AUX + s, 0); W(O_HP + s, 0);
    W(O_VXSUB + s, 0); W(O_VX + s, 0); W(O_VYSUB + s, 0); W(O_VY + s, 0);
    return s;
}
static int anim_phase(Obj *o, int sub, int t)
{
    int n = en_anim_frames(o, sub), len = en_anim_len(o, sub);
    if (n <= 0 || len <= 0) return 0;
    int d = len / n; if (d < 1) d = 1;
    return (t / d) % n;
}

/* ---- children ------------------------------------------------------------------------------ */
static void ai_shot(Obj *o)                                       /* $C5: aux bit 0 = fired, hp = the wait */
{
    W(O_INBOX + o->slot, 0);
    uint8_t *m = sr();
    if (!(o->aux & 1)) {                                          /* $B615: wait for an empty room */
        o->hidden = 1; o->cls = 0;
        if (!live() || others(o->slot, 8)) return;
        int vx, vy; b4w_aim(px(o->x), px(o->y), 0x400, &vx, &vy);
        o->vx = vx; o->vy = vy; o->aux |= 1; o->hp = 21; o->timer = 0;
        mm6x4_bg_col0(o->stage, 0x20);                            /* $0610 = $20: one frame */
        m[SR_SUB] = 0x16; m[SR_ACLK] = 0; m[SR_SHOWN] = 1;        /* the capsule's firing pose, shown */
        TRACE("[capsule] frame %u core shot fires, capsule shown at %d,%d\n", (unsigned)cyc_ring_frame, px(en_get_x(8)) & 255, px(en_get_y(8)));
        o->hidden = 0;
    } else {
        if (o->aux & 2) mm6x4_bg_col0(o->stage, 0x0F);            /* $B665: flash off */
        o->aux |= 2;
        if (o->hp) {
            if (o->hp == 0x10 && live()) { m[SR_SUB] = 0x30; m[SR_ACLK] = 0; }
            --o->hp;
        }
        if (!o->hp) {
            o->x += o->vx; o->y += o->vy;
            int sx = px(o->x) - CAM_X;
            if (o->y < 0 || o->y >= 0xF0 << 8 || sx < -8 || sx > 263) { o->fate = 2; return; }
        }
    }
    o->cls = (uint8_t)(0x60 | (b4w_contact(T_C5) & 0x0F));
    o->hitbox = (uint8_t)en_hitbox(2 * (b4w_rd(0x3F, 0xF9F4u + 0x0D) - 8), 2 * (b4w_rd(0x3F, 0xF9B4u + 0x0D) - 12));
    en_anim(o, 0x18, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
}
/* $4D ($B0F4): (dy, dx) per frame from $B188 / $B213 (variant bit 0), negated (bit 1), $80 = gone. The MM4
 * position (y screen * 240 + y, x) is kept in vy / vx (px): MM6's object stays inside the screen. */
static void ai_orb(Obj *o)
{
    W(O_INBOX + o->slot, 0);
    o->cls = 0;
    unsigned tab = (o->aux & 1) ? 0xB213u : 0xB188u, i = (unsigned)o->timer * 2u;
    int dy = (int8_t)r35(tab + i), dx = (int8_t)r35(tab + i + 1);
    if (r35(tab + i) == 0x80 || i > 400) { o->fate = 2; return; }
    if (o->aux >= 2) { dy = -dy; dx = -dx; }
    o->vy += dy; o->vx += dx;
    o->timer++;
    int y = o->vy, x = o->vx;
    o->x = (int32_t)(page_x() + (x < 0 ? 0 : x > 255 ? 255 : x)) << 8;
    o->y = (int32_t)(y < 0 ? 0 : y > 0xEF ? 0xEF : y) << 8;
    o->hidden = y < 0 || y > 0xEF || x < 0 || x > 255;
    en_anim(o, 0x17, o->timer, 1);
}
static void ai_fire(Obj *o)
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->timer) {
        o->x += o->vx; o->y += o->vy;
        int sx = px(o->x) - CAM_X;
        if (o->y < 0 || o->y >= 0xF0 << 8 || sx < 0 || sx > 255) { o->fate = 2; return; }
    }
    en_anim(o, ID_FIRE, o->timer, 1);
    o->timer = o->timer < 255 ? o->timer + 1 : 1;
}
static void ai_beam(Obj *o)                                       /* $60 sub $1D: its anim, then gone */
{
    o->cls = 0; W(O_INBOX + o->slot, 0);
    if (o->timer >= en_anim_len(o, 0x1D)) { o->fate = 2; return; }
    en_anim(o, 0x1D, o->timer, 0);
    o->timer++;
}
/* L_AE7C on stage $0F: 16 fireballs at double speed, music stop + sound $25 */
static void burst(Obj *o)
{
    SOUND(0xF2);
    sfx(0x25);
    for (int i = 15; i >= 0; --i) {
        int s = child(o->stage, R_FIRE, px(o->x) - page_x(), px(o->y));
        if (s < 0) break;
        int vx = (int16_t)(r35(0xAFA4u + (unsigned)i) << 8 | r35(0xAF94u + (unsigned)i));
        int vy = (int16_t)(r35(0xAFC4u + (unsigned)i) << 8 | r35(0xAFB4u + (unsigned)i));
        en_set_speed(s, vx * 2, vy * 2);
    }
}

/* ---- the capsule ------------------------------------------------------------------------------ */
static int entry_carry(const Obj *o)                              /* a bank-$35 child ran before it (approx.) */
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) if (s != o->slot && R(O_TYPE + s) && en_slot_kind(s) == T_C4) return 1;
    return 0;
}
static void teleport(Obj *o)                                      /* $B529 */
{
    uint8_t *m = sr();
    int k = o->stage;
    unsigned a = en_rng4(0) + en_rng4(1) + (unsigned)entry_carry(o);
    W(EN_RNG4_E4, a & 0xFF);
    unsigned spot = r35(0xB8AAu + (a & 0x0F)) * 2u;
    o->y = (int32_t)r35(0xB890u + spot) << 8;
    o->x = (int32_t)(page_x() + r35(0xB891u + spot)) << 8;
    unsigned b = (en_rng4(0) + en_rng4(2)) & 0xFF;               /* (carry cleared by the ASL) */
    W(EN_RNG4_E5, b);
    unsigned f = r35(0xB8BAu + (b & 7)) * 2u;
    int s = child(k, R_SHOT, r35(0xB8A1u + f), r35(0xB8A0u + f));
    if (s < 0) return;
    for (int n = 3, rec = (int)f * 8; n >= 0; --n, rec += 4) {
        int c = child(k, R_ORB, 0, 0);
        if (c < 0) break;
        int y = (int8_t)r35(0xB8C2u + (unsigned)rec) * 240 + r35(0xB8C3u + (unsigned)rec);
        int x = (int8_t)r35(0xB8C4u + (unsigned)rec) * 256 + r35(0xB8C5u + (unsigned)rec);
        W(O_VY + c, (uint8_t)((unsigned)y >> 8)); W(O_VYSUB + c, (uint8_t)y);
        W(O_VX + c, (uint8_t)((unsigned)x >> 8)); W(O_VXSUB + c, (uint8_t)x);
        W(O_AUX + c, r35(0xB916u + (unsigned)n));
    }
    m[SR_VIS] = r35(0xB912u + (en_rng4(0) & 1));
    m[SR_HID] = r35(0xB914u + (en_rng4(1) & 1));
    m[SR_SHOWN] = 0;
    m[SR_ST] = C_HOLD;
}
static int32_t yw(void) { uint8_t *m = sr(); return (int32_t)(int8_t)m[SR_YSCR] * 240 + m[SR_Y]; }
static void set_yw(int v) { uint8_t *m = sr(); int s = v < 0 ? -((-v + 239) / 240) : v / 240; m[SR_YSCR] = (uint8_t)s; m[SR_Y] = (uint8_t)(v - s * 240); }

static void scene_layer(int k)                                    /* screen 7 in place, the whole screen */
{
    Mm6x4Layer l = {0};
    l.top = 1; l.y = 0; l.topx = 1; l.top_x = 0; l.screen = 7;
    Mm6x4Split s = {238, 1, 238, 0, 0};
    l.split[0] = s; l.nsplit = 1;
    mm6x4_layer(k, &l);
}

static void capsule(Obj *o)
{
    uint8_t *m = sr();
    int k = o->stage;
    if (o->slot != 8 || !(m[SR_FL] & FL_INIT)) {                  /* its first frame: the boss slot */
        o->slot = b4w_to_slot8(o->slot);
        for (int i = 0; i < EN_STAGE_RAM; ++i) m[i] = 0;
        m[SR_FL] = FL_INIT; m[SR_PAGE] = (uint8_t)(px(o->x) >> 8); m[SR_ST] = C_GATE; m[SR_SUB] = 0x16;
        o->hp = 0x1B; o->timer = 0; o->phase = 1;
        TRACE("[capsule] frame %u spawned (page %d)\n", (unsigned)cyc_ring_frame, m[SR_PAGE]);
    }
    int st = m[SR_ST];
    if (st == C_HOLD && m[SR_SHOWN]) {
        const char *qa = getenv("MM6_CAPSULE_KILL");               /* QA: killed when shown from frame N on */
        int r = b4w_hits(o, T_C4, B4W_CAPSULE, 1);
        if (qa && cyc_ring_frame >= strtoul(qa, NULL, 10)) r = B4W_KILLED;
        if (r == B4W_KILLED) {                                    /* $C4 -> $CB */
            W(0x0640, 0);
            burst(o);
            m[SR_ST] = st = C_DEAD; m[SR_SUB] = 0x19; m[SR_ACLK] = 0;
            set_yw(px(o->y));
            TRACE("[capsule] frame %u down: $CB\n", (unsigned)cyc_ring_frame);
        }
    } else W(O_INBOX + o->slot, 0);
    int x = px(o->x) - page_x();
    switch (st) {
    case C_GATE:
        if (!b2w_locked(m[SR_PAGE]) || !en_player_placed() || !idle()) break;
        b4w_boss_music(k);
        b4w_start_bar(o);
        m[SR_TICK] = 0; m[SR_ST] = C_FILL;
        TRACE("[capsule] frame %u gate: bar\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case C_FILL:
        b4w_lock_input(1);
        if (!b4w_fill_bar(o, m[SR_TICK])) break;
        b4w_lock_input(0);
        m[SR_ST] = C_TELE;
        break;
    case C_TELE:
        teleport(o);
        break;
    case C_HOLD:                                                  /* $B5EF */
        if (m[SR_VIS]) {
            if (!m[SR_SHOWN]) break;
            if (--m[SR_VIS]) break;
            m[SR_SHOWN] = 0;
        }
        if (--m[SR_HID] == 0) m[SR_ST] = C_TELE;
        break;
    case C_DEAD:                                                  /* $B6BD: climbs 4 px/f off the top */
        set_yw((int)yw() - 4);
        o->y = (int32_t)(yw() < 0 ? 0 : yw()) << 8;
        if (yw() >= 0) break;
        m[SR_ST] = C_WAIT;
        /* fall through */
    case C_WAIT:                                                  /* $B6D7: the room empty, the player standing */
        if (others(o->slot, -1) || !idle()) break;
        W(0x0642, 0);                                             /* $0130-$0132 off (the boss bar) */
        m[SR_ST] = C_WALK; m[SR_TICK] = 0; m[SR_LVL] = 0x30;
        TRACE("[capsule] frame %u final scene: player state $12\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case C_WALK: {                                                /* $B721: to x $3C, then the fade */
        b4w_lock_input(0);
        int pxp = player_x() - page_x();
        if (pxp != 0x3C) {
            if (abs(pxp - 0x3C) <= 2) { W(O_X, 0x3C); W(O_XSUB, 0); pad(0, 0); }
            else pad(pxp < 0x3C ? 0x01 : 0x02, 0);
            break;
        }
        pad(0, 0);
        if (m[SR_TICK] & 0x0F) break;
        uint8_t p16[16];
        for (int i = 0; i < 16; ++i) { int v = r35(0xB924u + (unsigned)i) - m[SR_LVL]; p16[i] = v < 0 ? 0x0F : (uint8_t)v; }
        mm6x4_bg_palette(k, p16);
        m[SR_FL] |= FL_SCENE;                                     /* screen 7 shown from here on */
        if (m[SR_LVL] >= 0x10) { m[SR_LVL] -= 0x10; break; }
        /* $B756: Wily at ($C0, 0), palette program $AD, 5 beams */
        o->x = (int32_t)(page_x() + 0xC0) << 8; set_yw(0); o->vy = 0; o->aux = 0;
        mm6x4_bg_prog(k, 0, 0xAD);
        for (int n = 4; n >= 0; --n) {
            int c = child(k, R_BEAM, r35(0xB91Fu + (unsigned)n), r35(0xB91Au + (unsigned)n));
            if (c < 0) break;
        }
        m[SR_ST] = C_FALL; m[SR_SUB] = 0x19;
        TRACE("[capsule] frame %u Wily appears\n", (unsigned)cyc_ring_frame);
        break;
    }
    case C_FALL: {                                                /* $B7AF: MM4 gravity onto the floor (probe 0) */
        pad(0, 0);
        int32_t y = yw() * 256 + o->aux + o->vy;                 /* aux: y sub */
        o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700;
        int ny = (int)(y >> 8);
        o->aux = (int)(y & 0xFF);
        unsigned pp = b4w_rd(0x3F, 0xD69Eu) | b4w_rd(0x3F, 0xD6DEu) << 8;   /* vertical probe 0: its foot offset */
        int foot = (int8_t)b4w_rd(0x3F, pp + 1u), c = en4_coll(k, page_x() + x, ny + foot);
        if (c >= 0 && (c & 1)) {
            ny -= (ny + foot) & 15; o->vy = 0; o->aux = 0;
            m[SR_ST] = C_BEG; m[SR_SUB] = 0x1A; m[SR_ACLK] = 0; m[SR_HP] = 0;
            sfx(0x46);
            TRACE("[capsule] frame %u Wily begs\n", (unsigned)cyc_ring_frame);
        }
        set_yw(ny);
        break;
    }
    case C_BEG:                                                   /* $B7D5: 256 beats every other frame */
        pad(0, 0);
        if (m[SR_TICK] & 1) break;
        if (--m[SR_HP]) break;
        m[SR_ST] = C_HOLD60; m[SR_HP] = 0x3C; m[SR_ACLK] = 0;
        break;
    case C_HOLD60:                                                /* $B7F8: the anim held 60 frames */
        pad(0, 0);
        m[SR_ACLK] = 0;
        if (--m[SR_HP]) break;
        m[SR_ST] = C_KNEEL; m[SR_SUB] = 0x1B;
        break;
    case C_KNEEL:                                                 /* $B811: to anim phase $0C */
        pad(0, 0);
        if (anim_phase(o, 0x1B, m[SR_ACLK]) != 0x0C) break;
        m[SR_ST] = C_GONE; m[SR_SUB] = 0; m[SR_HP] = 0x3C;
        break;
    case C_GONE:                                                  /* $B82D */
        pad(0, 0);
        if (--m[SR_HP]) break;
        m[SR_SUB] = 0x1E; o->x = (int32_t)(page_x() + 0x80) << 8; set_yw(0x27); m[SR_HP] = 0x96;
        m[SR_ST] = C_SIREN;
        TRACE("[capsule] frame %u escape craft\n", (unsigned)cyc_ring_frame);
        /* fall through */
    case C_SIREN:                                                 /* $B858 */
        pad(0, 0);
        if (!(m[SR_HP] & 7)) sfx(0x36);
        mm6x4_bg_col0(k, (m[SR_HP] & 0x10) ? 0x16 : 0x0F);
        if (--m[SR_HP]) break;
        m[SR_ST] = C_OUT; m[SR_SUB] = 0;
        beam_out();                                               /* MM4 state $13: the ending */
        TRACE("[capsule] frame %u teleport out: the ending\n", (unsigned)cyc_ring_frame);
        break;
    default:
        break;
    }
    st = m[SR_ST];
    m[SR_TICK]++;
    m[SR_ACLK]++;
    if ((m[SR_FL] & FL_SCENE) && st < C_OUT) scene_layer(k);
    /* the object */
    if (st >= C_DEAD) {
        int y = (int)yw();
        o->y = (int32_t)(y < 0 ? 0 : y > 0xEF ? 0xEF : y) << 8;
        o->hidden = y < 0 || !m[SR_SUB] || st == C_WAIT || st == C_WALK || st == C_OUT;
        o->cls = 0;
    } else {
        o->hidden = !(st == C_HOLD && m[SR_SHOWN]);
        o->cls = o->hidden ? 0 : (uint8_t)(0x10 | (b4w_contact(T_C4) & 0x0F));
        o->hitbox = (uint8_t)en_hitbox(2 * (b4w_rd(0x3F, 0xF9F4u + 0x32) - 8), 2 * (b4w_rd(0x3F, 0xF9B4u + 0x32) - 12));
    }
    if (!o->hidden) en_anim(o, m[SR_SUB], m[SR_ACLK], m[SR_SUB] != 0x1B);
}

/* ---- lookups ------------------------------------------------------------------------------ */
static void ai(Obj *o)
{
    if (o->stage != W4) { o->fate = 2; return; }
    int role = o->phase & 0xF0;
    if (o->slot != 8 && role == R_SHOT) { ai_shot(o); return; }
    if (o->slot != 8 && role == R_ORB) { ai_orb(o); return; }
    if (o->slot != 8 && role == R_FIRE) { ai_fire(o); return; }
    if (o->slot != 8 && role == R_BEAM) { ai_beam(o); return; }
    capsule(o);
}
AiFn b4w_capsule_ai(uint8_t type) { return type == T_C4 ? ai : NULL; }
int b4w_capsule_anims(int type, uint8_t *types, uint8_t *subs, int cap)
{
    static const uint8_t k_c4[][2] = { {T_C4, 0x16}, {T_C4, 0x30}, {T_C5, 0x18}, {T_4D, 0x17}, {T_CB, 0x19}, {T_CB, 0x1A},
                                       {T_CB, 0x1B}, {T_CB, 0x1E}, {T_60, 0x1D}, {T_2E, 0x19} };
    int n = 0;
    if (type == T_C4) for (unsigned i = 0; i < sizeof k_c4 / 2 && n < cap; ++i) { types[n] = k_c4[i][0]; subs[n++] = k_c4[i][1]; }
    return n;
}
/* mm6_enemies4x.c [W4b]: $2E's sub $19 (the fireballs) beside $CB's sub $19 (Wily) in the capsule's kind */
int e4x_anim_id(int kind, int type, int sub) __attribute__((weak));   /* [E4] mm6_enemies4x_ai.c */
int mm6_boss4x_anim_id(int kind, int type, int sub) { return kind == T_C4 && type == T_2E && sub == 0x19 ? ID_FIRE : e4x_anim_id ? e4x_anim_id(kind, type, sub) : sub; }

/* ---- the boss bar's palette row (hook mm6.boss4w.bar, MM6 3E:$CF66: JSR $CFCA, the boss bar, attr in $04) ----
 * MM6 draws the boss bar with sprite row 3, whose tiles use colour 1 for the gaps and the empty part. The
 * MM4 rooms' row 3 comes from MM4's section record: Wily Machine 4's room has colour 1 = $20, the capsule's
 * $16 (its own sprites use it), so the bar showed a solid white / red block. MM4 draws its boss bar with row 2
 * (colour 1 $0F in both rooms): these two bosses' bars do the same. Stateless. */
int mm6_boss4w_bar_row(void)                  /* also read by mm6_hud.c (HD HUD boss bar colours) */
{
    int k = mm6_crossover_current(), kind = en_slot_kind(8);
    if (!((k == W4 && kind == T_C4) || (k == W4 - 1 && kind == 0xBB))) return 3;
    return R(0x037D) != 0x0F && R(0x0379) == 0x0F ? 2 : 3;
}
static int on_bar(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    if (mm6_boss4w_bar_row() == 2) W(0x04, 2);
    return 0;
}
void b4w_bar_register(void)
{
    if (!nes_mod_register_function_entry_plugin("mm6.boss4w.bar", 0xCF66, on_bar) ||
        !nes_mod_set_function_hook_enabled("mm6.boss4w.bar", 1))
        fprintf(stderr, "[boss4w] hook mm6.boss4w.bar not registered\n");
}
