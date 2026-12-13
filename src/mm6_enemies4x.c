/* [S4] Enemy data of Mega Man 4's endgame stages (crossover 55-62: Cossack 1-4, Wily 1-4), built at
 * install from the player's MM4 PRG like MM3's endgame (mm6_enemies3x.c): not in the generated
 * mm6_enemies_data.h. See mm6_enemies4x.h. MM4 stage s = 8 + (k - 55), table bank $20 | s at $A000
 * (tools/crossover/mm4/MM4_ENDGAME_STAGES.md section 1, MM4_ENDGAME_BOSSES.md section 1):
 *   rooms   one per converted section (mm6x4_sections: the endgame's $00 / warp rules), its sprite
 *           CHR and sprite colours as MM4 loads them (mm6x4_sprite_chr: the start visual set, bank $28,
 *           then the CHR streams, bank $29, of the sections on the way there);
 *   objects the spawn list ($B100 screen / $B180 x / $B200 y / $B280 code, ended by screen $FF; codes
 *           >= $C0 are palette commands, mm6_crossover4.c's), type = bank $38 $820F[code], the
 *           sub-type ($832F[code]) kept for items ($C1) and parts ($80); the adaptor item $C2 is left
 *           out (as on the Robot Master stages); Mm2Obj.screen = the MM4 screen;
 *   kinds   one per placed type. A type the Robot Master stages place too reuses that generated kind
 *           (frames, anims, numbers; its AI is the existing one, mm6_enemies.c ai4_for). Any other
 *           (the castle's own enemies, the bosses, the set pieces) is decoded here: hp $83BF[code],
 *           hitbox from shape $829F[code] (contact half box $F9F4 / $F9B4 of the fixed bank:
 *           [2 (W - 8), 2 (H - 12)] as the research files), contact damage bank $3A $8413 + type,
 *           buster bank $20 $B700 + type, spawn flags $817F[code], and its spawn anim $832F[code]
 *           (plus the anims a boss worker lists: mm6_boss4x_anims) decoded as MM4's renderer (fixed
 *           $DC67): anim bank $DFFA[type] at $A000 (its predecessor at $8000); descriptor
 *           ($BE00 / $BF00)[sub] = [last state | bit 7 alt records, ticks - 1, record ids...]; record
 *           ($B800 / $BA00, alt $B900 / $BB00)[id] = [count - 1, position set, (tile, attr)...];
 *           positions ($BC00 / $BD00)[set] = [dy, dx]...; a tile's pixels: the PRG offset the room of
 *           the type's first placement loaded into that sprite tile;
 *   tiles   each room's sprite tiles get ids $A0-$FF as the generator gives them (most shared first, the
 *           lowest id free in every room the tile is in; > 96 in a room: shared, re-uploaded when drawn).
 * Only offsets, positions and numbers are kept: pixels are read from the ROM when a room loads. */
#include "mm6_enemies4x.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NST MM6X_MM4X_STAGES
enum { MAXK = 192, MAXF = 4096, MAXS = 16384, MAXA = 1536, MAXT = 2400, MAXO = 128, MAXR = 16, MAXSK = 30, MAXOFF = 512 };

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

__attribute__((weak)) int mm6_boss4x_anims(int type, uint8_t *types, uint8_t *subs, int cap) { (void)type; (void)types; (void)subs; (void)cap; return 0; }
/* [W4b] the anim id an extra anim gets in kind `kind` (default: its sub-type; a boss file may rename one whose
 * sub-type another of the kind's anims already uses, e.g. $2E's sub $19 next to $CB's sub $19) */
__attribute__((weak)) int mm6_boss4x_anim_id(int kind, int type, int sub) { (void)kind; (void)type; return sub; }
/* [E4] phases to decode for anim (type, sub) (default n, the descriptor's count): an AI that steps the phase past
 * it (MM4 then shows the bytes after the descriptor) asks for more (mm6_enemies4x_ai.c) */
int e4x_anim_n(int type, int sub, int n) __attribute__((weak));

static const uint8_t *M;   /* MM4 PRG (512 KB, no header) */
static uint8_t prg(unsigned bank, unsigned addr) { return M[bank * 0x2000u + (addr & 0x1FFFu)]; }
static uint8_t fixed(unsigned a) { return prg(a >= 0xE000 ? 0x3Fu : 0x3Eu, a); }
static uint8_t b38(unsigned a) { return prg(0x38, a); }
static uint8_t rd(unsigned bank, unsigned addr) { return prg(addr >= 0xA000 ? bank : bank - 1u, addr); }   /* anim bank at $A000 */

const Mm2Kind *mm6_en4x_kind(unsigned i) { return i >= MM6_EN4X_KBASE && i - MM6_EN4X_KBASE < s_nk ? &s_kind[i - MM6_EN4X_KBASE] : NULL; }
const Mm2Frame *mm6_en4x_frame(unsigned i) { return i >= MM6_EN4X_FBASE && i - MM6_EN4X_FBASE < s_nf ? &s_frame[i - MM6_EN4X_FBASE] : NULL; }
const Mm2Spr *mm6_en4x_spr(unsigned i) { return i >= MM6_EN4X_SBASE && i - MM6_EN4X_SBASE < s_ns ? &s_spr[i - MM6_EN4X_SBASE] : NULL; }
uint32_t mm6_en4x_spr_off(unsigned i) { return i >= MM6_EN4X_SBASE && i - MM6_EN4X_SBASE < s_ns ? s_spr_off[i - MM6_EN4X_SBASE] : 0; }
const Mm2Anim *mm6_en4x_anim(unsigned i) { return i >= MM6_EN4X_ABASE && i - MM6_EN4X_ABASE < s_na ? &s_anim[i - MM6_EN4X_ABASE] : NULL; }
const Mm2Tile *mm6_en4x_tile(unsigned i) { return i >= MM6_EN4X_TBASE && i - MM6_EN4X_TBASE < s_nt ? &s_tile[i - MM6_EN4X_TBASE] : NULL; }
int mm6_en4x_ready(int k) { return mm6x_is_mm4x(k) && s_st[k - MM6X_MM4X_FIRST].ok; }
const Mm2Stage *mm6_en4x_stage(int k) { return &s_st[k - MM6X_MM4X_FIRST].def; }
const Mm2Obj *mm6_en4x_obj(int k, unsigned i) { return &s_st[k - MM6X_MM4X_FIRST].obj[i]; }
const Mm2Room *mm6_en4x_room(int k, unsigned r) { return &s_st[k - MM6X_MM4X_FIRST].room[r]; }
unsigned mm6_en4x_stage_kind(int k, unsigned i) { return s_st[k - MM6X_MM4X_FIRST].kind[i]; }
int mm6_en4x_code(int k, unsigned i)
{
    return mm6_en4x_ready(k) && i < s_st[k - MM6X_MM4X_FIRST].def.nobj ? s_st[k - MM6X_MM4X_FIRST].code[i] : -1;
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

/* One MM4 anim (type t's anim bank, sub) as frames of the kind being built (sprite chr = index into
 * s_off for now); offs: the room's sprite tile -> PRG offset. 0 = not decoded. */
static int decode_anim(int t, int sub, int id, const uint32_t offs[256], unsigned kframe0, int *missing)   /* [W4b] id */
{
    unsigned bank = fixed(0xDFFAu + (unsigned)t);
    if (bank < 1 || bank >= 0x40) return 0;
    if (!sub) return 1;                                           /* sub-type 0: no descriptor, nothing drawn (EC: L_DC86) */
    for (unsigned i = s_ka0; i < s_na; ++i) if (s_anim[i].id == id) return 1;   /* already decoded for this kind */
    unsigned p = rd(bank, 0xBE00u + (unsigned)sub) | rd(bank, 0xBF00u + (unsigned)sub) << 8;
    if (p < 0x8000 || p >= 0xC000 || s_na == MAXA) return 0;
    unsigned b0 = rd(bank, p), n = (b0 & 0x7F) + 1u, dur = rd(bank, p + 1) + 1u, alt = b0 & 0x80;
    if (e4x_anim_n) n = (unsigned)e4x_anim_n(t, sub, (int)n);   /* [E4] */
    if (n > 64) return 0;
    Mm2Anim *a = &s_anim[s_na++];
    a->id = (uint8_t)id; a->first = (uint8_t)(MM6_EN4X_FBASE + s_nf - kframe0); a->n = (uint8_t)n;
    for (unsigned st = 0; st < n; ++st) {
        if (s_nf == MAXF) return 0;
        Mm2Frame *f = &s_frame[s_nf++];
        f->spr = MM6_EN4X_SBASE + s_ns; f->n = 0; f->dur = (uint8_t)(dur > 255 ? 255 : dur);
        unsigned fid = rd(bank, p + 2 + st);
        if (!fid) continue;                                       /* record 0: MM4 removes the object */
        unsigned q = rd(bank, (alt ? 0xB900u : 0xB800u) + fid) | rd(bank, (alt ? 0xBB00u : 0xBA00u) + fid) << 8;
        if (q < 0x8000 || q >= 0xC000) continue;
        unsigned cnt = rd(bank, q) + 1u, pos = rd(bank, q + 1);
        unsigned pp = rd(bank, 0xBC00u + pos) | rd(bank, 0xBD00u + pos) << 8;
        if (cnt > 64 || pp < 0x8000 || pp >= 0xC000) continue;
        for (unsigned s = 0; s < cnt && s_ns < MAXS; ++s) {
            uint8_t tile = rd(bank, q + 2 + 2 * s), atr = rd(bank, q + 3 + 2 * s);
            int dy = (int8_t)rd(bank, pp + 2 * s), dx = (int8_t)rd(bank, pp + 2 * s + 1);
            if (!offs[tile]) { ++*missing; continue; }             /* not loaded in that room */
            int oi = off_index(offs[tile]);
            if (oi < 0) return 0;
            s_spr_off[s_ns] = offs[tile];
            Mm2Spr *sp = &s_spr[s_ns++];
            sp->x = (int8_t)dx; sp->y = (int8_t)dy; sp->chr = (uint8_t)oi; sp->attr = (uint8_t)(atr & 0xC3);
            f->n++;
        }
    }
    return 1;
}

/* the generated kind of MM4 type t with the most anims (a Robot Master stage places it), or NULL */
static const Mm2Kind *static_kind(const Mm6En4xStatic *st, int t)
{
    const Mm2Kind *best = NULL;
    for (unsigned i = 0; i < st->nkinds; ++i) {
        const Mm2Kind *kd = &st->kind[i];
        if (kd->game == 4 && kd->type == t && (!best || kd->nanims > best->nanims)) best = kd;
    }
    return best;
}
/* copy a generated kind's frames and anims (sprite chr = offset index, from k_mm4_spr_off) */
static int copy_kind(const Mm6En4xStatic *st, const Mm2Kind *src, Mm2Kind *kd)
{
    *kd = *src;
    kd->frame = (uint16_t)(MM6_EN4X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN4X_ABASE + s_na);
    for (unsigned a = 0; a < src->nanims; ++a) {
        if (s_na == MAXA) return 0;
        s_anim[s_na++] = st->anim[src->anim + a];                 /* (first: kind-relative) */
    }
    for (unsigned f = 0; f < src->frames; ++f) {
        if (s_nf == MAXF) return 0;
        const Mm2Frame *sf = &st->frame[src->frame + f];
        Mm2Frame *df = &s_frame[s_nf++];
        df->spr = MM6_EN4X_SBASE + s_ns; df->n = 0; df->dur = sf->dur;
        for (unsigned i = 0; i < sf->n && s_ns < MAXS; ++i) {
            unsigned sp = sf->spr + i;
            if (sp < st->spr0) continue;
            uint32_t off = st->spr_off[sp - st->spr0];
            int oi = off_index(off);
            if (oi < 0) return 0;
            s_spr_off[s_ns] = off;
            Mm2Spr *d = &s_spr[s_ns++];
            *d = st->spr[sp]; d->chr = (uint8_t)oi;
            df->n++;
        }
    }
    return 1;
}

static int is_item(int t) { return t == 0xC1; }
static int skipped(int t) { return t == 0xC2; }

static int build(int k, const Mm6En4xStatic *stat)
{
    int j = k - MM6X_MM4X_FIRST, s = mm6x_mm4_stage(k);
    unsigned sb = 0x20u | (unsigned)s;
    memset(&s_st[j], 0, sizeof s_st[j]);
    Mm2Stage *g = &s_st[j].def;
    static const char *const names[NST] = {"cossack1", "cossack2", "cossack3", "cossack4", "wily4-1", "wily4-2", "wily4-3", "wily4-4"};
    g->name = names[j];
    /* rooms: the converted sections */
    uint8_t first[16], count[16];
    if (!mm6x4_sections(s, first, count)) return 0;
    int sect_of_room[MAXR], nr = 0;
    static uint32_t offs[MAXR][256];
    for (int c = 0; c < 16; ++c) {
        if (!count[c] || nr == MAXR) continue;
        Mm2Room *rm = &s_st[j].room[nr];
        uint8_t pal[8];
        rm->first = first[c]; rm->last = (uint8_t)(first[c] + count[c] - 1);
        mm6x4_sprite_chr(s, c, offs[nr], pal);
        for (int i = 0; i < 3; ++i) { rm->pal[0][i] = pal[1 + i] & 0x3F; rm->pal[1][i] = pal[5 + i] & 0x3F; }
        sect_of_room[nr++] = c;
    }
    (void)sect_of_room;
    g->nrooms = (uint16_t)nr;
    /* objects */
    for (unsigned i = 0; i < 128 && g->nobj < MAXO; ++i) {
        unsigned scr = prg(sb, 0xB100 + i);
        if (scr == 0xFF) break;
        unsigned code = prg(sb, 0xB280 + i);
        if (code >= 0xC0) continue;                               /* palette command (mm6_crossover4.c) */
        int t = b38(0x820F + code), r = -1;
        for (int q = 0; q < nr && r < 0; ++q) if (scr >= s_st[j].room[q].first && scr <= s_st[j].room[q].last) r = q;
        if (r < 0 || skipped(t)) continue;                        /* a screen not converted */
        s_st[j].code[g->nobj] = (uint8_t)code;
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = (uint8_t)scr; o->x = prg(sb, 0xB180 + i); o->y = prg(sb, 0xB200 + i); o->type = (uint8_t)t;
        o->secondary = is_item(t) || t == 0x80 ? b38(0x832F + code) : 0;
    }
    /* kinds */
    s_noff = 0;
    unsigned k0 = s_nk;
    uint8_t seen[256] = {0};
    int missing = 0;
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        int t = o->type, code = s_st[j].code[i];
        if (is_item(t) || seen[t]) continue;
        seen[t] = 1;
        if (g->nkinds == MAXSK || s_nk == MAXK) { fprintf(stderr, "[enemies4x] %s: too many kinds\n", g->name); return 0; }
        int r = 0;
        while (r + 1 < nr && !(o->screen >= s_st[j].room[r].first && o->screen <= s_st[j].room[r].last)) ++r;
        Mm2Kind *kd = &s_kind[s_nk];
        memset(kd, 0, sizeof *kd);
        const Mm2Kind *src = static_kind(stat, t);
        if (src) {
            if (!copy_kind(stat, src, kd)) { fprintf(stderr, "[enemies4x] %s: $%02X not copied\n", g->name, t); return 0; }
        } else {
            unsigned shape = b38(0x829F + (unsigned)code) & 0x3F;
            int w = fixed(0xF9F4u + shape), h = fixed(0xF9B4u + shape);
            int hw = 2 * (w - 8), hh = 2 * (h - 12);
            kd->type = (uint8_t)t; kd->game = 4;
            kd->hit_w = (uint8_t)(hw < 8 ? 8 : hw > 255 ? 255 : hw); kd->hit_h = (uint8_t)(hh < 8 ? 8 : hh > 255 ? 255 : hh);
            kd->contact = prg(0x3A, 0x8413u + (unsigned)t); kd->buster = prg(0x20, 0xB700u + (unsigned)t);
            int hp = b38(0x83BF + (unsigned)code);
            kd->hp = (uint8_t)(hp == 0 && !kd->buster ? 0x7F : hp > 0x7F ? 0x7F : hp);
            kd->sflags = b38(0x817F + (unsigned)code);
            snprintf(s_names[s_nk], sizeof s_names[0], "MM4 type $%02X", t);
            kd->name = s_names[s_nk];
            kd->frame = (uint16_t)(MM6_EN4X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN4X_ABASE + s_na);
            unsigned f0 = MM6_EN4X_FBASE + s_nf;
            s_ka0 = s_na;
            if (!decode_anim(t, b38(0x832F + (unsigned)code), b38(0x832F + (unsigned)code), offs[r], f0, &missing))
                fprintf(stderr, "[enemies4x] %s: spawn anim of $%02X not decoded\n", g->name, t);
            uint8_t xt[16], xs[16];
            int nx = mm6_boss4x_anims(t, xt, xs, 16);
            for (int a = 0; a < nx && a < 16; ++a)
                if (!decode_anim(xt[a], xs[a], mm6_boss4x_anim_id(t, xt[a], xs[a]), offs[r], f0, &missing)) fprintf(stderr, "[enemies4x] %s: anim $%02X of $%02X not decoded\n", g->name, xs[a], t);
            kd->nanims = (uint8_t)(MM6_EN4X_ABASE + s_na - kd->anim);
            unsigned nf = MM6_EN4X_FBASE + s_nf - f0;
            if (!nf) {                                               /* nothing drawn: one empty frame */
                if (s_nf == MAXF) return 0;
                Mm2Frame *f = &s_frame[s_nf++]; f->spr = MM6_EN4X_SBASE + s_ns; f->n = 0; f->dur = 1; nf = 1;
            }
            if (nf > 255) { fprintf(stderr, "[enemies4x] %s: $%02X has %u frames\n", g->name, t, nf); return 0; }
            kd->frames = (uint8_t)nf;
        }
        s_st[j].kind[g->nkinds++] = (uint16_t)(MM6_EN4X_KBASE + s_nk);
        ++s_nk;
    }
    /* each room's tiles: the kinds placed in it */
    static uint8_t need[MAXR][MAXOFF];
    memset(need, 0, sizeof need);
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        if (is_item(o->type)) continue;
        int r = 0;
        while (r + 1 < nr && !(o->screen >= s_st[j].room[r].first && o->screen <= s_st[j].room[r].last)) ++r;
        for (unsigned kk = 0; kk < g->nkinds; ++kk) {
            const Mm2Kind *kd = &s_kind[s_st[j].kind[kk] - MM6_EN4X_KBASE];
            if (kd->type != o->type) continue;
            for (unsigned f = 0; f < kd->frames; ++f) {
                const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN4X_FBASE];
                for (unsigned q = 0; q < fr->n; ++q) need[r][s_spr[fr->spr + q - MM6_EN4X_SBASE].chr] = 1;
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
        int id = 0xA0 + pass % 96;                                   /* > 96: shared, re-uploaded when drawn (mm6_enemies.c show_tiles) */
        for (int i = 0; i < 96; ++i) if (!used[i]) { id = 0xA0 + i; break; }
        id_of[best] = id;
    }
    for (int r = 0; r < nr; ++r) {
        Mm2Room *rm = &s_st[j].room[r];
        rm->tiles = (uint16_t)(MM6_EN4X_TBASE + s_nt);
        int n = 0;
        for (int o = 0; o < s_noff; ++o) n += need[r][o];
        if (n > 96 && getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies4x] %s room %d: %d sprite tiles (> 96): ids shared, re-uploaded when drawn\n", g->name, r, n);
        for (int o = 0; o < s_noff; ++o)
            if (need[r][o] && s_nt < MAXT) { s_tile[s_nt].tile = (uint8_t)id_of[o]; s_tile[s_nt].off = s_off[o]; ++s_nt; rm->ntiles++; }
    }
    for (unsigned kk = k0; kk < s_nk; ++kk) {                       /* sprite chr: the tile ids */
        const Mm2Kind *kd = &s_kind[kk];
        for (unsigned f = 0; f < kd->frames; ++f) {
            const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN4X_FBASE];
            for (unsigned q = 0; q < fr->n; ++q) { Mm2Spr *sp = &s_spr[fr->spr + q - MM6_EN4X_SBASE]; sp->chr = (uint8_t)(id_of[sp->chr] < 0 ? 0xFF : id_of[sp->chr]); }
        }
    }
    s_st[j].ok = 1;
    if (getenv("MM6X_DEBUG"))
        fprintf(stderr, "[enemies4x] %s: %d rooms, %u objects, %u kinds, %d sprite tiles, %d sprites without a tile\n",
                g->name, nr, g->nobj, g->nkinds, s_noff, missing);
    return 1;
}

int mm6_en4x_build(const uint8_t *mm4, const Mm6En4xStatic *st)
{
    M = mm4;
    s_nk = s_nf = s_ns = s_na = s_nt = 0;
    int n = 0;
    for (int j = 0; j < NST; ++j) {
        s_st[j].ok = 0;
        if (mm4 && build(MM6X_MM4X_FIRST + j, st)) ++n;
    }
    if (getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies4x] %u kinds, %u frames, %u sprites, %u anims, %u tiles\n", s_nk, s_nf, s_ns, s_na, s_nt);
    return n;
}
