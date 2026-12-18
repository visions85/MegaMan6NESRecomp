/* MM1-MM5 music in their stages (mm6_music.h).
 *
 * MM6's sound requests all go through 3E:C8B2 (A = id, queued for the NMI's
 * driver call at 3E:C8C1, which maps banks $34/$35 and does JSR $8003 with a
 * queued id, then JSR $8000). MM2's driver (its bank $0C) has the same two
 * entries. While an MM2 stage is chosen, the hook at C8B2 turns MM6's stage,
 * boss, victory, weapon-get, boss-intro and game-over music into MM6's silent
 * track $1A and starts the MM2 track instead.
 *
 * The MM2 driver runs once per frame (frame_end) in an isolated call: its RAM
 * ($E0-$F5, $0500-$057F, which MM6 uses for other things) is swapped in from
 * a shadow copy, C8C1 is called with its two bank operands read as aliases of
 * MM2's sound bank, and the driver's APU writes are captured. They play on an
 * audio-only 2A03 voice (cyc_apu_voice.h) mixed into the output; MM6's own
 * APU then only plays MM6's sound effects, and the voice leaves a channel to
 * an MM6 effect while that effect holds it ($CF), as MM2's driver does for
 * its own effects. Driver shadow and voice are presentation state
 * (presentation savestate); the game's request stream is unchanged gameplay.
 *
 * MM3's driver (its banks $16 code / $17 data, the same $8000 tick / $8003
 * play entries) works the same way. Its RAM is $C0-$D8 and $0700-$077F; its
 * byte reader maps MM3 bank $18 into $A000 for data at $C000+ and back to $17
 * with immediate bank numbers, which are read as aliases during the call.
 *
 * MM4's driver (tools/crossover/mm4/MM4_MUSIC.md) is the same family as MM3's:
 * code bank $1E, data bank $1F, extra data bank $1D (read through the same
 * $A000 swap, immediates at bank offsets $52 #$1D / $5F #$1F), RAM $C0-$D8
 * and $0700-$077F, stop $F0. Its fade is $F6 with the rate in Y ($14, as
 * MM4's dispatcher at $FF90 sets it): call_driver passes Y = $14 for MM4.
 * Aliases $78 ($1E), $79 ($1F), $7A ($1D) map MM4's PRG as the crossover
 * loader copied it (MM6X_MM4_FIRST + b).
 *
 * MM5's driver (tools/crossover/mm5/MM5_MUSIC.md) is MM4 Rev 1's byte for
 * byte: code bank $18, data $19, extra $1A (immediates at bank offsets $52
 * #$1A / $5F #$19), same RAM. MM5 only ever stops with $F0, so its fade is
 * $F0 too. Aliases $7C ($18), $7D ($19), $7E ($1A), fixed for the whole run
 * like the other drivers' (MM6X_MM5_FIRST + b).
 *
 * MM1's driver (tools/crossover/mm1/MM1_MUSIC.md) is the MM2 driver's
 * ancestor: MM1 16 KB bank 4 (8 KB banks MM6X_MM1_FIRST + 8 / + 9, aliases
 * $E6 / $E7), the same RAM ($E0-$F5, $0500-$057F) and stop codes ($FE effects,
 * $FF music). Its entries are $9003 submit / $9000 tick, but C8C1's JSR $8003
 * / JSR $8000 are compiled (their operands cannot be overridden), so while it
 * runs the first 6 bytes of its bank (MM1 bank 4 $8000-$8005: Elec Man's
 * metatiles, which the driver never reads) read JMP $9000 / JMP $9003 (the
 * foreign code runs on the interpreter, which reads opcodes through the
 * overrides). Its tick skips the music streams while game RAM $41
 * bit 0 is set (MM1's pause flag; MM6 uses $41 for other things): call_driver
 * pokes $41 = 0 inside the isolated call (restored at its end). MM1 never
 * queues the $FD fade, so MM6's fade stops it ($FF). */
#include "mm6_music.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"   /* [S5] mm6_crossover_mm5 */
#include "mm6_wily5h.h"       /* [G3] mm6_wily5h_refight */
#include "cyc_apu_voice.h"
#include "cyc_mod.h"
#include "cyc_ring.h"
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define R(a) cyc_mod_peek((uint16_t)(a))
#define RATE 48000u
#define FRAME_CYCLES 29781u
#define OP_LO 0x7C8C7u                                /* PRG offsets of C8C1's #$34 / #$35 */
#define OP_HI 0x7C8D1u
#define MAX_WRITES 256

enum { SHADOW_N = 0x19 + 0x80 };
/* by MM2 stage (current_stage, stage_music_table 0E:345): 8-13 = Wily 1-6; Wily 6 reads the
 * table's $FF terminator (stop: it starts in silence, TRACK_SILENT) */
#define TRACK_SILENT 0x100
static const uint16_t k_mm2_stage_track[14] = {0x03, 0x04, 0x01, 0x07, 0x06, 0x00, 0x05, 0x02,
                                               0x08, 0x08, 0x09, 0x09, 0x09, TRACK_SILENT};
/* MM4 $C85B: stage 0-7 (bright toad drill pharaoh ring dust dive skull) -> track */
static const uint8_t k_mm4_stage_track[8] = {0x00, 0x01, 0x03, 0x04, 0x02, 0x07, 0x05, 0x06};
/* MM5 F:$D4D2: stage 0-7 (gravity wave stone gyro star charge napalm crystal) -> track */
static const uint8_t k_mm5_stage_track[8] = {0x00, 0x02, 0x01, 0x05, 0x03, 0x06, 0x07, 0x04};
/* MM1 05:$9394: stage 0-5 (cut ice bomb fire elec guts) -> track */
static const uint8_t k_mm1_stage_track[6] = {0x05, 0x0F, 0x08, 0x07, 0x09, 0x0A};
#define GAMES 5                 /* drivers: 0 MM2, 1 MM3, 2 MM4, 3 MM5, 4 MM1 */
#define MM1_DRV 4

/* One foreign driver: aliases for its banks, its RAM, its stop command, and
 * immediate bank operands inside its own code that must read as aliases. */
typedef struct {
    uint8_t alias;              /* code bank alias; data bank = alias + 1 */
    uint32_t phys;              /* physical bank of the code bank; data = phys + 1 */
    uint8_t extra_alias;        /* a third bank (alias + 2) or 0 */
    uint32_t extra_phys;
    uint16_t zp_first, zp_n, ram_first, ram_n;
    uint8_t stop, fade;
    uint32_t op_off[2];         /* PRG offsets of immediate bank numbers in the driver */
    uint8_t op_val[2], op_alias[2];
    uint8_t y;                  /* Y on every driver call (MM4: the $F6 fade rate) */
} Driver;
#define MM3_BANK(b) (MM6X_MM3_FIRST + (b))
#define MM4_BANK(b) (MM6X_MM4_FIRST + (b))
#define MM5_BANK(b) (MM6X_MM5_FIRST + (b))
static const Driver k_drv[GAMES] = {
    {0x72, MM6X_MM2_FIRST + 2u * 0x0Cu, 0, 0, 0xE0, 0x16, 0x0500, 0x80, 0xFF, 0xFD, {0, 0}, {0, 0}, {0, 0}, 0},
    {0x74, MM3_BANK(0x16), 0x76, MM3_BANK(0x18), 0xC0, 0x19, 0x0700, 0x80, 0xF0, 0xF1,
     {MM3_BANK(0x16) * 0x2000u + 0x52u, MM3_BANK(0x16) * 0x2000u + 0x5Fu}, {0x18, 0x17}, {0x76, 0x75}, 0},
    {0x78, MM4_BANK(0x1E), 0x7A, MM4_BANK(0x1D), 0xC0, 0x19, 0x0700, 0x80, 0xF0, 0xF6,
     {MM4_BANK(0x1E) * 0x2000u + 0x52u, MM4_BANK(0x1E) * 0x2000u + 0x5Fu}, {0x1D, 0x1F}, {0x7A, 0x79}, 0x14},
    {0x7C, MM5_BANK(0x18), 0x7E, MM5_BANK(0x1A), 0xC0, 0x19, 0x0700, 0x80, 0xF0, 0xF0,
     {MM5_BANK(0x18) * 0x2000u + 0x52u, MM5_BANK(0x18) * 0x2000u + 0x5Fu}, {0x1A, 0x19}, {0x7E, 0x7D}, 0},
    /* MM1: entries through s_tramp (below) */
    {0xE6, MM6X_MM1_FIRST + 8u, 0, 0, 0xE0, 0x16, 0x0500, 0x80, 0xFF, 0xFF, {0, 0}, {0, 0}, {0, 0}, 0},
};
static const char *const k_drv_name[GAMES] = {"MM2", "MM3", "MM4", "MM5", "MM1"};

/* presentation state */
static struct {
    uint8_t shadow[SHADOW_N];   /* MM2 driver RAM */
    uint8_t track;              /* MM2 track playing ($FF none) */
    uint8_t queue[4], nq;       /* MM2 commands for the next tick */
    uint8_t paused;
    uint8_t game;               /* driver of the shadow: 0 MM2, 1 MM3, 2 MM4, 3 MM5, 4 MM1 */
} S;
/* MM1's entry trampoline: JMP $9000 / JMP $9003 over its bank's $8000-$8005 (compare =
 * the MM1 PRG's own bytes, read at enable; host policy like the aliases) */
static const uint8_t k_tramp[6] = {0x4C, 0x00, 0x90, 0x4C, 0x03, 0x90};
static uint8_t s_tramp_cmp[6];
#define TRAMP_OFF (MM6X_MM1_FIRST + 8u) * 0x2000u
static CycApuVoice *s_voice;
static int s_on, s_ready[GAMES];
static CycApuWrite s_writes[MAX_WRITES];
static size_t s_nw;
static uint32_t s_base;

static void reset_state(void)
{
    memset(&S, 0, sizeof S);
    S.track = 0xFF;
}
static uint8_t sample_read(void *ctx, uint16_t addr) { (void)ctx; (void)addr; return 0; }
static int ensure_voice(void)
{
    if (!s_voice) s_voice = cyc_apu_voice_new(RATE, sample_read, NULL);
    return s_voice != NULL;
}

/* ---- requests (3E:C8B2, A = id) -------------------------------------------- */
static void queue(uint8_t cmd) { if (S.nq < sizeof S.queue) S.queue[S.nq++] = cmd; }
/* [S3] k: the crossover stage. Stage music: MM3's frame_loop_stage_music_table (fixed $CD0C, read from the
 * ROM) by MM3 stage number (the Doc stages reuse their Robot Master's, Wily 1-6 $09-$0B); Break Man's arena
 * $0C (wily_gate_init 18:2402, its fight); Robot Master and Doc Robot fights $0C (checked by ear-profile against MM3 gameplay), the castle's bosses $0D. */
static int mm3_track_for(uint8_t id, int k)
{
    const uint8_t *m3 = mm6_crossover_mm3();
    int s = mm6x_mm3_stage(k);
    if (id <= 0x07) return mm6x_is_break3(k) ? 0x0C : m3 && s >= 0 && s < 0x12 ? m3[0x3CD0C + s] : 0x01 + (k - 8);
    switch (id) {
    case 0x0C: return mm6x_is_wily3(k) ? 0x0D : 0x0C;    /* boss fight: $0C Robot Masters, Docs, Break Man (init_boss_wait); $0D castle bosses (bank $12) */
    case 0x10: return 0x33;     /* boss intro: the tune of MM3's boss scroll + name reveal (stage_transition_entry 03:$A000) */
    case 0x13: return 0x38;     /* boss defeated: stage clear */
    case 0x14: return 0x0F;     /* game over: continue screen */
    case 0x16: return 0x35;     /* weapon get: MM3's "Get A Weapon" (labelled MUSIC_BOSS_INTRO in the disassembly; checked by audio) */
    default: return -1;
    }
}
static int mm2_track_for(uint8_t id, int stage)
{
    if (id <= 0x07) return k_mm2_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x0B;     /* boss fight */
    case 0x10: return 0x0A;     /* boss intro: MM2's stage intro */
    case 0x13: return 0x15;     /* boss defeated: stage clear */
    case 0x14: return 0x0F;     /* game over */
    case 0x16: return 0x17;     /* weapon get */
    default: return -1;
    }
}
static int mm4_track_for(uint8_t id, int stage)
{
    const uint8_t *m4 = mm6_crossover_mm4();         /* [S4] the endgame (stage 8-15): MM4's $3E:$C85B[stage] */
    if (id <= 0x07 && stage >= 8) return m4 && stage < 16 ? m4[0x3Eu * 0x2000u + (0xC85Bu - 0xC000u) + (unsigned)stage] : -1;
    if (id <= 0x07) return k_mm4_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x11;     /* boss fight (MM4 queues it from $FD9C) */
    case 0x10: return 0x0F;     /* boss intro: MM4's stage-select intro jingle */
    case 0x13: return 0x0C;     /* boss defeated: victory fanfare */
    case 0x14: return 0x0E;     /* game over */
    case 0x16: return 0x14;     /* weapon get */
    default: return -1;
    }
}
static int mm5_track_for(uint8_t id, int stage)
{
    const uint8_t *m5 = mm6_crossover_mm5();         /* [S5] the castle (stage 8-15): MM5's F:$D4D2[stage] */
    if (id <= 0x07 && stage >= 8) return m5 && stage < 16 ? m5[0x1Eu * 0x2000u + (0xD4D2u - 0xC000u) + (unsigned)stage] : -1;
    if (id <= 0x07) return k_mm5_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x0A;     /* boss fight */
    case 0x10: return 0x0E;     /* boss intro: MM5's boss show */
    case 0x13: return 0x11;     /* boss defeated */
    case 0x14: return 0x12;     /* game over */
    case 0x16: return 0x14;     /* weapon get */
    default: return -1;
    }
}
static int mm1_track_for(uint8_t id, int stage)
{
    if (id <= 0x07 && stage >= 6) {                  /* [S1] Wily 1-4: MM1's stage music table 05:$9394[stage] */
        const uint8_t *p = mm6_crossover_mm1();
        return p && stage < 10 ? p[5u * 0x4000u + 0x1394u + (unsigned)stage] : -1;
    }
    if (stage < 0 || stage >= 6) return -1;
    if (id <= 0x07) return k_mm1_stage_track[stage];
    switch (id) {
    case 0x0C: return 0x0D;     /* boss fight: the Robot Master battle (05:$932F) */
    case 0x10: return 0x02;     /* boss intro: MM1's stage-select START tune (06:$B77A) */
    case 0x13: return 0x04;     /* boss defeated: victory (F:$C071) */
    case 0x14: return 0x03;     /* game over (F:$FAAD) */
    case 0x16: return 0x00;     /* weapon get: MM1 has none; its short tally jingle ($00) */
    default: return -1;
    }
}
/* [SEL] Stage select: each page plays its game's own stage-select theme (MM1 05:$B6DA $01, MM2 $0C,
 * MM3 $10, MM4 39:$8879[2] $10, MM5 17:$812C $0D); MM6's page and the rematch page keep MM6's ($0F).
 * mm6_select's F100 hook names the page the screen opens on; MM6's $0F request that follows plays that
 * page's track. A page flip switches between them: to a foreign theme, MM6's driver gets its silent
 * track $1A; back to MM6, its $0F is pushed into MM6's sound queue ($B0,$D9 as 3E:C8B2 does). */
static const uint8_t k_sel_track[6] = {0, 0x01, 0x0C, 0x10, 0x10, 0x0D};
static int s_sel_open;          /* page named at F100, for the next $0F (0 none) */
static int sel_driver(int page) { return page == 1 ? MM1_DRV : page >= 2 && page <= 5 ? page - 2 : -1; }
static int sel_ready(int page) { int g = sel_driver(page); return g >= 0 && s_ready[g]; }
static void start_track(int game, uint8_t t)
{
    if (game != S.game) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = (uint8_t)game; }
    queue(k_drv[game].stop);
    queue(t);
    S.track = t;
    S.paused = 0;
}
static void mm6_push(uint8_t id)
{
    uint8_t i = (uint8_t)(R(0xD9) & 0x0F);
    cyc_mod_poke((uint16_t)(0xB0 + i), id);
    cyc_mod_poke(0xD9, (uint8_t)((i + 1) & 0x0F));
}
void mm6_music_select_open(int page) { s_sel_open = s_on ? page : 0; }
void mm6_music_select_page(int old_page, int page)
{
    if (!s_on || cyc_mod_isolated()) return;
    int was = sel_ready(old_page), now = sel_ready(page);
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u select page %d -> %d\n", (unsigned)cyc_ring_frame, old_page, page);
    if (now) {
        if (!was) mm6_push(0x1A);                     /* MM6's select theme off */
        start_track(sel_driver(page), k_sel_track[page]);
    } else if (was) {
        if (S.track != 0xFF) queue(k_drv[S.game].stop);
        S.track = 0xFF;
        S.paused = 0;
        mm6_push(0x0F);                               /* MM6's select theme again */
    }
}
/* [CONT] The screen after a boss or a game over (SAVE / RETRY STAGE, 3F:F2B4) requests MM6's password
 * theme $15. Each time it shows, one of the six games' songs for that screen is picked at random: MM1's
 * continue screen (its game over tune $03, F:$FAAD), MM2's password $10, MM3's $0E, MM4's $0D, MM5's $13
 * or MM6's own $15. Presentation only: the pick hashes the frame number (deterministic per run, no game
 * RAM). QA: MM6_CONT_MUSIC=1..6 forces that game. */
static const int8_t k_cont_drv[6] = {MM1_DRV, 0, 1, 2, 3, -1};
static const uint8_t k_cont_track[6] = {0x03, 0x10, 0x0E, 0x0D, 0x13, 0x15};
static int cont_pick(void)
{
    const char *e = getenv("MM6_CONT_MUSIC");
    if (e && *e >= '1' && *e <= '6') return *e - '1';
    uint32_t h = (uint32_t)cyc_ring_frame * 0x9E3779B1u;
    h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13;
    return (int)(h % 6u);
}
static int on_request(uint16_t addr)
{
    (void)addr;
    if (!s_on) return 0;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint8_t id = r.a;
    int k = mm6_crossover_current();
    if (getenv("MM6_MUSIC_DEBUG") && (id < 0x23 || id >= 0xF0)) fprintf(stderr, "[music] frame %u request %02X stage %d\n", (unsigned)cyc_ring_frame, id, k);
    const Driver *d = &k_drv[S.game];
    if (id >= 0x23 && id < 0xF0) return 0;            /* MM6 sound effect */
    if (id == 0x0F && s_sel_open) {                   /* [SEL] the select opens on another game's page */
        int page = s_sel_open;
        s_sel_open = 0;
        if (sel_ready(page)) {
            start_track(sel_driver(page), k_sel_track[page]);
            if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u select page %d track %02X\n", (unsigned)cyc_ring_frame, page, k_sel_track[page]);
            r.a = 0x1A;
            cyc_mod_set_regs(&r);
            return 0;
        }
    }
    if (id == 0x15) {                                 /* [CONT] the SAVE / RETRY STAGE screen */
        int pick = cont_pick(), g = k_cont_drv[pick];
        if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u continue screen: game %d track %02X\n", (unsigned)cyc_ring_frame, pick + 1, k_cont_track[pick]);
        if (g >= 0 && s_ready[g]) {
            start_track(g, k_cont_track[pick]);
            r.a = 0x1A;
            cyc_mod_set_regs(&r);
        } else {                                      /* MM6's own: ours stops */
            if (S.track != 0xFF) queue(d->stop);
            S.track = 0xFF;
            S.paused = 0;
        }
        return 0;
    }
    if (id >= 0xF0) {                                 /* MM6 driver commands */
        if (id == 0xF0 || id == 0xF2) { if (S.track != 0xFF) queue(d->stop); S.track = 0xFF; S.paused = 0; }
        else if (id == 0xF3) S.paused = 1;
        else if (id == 0xF4) S.paused = 0;
        else if (id == 0xF6 && S.track != 0xFF) queue(d->fade);
        return 0;
    }
    int g = k >= 0 && k < MM6X_STAGES ? mm6x_game_of(k) : 0;   /* the Wily stages are MM2's */
    int game = g == 2 ? 0 : g == 3 ? 1 : g == 4 ? 2 : g == 5 ? 3 : g == 1 ? MM1_DRV : -1;
    int t = game < 0 || !s_ready[game] ? -1 : game == 0 ? mm2_track_for(id, mm6x_mm2_stage(k)) : game == 1 ? mm3_track_for(id, k) :
            game == 2 ? mm4_track_for(id, mm6x_mm4_stage(k)) : game == 3 ? mm5_track_for(id, mm6x_mm5_stage(k)) : mm1_track_for(id, mm6x_mm1_stage(k));   /* [S1] 0-9 */
    /* [G3] an MM5 Wily 3 refight (the Robot Master's stage loaded for it) plays Wily 3's track, not the Robot
     * Master's: MM5's pad transit stops the driver ($F1), then the arena's load requests F:$D4D2[$26 = $0E] = $09
     * (measured in the MM5 port: Star Man's pad, $09 on arrival, $0A 46 frames later) */
    if (id <= 0x07 && game == 3 && t >= 0 && mm6_wily5h_refight() >= 0) t = mm5_track_for(id, mm6x_mm5_stage(MM6X_WILY5X_FIRST + 2));
    if (getenv("MM6_MUSIC_DEBUG") && t >= 0) fprintf(stderr, "[music] frame %u %s track %02X\n", (unsigned)cyc_ring_frame, k_drv_name[game], t);
    if (t == TRACK_SILENT) {                          /* (Wily 6) ours stops, MM6 plays its silent track */
        if (S.track != 0xFF) queue(d->stop);
        S.track = 0xFF;
        S.paused = 0;
        r.a = 0x1A;
        cyc_mod_set_regs(&r);
        return 0;
    }
    if (t < 0) {                                      /* MM6 music: ours stops */
        if (S.track != 0xFF) queue(d->stop);
        S.track = 0xFF;
        return 0;
    }
    if (game != S.game) {                             /* other driver: drop the old one's state */
        memset(S.shadow, 0, sizeof S.shadow);
        S.nq = 0;
        S.game = (uint8_t)game;
        d = &k_drv[game];
    }
    queue(d->stop);
    queue((uint8_t)t);
    S.track = (uint8_t)t;
    S.paused = 0;
    r.a = 0x1A;                                       /* MM6 plays its silent track */
    cyc_mod_set_regs(&r);
    return 0;
}

/* An MM3 stage's own music request (MM3 submit_sound_ID_D9 from an entity):
 * Proto Man's whistle ($11) and the stage track after it. Skipped while that
 * track already plays, as MM3 does ($D9). */
void mm6_music_mm3(uint8_t track)
{
    int k = mm6_crossover_current();
    if (!s_on || !s_ready[1] || cyc_mod_isolated() || mm6x_game_of(k) != 3 || k < 8 || S.track == track) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM3 track %02X\n", (unsigned)cyc_ring_frame, track);
    if (S.game != 1) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 1; }
    queue(k_drv[1].stop);
    queue(track);
    S.track = track;
    S.paused = 0;
}

/* [G3] An MM5 track for an MM5 stage started at once on MM5's driver (as mm6_music_mm3): the castle bosses'
 * $0A. MM6's own request byte $DC holds one id a frame, and the player's landing sound in the same frame
 * replaced the boss-fight request (Dark Man 4 fought in silence). Skipped while that track already plays. */
void mm6_music_mm5_track(uint8_t track)
{
    int k = mm6_crossover_current();
    if (!s_on || !s_ready[3] || cyc_mod_isolated() || mm6x_mm5_stage(k) < 0 || S.track == track) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM5 track %02X (direct)\n", (unsigned)cyc_ring_frame, track);
    if (S.game != 3) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 3; }
    queue(k_drv[3].stop);
    queue(track);
    S.track = track;
    S.paused = 0;
}

/* [final] An MM4 track for an MM4 stage started at once on MM4's driver, as mm6_music_mm5_track: the MM4 castle
 * bosses' $11. The one-byte $DC request was lost the same way (Cockroach Twin fought to the stage track). */
void mm6_music_mm4_track(uint8_t track)
{
    int k = mm6_crossover_current();
    if (!s_on || !s_ready[2] || cyc_mod_isolated() || mm6x_game_of(k) != 4 || S.track == track) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM4 track %02X (direct)\n", (unsigned)cyc_ring_frame, track);
    if (S.game != 2) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 2; }
    queue(k_drv[2].stop);
    queue(track);
    S.track = track;
    S.paused = 0;
}

/* An MM5 stage's own sound effect (or driver command, e.g. $F1 stop effects) on MM5's driver, as
 * MM5's queue_sound F:$EC5D: the driver plays it on the same voice as the MM5 track, taking
 * channels from the music by its own priorities ($CE / $CF), as in MM5. */
void mm6_music_mm5_sfx(uint8_t id)
{
    int k = mm6_crossover_current();
    if (!s_on || !s_ready[3] || cyc_mod_isolated() || mm6x_mm5_stage(k) < 0 || S.game != 3) return;   /* [S5] castle too */
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM5 sfx %02X\n", (unsigned)cyc_ring_frame, id);
    queue(id);
}

/* An MM1 stage's own sound effect ($11-$32, MM1_MUSIC.md) or driver command ($FE stop effects),
 * as MM1's queue_sound F:$C477: MM1's driver plays it on the voice of the MM1 track, taking
 * channels from the music by its own priorities ($E0 high nibble, $E1 mask), as in MM1. */
void mm6_music_mm1_sfx(uint8_t id)
{
    int k = mm6_crossover_current();
    if (!s_on || !s_ready[MM1_DRV] || cyc_mod_isolated() || !mm6x_is_mm1(k) || S.game != MM1_DRV) return;   /* [S1] Wily too */
    if (id >= 0x33 && id < 0xFD) return;              /* MM1's NMI drops these */
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM1 sfx %02X\n", (unsigned)cyc_ring_frame, id);
    queue(id);
}

/* An MM2 scene's own request (mm6_scene2.c, MM2's sound_queue_push): a track ($00-$1A) restarts
 * the MM2 voice with it; a sound effect or driver command ($FD fade) goes to the driver as is. */
void mm6_music_mm2(uint8_t id)
{
    if (!s_on || !s_ready[0] || cyc_mod_isolated()) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM2 scene %02X\n", (unsigned)cyc_ring_frame, id);
    if (S.game != 0) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 0; }
    if (id <= 0x1A) {
        queue(k_drv[0].stop);
        S.track = id;
        S.paused = 0;
    }
    queue(id);
}

/* An MM3 scene's own request (mm6_scene3.c / mm6_ending3.c: MM3's play_sounds pops its queue into
 * the driver's play entry): every id goes to the driver as is (a track starts itself, $F0 silences).
 * The driver keeps ticking for the scene's effects ($FE: no MM3 stage track, ticks still run). */
void mm6_music_mm3_scene(uint8_t id)
{
    if (!s_on || !s_ready[1] || cyc_mod_isolated()) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM3 scene %02X\n", (unsigned)cyc_ring_frame, id);
    if (S.game != 1) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 1; }
    S.track = 0xFE;
    S.paused = 0;
    queue(id);
}

/* [C4] An MM4 scene's own request (mm6_scene4.c / mm6_ending4.c: MM4's scheduler pops its queue into
 * the driver's play entry): every id goes to the driver as is (a track starts itself, $F0 silences). */
void mm6_music_mm4_scene(uint8_t id)
{
    if (!s_on || !s_ready[2] || cyc_mod_isolated()) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM4 scene %02X\n", (unsigned)cyc_ring_frame, id);
    if (S.game != 2) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 2; }
    S.track = 0xFE;
    S.paused = 0;
    queue(id);
}

/* [C5] an MM5 track / sound / command from an MM5 scene (mm6_scene5.c / mm6_ending5.c: MM5's queue
 * as its NMI drains it), on the MM5 driver as mm6_music_mm4_scene does for MM4 */
void mm6_music_mm5_scene(uint8_t id)
{
    if (!s_on || !s_ready[3] || cyc_mod_isolated()) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM5 scene %02X\n", (unsigned)cyc_ring_frame, id);
    if (S.game != 3) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = 3; }
    S.track = 0xFE;
    S.paused = 0;
    queue(id);
}

/* [C1] an MM1 scene's own request (mm6_scene1.c / mm6_ending1.c: MM1's queue as its NMI drains it, ids
 * $33-$FC already dropped): a track, a sound effect or a driver command ($FE / $FF) to MM1's driver. */
void mm6_music_mm1_scene(uint8_t id)
{
    if (!s_on || !s_ready[MM1_DRV] || cyc_mod_isolated()) return;
    if (getenv("MM6_MUSIC_DEBUG")) fprintf(stderr, "[music] frame %u MM1 scene %02X\n", (unsigned)cyc_ring_frame, id);
    if (S.game != MM1_DRV) { memset(S.shadow, 0, sizeof S.shadow); S.nq = 0; S.game = MM1_DRV; }
    S.track = 0xFE;
    S.paused = 0;
    queue(id);
}

/* ---- the driver tick (frame_end) ------------------------------------------- */
static void on_apu(uint16_t addr, uint8_t value, uint64_t cycle)
{
    if (s_nw >= MAX_WRITES || addr < 0x4000 || addr > 0x4017) return;
    uint32_t c = s_base + (uint32_t)cycle;
    if (s_nw && c < s_writes[s_nw - 1].cycle) c = s_writes[s_nw - 1].cycle;
    if (c >= FRAME_CYCLES) c = FRAME_CYCLES - 1;
    s_writes[s_nw].cycle = c; s_writes[s_nw].addr = addr; s_writes[s_nw].value = value;
    ++s_nw;
}
static int call_driver(const Driver *d, uint8_t cmd, int has_cmd)
{
    for (int i = 0; i < d->zp_n; ++i) cyc_mod_poke((uint16_t)(d->zp_first + i), S.shadow[i]);
    for (int i = 0; i < d->ram_n; ++i) cyc_mod_poke((uint16_t)(d->ram_first + i), S.shadow[d->zp_n + i]);
    cyc_mod_poke(0xB0, cmd);
    cyc_mod_poke(0xDB, 0);
    cyc_mod_poke(0xD9, has_cmd ? 1 : 0);
    if (d == &k_drv[MM1_DRV]) cyc_mod_poke(0x41, 0);  /* MM1's pause flag (its tick reads $41 bit 0) */
    CycModRegs r;
    cyc_mod_regs(&r);
    r.a = 0; r.x = 0; r.y = d->y;
    uint32_t before = s_nw ? s_writes[s_nw - 1].cycle : 0;
    s_base = before;
    if (!cyc_mod_call(0xC8C1, &r)) return 0;
    for (int i = 0; i < d->zp_n; ++i) S.shadow[i] = cyc_mod_peek((uint16_t)(d->zp_first + i));
    for (int i = 0; i < d->ram_n; ++i) S.shadow[d->zp_n + i] = cyc_mod_peek((uint16_t)(d->ram_first + i));
    return 1;
}
/* MM6 effect channels ($CF bits 3..0 = pulse 1, pulse 2, triangle, noise) -> voice mask */
static uint8_t audible(void)
{
    uint8_t cf = R(0xCF), m = 0x1F;
    if (cf & 0x08) m &= (uint8_t)~0x01;
    if (cf & 0x04) m &= (uint8_t)~0x02;
    if (cf & 0x02) m &= (uint8_t)~0x04;
    if (cf & 0x01) m &= (uint8_t)~0x08;
    return m;
}
void mm6_music_frame(void)
{
    if (!s_on || !s_ready[S.game] || cyc_mod_isolated()) return;
    int active = S.track != 0xFF || S.nq || (S.game == 3 && (S.shadow[0x10] | S.shadow[0x11])) ||  /* MM5 effect ($D0/$D1) */
                 (S.game == MM1_DRV && ((S.shadow[0] & 0xF0) | S.shadow[1]));                        /* MM1 effect ($E0 hi / $E1) */
    if (!active) return;
    if (!ensure_voice()) return;
    s_nw = 0;
    const Driver *d = &k_drv[S.game];
    cyc_mod_set_prg_read_override(OP_LO, 0x34, d->alias);
    cyc_mod_set_prg_read_override(OP_HI, 0x35, (uint8_t)(d->alias + 1));
    for (int i = 0; i < 2; ++i) if (d->op_off[i]) cyc_mod_set_prg_read_override(d->op_off[i], d->op_val[i], d->op_alias[i]);
    int ok = 1;
    if (S.game == MM1_DRV)
        for (unsigned i = 0; i < 6 && ok; ++i) ok = cyc_mod_set_prg_read_override(TRAMP_OFF + i, s_tramp_cmp[i], k_tramp[i]);
    if (ok && cyc_mod_isolate_begin()) {
        cyc_mod_set_apu_write_hook(on_apu);
        if (S.paused) { for (unsigned i = 0; i < S.nq && ok; ++i) ok = call_driver(d, S.queue[i], 1); }
        else if (!S.nq) ok = call_driver(d, 0, 0);
        else for (unsigned i = 0; i < S.nq && ok; ++i) ok = call_driver(d, S.queue[i], 1);
        cyc_mod_isolate_end();
    } else ok = 0;
    cyc_mod_remove_prg_read_override(OP_LO);
    cyc_mod_remove_prg_read_override(OP_HI);
    for (int i = 0; i < 2; ++i) if (d->op_off[i]) cyc_mod_remove_prg_read_override(d->op_off[i]);
    if (S.game == MM1_DRV) for (unsigned i = 0; i < 6; ++i) cyc_mod_remove_prg_read_override(TRAMP_OFF + i);
    S.nq = 0;
    if (!ok) { static int warned; if (!warned++) fprintf(stderr, "[music] %s driver call failed\n", k_drv_name[S.game]); }
    cyc_apu_voice_run(s_voice, s_writes, s_nw, FRAME_CYCLES, S.paused ? 0 : audible());
    const char *dbg = getenv("MM6_MUSIC_DEBUG");
    if (dbg && dbg[0] == '2') {                       /* QA: the voice's periods / volumes after this frame */
        static uint8_t reg[0x18];
        for (size_t i = 0; i < s_nw; ++i) reg[s_writes[i].addr - 0x4000] = s_writes[i].value;
        fprintf(stderr, "[apu] %u %d %d %d %d %d\n", (unsigned)cyc_ring_frame, reg[2] | (reg[3] & 7) << 8,
                reg[6] | (reg[7] & 7) << 8, reg[0xA] | (reg[0xB] & 7) << 8, reg[0] & 15, reg[4] & 15);
    }
}
static void mix(int16_t *samples, size_t count)
{
    if (!s_voice || !s_on) return;
    int16_t tmp[1024];
    while (count) {
        size_t n = count < 1024 ? count : 1024, got = cyc_apu_voice_read(s_voice, tmp, n);
        for (size_t i = 0; i < got; ++i) {
            int v = samples[i] + tmp[i];
            samples[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        if (got < n) break;
        samples += n; count -= n;
    }
}
void mm6_music_mix(int16_t *samples, size_t count) { mix(samples, count); }

/* ---- presentation savestate --------------------------------------------------- */
static int ss_get(uint8_t *out, int cap)
{
    size_t vs = s_voice ? cyc_apu_voice_state_size() : 0, n = sizeof S + 1 + vs;
    if (cap < (int)n) return -1;
    memcpy(out, &S, sizeof S);
    out[sizeof S] = s_voice ? 1 : 0;
    if (s_voice && !cyc_apu_voice_state_get(s_voice, out + sizeof S + 1, vs)) return -1;
    return (int)n;
}
static int ss_valid(const uint8_t *in, int len)
{
    if (!len) return 1;
    if (!in || len < (int)sizeof S + 1) return 0;
    if (!in[sizeof S]) return len == (int)sizeof S + 1;
    return len == (int)(sizeof S + 1 + cyc_apu_voice_state_size());
}
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    if (!len) { reset_state(); return 1; }
    memcpy(&S, in, sizeof S);
    if (S.game >= GAMES) { reset_state(); return 0; }
    if (in[sizeof S] && ensure_voice()) return cyc_apu_voice_state_set(s_voice, in + sizeof S + 1, (size_t)len - sizeof S - 1);
    return 1;
}

void mm6_music_enable(int mm2, int mm3)
{
    /* MM4 / MM5: when any of that game's stages (16-23 / 24-31) is installed
     * (mm6_crossover owns the PRG copies) */
    int mm4 = 0, mm5 = 0, mm1 = 0;
    for (int k = 16; k < 24; ++k) mm4 |= mm6_crossover_stage_ready(k);
    for (int k = 24; k < 32; ++k) mm5 |= mm6_crossover_stage_ready(k);
    for (int k = MM6X_MM5X_FIRST; k < MM6X_MM5X_FIRST + MM6X_MM5X_STAGES; ++k) mm5 |= mm6_crossover_stage_ready(k);   /* [S5] */
    for (int k = 32; k < 38; ++k) mm1 |= mm6_crossover_stage_ready(k);
    for (int k = MM6X_WILY1_FIRST; k < MM6X_WILY1_FIRST + MM6X_WILY1_STAGES; ++k) mm1 |= mm6_crossover_stage_ready(k);   /* [S1] */
    const uint8_t *m1 = mm6_crossover_mm1();
    if (!m1) mm1 = 0;
    else for (int i = 0; i < 6; ++i) s_tramp_cmp[i] = m1[4u * 0x4000u + (unsigned)i];
    for (int g = 0; g < GAMES; ++g) {
        const Driver *d = &k_drv[g];
        int want = g == 0 ? mm2 : g == 1 ? mm3 : g == 2 ? mm4 : g == 3 ? mm5 : mm1;
        s_ready[g] = want && cyc_mod_set_prg_alias(d->alias, d->phys) && cyc_mod_set_prg_alias((uint8_t)(d->alias + 1), d->phys + 1) &&
                     (!d->extra_alias || cyc_mod_set_prg_alias(d->extra_alias, d->extra_phys));
    }
    s_on = 0;
    for (int g = 0; g < GAMES; ++g) s_on |= s_ready[g];
    reset_state();
    nes_mod_set_function_hook_enabled("mm6.music.request", s_on);
}
void mm6_music_register(void)
{
    reset_state();
    nes_mod_register_function_entry_plugin("mm6.music.request", 0xC8B2, on_request);
    nes_mod_register_presentation_savestate_hook("mm6.music", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.music", ss_valid);
}
