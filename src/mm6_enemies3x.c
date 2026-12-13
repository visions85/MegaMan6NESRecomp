/* [S3] Enemy data of Mega Man 3's endgame stages (crossover 44-54: Doc Robot stages, Break Man,
 * Wily 1-6), built at install from the player's MM3 ROM like MM2's Wily stages (mm6_enemies.c
 * build_wily): not in the generated mm6_enemies_data.h. See mm6_enemies3x.h.
 *
 * Per stage (tools/crossover/mm3/MM3_ENDGAME_STAGES.md):
 *   rooms   the converter's rooms (mm6x_mm3_rooms_for: MM6 pages), each with its MM3 room's
 *           enemy CHR pages ($AA60 + 2 room = chr_param; bank $01 $A200 + 2 param -> $EC / $ED)
 *           and sprite palettes 2-3 (bank $01 $A030 + 8 param); Break Man's arena: wily_gate_init's
 *           CHR $1D / $1E and palette ($9E2A of bank $18, sprite rows 2-3);
 *   objects the table bank's spawn list ($AB00 screen / $AC00 x / $AD00 y / $AE00 global id,
 *           ended by screen $FF), MM6 page = screen - the stage's first screen. Left out: the Robot
 *           Master intro objects ($47-$4E) and Proto Man's props ($74 / $78) as on the Robot Master
 *           stages. [D3] A Doc stage's second Doc Robot is placed too (no MM6 boss room; mm6_boss3d.c);
 *           Break Man is added as pseudo type MM6_EN3X_BREAK at (0, $C0) (MM3 makes him by code);
 *   kinds   one per placed type: name, hp (bank $00 $A400), hitbox (bank $00 $A200 shape -> 2 x the
 *           weapon ranges $FC23 / $FC03 of the fixed bank), contact / buster damage (bank $0A $A000 /
 *           $A100 by routine, bank $00 $A100), and the anims its AI shows (mm6_enemies3x_types.h; a
 *           type not described there: its spawn anim, bank $00 $A300), decoded as MM3's renderer
 *           (fixed sprites.asm): sequences bank $1A (ids < $80) / $1B, Doc Robots bank $15 (MM3's
 *           boss_active bank), [states - 1, ticks - 1, def ids], defs $8100 / $8200 -> [count - 1 |
 *           bit 7: offsets in bank $14 else $19][layout][(tile, attr)...], offsets $BE00 / $BF00 ->
 *           (dy, dx). A sprite tile's pixels: CHR page 0 / 1 / $EC / $ED by tile >> 6, in the room of
 *           the type's first placement;
 *   tiles   each room's sprite tiles get ids $A0-$FF as the generator gives them (most shared first,
 *           the lowest id free in every room the tile is in).
 * Only offsets, positions and numbers are kept: pixels are read from the ROM when a room loads. */
#include "mm6_enemies3x.h"
#include "mm6_enemies3x_types.h"
#include "mm6_crossover.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NST MM6X_MM3X_STAGES
enum { MAXK = 192, MAXF = 3072, MAXS = 14300, MAXA = 1024, MAXT = 2400, MAXO = 128, MAXR = 48, MAXSK = 30 };

static Mm2Kind s_kind[MAXK];
static Mm2Frame s_frame[MAXF];
static Mm2Spr s_spr[MAXS];
static uint32_t s_spr_off[MAXS];   /* [W3b] each sprite's tile in the MM3 ROM (re-upload where ids are shared) */
static Mm2Anim s_anim[MAXA];
static Mm2Tile s_tile[MAXT];
static unsigned s_nk, s_nf, s_ns, s_na, s_nt;
static char s_names[MAXK][24];
static uint8_t s_ident[MAXK];   /* [D3] the kind's sprites use MM3's own tile ids (Doc Robots) */
static struct {
    Mm2Stage def;
    Mm2Obj obj[MAXO];
    Mm2Room room[MAXR];
    uint16_t kind[MAXSK];
    uint8_t ok;
    int16_t boss;          /* a Doc stage's second Doc Robot (the last room's): its defeat clears the stage */
} s_st[NST];

static const uint8_t *M;   /* MM3 PRG (256 KB) then CHR (128 KB), no header */
static uint8_t at(unsigned bank, unsigned addr) { return M[bank * 0x2000u + (addr & 0x1FFFu)]; }

const Mm2Kind *mm6_en3x_kind(unsigned i) { return i >= MM6_EN3X_KBASE && i - MM6_EN3X_KBASE < s_nk ? &s_kind[i - MM6_EN3X_KBASE] : NULL; }
const Mm2Frame *mm6_en3x_frame(unsigned i) { return i >= MM6_EN3X_FBASE && i - MM6_EN3X_FBASE < s_nf ? &s_frame[i - MM6_EN3X_FBASE] : NULL; }
const Mm2Spr *mm6_en3x_spr(unsigned i) { return i >= MM6_EN3X_SBASE && i - MM6_EN3X_SBASE < s_ns ? &s_spr[i - MM6_EN3X_SBASE] : NULL; }
uint32_t mm6_en3x_spr_off(unsigned i) { return i >= MM6_EN3X_SBASE && i - MM6_EN3X_SBASE < s_ns ? s_spr_off[i - MM6_EN3X_SBASE] : 0; }   /* [W3b] */
const Mm2Anim *mm6_en3x_anim(unsigned i) { return i >= MM6_EN3X_ABASE && i - MM6_EN3X_ABASE < s_na ? &s_anim[i - MM6_EN3X_ABASE] : NULL; }
const Mm2Tile *mm6_en3x_tile(unsigned i) { return i >= MM6_EN3X_TBASE && i - MM6_EN3X_TBASE < s_nt ? &s_tile[i - MM6_EN3X_TBASE] : NULL; }
int mm6_en3x_ready(int k) { return mm6x_is_mm3x(k) && s_st[k - MM6X_MM3X_FIRST].ok; }
int mm6_en3x_stage_boss(int k) { return mm6_en3x_ready(k) ? s_st[k - MM6X_MM3X_FIRST].boss : -1; }
const Mm2Stage *mm6_en3x_stage(int k) { return &s_st[k - MM6X_MM3X_FIRST].def; }
const Mm2Obj *mm6_en3x_obj(int k, unsigned i) { return &s_st[k - MM6X_MM3X_FIRST].obj[i]; }
const Mm2Room *mm6_en3x_room(int k, unsigned r) { return &s_st[k - MM6X_MM3X_FIRST].room[r]; }
unsigned mm6_en3x_stage_kind(int k, unsigned i) { return s_st[k - MM6X_MM3X_FIRST].kind[i]; }

int mm6_boss3w_anims(int type, uint8_t *ids, int cap, int *bank15);   /* [W3a] mm6_boss3w.c */
int mm6_boss3d_anims(int type, uint8_t *ids, int cap);   /* [D3] mm6_boss3d.c */
static int is_doc(int t) { return t >= 0x68 && t <= 0x6F; }
static int skipped(int t) { return (t >= 0x47 && t <= 0x4E) || t == 0x74 || t == 0x78; }
static int is_item(int t) { return t >= 0x50 && t <= 0x55; }

/* sprite tile offsets of the stage being built (index = the temporary chr of a sprite) */
static uint32_t s_off[512];
static int s_noff;
static int off_index(uint32_t off)
{
    for (int i = 0; i < s_noff; ++i) if (s_off[i] == off) return i;
    if (s_noff == 512) return -1;
    s_off[s_noff] = off;
    return s_noff++;
}

/* One MM3 anim as frames of the kind being built (sprite chr = index into s_off for now). */
static int decode_anim(int id, int boss, int ec, int ed, unsigned kframe0, int ident)
{
    unsigned bank = boss ? 0x15u : id < 0x80 ? 0x1Au : 0x1Bu, i = (unsigned)id & 0x7F;
    unsigned p = at(bank, 0x8000 + i) | at(bank, 0x8080 + i) << 8;
    if (p < 0x8000 || p >= 0xA000 || s_na == MAXA) return 0;
    unsigned n = at(bank, p) + 1u, dur = at(bank, p + 1) + 1u;
    if (n > 32) return 0;
    Mm2Anim *a = &s_anim[s_na++];
    a->id = (uint8_t)id; a->first = (uint8_t)(MM6_EN3X_FBASE + s_nf - kframe0); a->n = (uint8_t)n;
    for (unsigned st = 0; st < n; ++st) {
        if (s_nf == MAXF) return 0;
        Mm2Frame *f = &s_frame[s_nf++];
        f->spr = (uint16_t)(MM6_EN3X_SBASE + s_ns); f->n = 0; f->dur = (uint8_t)(dur > 255 ? 255 : dur);
        unsigned d = at(bank, p + 2 + st);
        if (!d) continue;                                        /* def 0: MM3 removes the object */
        unsigned dp = at(bank, 0x8100 + d) | at(bank, 0x8200 + d) << 8;
        if (dp < 0x8000 || dp >= 0xA000) continue;
        unsigned c = at(bank, dp), ob = c & 0x80 ? 0x14u : 0x19u, cnt = (c & 0x7F) + 1u, lay = at(bank, dp + 1);
        unsigned op = at(ob, 0xBE00 + lay) | at(ob, 0xBF00 + lay) << 8;
        for (unsigned s = 0; s < cnt && s_ns < MAXS; ++s) {
            uint8_t t = at(bank, dp + 2 + 2 * s), atr = at(bank, dp + 3 + 2 * s);
            int dy = (int8_t)at(ob, op + 2 * s), dx = (int8_t)at(ob, op + 2 * s + 1);
            unsigned page = (unsigned)(t >> 6 == 0 ? 0 : t >> 6 == 1 ? 1 : t >> 6 == 2 ? ec : ed);
            int oi = ident ? t : off_index(0x40000u + page * 0x400u + (t & 0x3Fu) * 16u);   /* [D3] ident: MM3's tile */
            if (oi < 0) return 0;
            s_spr_off[s_ns] = s_off[oi];                         /* [W3b] */
            Mm2Spr *sp = &s_spr[s_ns++];
            sp->x = (int8_t)dx; sp->y = (int8_t)dy; sp->chr = (uint8_t)oi; sp->attr = (uint8_t)(atr & 0xC3);
            f->n++;
        }
    }
    return 1;
}
static const Mm3xType *type_info(int t)
{
    for (unsigned i = 0; i < sizeof k_mm3x_types / sizeof k_mm3x_types[0]; ++i) if (k_mm3x_types[i].type == t) return &k_mm3x_types[i];
    return NULL;
}

static int build(int k)
{
    int j = k - MM6X_MM3X_FIRST, tb = mm6x_mm3_stage(k), brk = mm6x_is_break3(k);
    memset(&s_st[j], 0, sizeof s_st[j]);
    Mm2Stage *g = &s_st[j].def;
    static const char *const names[NST] = {"docneedle", "docgemini", "docspark", "docshadow", "break3",
                                           "wily3-1", "wily3-2", "wily3-3", "wily3-4", "wily3-5", "wily3-6"};
    g->name = names[j];
    int first[MAXR], last[MAXR], nr = mm6x_mm3_rooms_for(k, first, last, MAXR);
    if (nr <= 0) return 0;
    int pages = last[nr - 1] + 1, scr0 = 0;
    for (int r = 0; brk && r < 13; ++r) scr0 += (at((unsigned)tb, 0xAA40 + (unsigned)r) & 0x1F) + 1;
    /* rooms: CHR pages and sprite colours */
    int ec[MAXR], ed[MAXR];
    for (int r = 0; r < nr; ++r) {
        Mm2Room *rm = &s_st[j].room[r];
        rm->first = (uint8_t)first[r]; rm->last = (uint8_t)last[r];
        const uint8_t *pal;
        if (brk) { ec[r] = 0x1D; ed[r] = 0x1E; pal = M + 0x18u * 0x2000u + (0x9E2Au - 0x8000u) + 24; }
        else {
            int room = mm6x_mm3_room_of(k, first[r]);
            unsigned p = at((unsigned)tb, 0xAA60 + 2u * (unsigned)(room < 0 ? 0 : room));
            ec[r] = at(0x01, 0xA200 + 2 * p); ed[r] = at(0x01, 0xA201 + 2 * p);
            pal = M + 0x01u * 0x2000u + ((0xA030u + 8u * p) & 0x1FFFu);
        }
        for (int i = 0; i < 3; ++i) { rm->pal[0][i] = pal[1 + i] & 0x3F; rm->pal[1][i] = pal[5 + i] & 0x3F; }
    }
    g->nrooms = (uint16_t)nr;
    /* objects */
    int last_room_first = first[nr - 1];
    s_st[j].boss = -1;
    for (unsigned i = 0; i < 256 && g->nobj < MAXO; ++i) {
        int scr = at((unsigned)tb, 0xAB00 + i);
        if (scr == 0xFF) break;
        int pg = scr - scr0, t = at((unsigned)tb, 0xAE00 + i);
        if (pg < 0 || pg >= pages || skipped(t)) continue;
        if (mm6x_is_doc3(k) && is_doc(t) && pg >= last_room_first)    /* the second Doc Robot: his defeat ends the stage */
            s_st[j].boss = (int16_t)t;                    /* ([D3] placed: mm6_boss3d.c; no MM6 boss room) */
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = (uint8_t)pg; o->x = at((unsigned)tb, 0xAC00 + i); o->y = at((unsigned)tb, 0xAD00 + i); o->type = (uint8_t)t; o->secondary = 0;
    }
    if (brk && g->nobj < MAXO) {
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = 0; o->x = 0xC0; o->y = 0xB0; o->type = MM6_EN3X_BREAK; o->secondary = 0;
    }
    if (k == MM6X_WILY3_FIRST && 0x0D - scr0 < pages && g->nobj < MAXO) {   /* [W3a] the blocks' spawner, screen $0D */
        Mm2Obj *o = &s_st[j].obj[g->nobj++];
        o->screen = (uint8_t)(0x0D - scr0); o->x = 0x80; o->y = 0x80; o->type = MM6_EN3X_BLOCKS; o->secondary = 0;
    }
    /* kinds */
    s_noff = 0;
    unsigned k0 = s_nk;
    uint8_t seen[256] = {0};
    int kroom[MAXSK];
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        int t = o->type;
        if (is_item(t) || seen[t]) continue;
        seen[t] = 1;
        if (g->nkinds == MAXSK || s_nk == MAXK) { fprintf(stderr, "[enemies3x] %s: too many kinds\n", g->name); return 0; }
        int r = 0;
        while (r + 1 < nr && o->screen > last[r]) ++r;
        Mm2Kind *kd = &s_kind[s_nk];
        memset(kd, 0, sizeof *kd);
        int src = t == MM6_EN3X_BREAK ? 0x3E : t;                 /* Break Man: Proto Man's type ($3E) for the name only */
        const Mm3xType *ti = type_info(src);
        unsigned rt = t == MM6_EN3X_BREAK ? 0x53u : t == MM6_EN3X_BLOCKS ? 0u : at(0x00, 0xA100 + (unsigned)src);
        unsigned hb = t == MM6_EN3X_BREAK ? 0xC2u : t == MM6_EN3X_BLOCKS ? 0x17u : at(0x00, 0xA200 + (unsigned)src);   /* [W3a] blocks: $17 */
        unsigned w = M[0x3C000 + (0xFC23 - 0xC000) + (hb & 0x1F)], h = M[0x3C000 + (0xFC03 - 0xC000) + (hb & 0x1F)];
        kd->type = (uint8_t)t; kd->game = 3;
        s_ident[s_nk] = 0;
        kd->hit_w = (uint8_t)(2 * w > 255 ? 255 : 2 * w); kd->hit_h = (uint8_t)(2 * h > 255 ? 255 : 2 * h);
        kd->contact = at(0x0A, 0xA000 + rt); kd->buster = at(0x0A, 0xA100 + rt);
        kd->hp = t == MM6_EN3X_BREAK ? 24 : at(0x00, 0xA400 + (unsigned)src);   /* Break Man: bank18 wily_gate_init's HP $18 */
        if (t == MM6_EN3X_BLOCKS) kd->hp = 1;
        if (t == MM6_EN3X_BREAK) snprintf(s_names[s_nk], sizeof s_names[0], "Break Man");
        else if (t == MM6_EN3X_BLOCKS) snprintf(s_names[s_nk], sizeof s_names[0], "Appearing blocks");
        else if (ti && ti->name[0]) snprintf(s_names[s_nk], sizeof s_names[0], "%s", ti->name);
        else snprintf(s_names[s_nk], sizeof s_names[0], "MM3 type $%02X", t);
        kd->name = s_names[s_nk];
        kd->frame = (uint16_t)(MM6_EN3X_FBASE + s_nf); kd->anim = (uint16_t)(MM6_EN3X_ABASE + s_na);
        unsigned f0 = MM6_EN3X_FBASE + s_nf;
        int boss = is_doc(t), nx, x15 = 0;
        uint8_t xids[16];
        /* [H3] routine $53 (mm6_enemies3_magnet.c's $53 variant): beam, post-beam / walk / falling jump
         * (proto_man_*_anim_table + 1), the wall jump and shoot anims the ROM's tya reads ($52's), shot */
        static const uint8_t k_break_anims[7] = {0x99, 0x8A, 0x8C, 0x8F, 0x86, 0x85, 0x73};
        if (t == MM6_EN3X_BREAK) {
            for (int a = 0; a < 7; ++a)
                if (!decode_anim(k_break_anims[a], 0, ec[r], ed[r], f0, 0)) { fprintf(stderr, "[enemies3x] %s: Break Man anim $%02X not decoded\n", g->name, k_break_anims[a]); return 0; }
        } else if (t == 0x57) {                                         /* [H3] Giant Met: its Mets, pellets, explosions */
            static const uint8_t k_gmet_anims[3] = {0x1D, 0x6F, 0x71};    /* (the body is BG: mm6_set3.c) */
            for (int a = 0; a < 3; ++a)
                if (!decode_anim(k_gmet_anims[a], 0, ec[r], ed[r], f0, 0)) { fprintf(stderr, "[enemies3x] %s: Giant Met anim $%02X not decoded\n", g->name, k_gmet_anims[a]); return 0; }
        } else if (boss && (nx = mm6_boss3d_anims(t, xids, 16)) > 0) {  /* [D3] Doc Robots: bank $15, MM3's own tile ids */
            s_ident[s_nk] = 1;
            for (int a = 0; a < nx; ++a)                                 /* ($A0-$FF; mm6_boss3d.c uploads their CHR) */
                if (!decode_anim(xids[a], xids[a] != 0x5B, ec[r], ed[r], f0, 1))   /* ($5B: bank $1A) */ { fprintf(stderr, "[enemies3x] %s: anim $%02X of $%02X not decoded\n", g->name, xids[a], t); return 0; }
        } else if ((nx = mm6_boss3w_anims(t, xids, 16, &x15)) > 0) {      /* [W3a] fortress bosses (mm6_boss3w.c) */
            for (int a = 0; a < nx; ++a)
                if (!decode_anim(xids[a], x15, ec[r], ed[r], f0, 0)) { fprintf(stderr, "[enemies3x] %s: anim $%02X of $%02X not decoded\n", g->name, xids[a], t); return 0; }
        } else if (ti) {
            for (int a = 0; a < ti->nanims; ++a)
                if (!decode_anim(ti->anim[a], boss, ec[r], ed[r], f0, 0)) { fprintf(stderr, "[enemies3x] %s: anim $%02X of $%02X not decoded\n", g->name, ti->anim[a], t); return 0; }
        } else if (!decode_anim(at(0x00, 0xA300 + (unsigned)src), boss, ec[r], ed[r], f0, 0)) {
            fprintf(stderr, "[enemies3x] %s: spawn anim of $%02X not decoded\n", g->name, t); return 0;
        }
        kd->nanims = (uint8_t)(MM6_EN3X_ABASE + s_na - kd->anim);
        unsigned nf = MM6_EN3X_FBASE + s_nf - f0;
        if (!nf) {                                                   /* nothing drawn: one empty frame */
            if (s_nf == MAXF) return 0;
            Mm2Frame *f = &s_frame[s_nf++]; f->spr = (uint16_t)(MM6_EN3X_SBASE + s_ns); f->n = 0; f->dur = 1; nf = 1;
        }
        if (nf > 255) { fprintf(stderr, "[enemies3x] %s: $%02X has %u frames\n", g->name, t, nf); return 0; }
        kd->frames = (uint8_t)nf;
        kroom[g->nkinds] = r;
        s_st[j].kind[g->nkinds++] = (uint16_t)(MM6_EN3X_KBASE + s_nk);
        ++s_nk;
    }
    /* each room's tiles: the kinds placed in it (Break Man: his room) */
    static uint8_t need[MAXR][512];
    memset(need, 0, sizeof need);
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *o = &s_st[j].obj[i];
        if (is_item(o->type)) continue;
        int r = 0;
        while (r + 1 < nr && o->screen > last[r]) ++r;
        for (unsigned kk = 0; kk < g->nkinds; ++kk) {
            const Mm2Kind *kd = &s_kind[s_st[j].kind[kk] - MM6_EN3X_KBASE];
            if (kd->type != o->type || s_ident[kd - s_kind]) continue;   /* [D3] */
            for (unsigned f = 0; f < kd->frames; ++f) {
                const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN3X_FBASE];
                for (unsigned s = 0; s < fr->n; ++s) need[r][s_spr[fr->spr + s - MM6_EN3X_SBASE].chr] = 1;
            }
        }
    }
    (void)kroom;
    int id_of[512], cnt[512];
    for (int o = 0; o < s_noff; ++o) { id_of[o] = -1; cnt[o] = 0; for (int r = 0; r < nr; ++r) cnt[o] += need[r][o]; }
    for (int pass = 0; pass < s_noff; ++pass) {
        int best = -1;                                               /* most shared first, then lowest offset */
        for (int o = 0; o < s_noff; ++o)
            if (id_of[o] < 0 && (best < 0 || cnt[o] > cnt[best] || (cnt[o] == cnt[best] && s_off[o] < s_off[best]))) best = o;
        if (best < 0) break;
        uint8_t used[96] = {0};
        for (int r = 0; r < nr; ++r)
            if (need[r][best]) for (int o = 0; o < s_noff; ++o) if (need[r][o] && id_of[o] >= 0) used[id_of[o] - 0xA0] = 1;
        int id = 0xA0 + pass % 96;                                   /* [W3b] > 96: shared, re-uploaded when drawn (mm6_enemies.c show_tiles3) */
        for (int i = 0; i < 96; ++i) if (!used[i]) { id = 0xA0 + i; break; }
        id_of[best] = id;
    }
    for (int r = 0; r < nr; ++r) {
        Mm2Room *rm = &s_st[j].room[r];
        rm->tiles = (uint16_t)(MM6_EN3X_TBASE + s_nt);
        int n = 0;
        for (int o = 0; o < s_noff; ++o) n += need[r][o];
        if (n > 96) fprintf(stderr, "[enemies3x] %s room %d: %d sprite tiles (> 96): ids shared, re-uploaded when drawn\n", g->name, r, n);
        for (int o = 0; o < s_noff; ++o)
            if (need[r][o] && s_nt < MAXT) { s_tile[s_nt].tile = (uint8_t)id_of[o]; s_tile[s_nt].off = s_off[o]; ++s_nt; rm->ntiles++; }
    }
    for (unsigned kk = k0; kk < s_nk; ++kk) {                       /* sprite chr: the tile ids */
        const Mm2Kind *kd = &s_kind[kk];
        if (s_ident[kk]) continue;                                   /* [D3] */
        for (unsigned f = 0; f < kd->frames; ++f) {
            const Mm2Frame *fr = &s_frame[kd->frame + f - MM6_EN3X_FBASE];
            for (unsigned s = 0; s < fr->n; ++s) { Mm2Spr *sp = &s_spr[fr->spr + s - MM6_EN3X_SBASE]; sp->chr = (uint8_t)(id_of[sp->chr] < 0 ? 0xFF : id_of[sp->chr]); }
        }
    }
    s_st[j].ok = 1;
    if (getenv("MM6X_DEBUG"))
        fprintf(stderr, "[enemies3x] %s: %d rooms, %u objects, %u kinds, %d sprite tiles\n", g->name, nr, g->nobj, g->nkinds, s_noff);
    return 1;
}

int mm6_en3x_build(const uint8_t *mm3)
{
    M = mm3;
    s_nk = s_nf = s_ns = s_na = s_nt = 0;
    int n = 0;
    for (int j = 0; j < NST; ++j) {
        s_st[j].ok = 0;
        if (mm3 && build(MM6X_MM3X_FIRST + j)) ++n;
    }
    if (getenv("MM6X_DEBUG")) fprintf(stderr, "[enemies3x] %u kinds, %u frames, %u sprites, %u anims, %u tiles\n", s_nk, s_nf, s_ns, s_na, s_nt);
    return n;
}
