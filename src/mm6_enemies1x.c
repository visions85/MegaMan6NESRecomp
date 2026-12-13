/* [S1] Enemy data of Mega Man 1's Wily stages (crossover 63-66), built at install from the player's MM1 PRG like
 * MM4's endgame (mm6_enemies4x.c): not in the generated mm6_enemies_data.h. See mm6_enemies1x.h. MM1 stage
 * s = 6 + (k - 63), data bank s - 6 (MM1_WILY_STAGES.md 1.1, MM1_ENEMIES_0-2.md 1.x):
 *   rooms   one per MM1 room (05:$93A0[s] on, screens from fixed $C2EB[s]), split where a CHR stream record
 *           (type $FF: dest page fixed $C6B0[y], packed source $C6B1[y]) changes a sprite page, as the generator
 *           splits the Robot Master stages; sprite pages $0000-$0FFF: the stage's CHR list ($8D20: packed ref
 *           bits 7-2 page at $8000 + $100 page, bits 1-0 bank; page count), from the second room on the room's
 *           column record ($8D40[first screen] -> $8D80 + off: 5 refs = pages 8-12, then sprite colours 2-3);
 *           (the generated Robot Master rooms match this reading tile for tile);
 *   objects the spawn list (06:$A452[s]: screen, x, y, type; MM1 screens, page = screen - $C2EB[s]); type $FF
 *           (CHR streams, the rooms above) left out, y $FE = activate (pseudo kind $FE, secondary = the type),
 *           y $FF multi-spawner (secondary $FF); the stage's boss (no record in MM1: the boss room entry starts
 *           it) is one object of pseudo type $80 + mode in the boss room (mm6_enemies1x.h);
 *   kinds   one per placed type, its children (the generator's table of MM1 parents / children) and per refight
 *           room ($3B on Wily 2 / 4) the Robot Master pseudo type $80 + mode, a copy of the generated Robot
 *           Master kind. Any other kind is decoded here: hp 20 (bosses 28), hitbox 2 x fixed $FB38 / $FC06[type],
 *           contact fixed $FE89[type] (bosses $FEBB[mode]), spawn flags 06:$A380[type], dmg1 from the weapon
 *           tables fixed $FC51 + $3B w (types 0-$3A); its anim as MM1's renderer draws an anim-$FF entity
 *           (06:$8770[type] -> [last slot << 4 | ticks - 1, frame ids] -> record 06:$8650 / $8750[f] = [count,
 *           layout, (tile, attr)...] -> positions 06:$82AA[layout] -> dy $833A / dx $843A[code]); a boss's anims
 *           by MM1 anim id (06:$8186[anim] -> the same lists, records $8000[f]);
 *   tiles   key = (PRG offset of the tile as the room loads it, drawn with palette 0 / 1); ids $A0-$FF, chr + $20
 *           where the chr is $80-$CF and not palette 0 / 1 (as the generator), else the free ids from $F0 up then
 *           $EF down; no clash inside a room (> 96 in a room: shared, re-uploaded when drawn).
 * Only offsets, positions and numbers are kept: pixels are read from the ROM when a room loads. */
#include "mm6_enemies1x.h"
#include "mm6_crossover.h"
#include "mm6_crossover1.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NST MM6X_WILY1_STAGES
enum { MAXK = 96, MAXF = 2048, MAXS = 8192, MAXA = 384, MAXT = 1024, MAXO = 72, MAXR = 16, MAXSK = 30, MAXOFF = 640 };   /* [B1c] MAXOFF was 384: Wily 4 + the Wily Machine's sprites */

static Mm2Kind s_kind[MAXK];
static Mm2Frame s_frame[MAXF];
static Mm2Spr s_spr[MAXS];
static uint32_t s_spr_off[MAXS];      /* the sprite's tile key (MM1 PRG offset | bit 31 palette 0/1) */
static uint8_t s_spr_chr[MAXS];       /* while building: its MM1 chr (0xFF unknown: a copied kind) */
static uint16_t s_spr_ki[MAXS];       /* [B1c] while building: its tile key index (> 255 on Wily 4: was kept in .chr) */
static Mm2Anim s_anim[MAXA];
static Mm2Tile s_tile[MAXT];
static unsigned s_nk, s_nf, s_ns, s_na, s_nt;
static char s_names[MAXK][24];
static struct {
    Mm2Stage def;
    Mm2Obj obj[MAXO];
    Mm2Room room[MAXR];
    uint32_t pages[MAXR][16];
    uint16_t kind[MAXSK];
    uint8_t ok;
} s_st[NST];

__attribute__((weak)) int mm6_boss1x_anims(int type, uint8_t *ids, int cap) { (void)type; (void)ids; (void)cap; return 0; }

static const uint8_t *M;   /* MM1 PRG (128 KB, no header) */
static uint8_t rd(unsigned bank, unsigned a) { return a >= 0xC000 ? M[7u * 0x4000u + (a & 0x3FFFu)] : M[bank * 0x4000u + (a & 0x3FFFu)]; }
static unsigned w6(unsigned a) { return rd(6, a) | (unsigned)rd(6, a + 1) << 8; }
static uint32_t packed(uint8_t ref) { return (ref & 3u) * 0x4000u + (ref >> 2) * 0x100u; }

const Mm2Kind *mm6_en1x_kind(unsigned i) { return i >= MM6_EN1X_KBASE && i - MM6_EN1X_KBASE < s_nk ? &s_kind[i - MM6_EN1X_KBASE] : NULL; }
const Mm2Frame *mm6_en1x_frame(unsigned i) { return i >= MM6_EN1X_FBASE && i - MM6_EN1X_FBASE < s_nf ? &s_frame[i - MM6_EN1X_FBASE] : NULL; }
const Mm2Spr *mm6_en1x_spr(unsigned i) { return i >= MM6_EN1X_SBASE && i - MM6_EN1X_SBASE < s_ns ? &s_spr[i - MM6_EN1X_SBASE] : NULL; }
uint32_t mm6_en1x_spr_off(unsigned i) { return i >= MM6_EN1X_SBASE && i - MM6_EN1X_SBASE < s_ns ? s_spr_off[i - MM6_EN1X_SBASE] : 0; }
const Mm2Anim *mm6_en1x_anim(unsigned i) { return i >= MM6_EN1X_ABASE && i - MM6_EN1X_ABASE < s_na ? &s_anim[i - MM6_EN1X_ABASE] : NULL; }
const Mm2Tile *mm6_en1x_tile(unsigned i) { return i >= MM6_EN1X_TBASE && i - MM6_EN1X_TBASE < s_nt ? &s_tile[i - MM6_EN1X_TBASE] : NULL; }
int mm6_en1x_ready(int k) { return mm6x_is_wily1(k) && s_st[k - MM6X_WILY1_FIRST].ok; }
const Mm2Stage *mm6_en1x_stage(int k) { return &s_st[k - MM6X_WILY1_FIRST].def; }
const Mm2Obj *mm6_en1x_obj(int k, unsigned i) { return &s_st[k - MM6X_WILY1_FIRST].obj[i]; }
const Mm2Room *mm6_en1x_room(int k, unsigned r) { return &s_st[k - MM6X_WILY1_FIRST].room[r]; }
unsigned mm6_en1x_stage_kind(int k, unsigned i) { return s_st[k - MM6X_WILY1_FIRST].kind[i]; }
/* MM1 spawn record i of stage s (as mm6x1_spawn_record: this runs before mm6x1_build) */
static int spawn_rec(int s, int i, uint8_t out[4])
{
    unsigned p = w6(0xA452u + 2u * (unsigned)s);
    for (int k = 0; k < 4; ++k) out[k] = rd(6, p + 4u * (unsigned)i + (unsigned)k);
    return i < 255 && out[0] < 0x80;
}
int mm6_en1x_refight_mode(int s, int screen)
{
    if (!M) return -1;
    uint8_t r[4];
    int has = 0;
    for (int i = 0; spawn_rec(s, i, r); ++i) has |= r[0] == screen && r[3] == 0x3B;
    if (!has) return -1;
    if (s == 7) return screen == 0x1C ? 0 : 4;                          /* B5: 6708 */
    if (s >= 8) { int m = rd(5, 0xBDCAu + (unsigned)screen); return m < 6 ? m : -1; }
    return -1;                                                          /* Wily 1: the Foot Holder pair */
}

/* MM1 parents and the objects they make (gen_enemy_data.py mm1_data: the research's children / parents and
 * MM1_EXTRA_CHILDREN), plus the Wily set pieces' (B5: 6708 $3B -> $13 on Wily 1; $2F's bots $00) */
static const uint8_t k_children[][2] = {
    {0x01, 0x2D}, {0x05, 0x2D}, {0x06, 0x2A}, {0x08, 0x28}, {0x0A, 0x2D}, {0x0B, 0x2D}, {0x0D, 0x1B}, {0x0D, 0x26},
    {0x10, 0x27}, {0x12, 0x1A}, {0x13, 0x2D}, {0x14, 0x1D}, {0x14, 0x1E}, {0x14, 0x1F}, {0x14, 0x20}, {0x14, 0x29},
    {0x15, 0x2E}, {0x16, 0x2D}, {0x17, 0x2D}, {0x1C, 0x11}, {0x1D, 0x1F}, {0x1E, 0x1A}, {0x1E, 0x29}, {0x1F, 0x20},
    {0x22, 0x2D}, {0x23, 0x2D}, {0x26, 0x1B}, {0x29, 0x1B}, {0x2A, 0x2B},
    {0x3B, 0x13},                       /* [H1] $2F's four splashes are its own kind (anim $7B, mm6_set1.c) */
    {0x86, 0x38}, {0x86, 0x39}, {0x86, 0x2D}, {0x88, 0x3A}};   /* [B1a] Yellow Devil pieces / columns / shot, CWU-01P's bubble */
static int is_item(int t) { return t >= 0x3C && t <= 0x41; }            /* MM6's pickups (mm6_item) */
static int skipped(int t) { return t == 0x1B || t == 0xFF; }            /* placed: the death explosion (MM6's), CHR streams */

/* sprite tile keys of the stage being built */
static uint32_t s_key[MAXOFF];
static uint8_t s_key_chr[MAXOFF];
static int s_nkey;
static int key_index(uint32_t key, uint8_t chr)
{
    for (int i = 0; i < s_nkey; ++i) if (s_key[i] == key) return i;
    if (s_nkey == MAXOFF) return -1;
    s_key[s_nkey] = key; s_key_chr[s_nkey] = chr;
    return s_nkey++;
}

/* One MM1 frame list (lp: [last << 4 | ticks - 1, frame ids...]) as an anim of the kind being built; records from
 * the $FF path (06:$8650 / $8750) or the anim-id path (06:$8000); pages: the room's sprite pages */
static int decode_list(unsigned lp, int idpath, int id, const uint32_t pages[16], unsigned kframe0)
{
    if (lp < 0x8000 || lp >= 0xC000 || s_na == MAXA) return 0;
    unsigned b0 = rd(6, lp), n = (b0 >> 4) + 1u, dur = (b0 & 15u) + 1u;
    Mm2Anim *a = &s_anim[s_na++];
    a->id = (uint8_t)id; a->first = (uint8_t)(MM6_EN1X_FBASE + s_nf - kframe0); a->n = (uint8_t)n;
    for (unsigned st = 0; st < n; ++st) {
        if (s_nf == MAXF) return 0;
        Mm2Frame *f = &s_frame[s_nf++];
        f->spr = MM6_EN1X_SBASE + s_ns; f->n = 0; f->dur = (uint8_t)dur;
        unsigned fid = rd(6, lp + 1 + st);
        unsigned rec = idpath ? w6(0x8000u + 2u * fid) : fid < 0x80 ? w6(0x8650u + 2u * fid) : w6(0x8750u + 2u * (fid - 0x80));
        if (rec < 0x8000 || rec >= 0xC000) continue;
        unsigned cnt = rd(6, rec), lay = w6(0x82AAu + 2u * rd(6, rec + 1));
        if (cnt > 64 || lay < 0x8000 || lay >= 0xC000) continue;
        for (unsigned i = 0; i < cnt && s_ns < MAXS; ++i) {
            uint8_t tile = rd(6, rec + 2 + 2 * i), atr = rd(6, rec + 3 + 2 * i), code = rd(6, lay + i);
            if (!pages[tile >> 4]) continue;
            uint32_t key = (pages[tile >> 4] + (tile & 15u) * 16u) | ((atr & 3) < 2 ? 0x80000000u : 0);
            s_spr_off[s_ns] = key; s_spr_chr[s_ns] = tile;
            Mm2Spr *sp = &s_spr[s_ns++];
            sp->x = (int8_t)rd(6, 0x843Au + code); sp->y = (int8_t)rd(6, 0x833Au + code); sp->chr = 0; sp->attr = (uint8_t)(atr & 0xE3);
            f->n++;
        }
    }
    return 1;
}

/* a generated kind (the refight boss): frames, anims, numbers; tile keys from its Robot Master stage's rooms */
static int copy_kind(const Mm6En1xStatic *st, int mode, const Mm2Kind *src, Mm2Kind *kd)
{
    *kd = *src;
    kd->frame = (uint16_t)(MM6_EN1X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN1X_ABASE + s_na);
    for (unsigned a = 0; a < src->nanims; ++a) {
        if (s_na == MAXA) return 0;
        s_anim[s_na++] = st->anim[src->anim + a];
    }
    const Mm2Stage *g = &st->stage[32 + mode];
    for (unsigned f = 0; f < src->frames; ++f) {
        if (s_nf == MAXF) return 0;
        const Mm2Frame *sf = &st->frame[src->frame + f];
        Mm2Frame *df = &s_frame[s_nf++];
        df->spr = MM6_EN1X_SBASE + s_ns; df->n = 0; df->dur = sf->dur;
        for (unsigned i = 0; i < sf->n && s_ns < MAXS; ++i) {
            const Mm2Spr *sp = &st->spr[sf->spr + i];
            uint32_t key = 0;
            for (int r = (int)g->nrooms - 1; r >= 0 && !key; --r) {   /* the boss room is the last */
                const Mm2Room *rm = &st->room[g->room + r];
                for (unsigned t = 0; t < rm->ntiles && !key; ++t) if (st->tile[rm->tiles + t].tile == sp->chr) key = st->tile[rm->tiles + t].off;
            }
            if (!key) continue;
            s_spr_off[s_ns] = key; s_spr_chr[s_ns] = 0xFF;
            s_spr[s_ns++] = *sp;
            df->n++;
        }
    }
    return 1;
}

static int type_in(const uint8_t *set, int t) { return set[t]; }
/* [H1] s: the MM1 stage; the $3B makes Foot Holders only on Wily 1 (elsewhere it starts a refight: its $13 and
 * their shots $2D would cost the refight rooms 16 sprite tiles, past the 96) */
static void close_children(uint8_t set[256], int s)
{
    for (int more = 1; more; ) {
        more = 0;
        for (unsigned i = 0; i < sizeof k_children / sizeof k_children[0]; ++i) {
            if (k_children[i][0] == 0x3B && s != 6) continue;
            if (set[k_children[i][0]] && !set[k_children[i][1]]) { set[k_children[i][1]] = 1; more = 1; }
        }
    }
}
static int boss_type(int s) { return 0x80 + s; }      /* MM1 boss mode = the stage (6-9) */

static int build(int k, const Mm6En1xStatic *stat)
{
    int j = k - MM6X_WILY1_FIRST, s = mm6x_mm1_stage(k);
    unsigned bk = (unsigned)(s - 6);
    memset(&s_st[j], 0, sizeof s_st[j]);
    Mm2Stage *g = &s_st[j].def;
    static const char *const names[NST] = {"wily1-1", "wily1-2", "wily1-3", "wily1-4"};
    g->name = names[j];
    /* spawn records */
    uint8_t rec[160][4];
    int nrec = 0;
    while (nrec < 160 && spawn_rec(s, nrec, rec[nrec])) ++nrec;
    /* sprite pages: the CHR list (16 pages from PPU $0000) */
    uint32_t base[16] = {0};
    {
        unsigned n = rd(bk, 0x8D20), dest = 0;
        for (unsigned i = 0; i < n && i < 15; ++i) {
            uint8_t ref = rd(bk, 0x8D21u + 2u * i), pages = rd(bk, 0x8D22u + 2u * i);
            for (unsigned q = 0; q < pages; ++q, ++dest) if (dest < 16) base[dest] = packed(ref) + 0x100u * q;
        }
    }
    /* rooms (MM1 rooms, split at CHR streams) */
    int sc0 = rd(7, 0xC2EBu + (unsigned)s), nr = 0, r0 = rd(5, 0x93A0u + (unsigned)s), screen = sc0, boss_scr = -1;
    for (int r = 0; r < 32; ++r) {
        uint8_t d = rd(bk, 0x8C71u + (unsigned)(r0 + r));
        int first = screen, last = screen + (d & 0x1F);
        screen = last + 1;
        uint32_t pages[16];
        memcpy(pages, base, sizeof pages);
        unsigned off = rd(bk, 0x8D40u + (unsigned)first);
        if (r > 0) for (int i = 0; i < 5; ++i) pages[8 + i] = packed(rd(bk, 0x8D80u + off + (unsigned)i));
        int s0 = first;
        for (int sc = first; sc <= last; ++sc) {
            int split = sc == last;
            for (int i = 0; i < nrec; ++i) if (rec[i][3] == 0xFF && rec[i][0] == sc + 1) split = 1;
            if (!split) continue;
            if (nr == MAXR) return 0;
            Mm2Room *rm = &s_st[j].room[nr];
            rm->first = (uint8_t)s0; rm->last = (uint8_t)sc;
            memcpy(s_st[j].pages[nr], pages, sizeof pages);
            for (int i = 0; i < nrec; ++i)                              /* the streams up to this screen */
                if (rec[i][3] == 0xFF && rec[i][0] >= first && rec[i][0] <= sc) {
                    unsigned pg = rd(7, 0xC6B0u + rec[i][2]);
                    if (pg < 16) s_st[j].pages[nr][pg] = packed(rd(7, 0xC6B1u + rec[i][2]));
                }
            for (int i = 0; i < 3; ++i) {                               /* sprite colours 2-3 (the column record) */
                rm->pal[0][i] = rd(bk, 0x8D80u + off + 5u + (unsigned)i) & 0x3F;
                rm->pal[1][i] = rd(bk, 0x8D80u + off + 8u + (unsigned)i) & 0x3F;
            }
            ++nr; s0 = sc + 1;
        }
        if (!(d & 0xE0)) { boss_scr = first; break; }
    }
    g->nrooms = (uint16_t)nr;
    if (boss_scr < 0) return 0;
    /* objects */
    for (int i = 0; i < nrec && g->nobj < MAXO - 1; ++i) {
        int t = rec[i][3];
        if (skipped(t) || t == 0x3C) continue;
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = rec[i][0]; o->x = rec[i][1]; o->y = rec[i][2];
        if (rec[i][2] == 0xFE) { o->type = 0xFE; o->secondary = (uint8_t)t; }
        else { o->type = (uint8_t)t; o->secondary = rec[i][2] == 0xFF ? 0xFF : 0; }
    }
    {   /* the boss */
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = (uint8_t)boss_scr; o->x = 0x80; o->y = 0x80; o->type = (uint8_t)boss_type(s); o->secondary = 0;
    }
    /* the kinds of each room: its placements and their children, its refight boss, the boss */
    static uint8_t room_set[MAXR][256];
    memset(room_set, 0, sizeof room_set);
    uint8_t all[256] = {0};
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        int r = 0;
        while (r + 1 < nr && !(o->screen >= s_st[j].room[r].first && o->screen <= s_st[j].room[r].last)) ++r;
        if (is_item(o->type)) continue;
        room_set[r][o->type] = 1;
        if (o->type == 0x3B) {
            int m = mm6_en1x_refight_mode(s, o->screen);
            if (m >= 0) room_set[r][0x80 + m] = 1;
            if (m >= 0 && s == 9) room_set[r][0x43] = 1;                 /* the warp item a won refight drops */
        }
    }
    for (int r = 0; r < nr; ++r) { close_children(room_set[r], s); for (int t = 0; t < 256; ++t) all[t] |= room_set[r][t]; }
    s_nkey = 0;
    unsigned k0 = s_nk;
    for (int t = 0; t < 256; ++t) {
        if (!type_in(all, t)) continue;
        if (g->nkinds == MAXSK || s_nk == MAXK) { fprintf(stderr, "[enemies1x] %s: too many kinds\n", g->name); return 0; }
        int r = 0;                                                      /* the first room placing it: its pages */
        while (r + 1 < nr && !room_set[r][t]) ++r;
        Mm2Kind *kd = &s_kind[s_nk];
        memset(kd, 0, sizeof *kd);
        if (t >= 0x80 && t < 0x86) {                                    /* a refight: the Robot Master's kind */
            const Mm2Kind *src = NULL;
            for (unsigned i = 0; i < stat->nkinds && !src; ++i) if (stat->kind[i].game == 1 && stat->kind[i].type == t) src = &stat->kind[i];
            if (!src || !copy_kind(stat, t - 0x80, src, kd)) { fprintf(stderr, "[enemies1x] %s: refight $%02X not copied\n", g->name, t); return 0; }
            unsigned f0 = kd->frame, a0 = s_na;                         /* [B1c] boss_defeated's death orbs (anim $5F) */
            if (decode_list(w6(0x8186u + 2u * 0x5Fu), 1, 0x5F, s_st[j].pages[r], f0)) {
                kd->nanims = (uint8_t)(kd->nanims + (s_na - a0));
                kd->frames = (uint8_t)(MM6_EN1X_FBASE + s_nf - f0);
            }
        } else {
            int boss = t >= 0x86 && t < 0xFE, mode = t - 0x80;
            kd->type = (uint8_t)t; kd->game = 1;
            int hw = t < 0x80 ? rd(7, 0xFB38u + (unsigned)t) : 8, hh = t < 0x80 ? rd(7, 0xFC06u + (unsigned)t) : 12;
            if (t == MM6_EN1X_DEVIL || t == MM6_EN1X_MACHINE) { hw = 16; hh = 16; }
            kd->hit_w = (uint8_t)(2 * hw < 8 ? 8 : 2 * hw); kd->hit_h = (uint8_t)(2 * hh < 8 ? 8 : 2 * hh);
            kd->contact = t < 0x80 ? rd(7, 0xFE89u + (unsigned)t) : boss ? rd(7, 0xFEBBu + (unsigned)mode) : 0;
            kd->hp = boss ? 28 : 20;
            kd->sflags = t < 0x80 ? rd(6, 0xA380u + (unsigned)t) : 0;
            for (int w = 0; w < 7 && t <= 0x3A; ++w) kd->dmg1[w] = rd(7, 0xFC51u + 0x3Bu * (unsigned)w + (unsigned)t);
            kd->buster = kd->dmg1[0];
            static const char *const bn[4] = {"Yellow Devil", "Copy Robot", "CWU-01P", "Wily Machine 1"};
            if (boss) snprintf(s_names[s_nk], sizeof s_names[0], "%s", bn[mode - 6]);
            else snprintf(s_names[s_nk], sizeof s_names[0], t == 0xFE ? "activator ($FE record)" : "MM1 type $%02X", t);
            kd->name = s_names[s_nk];
            kd->frame = (uint16_t)(MM6_EN1X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN1X_ABASE + s_na);
            unsigned f0 = MM6_EN1X_FBASE + s_nf;
            if (t < 0x80) {                                             /* anim-$FF entity: anim id = the type */
                if (!decode_list(w6(0x8770u + 2u * (unsigned)t), 0, t, s_st[j].pages[r], f0))
                    fprintf(stderr, "[enemies1x] %s: anim of $%02X not decoded\n", g->name, t);
                if (t == 0x2F && !decode_list(w6(0x8186u + 2u * 0x7Bu), 1, 0x7B, s_st[j].pages[r], f0))   /* [H1] the splash */
                    fprintf(stderr, "[enemies1x] %s: anim $7B of $2F not decoded\n", g->name);
            } else if (boss) {
                static const uint8_t k_first[4] = {0x7A, 0x00, 0x7C, 0x7E};   /* eye, the player's stand, shot, Wily */
                uint8_t ids[40];                                  /* [B1b] 16 -> 40: the Copy Robot's mimics */
                int n = 1;
                ids[0] = k_first[mode - 6];
                n += mm6_boss1x_anims(t, ids + 1, 39);
                for (int a = 0; a < n && a < 40; ++a) {
                    int dup = 0;
                    for (int b = 0; b < a; ++b) dup |= ids[b] == ids[a];
                    if (!dup && !decode_list(w6(0x8186u + 2u * ids[a]), 1, ids[a], s_st[j].pages[r], f0))
                        fprintf(stderr, "[enemies1x] %s: anim $%02X of $%02X not decoded\n", g->name, ids[a], t);
                }
                if (t == MM6_EN1X_COPY) for (unsigned tt = 0x33; tt <= 0x37; ++tt) decode_list(w6(0x8770u + 2u * tt), 0, (int)tt, s_st[j].pages[r], f0);   /* [B1b] mimics */
                if (t == MM6_EN1X_MACHINE) {                            /* [B1c] type-path sprites (anim id = type): the
                                                                          * orbiter $48; the fleeing Wily $4A with sprite pages
                                                                          * 9 / A as machine_defeated uploads them (2:$B900, 2:$B200) */
                    uint32_t pg[16];
                    memcpy(pg, s_st[j].pages[r], sizeof pg);
                    decode_list(w6(0x8770u + 2u * 0x48u), 0, 0x48, pg, f0);
                    pg[9] = packed((uint8_t)(0x39u << 2 | 2u)); pg[10] = packed((uint8_t)(0x32u << 2 | 2u));
                    decode_list(w6(0x8770u + 2u * 0x4Au), 0, 0x4A, pg, f0);
                }
            }
            kd->nanims = (uint8_t)(MM6_EN1X_ABASE + s_na - kd->anim);
            unsigned nf = MM6_EN1X_FBASE + s_nf - f0;
            if (!nf) {
                if (s_nf == MAXF) return 0;
                Mm2Frame *f = &s_frame[s_nf++]; f->spr = MM6_EN1X_SBASE + s_ns; f->n = 0; f->dur = 1; nf = 1;
            }
            if (nf > 255) { fprintf(stderr, "[enemies1x] %s: $%02X has %u frames\n", g->name, t, nf); return 0; }
            kd->frames = (uint8_t)nf;
        }
        s_st[j].kind[g->nkinds++] = (uint16_t)(MM6_EN1X_KBASE + s_nk);
        ++s_nk;
    }
    /* tile keys and each room's need (sprite chr = key index for now) */
    for (unsigned kk = k0; kk < s_nk; ++kk) {
        const Mm2Kind *kd = &s_kind[kk];
        for (unsigned f = 0; f < kd->frames; ++f) {
            const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN1X_FBASE];
            for (unsigned q = 0; q < fr->n; ++q) {
                unsigned si = fr->spr + q - MM6_EN1X_SBASE;
                int ki = key_index(s_spr_off[si], s_spr_chr[si]);
                if (ki < 0) { fprintf(stderr, "[enemies1x] %s: too many sprite tiles\n", g->name); return 0; }
                s_spr_ki[si] = (uint16_t)ki;
            }
        }
    }
    static uint8_t need[MAXR][MAXOFF];
    memset(need, 0, sizeof need);
    for (int r = 0; r < nr; ++r)
        for (unsigned kk = 0; kk < g->nkinds; ++kk) {
            const Mm2Kind *kd = &s_kind[s_st[j].kind[kk] - MM6_EN1X_KBASE];
            if (!room_set[r][kd->type]) continue;
            for (unsigned f = 0; f < kd->frames; ++f) {
                const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN1X_FBASE];
                for (unsigned q = 0; q < fr->n; ++q) need[r][s_spr_ki[fr->spr + q - MM6_EN1X_SBASE]] = 1;
            }
        }
    /* ids: preferred chr + $20 first, then most shared */
    int id_of[MAXOFF], cnt[MAXOFF];
    for (int o = 0; o < s_nkey; ++o) { id_of[o] = -1; cnt[o] = 0; for (int r = 0; r < nr; ++r) cnt[o] += need[r][o]; }
    for (int pass = 0; pass < s_nkey; ++pass) {
        int best = -1;
        for (int o = 0; o < s_nkey; ++o) {
            if (id_of[o] >= 0) continue;
            int po = s_key_chr[o] >= 0x80 && s_key_chr[o] < 0xD0 && !(s_key[o] >> 31);
            int pb = best >= 0 && s_key_chr[best] >= 0x80 && s_key_chr[best] < 0xD0 && !(s_key[best] >> 31);
            if (best < 0 || po > pb || (po == pb && cnt[o] > cnt[best])) best = o;
        }
        if (best < 0) break;
        uint8_t used[96] = {0};
        for (int r = 0; r < nr; ++r)
            if (need[r][best]) for (int o = 0; o < s_nkey; ++o) if (need[r][o] && id_of[o] >= 0) used[id_of[o] - 0xA0] = 1;
        int c = s_key_chr[best], id = -1;
        if (c >= 0x80 && c < 0xD0 && !(s_key[best] >> 31) && !used[c + 0x20 - 0xA0]) id = c + 0x20;
        for (int i = 0x50; i < 0x60 && id < 0; ++i) if (!used[i]) id = 0xA0 + i;     /* $F0-$FF */
        for (int i = 0x4F; i >= 0 && id < 0; --i) if (!used[i]) id = 0xA0 + i;       /* $EF down */
        if (id < 0) id = 0xA0 + pass % 96;                              /* > 96: shared, re-uploaded when drawn */
        id_of[best] = id;
    }
    for (int r = 0; r < nr; ++r) {
        Mm2Room *rm = &s_st[j].room[r];
        rm->tiles = (uint16_t)(MM6_EN1X_TBASE + s_nt);
        int n = 0;
        for (int o = 0; o < s_nkey; ++o) n += need[r][o];
        if (n > 96) fprintf(stderr, "[enemies1x] %s room %d: %d sprite tiles (> 96): ids shared\n", g->name, r, n);
        for (int o = 0; o < s_nkey; ++o)
            if (need[r][o] && s_nt < MAXT) { s_tile[s_nt].tile = (uint8_t)id_of[o]; s_tile[s_nt].off = s_key[o]; ++s_nt; rm->ntiles++; }
    }
    for (unsigned kk = k0; kk < s_nk; ++kk) {
        const Mm2Kind *kd = &s_kind[kk];
        for (unsigned f = 0; f < kd->frames; ++f) {
            const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN1X_FBASE];
            for (unsigned q = 0; q < fr->n; ++q) { unsigned si = fr->spr + q - MM6_EN1X_SBASE; s_spr[si].chr = (uint8_t)id_of[s_spr_ki[si]]; }
        }
    }
    s_st[j].ok = 1;
    if (getenv("MM6X_DEBUG") || getenv("MM6_WILY1_TRACE"))
        fprintf(stderr, "[enemies1x] %s: %d rooms, %u objects, %u kinds, %d sprite tiles\n", g->name, nr, g->nobj, g->nkinds, s_nkey);
    return 1;
}

int mm6_en1x_build(const uint8_t *mm1, const Mm6En1xStatic *st)
{
    M = mm1;
    s_nk = s_nf = s_ns = s_na = s_nt = 0;
    int n = 0;
    for (int j = 0; j < NST; ++j) {
        s_st[j].ok = 0;
        if (mm1 && build(MM6X_WILY1_FIRST + j, st)) ++n;
    }
    if (getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies1x] %u kinds, %u frames, %u sprites, %u anims, %u tiles\n", s_nk, s_nf, s_ns, s_na, s_nt);
    return n;
}
