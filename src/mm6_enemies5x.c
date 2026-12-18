/* [D5a] Enemy data of Mega Man 5's endgame stages (crossover 68-75), built at install from the player's MM5 ROM:
 * the MM5 sibling of S4's mm6_enemies4x.c. See mm6_enemies5x.h (what a kind is, the MM5 addresses, the
 * per-worker registration). Only offsets, positions and numbers are kept: pixels are read from the CHR-ROM
 * when a room loads (mm6_enemies.c load_room / show_tiles).
 *   rooms   one per converted MM5 section (mm6x5_layout: section of each page), first / last = the lowest /
 *           highest MM5 screen of its pages (sprite colours: mm6_crossover5.c's palette records);
 *   objects the spawn list (stage bank $AA00 screen / $AA80 x / $AB00 y / $AB80 code, ended by screen $FF),
 *           type 1B:$9AD2[code]; a type no worker registers is left out (E5: the ordinary enemies), except
 *           the items $B6 (mm6_enemies.c mm6_item: MM6's pickups and the Beat plates);
 *   kinds   one per registered type: hp 1B:$9C82[code], hitbox from the shape 1B:$9B62[code] (F:$F0F1 / $F0B1
 *           contact half sizes: [2 (W - 8), 2 (H - 12)] as the MM4 / MM5 research files), contact 1C:$85C3 +
 *           type, buster bank 0 $A800 + type, flags 1B:$9A42[code]; its spawn anim 1B:$9BF2[code] plus the
 *           registered extras, decoded as the fixed bank draws them (mm6_enemies5x.h);
 *   tiles   each room's sprite tiles get ids $A0-$FF (most shared first, the lowest id free in every room the
 *           tile is in; > 96 in a room: shared, re-uploaded when drawn). */
#include "mm6_enemies5x.h"
#include "mm6_crossover.h"
#include "mm6_crossover5.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NST MM6X_MM5X_STAGES
enum { MAXK = 96, MAXF = 4096, MAXS = 16384, MAXA = 1024, MAXT = 4800 /* [E5] was 2400: the ordinary enemies' rooms */, MAXO = 128, MAXR = 16, MAXSK = 30, MAXOFF = 768, MAXX = 48 };

static Mm2Kind s_kind[MAXK];
static Mm2Frame s_frame[MAXF];
static Mm2Spr s_spr[MAXS];
static uint32_t s_spr_off[MAXS];
static Mm2Anim s_anim[MAXA];
static Mm2Tile s_tile[MAXT];
static unsigned s_nk, s_nf, s_ns, s_na, s_nt;
static char s_names[MAXK][24];
static struct {
    Mm2Stage def;
    Mm2Obj obj[MAXO];
    uint8_t code[MAXO];
    Mm2Room room[MAXR];
    uint16_t kind[MAXSK];
    uint8_t ok;
} s_st[NST];

/* ---- per-worker registration (weak defaults: not mine / none) ---- */
#define WEAK_KIND(w) __attribute__((weak)) int en5x_##w##_kind(int k, int type, En5xAnim *x, int cap) { (void)k; (void)type; (void)x; (void)cap; return -1; }
#define WEAK_TYPES(w) __attribute__((weak)) int en5x_##w##_types(int k, En5xType *o, int cap) { (void)k; (void)o; (void)cap; return 0; }
WEAK_KIND(d5a) WEAK_KIND(d5b) WEAK_KIND(w5a) WEAK_KIND(w5b) WEAK_KIND(h5) WEAK_KIND(e5)
WEAK_TYPES(d5a) WEAK_TYPES(d5b) WEAK_TYPES(w5a) WEAK_TYPES(w5b) WEAK_TYPES(h5)
static int ask_kind(int k, int type, En5xAnim *x, int cap)      /* -1 = nobody's */
{
    static int (*const k_w[])(int, int, En5xAnim *, int) = {en5x_d5a_kind, en5x_d5b_kind, en5x_w5a_kind,
                                                              en5x_w5b_kind, en5x_h5_kind, en5x_e5_kind};
    for (unsigned i = 0; i < sizeof k_w / sizeof k_w[0]; ++i) {
        int n = k_w[i](k, type, x, cap);
        if (n >= 0) return n > cap ? cap : n;
    }
    return -1;
}
static int ask_types(int k, En5xType *o, int cap)
{
    static int (*const k_w[])(int, En5xType *, int) = {en5x_d5a_types, en5x_d5b_types, en5x_w5a_types,
                                                         en5x_w5b_types, en5x_h5_types};
    int n = 0;
    for (unsigned i = 0; i < sizeof k_w / sizeof k_w[0] && n < cap; ++i) {
        int m = k_w[i](k, o + n, cap - n);
        if (m > 0) n += m > cap - n ? cap - n : m;
    }
    return n;
}

static const uint8_t *M;   /* MM5 PRG (256 KB) then CHR-ROM (256 KB), no header */
static uint8_t prg(unsigned bank, unsigned addr)
{
    return addr >= 0xC000 ? M[0x3C000u + (addr - 0xC000u)] : M[(bank & 0x1Fu) * 0x2000u + (addr & 0x1FFFu)];
}
static uint8_t b1b(unsigned a) { return prg(0x1B, a); }
static uint8_t rd(unsigned bank, unsigned addr) { return prg(addr >= 0xA000 ? bank + 1u : bank, addr); }   /* anim bank at $8000, +1 at $A000 */

const Mm2Kind *mm6_en5x_kind(unsigned i) { return i >= MM6_EN5X_KBASE && i - MM6_EN5X_KBASE < s_nk ? &s_kind[i - MM6_EN5X_KBASE] : NULL; }
const Mm2Frame *mm6_en5x_frame(unsigned i) { return i >= MM6_EN5X_FBASE && i - MM6_EN5X_FBASE < s_nf ? &s_frame[i - MM6_EN5X_FBASE] : NULL; }
const Mm2Spr *mm6_en5x_spr(unsigned i) { return i >= MM6_EN5X_SBASE && i - MM6_EN5X_SBASE < s_ns ? &s_spr[i - MM6_EN5X_SBASE] : NULL; }
uint32_t mm6_en5x_spr_off(unsigned i) { return i >= MM6_EN5X_SBASE && i - MM6_EN5X_SBASE < s_ns ? s_spr_off[i - MM6_EN5X_SBASE] : 0; }
const Mm2Anim *mm6_en5x_anim(unsigned i) { return i >= MM6_EN5X_ABASE && i - MM6_EN5X_ABASE < s_na ? &s_anim[i - MM6_EN5X_ABASE] : NULL; }
const Mm2Tile *mm6_en5x_tile(unsigned i) { return i >= MM6_EN5X_TBASE && i - MM6_EN5X_TBASE < s_nt ? &s_tile[i - MM6_EN5X_TBASE] : NULL; }
int mm6_en5x_ready(int k) { return mm6x_is_mm5x(k) && s_st[k - MM6X_MM5X_FIRST].ok; }
const Mm2Stage *mm6_en5x_stage(int k) { return &s_st[k - MM6X_MM5X_FIRST].def; }
const Mm2Obj *mm6_en5x_obj(int k, unsigned i) { return &s_st[k - MM6X_MM5X_FIRST].obj[i]; }
const Mm2Room *mm6_en5x_room(int k, unsigned r) { return &s_st[k - MM6X_MM5X_FIRST].room[r]; }
unsigned mm6_en5x_stage_kind(int k, unsigned i) { return s_st[k - MM6X_MM5X_FIRST].kind[i]; }
int mm6_en5x_code(int k, unsigned i)
{
    return mm6_en5x_ready(k) && i < s_st[k - MM6X_MM5X_FIRST].def.nobj ? s_st[k - MM6X_MM5X_FIRST].code[i] : -1;
}
int mm6_en5x_code_of(int k, int type)
{
    if (!mm6_en5x_ready(k)) return -1;
    for (unsigned i = 0; i < s_st[k - MM6X_MM5X_FIRST].def.nobj; ++i)
        if (s_st[k - MM6X_MM5X_FIRST].obj[i].type == type) return s_st[k - MM6X_MM5X_FIRST].code[i];
    return -1;
}

/* sprite tile offsets of the stage being built (index = the temporary chr of a sprite) */
static uint32_t s_off[MAXOFF];
static int s_noff;
static unsigned s_ka0;     /* the first anim of the kind being built */
static int off_index(uint32_t off)
{
    for (int i = 0; i < s_noff; ++i) if (s_off[i] == off) return i;
    if (s_noff == MAXOFF) return -1;
    s_off[s_noff] = off;
    return s_noff++;
}

/* One MM5 anim (type t's anim bank, sub) as frames of the kind being built (sprite chr = index into s_off for
 * now). 0 = not decoded. */
static int decode_anim(int t, int sub, int id, unsigned kframe0, int *missing)
{
    unsigned ab = prg(0x1F, 0xE33Bu + (unsigned)t);                  /* F:$E33B[type] */
    if (ab >= 0x1E) return 0;
    if (!sub) return 1;                                              /* sub-type 0: nothing drawn */
    for (unsigned i = s_ka0; i < s_na; ++i) if (s_anim[i].id == id) return 1;   /* already in this kind */
    unsigned p = rd(ab, 0x8600u + (unsigned)sub) | rd(ab, 0x8700u + (unsigned)sub) << 8;
    if (p < 0x8000 || p >= 0xC000 || s_na == MAXA) return 0;
    unsigned b0 = rd(ab, p), n = (b0 & 0x7F) + 1u, dur = rd(ab, p + 1) + 1u, alt = b0 & 0x80;
    if (n > 64) return 0;
    Mm2Anim *a = &s_anim[s_na++];
    a->id = (uint8_t)id; a->first = (uint8_t)(MM6_EN5X_FBASE + s_nf - kframe0); a->n = (uint8_t)n;
    unsigned wpage = prg(0x01, 0x85F1);                              /* slot 1: the weapon page (01:$85F1[0]) */
    for (unsigned st = 0; st < n; ++st) {
        if (s_nf == MAXF) return 0;
        Mm2Frame *f = &s_frame[s_nf++];
        f->spr = MM6_EN5X_SBASE + s_ns; f->n = 0; f->dur = (uint8_t)(dur > 255 ? 255 : dur);
        unsigned fid = rd(ab, p + 2 + st);
        if (!fid) continue;                                          /* record 0: MM5 removes the object */
        unsigned q = rd(ab, (alt ? 0x8100u : 0x8000u) + fid) | rd(ab, (alt ? 0x8300u : 0x8200u) + fid) << 8;
        if (q < 0x8000 || q >= 0xC000) continue;
        unsigned chr1k = rd(ab, q), cnt = rd(ab, q + 1) + 1u, pos = rd(ab, q + 2);
        unsigned pp = rd(ab, 0x8400u + pos) | rd(ab, 0x8500u + pos) << 8;
        if (cnt > 64 || pp < 0x8000 || pp >= 0xC000) continue;
        unsigned first = rd(ab, q + 3) >> 6;
        for (unsigned s = 0; s < cnt && s_ns < MAXS; ++s) {
            uint8_t tile = rd(ab, q + 3 + 2 * s), atr = rd(ab, q + 4 + 2 * s);
            int dy = (int8_t)rd(ab, pp + 2 * s), dx = (int8_t)rd(ab, pp + 2 * s + 1);
            unsigned slot = tile >> 6, b;
            if (slot == 1) b = wpage;                                /* fixed DF5E: the weapon page R3 */
            else if (slot == first && first != 1) b = chr1k;
            else if (first == 2 && slot == 3) b = chr1k + 1u;        /* R5 unassigned = R4 + 1 (fixed DFB8) */
            else { ++*missing; continue; }
            uint32_t off = 0x40000u + b * 0x400u + (tile & 0x3Fu) * 16u;
            if (off + 16u > 0x80000u) { ++*missing; continue; }
            int oi = off_index(off);
            if (oi < 0) return 0;
            s_spr_off[s_ns] = off;
            Mm2Spr *sp = &s_spr[s_ns++];
            sp->x = (int8_t)dx; sp->y = (int8_t)dy; sp->chr = (uint8_t)oi; sp->attr = (uint8_t)(atr & 0xC3);
            f->n++;
        }
    }
    return 1;
}

static int is_item(int t) { return t == 0xB6; }

static int room_of_screen(int j, int nr, int scr)
{
    for (int q = 0; q < nr; ++q) if (scr >= s_st[j].room[q].first && scr <= s_st[j].room[q].last) return q;
    return -1;
}

static int make_kind(int k, int j, int t, int code, int *missing)
{
    Mm2Stage *g = &s_st[j].def;
    En5xAnim x[MAXX];
    int nx = ask_kind(k, t, x, MAXX);
    if (nx < 0) return 0;                                            /* nobody's (E5: ordinary enemies) */
    if (g->nkinds == MAXSK || s_nk == MAXK) { fprintf(stderr, "[enemies5x] %s: too many kinds\n", g->name); return -1; }
    Mm2Kind *kd = &s_kind[s_nk];
    memset(kd, 0, sizeof *kd);
    int shape = code >= 0 ? b1b(0x9B62u + (unsigned)code) & 0x3F : 0;
    int w = prg(0x1F, 0xF0F1u + (unsigned)shape), h = prg(0x1F, 0xF0B1u + (unsigned)shape);
    int hw = 2 * (w - 8), hh = 2 * (h - 12);
    kd->type = (uint8_t)t; kd->game = 5;
    kd->hit_w = (uint8_t)(hw < 8 ? 8 : hw > 255 ? 255 : hw); kd->hit_h = (uint8_t)(hh < 8 ? 8 : hh > 255 ? 255 : hh);
    kd->contact = prg(0x1C, 0x85C3u + (unsigned)t); kd->buster = prg(0x00, 0xA800u + (unsigned)t);
    int hp = code >= 0 ? b1b(0x9C82u + (unsigned)code) : 0x7F;
    kd->hp = (uint8_t)(hp == 0 && !kd->buster ? 0x7F : hp > 0x7F ? 0x7F : hp);
    kd->sflags = code >= 0 ? b1b(0x9A42u + (unsigned)code) : 0;
    snprintf(s_names[s_nk], sizeof s_names[0], "MM5 type $%02X", t);
    kd->name = s_names[s_nk];
    kd->frame = (uint16_t)(MM6_EN5X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN5X_ABASE + s_na);
    unsigned f0 = MM6_EN5X_FBASE + s_nf;
    s_ka0 = s_na;
    if (code >= 0) {
        int sub = b1b(0x9BF2u + (unsigned)code);
        if (!decode_anim(t, sub, sub, f0, missing)) fprintf(stderr, "[enemies5x] %s: spawn anim $%02X of $%02X not decoded\n", g->name, sub, t);
    }
    for (int a = 0; a < nx; ++a)
        if (!decode_anim(x[a].type, x[a].sub, x[a].id, f0, missing))
            fprintf(stderr, "[enemies5x] %s: anim $%02X (bank of $%02X) of $%02X not decoded\n", g->name, x[a].sub, x[a].type, t);
    kd->nanims = (uint8_t)(MM6_EN5X_ABASE + s_na - kd->anim);
    unsigned nf = MM6_EN5X_FBASE + s_nf - f0;
    if (!nf) {                                                       /* nothing drawn: one empty frame */
        if (s_nf == MAXF) return -1;
        Mm2Frame *f = &s_frame[s_nf++]; f->spr = MM6_EN5X_SBASE + s_ns; f->n = 0; f->dur = 1; nf = 1;
    }
    if (nf > 255) { fprintf(stderr, "[enemies5x] %s: $%02X has %u frames\n", g->name, t, nf); return -1; }
    kd->frames = (uint8_t)nf;
    s_st[j].kind[g->nkinds++] = (uint16_t)(MM6_EN5X_KBASE + s_nk);
    ++s_nk;
    return 1;
}

static int build(int k)
{
    int j = k - MM6X_MM5X_FIRST, s = mm6x_mm5_stage(k);
    memset(&s_st[j], 0, sizeof s_st[j]);
    Mm2Stage *g = &s_st[j].def;
    static const char *const names[NST] = {"darkman1", "darkman2", "darkman3", "darkman4", "wily5-1", "wily5-2", "wily5-3", "wily5-4"};
    g->name = names[j];
    const M4Layout *L = mm6x5_layout(s);
    if (!L) return 0;
    /* rooms: the converted sections */
    int nr = 0, sect[MAXR];
    for (int p = 0; p < L->pages; ++p) {
        int sc = (uint8_t)L->screen[p], q = 0;
        while (q < nr && sect[q] != L->section[p]) ++q;
        if (q == nr) {
            if (nr == MAXR) continue;
            sect[nr] = L->section[p];
            s_st[j].room[nr].first = s_st[j].room[nr].last = (uint8_t)sc;
            ++nr;
        }
        Mm2Room *rm = &s_st[j].room[q];
        if (sc < rm->first) rm->first = (uint8_t)sc;
        if (sc > rm->last) rm->last = (uint8_t)sc;
    }
    g->nrooms = (uint16_t)nr;
    /* objects: registered types and the items */
    uint8_t want[256] = {0};                                         /* 1 registered, 2 not */
    En5xAnim dummy[MAXX];
    for (unsigned i = 0; i < 128 && g->nobj < MAXO; ++i) {
        unsigned scr = prg((unsigned)s, 0xAA00 + i);
        if (scr == 0xFF) break;
        unsigned code = prg((unsigned)s, 0xAB80 + i);
        int t = b1b(0x9AD2 + code);
        if (room_of_screen(j, nr, (int)scr) < 0) continue;           /* a screen not converted */
        if (!is_item(t)) {
            if (!want[t]) want[t] = ask_kind(k, t, dummy, MAXX) >= 0 ? 1 : 2;
            if (want[t] != 1) continue;
        }
        s_st[j].code[g->nobj] = (uint8_t)code;
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = (uint8_t)scr; o->x = prg((unsigned)s, 0xAA80 + i); o->y = prg((unsigned)s, 0xAB00 + i); o->type = (uint8_t)t;
        o->secondary = is_item(t) ? b1b(0x9BF2 + code) : 0;
    }
    /* kinds: one per placed type, then the extra types */
    s_noff = 0;
    unsigned k0 = s_nk;
    uint8_t seen[256] = {0};
    uint32_t krooms[MAXSK] = {0};                                   /* rooms that must hold each kind's tiles */
    int missing = 0;
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        int t = o->type;
        if (is_item(t) || seen[t]) continue;
        seen[t] = 1;
        int r = make_kind(k, j, t, s_st[j].code[i], &missing);
        if (r < 0) return 0;
        if (r) krooms[g->nkinds - 1] |= 1u << room_of_screen(j, nr, o->screen);
    }
    En5xType xt[32];
    int nxt = ask_types(k, xt, 32);
    for (int i = 0; i < nxt; ++i) {
        int t = xt[i].type, rr = room_of_screen(j, nr, xt[i].screen);
        if (rr < 0) continue;
        if (seen[t]) {                                               /* listed again (or placed): one more room */
            for (unsigned kk = 0; kk < g->nkinds; ++kk)
                if (s_kind[s_st[j].kind[kk] - MM6_EN5X_KBASE].type == t) krooms[kk] |= 1u << rr;
            continue;
        }
        seen[t] = 1;
        int r = make_kind(k, j, t, -1, &missing);
        if (r < 0) return 0;
        if (r) krooms[g->nkinds - 1] |= 1u << rr;
    }
    /* each room's tiles: the kinds placed in it (extra kinds: the room asked for) */
    static uint8_t need[MAXR][MAXOFF];
    memset(need, 0, sizeof need);
    for (unsigned kk = 0; kk < g->nkinds; ++kk) {
        const Mm2Kind *kd = &s_kind[s_st[j].kind[kk] - MM6_EN5X_KBASE];
        uint32_t rooms = krooms[kk];
        for (unsigned i = 0; i < g->nobj; ++i)
            if (s_st[j].obj[i].type == kd->type) {
                int r = room_of_screen(j, nr, s_st[j].obj[i].screen);
                if (r >= 0) rooms |= 1u << r;
            }
        for (int r = 0; r < nr; ++r) {
            if (!(rooms >> r & 1)) continue;
            for (unsigned f = 0; f < kd->frames; ++f) {
                const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN5X_FBASE];
                for (unsigned q = 0; q < fr->n; ++q) need[r][s_spr[fr->spr + q - MM6_EN5X_SBASE].chr] = 1;
            }
        }
    }
    int id_of[MAXOFF], cnt[MAXOFF];
    for (int o = 0; o < s_noff; ++o) { id_of[o] = -1; cnt[o] = 0; for (int r = 0; r < nr; ++r) cnt[o] += need[r][o]; }
    for (int pass = 0; pass < s_noff; ++pass) {
        int best = -1;                                               /* most shared first, then lowest offset */
        for (int o = 0; o < s_noff; ++o)
            if (id_of[o] < 0 && (best < 0 || cnt[o] > cnt[best] || (cnt[o] == cnt[best] && s_off[o] < s_off[best]))) best = o;
        if (best < 0) break;
        uint8_t used[96] = {0};
        for (int r = 0; r < nr; ++r)
            if (need[r][best]) for (int o = 0; o < s_noff; ++o) if (need[r][o] && id_of[o] >= 0) used[id_of[o] - 0xA0] = 1;
        int id = 0xA0 + pass % 96;                                   /* > 96: shared, re-uploaded when drawn */
        for (int i = 0; i < 96; ++i) if (!used[i]) { id = 0xA0 + i; break; }
        id_of[best] = id;
    }
    for (int r = 0; r < nr; ++r) {
        Mm2Room *rm = &s_st[j].room[r];
        rm->tiles = (uint16_t)(MM6_EN5X_TBASE + s_nt);
        int n = 0;
        for (int o = 0; o < s_noff; ++o) n += need[r][o];
        if (n > 96 && getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies5x] %s room %d: %d sprite tiles (> 96): ids shared, re-uploaded when drawn\n", g->name, r, n);
        for (int o = 0; o < s_noff; ++o)
            if (need[r][o] && s_nt < MAXT) { s_tile[s_nt].tile = (uint8_t)id_of[o]; s_tile[s_nt].off = s_off[o]; ++s_nt; rm->ntiles++; }
    }
    for (unsigned kk = k0; kk < s_nk; ++kk) {                       /* sprite chr: the tile ids */
        const Mm2Kind *kd = &s_kind[kk];
        for (unsigned f = 0; f < kd->frames; ++f) {
            const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN5X_FBASE];
            for (unsigned q = 0; q < fr->n; ++q) { Mm2Spr *sp = &s_spr[fr->spr + q - MM6_EN5X_SBASE]; sp->chr = (uint8_t)(id_of[sp->chr] < 0 ? 0xFF : id_of[sp->chr]); }
        }
    }
    s_st[j].ok = 1;
    if (getenv("MM6X_DEBUG"))
        fprintf(stderr, "[enemies5x] %s: %d rooms, %u objects, %u kinds, %d sprite tiles, %d sprites without a tile\n",
                g->name, nr, g->nobj, g->nkinds, s_noff, missing);
    return 1;
}

int mm6_en5x_build(const uint8_t *mm5)
{
    M = mm5;
    s_nk = s_nf = s_ns = s_na = s_nt = 0;
    if (mm5 && !mm6x5_layout(8)) mm6x5_build();                      /* (install_all analyses the layouts after the enemies) */
    int n = 0;
    for (int j = 0; j < NST; ++j) {
        s_st[j].ok = 0;
        if (mm5 && build(MM6X_MM5X_FIRST + j)) ++n;
    }
    if (getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies5x] %u kinds, %u frames, %u sprites, %u anims, %u tiles\n", s_nk, s_nf, s_ns, s_na, s_nt);
    return n;
}
