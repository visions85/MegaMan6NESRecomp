/* [W5a] MM5's death handler $AD (0A:$A053, file 0x14063), shared by Big Pets ($4F) and Circring Q9 ($7C):
 * MM5_ENDGAME_BOSSES.md 3.3. MM5 turns the boss's slot into type $AD on the kill (1C:$87C3[type]); here the
 * boss object keeps its kind and runs these phases (W5A_AD_*), then the base's victory tail.
 *   kill    1C:$84BF: music $F0, slots 8-$17 but itself deleted; pal-anim slots and the CHR-anim off; sub 0
 *           (the eye gone); BG palettes 1-3 (+ masters) = $0F: the BG body vanishes; a type $30 spawner
 *           (1C:$90BA) at the boss; $0468 = $80 -> the strobe (this same frame).
 *   STROBE  every frame: ($0468 & 7) == 0 -> backdrop $0610 = 0A:$A2B1[($0468 >> 3) & 1]; $0468 - 1; at 0:
 *           $0468 = $80 -> WAIT.
 *   WAIT    0A:$A2A4 counts $0468 down (128 frames) -> STAND.
 *   STAND   player state 0 -> 0A:$A276 (sound $F1, player shots cleared), player state $18 (victory) -> here the
 *           base's tail (b5w_victory: the fanfare, the pose, the teleport out, mm6_wily5_boss_down).
 * The spawner ($30, 1C:$90BA): $0468 = 0 first -> an explosion now; then every 16 frames: type $2F sub $42 at
 * spawner + (F:$EB62[$19 + n], F:$EBBC[$19 + n]) (fixed $EAF5), MM5 sound $2C; after 5 it deletes itself.
 * MM5 leaves its IRQ mode on through all of it (the body is black): the boss files keep their layer while
 * w5a_ad_run returns 1.
 * RAM: the boss's phase / timer ($0468) only (vx / vy / aux stay the boss file's); the spawner child: timer =
 * $0468, aux = count; an explosion: timer = its clock. */
#include "mm6_boss5w_w5a.h"
#include "mm6_crossover5.h"
#include "mm6_music.h"
#include "cyc_ring.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int w5a_tracing(void) { const char *e = getenv("MM6_W5A_TRACE"); return e && *e == '1'; }
int w5a_qa_kill(void)
{
    const char *e = getenv("MM6_W5A_KILL");
    return e && (unsigned)atoi(e) == (unsigned)cyc_ring_frame;
}
#define TRACE(...) do { if (w5a_tracing() || b5w_tracing()) fprintf(stderr, __VA_ARGS__); } while (0)

int mm6x5_bg_set(int k, const uint8_t c[16], int r1);             /* mm6_crossover5.c */

void w5a_backdrop(int k, uint8_t c)
{
    if ((R(0x0360) & 0x3F) == c) return;
    uint8_t p[16];
    for (int i = 0; i < 16; ++i) p[i] = R(0x0360 + i) & 0x3F;
    p[0] = c;
    mm6x5_bg_set(k, p, -1);
}
/* 1C:$8420's colours: a 20-byte table (BG 1-3, SP2, SP3, each c0-c3) - level (< 0 -> $0F); white = fixed $E208 */
void w5a_fade(int k, unsigned bank, unsigned table, int level, int white)
{
    uint8_t t[9], c[9], s6[6];
    for (unsigned r = 0; r < 3; ++r) for (unsigned i = 0; i < 3; ++i) t[3 * r + i] = b5w_rd(bank, table + 4u * r + 1u + i);
    b5w_bg_fade(t, level, c);
    if (white) memset(c, 0x30, sizeof c);
    b5w_bg_rows(k, c);
    for (unsigned r = 0; r < 2; ++r) for (unsigned i = 0; i < 3; ++i) {
        int v = b5w_rd(bank, table + 12u + 4u * r + 1u + i) - level;
        s6[3 * r + i] = (uint8_t)(v < 0 ? 0x0F : v);
    }
    b5w_spr_rows(s6, 0);
}
int w5a_freeze_ready(const Obj *o)
{
    int x, y; en_player_pos(&x, &y); (void)y;
    int page = px(o->x) & ~0xFF;
    return b5w_player_free() && (x & ~0xFF) == page && CAM_X == page && b5w_player_standing();
}
int w5a_anim_d(const Obj *o, int sub)
{
    int n = en_anim_frames(o, sub), l = en_anim_len(o, sub);
    return n > 0 && l >= n ? l / n : 1;
}
int w5a_anim_last(const Obj *o, int sub) { int n = en_anim_frames(o, sub); return n > 0 ? n - 1 : 0; }

static void strobe(Obj *o)
{
    if (!(o->timer & 7)) w5a_backdrop(o->stage, b5w_rd(0x0A, 0xA2B1u + (unsigned)((o->timer >> 3) & 1)));
    if (!--o->timer) { o->phase = W5A_AD_WAIT; o->timer = 0x80; TRACE("[w5a] frame %u $AD: strobe done\n", (unsigned)cyc_ring_frame); }
}
void w5a_ad_start(Obj *o)
{
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)                 /* 1C:$84BF */
        if (s != o->slot && R(O_TYPE + s)) { W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); }
    SOUND(0xF2);                                                  /* music $F0 (stop) */
    mm6x5_bg_chr(o->stage, -1, -1, 0);                            /* $05D0 = 0 */
    uint8_t black[9];
    memset(black, 0x0F, sizeof black);                            /* (LDA #$0F) */
    b5w_bg_rows(o->stage, black);                               /* (stops the rows' palette animation too) */
    W(0x0640, 0);
    W(O_HP + 8, 0xFF);                                            /* the bar: empty */
    W(O_INBOX + o->slot, 0);
    o->hp = -1; o->cls = 0; o->hidden = 1; o->flash = 0;
    b5w_lock_input(0);
    int s = en_spawn(o->stage, o->kd->type, px(o->x), px(o->y), 0);   /* type $30 */
    if (s >= 0) { W(O_PHASE + s, W5A_R_SPAWN); W(O_TIMER + s, 0); W(O_AUX + s, 0); }
    o->phase = W5A_AD_STROBE; o->timer = 0x80;
    TRACE("[w5a] frame %u $AD: blackout, explosions, strobe\n", (unsigned)cyc_ring_frame);
    strobe(o);
}
int w5a_ad_run(Obj *o)
{
    if (o->phase >= B5W_PH_DEATH) {                               /* the base's tail */
        int out = o->phase >= B5W_PH_DEATH + 3;
        b5w_dying(o);
        return out ? 2 : 1;
    }
    if (o->phase < W5A_AD_STROBE || o->phase > W5A_AD_STAND) return 0;
    o->hidden = 1; o->cls = 0; o->flash = 0;
    W(O_INBOX + o->slot, 0);
    switch (o->phase) {
    case W5A_AD_STROBE: strobe(o); break;
    case W5A_AD_WAIT:                                             /* 0A:$A2A4 */
        if (o->timer && --o->timer) break;
        o->phase = W5A_AD_STAND;
        /* fall through: the type test and the state wait this same frame */
    case W5A_AD_STAND:
        if (!b5w_player_standing()) break;                        /* (MM5: player state 0) */
        mm6_music_mm5_sfx(0xF1);                                  /* 0A:$A276 */
        TRACE("[w5a] frame %u $AD: victory\n", (unsigned)cyc_ring_frame);
        b5w_victory(o);
        break;
    }
    return 1;
}
int w5a_ad_child(Obj *o)
{
    if (o->phase == W5A_R_SPAWN) {                                /* 1C:$90BA */
        o->hidden = 1; o->cls = 0; W(O_INBOX + o->slot, 0);
        if (o->timer && --o->timer) return 1;
        o->timer = 0x10;
        int i = 0x19 + o->aux;
        int dx = (int8_t)b5w_rd(0x1F, 0xEB62u + (unsigned)i), dy = (int8_t)b5w_rd(0x1F, 0xEBBCu + (unsigned)i);
        int s = en_spawn(o->stage, o->kd->type, px(o->x) + dx, px(o->y) + dy, 0);
        if (s >= 0) { W(O_PHASE + s, W5A_R_EXPL); W(O_TIMER + s, 0); }
        mm6_music_mm5_sfx(0x2C);
        if (++o->aux >= 5) o->fate = 2;
        return 1;
    }
    if (o->phase == W5A_R_EXPL) {                                 /* type $2F: sub $42 once */
        o->cls = 0; o->hidden = 0; W(O_INBOX + o->slot, 0);
        if (o->timer >= en_anim_len(o, 0x42)) { o->fate = 2; return 1; }
        en_anim(o, 0x42, o->timer++, 0);
        return 1;
    }
    return 0;
}
