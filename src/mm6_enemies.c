/* Mega Man 2 and 3 enemies and platforms in the converted MM2 / MM3 stages.
 *
 * Types: MM6 has 30 object type ids with no AI ($42, $7B-$7E, $BA-$BF, $CE,
 * $D7, $DB-$DF, $F4-$FF). In the image their AI entries point at 39:8000
 * (JSR E468 / JMP $8000, MM6's idle coroutine), so with the hook off they
 * are harmless idlers. Stage k's i-th MM2 kind uses k_types[i]; the type in
 * the object list is the kind, so MM6's own spawner places them.
 *
 * Per frame: hook 3F:E482 (the object dispatch, X/$8F = slot). For our types
 * the C AI runs and the hook returns 1 (the continuation is never resumed).
 * State lives in the slot arrays only (savestates, rewind and netplay need
 * nothing more): $060D phase, $0624 timer, $03CE aux, $05B1/$05C8 x speed,
 * $05DF/$05F6 y speed (8.8, + = right / down), $03E5 hp, $042A = 3 once
 * initialised. Player contact, shots, the hit inbox ($056C), solid platforms
 * (class 5), the death explosion with item drop (type $17) are MM6's.
 *
 * Sprites: one 16 KB bank pair per stage (physical 128+2k, alias $60+2k) in
 * MM6's animation format: per kind one frameset per MM2 anim id (held) and
 * one looping all of them. Tiles are MM2's own numbers: MM2 also keeps its
 * enemy tiles at $A0-$FF, loaded per room; the few shared MM2 tiles below $A0
 * get a tile id no enemy of that stage draws (gen_enemy_data.py).
 *
 * CHR/palettes: per MM2 room (screen range) six 256-byte pages to $1A00 and
 * sprite palettes 2-3, uploaded when the camera's page enters another room
 * (hook 3F:E41C, every stage frame) and at stage start (hook 3A:826F, MM6's
 * page loader, which also stops it from reading enemy gfx ids of our types).
 *
 * MM3 stages (crossover 8-15) work the same way with MM3 kinds (one per stage
 * and MM3 type; children use their parent's kind): sprite banks 230+2j
 * (alias $90+2j), and per room exactly the tiles its enemies draw, uploaded
 * from the MM3 CHR-ROM to the ids the generator gave them ($A0-$FF).
 *
 * MM4 stages (crossover 16-23) as MM3: kinds per stage and placed MM4 type
 * (children are spawned as their root parent's kind, which holds their anims),
 * sprite banks 347+2j (alias $C0+2j), rooms = MM4 sections (by MM4 screen; MM6
 * page -> screen through mm6x4_layout), tiles copied from the MM4 PRG (MM4 has
 * CHR-RAM: its sprite tiles are PRG data). A tile id may be shared by boss anims
 * never shown together (and, in the 3 rooms that need more than 96, by the
 * kinds that clash least): when an MM4 object shows a frame, its tiles are
 * written again where CHR-RAM holds another tile (show_tiles).
 *
 * MM1 stages (crossover 32-37) as MM4 / MM5: kinds per stage and MM1 type (children
 * are their own kinds: MM1 children are real MM1 types), sprite banks MM6X_MM1_ENEMIES
 * (aliases $C0+2j, shared with MM4 / MM5), rooms = MM1 rooms split where a CHR stream
 * record changes a page, by MM1 screen (MM6 page = MM1 screen, mm6x1_layout). Tiles are
 * MM1's own sprite CHR numbers as MM1 loads them per room (bulk list, column record
 * pages 8-C, streams), copied from the MM1 PRG (CHR-RAM game); MM1 tiles drawn with
 * sprite palette 0 / 1 (MM6's own rows: colour order 0F 0F light dark against MM1's
 * 0F light dark 0F) get their pixels 1 2 3 turned into 2 3 1. Sprite rows 2-3 are
 * mm6_crossover1.c's (the room's column record, MM1's order, MM1 tiles unchanged).
 * MM1 rules here: damage = plain subtraction from 20 hp (the kind's dmg1 by MM1 weapon
 * id), a 0 entry is still a hit; MM1's death drop roll (05:$BEE9) in MM6's type $17;
 * despawn when off the camera's screen; $FE activate records (pseudo kind $FE) set
 * EN1_ACT on the live objects of their type; the Robot Master's bar fills in MM1's 56
 * frames and its hits use dmg1 with MM1's invulnerability (30 / 63 frames). */
#include "mm6_enemies.h"
#include "mm6_enemies_data.h"
#include "mm6_enemies_ai.h"
#include "mm6_crossover.h"
#include "mm6_crossover4.h"
#include "mm6_crossover5.h"
#include "mm6_crossover1.h"
#include "mm6_weapons.h"
#include "mm6_tanks.h"
#include "mm6_weak.h"
int b2w_part_themed(uint8_t type, uint8_t v);   /* [A] mm6_boss2w.c (its header pulls in the enemy data) */
#include "mm6_boss2w.h"
#include "mm6_wily2.h"
#include "mm6_wily3h.h"
#include "mm6_wily4h.h"
#include "mm6_enemies3x.h"
#include "mm6_enemies4x.h"
#include "mm6_enemies1x.h"
#include "mm6_enemies5x.h"   /* [D5a] MM5 endgame kinds */
#include "mm6_music.h"
#include "cyc_mod.h"
#include "cyc_core.h"
#include "cyc_render.h"   /* [G1] cyc_render_nametable (en_put_cell) */
#include "mod_function_hooks.h"
#include "mod_savestate.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t k_types[30] = {0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD, 0xFE, 0xFF,
                                    0xDB, 0xDC, 0xDD, 0xDE, 0xDF, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
                                    0x7B, 0x7C, 0x7D, 0x7E, 0x42, 0xCE, 0xD7};
#define NSTAGES MM6X_STAGES           /* MM2 0-7, MM3 8-15, MM4 16-23, MM5 24-31, MM1 32-37, MM2 Wily 38-43 */
#define BANK_PHYS(k) (mm6x_is_mm3x(k) ? MM6X_MM3X_ENEMIES + 2u * (unsigned)((k) - MM6X_MM3X_FIRST) \
                      : mm6x_is_wily2(k) ? MM6X_WILY2_ENEMIES + 2u * (unsigned)((k) - MM6X_WILY2_FIRST) \
                      : mm6x_is_mm4x(k) ? MM6X_MM4X_ENEMIES + 2u * (unsigned)((k) - MM6X_MM4X_FIRST) \
                      : mm6x_is_wily1(k) ? MM6X_WILY1_ENEMIES + 2u * (unsigned)((k) - MM6X_WILY1_FIRST) \
                      : mm6x_is_mm5x(k) ? MM6X_MM5X_ENEMIES + 2u * (unsigned)((k) - MM6X_MM5X_FIRST) \
                      : (k) < 8 ? 128u + 2u * (unsigned)(k) : (k) < 16 ? 230u + 2u * (unsigned)((k) - 8) \
                      : (k) < 24 ? MM6X_MM4_ENEMIES + 2u * (unsigned)((k) - 16) : (k) < 32 ? MM6X_MM5_ENEMIES + 2u * (unsigned)((k) - 24) \
                      : MM6X_MM1_ENEMIES + 2u * (unsigned)((k) - 32))
/* MM4, MM5, MM1 and MM2 Wily stage j share the aliases $C0+2j / $C1+2j: they point at the
 * chosen set's banks (mm6_enemies_choose, from mm6_crossover_choose: stage entry, savestate load) */
#define BANK_ALIAS(k) (!mm6x_alias_set(k) ? ((k) < 8 ? 0x60u + 2u * (unsigned)(k) : 0x90u + 2u * (unsigned)((k) - 8)) \
                       : 0xC0u + 2u * (unsigned)mm6x_set_index(k))

/* MM4 weapons (worker W, mm6_weapons.c): MM4 table damage of the selected MM4 weapon's shot
 * byte against an MM4 type (enemy or Robot Master routine type; 0 = tink, $FF = Flash Stopper
 * freeze, -1 = not an MM4 weapon shot), and the selected MM4 weapon as an index into an MM4
 * boss's damage row (Mm2Boss.dmg4: P coil jet marine rain wire balloon dive ring drill dust
 * pharaoh flash skull), -1 = none. Weak stand-ins until mm6_weapons.c has them. */
int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot);
int mm6_weapons_mm4_index(void);
__attribute__((weak)) int mm6_weapons_mm4_damage(int mm4_type, uint8_t shot) { (void)mm4_type; (void)shot; return -1; }
__attribute__((weak)) int mm6_weapons_mm4_index(void) { return -1; }
/* MM5 weapons (worker W, mm6_weapons.c; names agreed for mm6_weapons.h):
 * mm6_weapons_mm5_damage: the MM5 table byte (bank w $A800 + type, bit 7 kept: with Water Wave
 *   or Star Crash it means "deleted outright") of the selected MM5 weapon's shot byte against
 *   MM5 type mm5_type (Robot Master routine types included), -1 = not an MM5 weapon shot;
 * mm6_weapons_mm5_index: the selected MM5 weapon as MM5's weapon id $32 (1 Water Wave, 2 Gyro
 *   Attack, 3 Crystal Eye, 4 Napalm Bomb, 5 Super Arrow, 6 Power Stone, 7 Gravity Hold, 8 Charge
 *   Kick, 9 Star Crash, A Rush Coil, B Rush Jet, C Beat): an index into Mm2Boss.dmg5, -1 = none;
 * mm6_weapons_mm5_letter(i) / _has_letter(i): Beat plate i (0-7 = M E G A M A N V, MM5 B6 sub
 *   $79 + i) picked up / already owned (the plates are placed by this framework).
 * Weak stand-ins until mm6_weapons.c has them. */
int mm6_weapons_mm5_damage(int mm5_type, uint8_t shot);
int mm6_weapons_mm5_index(void);
void mm6_weapons_mm5_letter(int i);
int mm6_weapons_mm5_has_letter(int i);
__attribute__((weak)) int mm6_weapons_mm5_damage(int mm5_type, uint8_t shot) { (void)mm5_type; (void)shot; return -1; }
__attribute__((weak)) int mm6_weapons_mm5_index(void) { return -1; }
__attribute__((weak)) void mm6_weapons_mm5_letter(int i) { (void)i; }
__attribute__((weak)) int mm6_weapons_mm5_has_letter(int i) { (void)i; return 0; }
__attribute__((weak)) int mm6_weapons_mm5_gravity_kill(int slot) { (void)slot; return 0; }
/* MM1 stage gimmicks that are objects (CS, mm6_gimmick1.c): lifts, appearing blocks, pillars */
__attribute__((weak)) AiFn mm6_ai1_gimmick(uint8_t type) { (void)type; return NULL; }

/* MM2 / MM3 / MM4 pickups placed in stages -> MM6's own items (MM4: type $C1, sub-type) */
static int mm6_item(int stage, uint8_t mm2, uint8_t sub)
{
    /* MM5 $B6 (1D:$ADED): $72 E-tank, $73 M-tank (MM6's E-tank object, an M-tank by mm6_tanks.c), $74 / $75 large /
     * small health, $76 / $77 large / small weapon energy, $78 1-UP; $79-$80 Beat plates: ours */
    /* MM1 (05:$BEE9 / the placed pickups): $3D / $3E small weapon / life, $3F / $40 large weapon /
     * life, $41 1-UP; $3C bonus pearls have no MM6 counterpart (left out), MM1 has no E-tank;
     * $42 Magnet Beam is ours (magnet1) */
    int game = mm6x_game_of(stage);
    if (game == 1) switch (mm2) {
    case 0x3D: return 0x49; case 0x3E: return 0x38; case 0x3F: return 0x4A;
    case 0x40: return 0x39; case 0x41: return 0x37;
    default: return -1;
    }
    if (game == 5) switch (mm2 == 0xB6 ? sub : 0) {
    case 0x72: case 0x73: return 0x1D; case 0x74: return 0x39; case 0x75: return 0x38;
    case 0x76: return 0x4A; case 0x77: return 0x49; case 0x78: return 0x37;
    default: return -1;
    }
    if (game == 4) switch (mm2 == 0xC1 ? sub : 0) {
    case 0x1A: return 0x39; case 0x1B: return 0x38; case 0x1C: return 0x4A;
    case 0x1D: return 0x49; case 0x1E: return 0x37; case 0x1F: return 0x1D;
    default: return -1;
    }
    if (game == 3) switch (mm2) {
    case 0x50: return 0x39; case 0x51: return 0x38; case 0x52: return 0x4A;
    case 0x53: return 0x49; case 0x54: return 0x1D; case 0x55: return 0x37;
    default: return -1;
    }
    switch (mm2) {
    case 0x76: return 0x39; case 0x77: return 0x38; case 0x78: return 0x4A;
    case 0x79: return 0x49; case 0x7A: return 0x1D; case 0x7B: return 0x37;
    default: return -1;
    }
}

/* ---- per-stage tables built at install ---------------------------------- */
/* Frameset ids are ours (the AI picks a frameset by address); only ids 0-7 (the boss
 * intro's) are in the bank's $8600/$8700 table that MM6 reads. */
#define NFS 512
typedef struct {
    uint16_t kind[30];                /* stage-local kind -> index into k_mm2_kind */
    int nkinds;
    uint16_t fs_base[30];             /* frameset id of anim 0; + frames = the loop */
    uint16_t fs_ptr[NFS];             /* frameset id -> CPU address in the bank pair */
    uint8_t fs_len[NFS];              /* byte0 & $7F */
    uint8_t fs_empty[NFS];            /* frame with no sprites (draw hidden) */
    uint8_t hitbox[30], hp[30];
    int boss;                         /* stage-local kind of the Robot Master's body, -1 none */
} StageSprites;
static StageSprites s_st[NSTAGES];
static uint8_t s_have[NSTAGES];        /* stage built */
static int s_local_of_type[256];      /* type id -> stage-local kind, -1 = not ours */
static int s_built;
static const uint8_t *s_mm2, *s_mm3, *s_mm4, *s_mm5, *s_mm1;
const uint8_t *en_mm1(void) { return s_mm1; }
const uint8_t *en_mm2(void) { return s_mm2; }
const uint8_t *en_mm3(void) { return s_mm3; }
const uint8_t *en_mm4(void) { return s_mm4; }
const uint8_t *en_mm5(void) { return s_mm5; }
static int game_of(int stage) { return mm6x_game_of(stage); }
/* MM4, MM5 and MM1 stages: pages from a layout (screens), objects that wait for the player */
static int laid_out(int stage) { int g = game_of(stage); return g == 4 || g == 5 || g == 1; }
static int s_room = -1;               /* MM2 room whose CHR/palettes are loaded (savestate) */
/* stage-wide state for the MM3 stage ticks (savestate), cleared when another stage starts */
static uint8_t s_sram[EN_STAGE_RAM], s_sram_stage = 0xFF;
uint8_t *en_stage_ram(void) { return s_sram; }
static uint8_t s_die[2][4];
/* MM6 items an MM1 death may drop (MM1 05:$BEE9 -> MM6): $49 small / $4A large weapon energy,
 * $38 small / $39 large life, $37 1-UP; their AI entry and sprite bank (as s_die) */
static const uint8_t k_drop1[5] = {0x49, 0x38, 0x4A, 0x39, 0x37};
static uint8_t s_drop1[5][4];
/* Small explosion (fates 5 / 6): MM6's enemy-death burst, type $17's frameset 9 of
 * sprite bank $20 (10 frames), shown without $17's item drop; or the kind's MM3 $71.
 * The exploding object stays our type with O_FLAGS bit 4 set (MM6 masks bits 2-4
 * out of OAM attributes and never tests them); O_TIMER counts its frames. */
enum { EXPL_FLAG = 0x10, EXPL_BANK = 0x20, EXPL_FS = 9, EXPL_LEN = 10 };
static uint16_t s_expl_ptr;
static uint8_t s_expl_len;
/* MM2's ent_child_hp: hp per stage-list index of the kinds that keep it (s_keep_hp:
 * placed in MM2's secondary list and weapon-collidable in MM2's entity_flags_table,
 * bank $0F $D805, bit 1). hp + 1, 0 = none kept. Savestate; cleared by MM6's stage
 * setup (3E:CE4A, which also clears its "gone" bits $0650-$066F). */
static uint8_t s_list_hp[128];
static uint32_t s_keep_hp[MM6X_STAGES];
static int s_trace;                  /* MM6_ENEMY_TRACE=1: log spawns and removals */           /* type $17 / $25: AI lo, hi, bank, sprite bank */

/* ---- MM2 Wily stages (crossover 38-43) -------------------------------------
 * Not in the generated data: built at install from the player's MM2 PRG. A Wily stage's data
 * bank (MM2 stage & 7) is the Robot Master stage's. Rooms: MM2's from checkpoint slot 3 (first
 * room $BB30 + 3, first screen $BB06 + 3) to the first room without an exit, MM6 page = MM2
 * screen - first screen (as mm6_crossover.c's converter). Each room's six enemy CHR pages and
 * sprite palettes 2-3: its overlay record ($B42C[room] into $B460: 6 x (page, bank), then the
 * 6 colours; an all-$FF record uploads nothing, so the room keeps the previous room's).
 * Placements: the entries of the primary ($B600 screen / $B700 x / $B800 y / $B900 type) and
 * secondary ($BA00 / $BA40 / $BA80 / $BAC0) lists, shared with the Robot Master stage (sorted
 * by screen, ended by screen $FF), on the Wily stage's screens; Mm2Obj.screen holds the MM6
 * page. Kinds: the placed types but those MM6 draws itself, with their children (the
 * generator's NOT_DRAWN and CHILDREN); the shared MM2 tiles below $A0 get tile ids the way
 * the generator gives them (per room, the highest id none of the room's kinds draws). */
#define NWILY MM6X_WILY2_STAGES
#define WILY_OBJ 128
#define WILY_ROOMS 32
typedef struct {
    Mm2Stage def;
    Mm2Obj obj[WILY_OBJ];
    Mm2Room room[WILY_ROOMS];
    uint16_t kind[30];
    char name[8];
    int first;                        /* MM2 screen of MM6 page 0 */
    uint8_t skipped[256];             /* placed types left out (no kind or no AI), for the report */
} WilyData;
static WilyData s_wily[NWILY];
#define WILY_NONE 0xFFFFFFFFu         /* Mm2Room.page[0]: an all-$FF overlay record (nothing to upload) */
/* [S3] MM3's endgame stages (44-54): mm6_enemies3x.c, built at install like the MM2 Wily stages */
static const Mm2Stage *stage_def(int stage)
{
    return mm6x_is_mm5x(stage) ? mm6_en5x_stage(stage) : /* [D5a] */ mm6x_is_wily1(stage) ? mm6_en1x_stage(stage) : mm6x_is_mm4x(stage) ? mm6_en4x_stage(stage) : mm6x_is_mm3x(stage) ? mm6_en3x_stage(stage) : mm6x_is_wily2(stage) ? &s_wily[stage - MM6X_WILY2_FIRST].def : &k_mm2_stage[stage];
}
static const Mm2Obj *obj_of(int stage, unsigned i)
{
    return mm6x_is_mm5x(stage) ? mm6_en5x_obj(stage, i) : /* [D5a] */ mm6x_is_wily1(stage) ? mm6_en1x_obj(stage, i) : mm6x_is_mm4x(stage) ? mm6_en4x_obj(stage, i) : mm6x_is_mm3x(stage) ? mm6_en3x_obj(stage, i) :
           mm6x_is_wily2(stage) ? &s_wily[stage - MM6X_WILY2_FIRST].obj[i] : &k_mm2_obj[k_mm2_stage[stage].obj + i];
}
static const Mm2Room *room_def(int stage, unsigned r)
{
    return mm6x_is_mm5x(stage) ? mm6_en5x_room(stage, r) : /* [D5a] */ mm6x_is_wily1(stage) ? mm6_en1x_room(stage, r) : mm6x_is_mm4x(stage) ? mm6_en4x_room(stage, r) : mm6x_is_mm3x(stage) ? mm6_en3x_room(stage, r) :
           mm6x_is_wily2(stage) ? &s_wily[stage - MM6X_WILY2_FIRST].room[r] : &k_mm2_room[k_mm2_stage[stage].room + r];
}
static unsigned stage_kind(int stage, unsigned i)
{
    return mm6x_is_mm5x(stage) ? mm6_en5x_stage_kind(stage, i) : /* [D5a] */ mm6x_is_wily1(stage) ? mm6_en1x_stage_kind(stage, i) : mm6x_is_mm4x(stage) ? mm6_en4x_stage_kind(stage, i) : mm6x_is_mm3x(stage) ? mm6_en3x_stage_kind(stage, i) :
           mm6x_is_wily2(stage) ? s_wily[stage - MM6X_WILY2_FIRST].kind[i] : k_mm2_stage_kind[k_mm2_stage[stage].kind + i];
}
/* the stage's Robot Master row (the Wily stages have none yet: an empty row, body $FF) */
static const Mm2Boss k_no_boss = {0xFF, 0, 0, 0, 0, 0, {{0}}, 0, 0, 0, {0}, {0}, {0}, {0}, 0};
static const Mm2Boss *boss_def(int stage) { return stage >= 0 && stage < (int)(sizeof k_mm2_boss / sizeof k_mm2_boss[0]) ? &k_mm2_boss[stage] : &k_no_boss; }

/* [B] generated kinds, then MM2's Wily-only kinds built at install (mm6_boss2w.c) */
#define NK_STATIC (sizeof k_mm2_kind / sizeof k_mm2_kind[0])
#define NF_STATIC (sizeof k_mm2_frame / sizeof k_mm2_frame[0])
#define NS_STATIC (sizeof k_mm2_spr / sizeof k_mm2_spr[0])
static const Mm2Kind *KIND(unsigned i) { return i < NK_STATIC ? &k_mm2_kind[i] : i >= MM6_EN5X_KBASE ? mm6_en5x_kind(i) : i >= MM6_EN1X_KBASE ? mm6_en1x_kind(i) : i >= MM6_EN4X_KBASE ? mm6_en4x_kind(i) : i >= MM6_EN3X_KBASE ? mm6_en3x_kind(i) : mm6_boss2w_kind(i - (unsigned)NK_STATIC); }
static const Mm2Frame *FRAME(unsigned i) { return i < NF_STATIC ? &k_mm2_frame[i] : i >= MM6_EN5X_FBASE ? mm6_en5x_frame(i) : i >= MM6_EN1X_FBASE ? mm6_en1x_frame(i) : i >= MM6_EN4X_FBASE ? mm6_en4x_frame(i) : i >= MM6_EN3X_FBASE ? mm6_en3x_frame(i) : mm6_boss2w_frm(i); }
static const Mm2Spr *SPR(unsigned i) { return i < NS_STATIC ? &k_mm2_spr[i] : i >= MM6_EN5X_SBASE ? mm6_en5x_spr(i) : i >= MM6_EN1X_SBASE ? mm6_en1x_spr(i) : i >= MM6_EN4X_SBASE ? mm6_en4x_spr(i) : i >= MM6_EN3X_SBASE ? mm6_en3x_spr(i) : mm6_boss2w_spr(i); }
/* [S3] anims and room tiles: generated, then mm6_enemies3x.c's */
static const Mm2Anim *ANIM(unsigned i) { return i >= MM6_EN5X_ABASE ? mm6_en5x_anim(i) : /* [D5a] */ i >= MM6_EN1X_ABASE ? mm6_en1x_anim(i) : i >= MM6_EN4X_ABASE ? mm6_en4x_anim(i) : i >= MM6_EN3X_ABASE ? mm6_en3x_anim(i) : &k_mm2_anim[i]; }   /* [S4] MM4 endgame */
static const Mm2Tile *TILE(unsigned i) { return i >= MM6_EN5X_TBASE ? mm6_en5x_tile(i) : /* [D5a] */ i >= MM6_EN1X_TBASE ? mm6_en1x_tile(i) : i >= MM6_EN4X_TBASE ? mm6_en4x_tile(i) : i >= MM6_EN3X_TBASE ? mm6_en3x_tile(i) : &k_mm2_tile[i]; }
static const Mm2Kind *kind_of(int stage, int local) { return KIND(s_st[stage].kind[local]); }
static int local_of_mm2(int stage, uint8_t mm2)
{
    for (int i = 0; i < s_st[stage].nkinds; ++i) if (kind_of(stage, i)->type == mm2) return i;
    return -1;
}

/* Which MM2 kinds have an AI here (others are left out of the lists). */
static int has_ai_in(int stage, uint8_t type);
static AiFn ai_for(uint8_t mm2);
/* MM4 / MM5 stages: the layout (MM6 pages <- game screens), and the MM6 page of a screen */
static const M4Layout *layout_of(int stage)
{
    int g = game_of(stage);
    return g == 1 ? mm6x1_layout(mm6x_mm1_stage(stage)) : g == 5 ? mm6x5_layout(mm6x_mm5_stage(stage)) : g == 4 ? mm6x4_layout(mm6x_mm4_stage(stage)) : NULL;   /* [S4] */
}
static int page_of_screen(int stage, int screen)
{
    const M4Layout *L = layout_of(stage);
    if (!L) return screen;
    if (game_of(stage) == 4) return screen < 64 ? L->page_of[screen] : -1;
    for (int p = 0; p < L->pages; ++p) if ((uint8_t)L->screen[p] == screen) return p;   /* MM5: screens up to 95 */
    return -1;
}

/* tank kind of each entry of the last mm6_enemies_entries call (mm6_tanks.c: 0 E / none, 1 W, 2 M) */
static uint8_t s_entry_tank[256];
int mm6_enemies_entry_tank(int i) { return i >= 0 && i < 256 ? s_entry_tank[i] : 0; }
int mm6_enemies_entries(int stage, uint8_t *page, uint8_t *x, uint8_t *y, uint8_t *type, int cap)
{
    if (!s_built || stage < 0 || stage >= NSTAGES || !s_have[stage]) return 0;
    const Mm2Stage *g = stage_def(stage);
    const M4Layout *L = layout_of(stage);
    if (laid_out(stage) && !L) return 0;
    int n = 0;
    for (unsigned i = 0; i < g->nobj && n < cap; ++i) {
        const Mm2Obj *o = obj_of(stage, i);
        int pg = o->screen;
        if (L && (pg = page_of_screen(stage, o->screen)) < 0) continue;   /* MM4 / MM5 screen not converted */
        int t = mm6_item(stage, o->type, o->secondary), tk = t >= 0 ? mm6_tanks_placed(stage, (int)i, o->type, o->secondary) : 0;
        if (tk) t = 0x1D;                                   /* W / M tanks are MM6's E-tank object */
        if (t < 0) {
            if (game_of(stage) == 4 && o->type == 0xC1) continue;
            if (game_of(stage) == 5 && o->type == 0xB6 && (o->secondary < 0x79 || o->secondary > 0x80)) continue;
            int local = local_of_mm2(stage, o->type);
            if (local < 0 || !has_ai_in(stage, o->type)) continue;
            t = k_types[local];
        }
        /* insert sorted by (page, x): MM2's secondary list (items) follows the primary */
        int j = n++;
        while (j > 0 && (page[j - 1] > pg || (page[j - 1] == pg && x[j - 1] > o->x))) {
            page[j] = page[j - 1]; x[j] = x[j - 1]; y[j] = y[j - 1]; type[j] = type[j - 1];
            if (j < 256) s_entry_tank[j] = s_entry_tank[j - 1];
            --j;
        }
        page[j] = (uint8_t)pg; x[j] = o->x; y[j] = o->y; type[j] = (uint8_t)t;
        if (j < 256) s_entry_tank[j] = (uint8_t)tk;
    }
    return n;
}

/* Top Y of MM2's boss shutters (type $2F, two 16x32 halves; Y is the half's centre). */
int mm6_enemies_door_top(int stage)
{
    int top = 0x100;
    if (stage >= 0 && stage < 8)
        for (unsigned i = 0; i < k_mm2_stage[stage].nobj; ++i) {
            const Mm2Obj *o = &k_mm2_obj[k_mm2_stage[stage].obj + i];
            if (o->type == 0x2F && o->y - 15 < top) top = o->y - 15;
        }
    return top > 0xFF ? 0x60 : top & 0xF0;
}

/* ---- sprite banks ------------------------------------------------------- */
static uint8_t *bank_at(uint8_t *img, unsigned k, unsigned addr) { return img + BANK_PHYS(k) * 0x2000u + (addr - 0x8000u); }

static uint8_t s_hbw[0x69], s_hbh[0x69];   /* MM6 hitbox half sizes (3F:F7DC / F845) */
static int nearest_hitbox(const uint8_t *img, int w, int h)
{
    const uint8_t *hw = img + 0x7F7DC, *hh = img + 0x7F845;
    memcpy(s_hbw, hw, sizeof s_hbw); memcpy(s_hbh, hh, sizeof s_hbh);
    int best = 0x05, bd = 1 << 30;
    for (int i = 0; i < 0x69; ++i) {
        if (i == 0x00 || i == 0x19 || i == 0x4D) continue;    /* the player's; 127-wide bars */
        int d = abs(hw[i] - w / 2) + abs(hh[i] - h / 2);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static int same_frame(const Mm2Frame *a, const Mm2Frame *b)
{
    if (a->n != b->n) return 0;
    for (unsigned i = 0; i < a->n; ++i) {
        const Mm2Spr *p = SPR(a->spr + i), *q = SPR(b->spr + i);   /* [S4] (MM4 endgame sprites too) */
        if (p->y != q->y || p->x != q->x || p->chr != q->chr || p->attr != q->attr) return 0;
    }
    return 1;
}
/* Crossover balance (not from the games): MM1 and MM2 have more enemies that die to one plain
 * shot than MM3-MM5 (about 50% against 30%), so the full charge rarely mattered there. These
 * kinds take this many plain buster shots instead (a full charge still kills them in one).
 * MM2: the kind's hp (its MM2 weapons keep MM2's hit counts); MM1: the buster's damage
 * ceil(20 / hits), so MM1's weapons keep their table damage. Fodder (Bunby Heli, Telly,
 * Batton, Mets, swarms) stays at one shot. */
static const struct { uint8_t game, type, hits; } k_buster_hits[] = {
    {1, 0x0A, 2},                                                  /* Mambu */
    {1, 0x0B, 2}, {1, 0x17, 2}, {1, 0x22, 2}, {1, 0x23, 2},        /* Blaster (each facing) */
    {1, 0x07, 2},                                                  /* Pepe */
    {1, 0x31, 2},                                                  /* Changkey */
    {1, 0x06, 2}, {1, 0x2A, 2},                                    /* Watcher (closed, open) */
    {2, 0x0A, 2},                                                  /* Tanishi (shelled) */
    {2, 0x2A, 2},                                                  /* Pierobot */
    {2, 0x31, 3},                                                  /* Blocky */
    {2, 0x38, 2},                                                  /* Pipi */
    {2, 0x45, 2},                                                  /* Petit Goblin */
};
static int buster_hits(const Mm2Kind *kd)
{
    for (unsigned i = 0; i < sizeof k_buster_hits / sizeof k_buster_hits[0]; ++i)
        if (k_buster_hits[i].game == kd->game && k_buster_hits[i].type == kd->type) return k_buster_hits[i].hits;
    return 0;
}
/* MM1: the buster's damage to a kind (its dmg1[0], or the balance above) */
static int buster1(const Mm2Kind *kd)
{
    int n = buster_hits(kd);
    return n && kd->dmg1[0] ? (kd->hp + n - 1) / n : kd->dmg1[0];
}

static int build_stage(uint8_t *img, unsigned k)
{
    const Mm2Stage *g = stage_def((int)k);
    StageSprites *st = &s_st[k];
    memset(bank_at(img, k, 0x8000), 0, 0x4000);
    st->nkinds = 0;
    /* frameset ids 0-7 are kept free: MM6's boss intro object ($93) shows ids
     * F1FC[0] (falling) and F204[0] (pose) from slot 8's sprite bank */
    unsigned at = 0x8800, sid = 0, fsid = 8;
    #define PUT(v) (*bank_at(img, k, at++) = (uint8_t)(v))
    for (unsigned i = 0; i < g->nkinds; ++i) {
        if (st->nkinds == 30) { fprintf(stderr, "[enemies] %s: more than 30 kinds\n", g->name); return 0; }
        int ki = (int)stage_kind((int)k, i);
        const Mm2Kind *kd = KIND((unsigned)ki);
        int local = st->nkinds++;
        st->kind[local] = (uint16_t)ki;
        st->hitbox[local] = (uint8_t)nearest_hitbox(img, kd->hit_w, kd->hit_h);
        if (kd->game >= 3 || kd->game == 1) st->hp[local] = kd->hp >= 0x7F ? 0x7F : kd->hp;   /* MM3-MM5 hp; $7F: cannot be hurt; MM1 20 */
        else {
            unsigned hits = kd->buster ? (20u + 2u * kd->buster - 1u) / (2u * kd->buster) : 4u;
            if (kd->buster && buster_hits(kd)) hits = (unsigned)buster_hits(kd);   /* crossover balance */
            st->hp[local] = (uint8_t)(hits ? hits - 1 : 0);
        }
        int dup = -1;                     /* MM4: a kind with the same frames (Ring's bridges) shares them */
        for (int l = 0; l < local && kd->game == 4; ++l)
            if (kind_of((int)k, l)->frame == kd->frame) dup = l;
        if (dup >= 0) { st->fs_base[local] = st->fs_base[dup]; continue; }
        if (fsid + kd->frames + 1 > NFS) { fprintf(stderr, "[enemies] %s: too many frames\n", g->name); return 0; }
        st->fs_base[local] = (uint16_t)fsid;
        uint8_t sid_of[256];              /* sprite id of each frame (kd->frames < 256) */
        for (unsigned a = 0; a < kd->frames; ++a) {
            const Mm2Frame *fr = FRAME(kd->frame + a);
            unsigned n = fr->n ? fr->n : 1;
            /* MM4: a frame equal to an earlier one of the kind (MM4 anims repeat their
             * records, e.g. the pillar's $0C) shares its sprite id */
            int same = -1;
            for (unsigned b = 0; b < a && kd->game == 4 && same < 0; ++b) if (same_frame(fr, FRAME(kd->frame + b))) same = (int)b;
            if (same >= 0) {
                sid_of[a] = sid_of[same];
                uint16_t fs = (uint16_t)at;
                st->fs_ptr[fsid + a] = fs; st->fs_len[fsid + a] = 2; st->fs_empty[fsid + a] = !fr->n;
                if (fsid + a < 256) { *bank_at(img, k, 0x8600 + fsid + a) = (uint8_t)fs; *bank_at(img, k, 0x8700 + fsid + a) = (uint8_t)(fs >> 8); }
                PUT(2); PUT(sid_of[a]); PUT(255);
                continue;
            }
            if (sid >= 256) { fprintf(stderr, "[enemies] %s: too many frames\n", g->name); return 0; }
            sid_of[a] = (uint8_t)sid;
            /* coords [dy, dx]; sprite [count-1][coord id][tile, attr]... */
            *bank_at(img, k, 0x8400 + sid) = (uint8_t)at; *bank_at(img, k, 0x8500 + sid) = (uint8_t)(at >> 8);
            for (unsigned s = 0; s < n; ++s) {
                if (fr->n) { PUT(SPR(fr->spr + s)->y); PUT(SPR(fr->spr + s)->x); }
                else { PUT(0); PUT(0); }
            }
            *bank_at(img, k, 0x8000 + sid) = (uint8_t)at; *bank_at(img, k, 0x8200 + sid) = (uint8_t)(at >> 8);
            PUT(n - 1); PUT(sid);
            for (unsigned s = 0; s < n; ++s) {
                uint8_t tile = 0xA0, attr = 0;
                if (fr->n) {
                    const Mm2Spr *sp = SPR(fr->spr + s);
                    tile = sp->chr; attr = sp->attr;
                    if (tile < 0xA0 && kd->game == 2) {
                        unsigned l = 0;
                        while (l < g->nlow && g->low[l].chr != tile) ++l;
                        tile = l < g->nlow ? g->low[l].tile : 0xA0;
                    }
                }
                PUT(tile); PUT(attr);
            }
            /* single frame, held */
            uint16_t fs = (uint16_t)at;
            st->fs_ptr[fsid + a] = fs; st->fs_len[fsid + a] = 2; st->fs_empty[fsid + a] = !fr->n;
            if (fsid + a < 256) { *bank_at(img, k, 0x8600 + fsid + a) = (uint8_t)fs; *bank_at(img, k, 0x8700 + fsid + a) = (uint8_t)(fs >> 8); }
            PUT(2); PUT(sid); PUT(255);
            ++sid;
            if (at > 0xBF00) { fprintf(stderr, "[enemies] %s: sprite bank full\n", g->name); return 0; }
        }
        /* all anim ids, looping with MM2's durations */
        unsigned loop = fsid + kd->frames;
        uint16_t fs = (uint16_t)at;
        st->fs_ptr[loop] = fs; st->fs_len[loop] = (uint8_t)(2 * kd->frames); st->fs_empty[loop] = 0;
        if (loop < 256) { *bank_at(img, k, 0x8600 + loop) = (uint8_t)fs; *bank_at(img, k, 0x8700 + loop) = (uint8_t)(fs >> 8); }
        PUT(2 * kd->frames);
        for (unsigned a = 0; a < kd->frames; ++a) { PUT(sid_of[a]); PUT(FRAME(kd->frame + a)->dur); }
        fsid = loop + 1;
        if (at > 0xBF00) { fprintf(stderr, "[enemies] %s: sprite bank full\n", g->name); return 0; }
    }
    /* Boss intro: falling = body anim 0 held; pose = anims 0..pose with MM2's
     * durations, then the pose held (MM2's entrance, boss_entrance_ai).
     * MM3: the intro anim's states 0..pose (robot_master_intro); MM4 the same
     * (the intro shell's anim $44+stage, held at state 5); MM5 / MM1 the same (MM1: the
     * one-shot intro anim, 7:ED91[stage], held at its pose state). */
    st->boss = -1;
    for (int l = 0; l < st->nkinds && !mm6x_is_wily2((int)k) && k < sizeof k_mm2_boss / sizeof k_mm2_boss[0]; ++l)   /* (Wily, [S3] MM3 endgame: no boss kinds yet) */
        if (kind_of((int)k, l)->type == k_mm2_boss[k].body && kind_of((int)k, l)->game == game_of((int)k)) st->boss = l;
    if (st->boss >= 0) {
        const Mm2Kind *kd = kind_of((int)k, st->boss);
        #define SID_OF(a) (*bank_at(img, k, st->fs_ptr[st->fs_base[st->boss] + (a)] + 1u))   /* [2][sid][255] */
        uint8_t fall = img[0x7E000 + 0x11FC], pose = img[0x7E000 + 0x1204];
        unsigned n = k_mm2_boss[k].pose < kd->frames ? k_mm2_boss[k].pose : kd->frames - 1u;
        unsigned f0 = 0;                                   /* frame index of the intro's first state */
        if (game_of((int)k) != 2) {
            const Mm2Anim *a = NULL;
            for (unsigned i = 0; i < kd->nanims; ++i)
                if (ANIM(kd->anim + i)->id == k_mm2_boss[k].intro) a = ANIM(kd->anim + i);
            if (!a) { fprintf(stderr, "[enemies] %s: no intro anim\n", g->name); return 0; }
            f0 = a->first;
            n = k_mm2_boss[k].pose < a->n ? k_mm2_boss[k].pose : a->n - 1u;
        }
        if (fall > 7 || pose > 7) { fprintf(stderr, "[enemies] boss intro frameset ids not free\n"); return 0; }
        uint16_t fs = (uint16_t)at;
        *bank_at(img, k, 0x8600 + fall) = (uint8_t)fs; *bank_at(img, k, 0x8700 + fall) = (uint8_t)(fs >> 8);
        PUT(2); PUT(SID_OF(f0)); PUT(255);
        fs = (uint16_t)at;
        *bank_at(img, k, 0x8600 + pose) = (uint8_t)fs; *bank_at(img, k, 0x8700 + pose) = (uint8_t)(fs >> 8);
        PUT(2 * (n + 2));
        for (unsigned a = 0; a <= n; ++a) { PUT(SID_OF(f0 + a)); PUT(k_mm2_frame[kd->frame + f0 + a].dur); }
        PUT(SID_OF(f0 + n)); PUT(255);
        #undef SID_OF
        if (at > 0xBF00) { fprintf(stderr, "[enemies] %s: sprite bank full\n", g->name); return 0; }
    }
    #undef PUT
    return 1;
}

/* The MM2 types MM6 draws itself or the converter makes terrain (gen_enemy_data.py NOT_DRAWN),
 * and the objects an MM2 enemy creates (its CHILDREN): (parent, child) */
static const uint8_t k_not_drawn2[] = {0x06, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0x2D, 0x2F};
static const uint8_t k_children2[][2] = {
    {0x02, 0x01}, {0x03, 0x04}, {0x07, 0x08}, {0x0A, 0x0B}, {0x0C, 0x0D}, {0x14, 0x15}, {0x17, 0x18},
    {0x1C, 0x19}, {0x1C, 0x1A}, {0x1C, 0x1B}, {0x1C, 0x2E}, {0x19, 0x1B}, {0x1E, 0x1F}, {0x21, 0x22},
    {0x23, 0x24}, {0x2A, 0x29}, {0x2B, 0x2C}, {0x30, 0x52}, {0x31, 0x32}, {0x31, 0x33}, {0x37, 0x38},
    {0x38, 0x3A}, {0x3A, 0x3B}, {0x3A, 0x3C}, {0x3E, 0x3D}, {0x3D, 0x3F}, {0x40, 0x44}, {0x40, 0x45},
    {0x41, 0x44}, {0x41, 0x45}, {0x47, 0x48}, {0x47, 0x49}, {0x34, 0x35}, {0x4B, 0x4D}, {0x4C, 0x4D},
    {0x4E, 0x35}, {0x4E, 0x4F}, {0x4F, 0x35}, {0x50, 0x51},
    {0x8B, 0x6D}, {0x6D, 0x6E}, {0x8D, 0x6F}, {0x72, 0x74}, {0x73, 0x74},   /* [A] Wily 4 / 6 (mm6_boss2w.h) */
    {0x8C, 0x6B}, {0x8C, 0x6C}, {0x8C, 0xB0}, {0x8C, 0xB1}, {0x8C, 0xB2}};   /* [M] Wily 5's Wily Machine */
/* the types in set[] plus their children (closure) */
static void close_children(uint8_t set[256])
{
    for (int more = 1; more; ) {
        more = 0;
        for (unsigned i = 0; i < sizeof k_children2 / sizeof k_children2[0]; ++i)
            if (set[k_children2[i][0]] && !set[k_children2[i][1]]) { set[k_children2[i][1]] = 1; more = 1; }
    }
}
static int mm2_kind_index(uint8_t type)
{
    for (unsigned i = 0; i < NK_STATIC + mm6_boss2w_nkinds(); ++i)
        if (KIND(i)->game == 2 && KIND(i)->type == type) return (int)i;
    return -1;
}
/* the MM2 tiles a kind draws */
static void kind_tiles(int ki, uint8_t used[256])
{
    const Mm2Kind *kd = KIND((unsigned)ki);
    for (unsigned a = 0; a < kd->frames; ++a) {
        const Mm2Frame *fr = FRAME(kd->frame + a);
        for (unsigned i = 0; i < fr->n; ++i) used[SPR(fr->spr + i)->chr] = 1;
    }
}
static int build_wily(int k)
{
    WilyData *d = &s_wily[k - MM6X_WILY2_FIRST];
    memset(d, 0, sizeof *d);
    snprintf(d->name, sizeof d->name, "wily%d", k - MM6X_WILY2_FIRST + 1);
    d->def.name = d->name;
    if (!s_mm2) return 0;
    unsigned bank = (unsigned)mm6x_mm2_stage(k) & 7u;
    #define AT(a) s_mm2[bank * 0x4000u + ((a) - 0x8000u)]
    /* rooms (as mm6_crossover.c mm2_rooms) */
    int first = AT(0xBB06u + 3), screen = 0, nrooms = 0;
    const uint32_t *prev = NULL; const uint8_t *prev_pal = NULL;
    for (unsigned r = AT(0xBB30u + 3); r < 44 && nrooms < WILY_ROOMS; ++r) {
        uint8_t f = AT(0xB400u + r);
        int xr = mm6x_wily5_room(k, screen);               /* [H] Wily 5's Wily Machine pages: rooms $14 / $15 */
        if (xr >= 0) { f = 0; r = (unsigned)xr; }
        Mm2Room *rm = &d->room[nrooms++];
        rm->first = (uint8_t)screen; rm->last = (uint8_t)(screen + (f & 0x1F));
        screen = rm->last + 1;
        unsigned rec = 0xB460u + AT(0xB42Cu + r);
        int none = 1;
        for (int i = 0; i < 18; ++i) none &= AT(rec + (unsigned)i) == 0xFF;
        if (none) {                                        /* nothing uploaded: the previous room's */
            if (prev) { memcpy(rm->page, prev, sizeof rm->page); memcpy(rm->pal, prev_pal, sizeof rm->pal); }
            else rm->page[0] = WILY_NONE;
        } else {
            for (int p = 0; p < 6; ++p) {
                unsigned pg = AT(rec + 2u * (unsigned)p), b = AT(rec + 2u * (unsigned)p + 1);
                rm->page[p] = pg >= 0x80 && pg < 0xC0 && b < 0x0F ? b * 0x4000u + ((pg << 8) - 0x8000u) : 0;
            }
            for (int i = 0; i < 6; ++i) rm->pal[i / 3][i % 3] = AT(rec + 12u + (unsigned)i) & 0x3F;
        }
        prev = rm->page; prev_pal = &rm->pal[0][0];
        if (!(f & 0xE0) && mm6x_wily5_room(k, screen) < 0) break;
    }
    int pages = screen;
    if (!nrooms || pages > 32) return 0;
    d->first = first;
    d->def.nrooms = (uint16_t)nrooms;
    /* placements: primary then secondary list, the entries on this stage's screens */
    static const uint16_t list[2][4] = {{0xB600, 0xB700, 0xB800, 0xB900}, {0xBA00, 0xBA40, 0xBA80, 0xBAC0}};
    uint8_t placed[256] = {0};
    for (int l = 0; l < 2; ++l)
        for (unsigned i = 0; i < (l ? 0x40u : 0x100u); ++i) {
            int sc = AT(list[l][0] + i);
            if (sc == 0xFF) break;
            int pg = -1;                                      /* [H] the MM6 page showing MM2 screen sc */
            for (int q = 0; q < pages && pg < 0; ++q) if (mm6x_mm2_screen(s_mm2, k, q) == sc) pg = q;
            if (pg < 0 || d->def.nobj >= WILY_OBJ) continue;
            Mm2Obj *o = &d->obj[d->def.nobj++];
            o->screen = (uint8_t)pg; o->x = AT(list[l][1] + i); o->y = AT(list[l][2] + i);
            o->type = AT(list[l][3] + i); o->secondary = (uint8_t)l;
            mm6_boss2w_place(k, o->type, &o->x);              /* [B] */
            placed[o->type] = 1;
        }
    {   /* [B] the fortress boss's controller on its page (Wily 2 / 3) */
        uint8_t pg, ox, oy, ot;
        if (mm6_boss2w_inject(k, &pg, &ox, &oy, &ot) && d->def.nobj < WILY_OBJ) {
            Mm2Obj *o = &d->obj[d->def.nobj++];
            o->screen = pg; o->x = ox; o->y = oy; o->type = ot; o->secondary = 0;
            placed[ot] = 1;
        }
        if (mm6_wily2_inject(k, &pg, &ox, &oy, &ot) && d->def.nobj < WILY_OBJ) {   /* [H] Wily 5's Wily Machine */
            Mm2Obj *o = &d->obj[d->def.nobj++];
            o->screen = pg; o->x = ox; o->y = oy; o->type = ot; o->secondary = 0;
            placed[ot] = 1;
        }
    }
    #undef AT
    /* kinds: the placed types but MM6's own, their children */
    uint8_t set[256];
    memcpy(set, placed, sizeof set);
    mm6_boss2w_kinds_of(k, set);                          /* [B] fortress boss parts */
    for (unsigned i = 0; i < sizeof k_not_drawn2; ++i) set[k_not_drawn2[i]] = 0;
    close_children(set);
    for (int t = 0; t < 256; ++t) {
        int ki = set[t] ? mm2_kind_index((uint8_t)t) : -1;
        if (ki < 0) continue;
        if (d->def.nkinds == 30) break;
        d->kind[d->def.nkinds++] = (uint16_t)ki;
    }
    for (unsigned i = 0; i < d->def.nobj; ++i) {           /* left out: no MM6 item, no kind or no AI */
        uint8_t t = d->obj[i].type;
        int have = mm6_item(k, t, 0) >= 0;
        for (unsigned j = 0; j < d->def.nkinds && !have; ++j) have = KIND(d->kind[j])->type == t && ai_for(t) != NULL;
        if (!have) for (unsigned j = 0; j < sizeof k_not_drawn2; ++j) have |= t == k_not_drawn2[j];   /* terrain (Crash walls, doors) */
        if (!have && d->skipped[t] < 255) ++d->skipped[t];
    }
    /* shared MM2 tiles (< $A0): their PRG offsets as the Robot Master stages have them */
    uint32_t low_off[0xA0] = {0};
    for (int st = 0; st < 8; ++st)
        for (unsigned l = 0; l < k_mm2_stage[st].nlow; ++l)
            if (k_mm2_stage[st].low[l].chr < 0xA0) low_off[k_mm2_stage[st].low[l].chr] = k_mm2_stage[st].low[l].off;
    uint8_t all[256] = {0}, room_tiles[WILY_ROOMS][256], taken[WILY_ROOMS][256];
    memset(room_tiles, 0, sizeof room_tiles); memset(taken, 0, sizeof taken);
    for (unsigned j = 0; j < d->def.nkinds; ++j) kind_tiles(d->kind[j], all);
    for (int r = 0; r < nrooms; ++r) {
        uint8_t rk[256] = {0};
        for (unsigned i = 0; i < d->def.nobj; ++i)
            if (d->obj[i].screen >= d->room[r].first && d->obj[i].screen <= d->room[r].last) rk[d->obj[i].type] = 1;
        close_children(rk);
        for (unsigned j = 0; j < d->def.nkinds; ++j) if (rk[KIND(d->kind[j])->type]) kind_tiles(d->kind[j], room_tiles[r]);
    }
    for (int c = 0; c < 0xA0; ++c) {
        if (!all[c] || !low_off[c]) continue;
        if (d->def.nlow == 6) { fprintf(stderr, "[enemies] %s: more than 6 shared tiles\n", d->name); break; }
        unsigned li = d->def.nlow++;
        uint8_t freeid[256];
        for (int t = 0; t < 256; ++t) freeid[t] = t >= 0xA0;
        for (int r = 0; r < nrooms; ++r)
            if (room_tiles[r][c])
                for (int t = 0xA0; t < 256; ++t) if (room_tiles[r][t] || taken[r][t]) freeid[t] = 0;
        int id = -1;
        for (int t = 255; t >= 0xA0 && id < 0; --t) if (freeid[t]) id = t;
        d->def.low[li].chr = (uint8_t)c; d->def.low[li].off = low_off[c];
        d->def.low[li].tile = (uint8_t)(id < 0 ? c : id);  /* none free: MM6's own tile of that number */
        if (id < 0) continue;
        for (int r = 0; r < nrooms; ++r)
            if (room_tiles[r][c]) { taken[r][id] = 1; d->room[r].lowmask |= (uint8_t)(1u << li); }
    }
    if (getenv("MM6X_DEBUG")) {
        fprintf(stderr, "[enemies] %s: MM2 screens $%02X-$%02X, %d rooms, %u placements, %u kinds, %u shared tiles; left out:",
                d->name, first, first + pages - 1, nrooms, d->def.nobj, d->def.nkinds, d->def.nlow);
        for (int t = 0; t < 256; ++t) if (d->skipped[t]) fprintf(stderr, " $%02X x%d", t, d->skipped[t]);
        fprintf(stderr, "\n");
    }
    return 1;
}
/* MM2's screen of an MM6 page of MM2 stage k (the Wily stages start on a later screen) */
int en_mm2_screen(int stage, int page) { return mm6x_is_wily2(stage) && s_mm2 ? mm6x_mm2_screen(s_mm2, stage, page) : page; }
/* placed types of Wily stage k left out (no MM6 item, kind or AI): count of type t */
int mm6_enemies_wily_skipped(int k, int t)
{
    return mm6x_is_wily2(k) && t >= 0 && t < 256 ? s_wily[k - MM6X_WILY2_FIRST].skipped[t] : 0;
}

int mm6_enemies_build(uint8_t *img, const uint8_t *mm2_prg, const uint8_t *mm3_rom)
{
    s_mm2 = mm2_prg; s_mm3 = mm3_rom; s_mm4 = mm6_crossover_mm4(); s_mm5 = mm6_crossover_mm5(); s_mm1 = mm6_crossover_mm1(); s_built = 0;
    memset(s_have, 0, sizeof s_have);
    for (int t = 0; t < 256; ++t) s_local_of_type[t] = -1;
    for (int i = 0; i < 30; ++i) {
        uint8_t t = k_types[i];
        /* stock: AI entry $0000 (unused); point it at the idle coroutine 39:8000 */
        if (img[0x742C9 + t] || img[0x743C9 + t]) { fprintf(stderr, "[enemies] type $%02X is in use\n", t); return 0; }
        img[0x742C9 + t] = 0x00; img[0x743C9 + t] = 0x80; img[0x744C9 + t] = 0x39;
        s_local_of_type[t] = i;
    }
    for (int i = 0; i < 2; ++i) {
        uint8_t t = i ? 0x25 : 0x17;
        s_die[i][0] = img[0x742C9 + t]; s_die[i][1] = img[0x743C9 + t]; s_die[i][2] = img[0x744C9 + t]; s_die[i][3] = img[0x745C9 + (t >> 4)];
    }
    for (int i = 0; i < 5; ++i) {
        uint8_t t = k_drop1[i];
        s_drop1[i][0] = img[0x742C9 + t]; s_drop1[i][1] = img[0x743C9 + t]; s_drop1[i][2] = img[0x744C9 + t]; s_drop1[i][3] = img[0x745C9 + (t >> 4)];
    }
    {   /* type $17's explosion: frameset EXPL_FS of sprite bank $20 (8 KB bank $20, tables at $8600/$8700) */
        const uint8_t *b = img + (unsigned)EXPL_BANK * 0x2000u;
        s_expl_ptr = (uint16_t)(b[0x0600 + EXPL_FS] | b[0x0700 + EXPL_FS] << 8);
        s_expl_len = s_expl_ptr >= 0x8000 && s_expl_ptr < 0xC000 ? b[s_expl_ptr - 0x8000] : 0;
        if (s_die[0][3] != EXPL_BANK || s_expl_len != 2 * 5) { fprintf(stderr, "[enemies] type $17 explosion not found\n"); s_expl_len = 0; }
    }
    mm6_boss2w_build(mm2_prg, (unsigned)NK_STATIC, (unsigned)NF_STATIC, (unsigned)NS_STATIC);   /* [B] */
    if (s_mm3) mm6_en3x_build(s_mm3);                                                  /* [S3] MM3 endgame */
    if (s_mm4) {                                                                        /* [S4] MM4 endgame */
        const Mm6En4xStatic st4 = {k_mm2_kind, (unsigned)NK_STATIC, k_mm2_frame, k_mm2_spr, k_mm2_anim, k_mm4_spr_off, MM4_SPR0};
        mm6_en4x_build(s_mm4, &st4);
    }
    if (s_mm1) {                                                                        /* [S1] MM1 Wily 1-4 */
        const Mm6En1xStatic st1 = {k_mm2_kind, (unsigned)NK_STATIC, k_mm2_frame, k_mm2_spr, k_mm2_anim, k_mm2_stage, k_mm2_room, k_mm2_tile};
        mm6_en1x_build(s_mm1, &st1);
    }
    if (s_mm5) mm6_en5x_build(s_mm5);                                                  /* [D5a] MM5 endgame */
    for (unsigned k = 0; k < NSTAGES; ++k) {
        static const uint8_t *const *const rom_of[6] = {NULL, &s_mm1, &s_mm2, &s_mm3, &s_mm4, &s_mm5};
        if (mm6x_is_hub((int)k)) continue;                  /* [HUB] the rematch room: no enemies */
        if (!*rom_of[game_of((int)k)]) continue;
        if (mm6x_is_wily2((int)k) && !build_wily((int)k)) continue;   /* (not converted: mm6_crossover.c drops it) */
        int x34 = mm6x_is_mm3x((int)k) ? mm6_en3x_ready((int)k) : mm6x_is_mm4x((int)k) ? mm6_en4x_ready((int)k)
                : mm6x_is_wily1((int)k) ? mm6_en1x_ready((int)k) : mm6x_is_mm5x((int)k) ? mm6_en5x_ready((int)k) : 1;   /* [D5a] */   /* [S4] [S1] */
        if (!x34 || !build_stage(img, k)) {
            if (mm6x_is_mm3x((int)k) || mm6x_is_mm4x((int)k) || mm6x_is_wily1((int)k) || mm6x_is_mm5x((int)k)) continue;   /* [D5a] mm5x too */   /* [S3] (the stage stays enemy-free) */
            return 0;
        }
        s_have[k] = 1;
        s_keep_hp[k] = 0;
        for (unsigned i = 0; game_of((int)k) == 2 && i < stage_def((int)k)->nobj; ++i) {    /* MM2 secondary list, weapon-collidable */
            const Mm2Obj *o = obj_of((int)k, i);
            int local = local_of_mm2((int)k, o->type);
            if (o->secondary && local >= 0 && o->type < 0x80 && (s_mm2[0x3D805 + o->type] & 0x02)) s_keep_hp[k] |= 1u << local;
        }
    }
    s_built = 1;
    return 1;
}

/* $C0-$CF: MM4's (game 4), MM5's (5) or MM1's (1) stage banks; host policy like the stage TSA aliases */
static int s_alias_game;
static int game_aliases(int game)             /* game: an alias set (mm6x_alias_set: 4, 5, 1, 6 = MM2 Wily) */
{
    if (game == s_alias_game) return 1;
    int ok = 1;
    for (int j = 0; j < mm6x_set_count(game) && ok; ++j) {
        unsigned k = (unsigned)mm6x_set_first(game) + (unsigned)j;
        if (s_have[k])
            ok = cyc_mod_set_prg_alias((uint8_t)BANK_ALIAS(k), BANK_PHYS(k)) &&
                 cyc_mod_set_prg_alias((uint8_t)(BANK_ALIAS(k) + 1), BANK_PHYS(k) + 1);
    }
    if (ok) s_alias_game = game;
    return ok;
}
int mm6_enemies_aliases(void)
{
    int ok = s_built;
    for (unsigned k = 0; k < NSTAGES && ok; ++k)            /* MM2 / MM3 Robot Masters: fixed aliases */
        if (s_have[k] && !mm6x_alias_set((int)k))
            ok = cyc_mod_set_prg_alias((uint8_t)BANK_ALIAS(k), BANK_PHYS(k)) &&
                 cyc_mod_set_prg_alias((uint8_t)(BANK_ALIAS(k) + 1), BANK_PHYS(k) + 1);
    s_alias_game = 0;
    if (ok) ok = game_aliases(s_mm4 ? 4 : s_mm5 ? 5 : 1);
    return ok;
}
void mm6_enemies_choose(int k)
{
    if (s_built && k >= 0 && k < NSTAGES && mm6x_alias_set(k) && !game_aliases(mm6x_alias_set(k))) fprintf(stderr, "[enemies] bank aliases refused\n");
}

/* ---- room CHR and colours ----------------------------------------------- */
static int stage_now(void)
{
    if (!s_built || R(0x51) != 0) return -1;
    int k = mm6_crossover_current();
    int g = mm6_wily2_guest();                            /* [H2] Wily 5's refight arena: its Robot Master's kinds */
    if (g < 0) g = mm6_wily3h_guest();                    /* [H3] MM3 Wily 4's refight arenas */
    if (g < 0) g = mm6_wily4h_guest();                    /* [H4] MM4 Wily 3's refight arenas */
    if (g >= 0 && g < NSTAGES && s_have[g]) return g;
    return k >= 0 && k < NSTAGES && s_have[k] ? k : -1;
}
/* the page whose room the camera shows ([H2] the refight arena: its Robot Master's boss room) */
static int page_now(void) { return mm6_wily2_guest() >= 0 ? mm6_wily2_guest_page() : mm6_wily3h_guest() >= 0 ? mm6_wily3h_guest_page() :
                                   mm6_wily4h_guest() >= 0 ? mm6_wily4h_guest_page() : R(0x57); }   /* [H4] */
static int room_of(int stage, int page)
{
    const Mm2Stage *g = stage_def(stage);
    if (laid_out(stage)) {                                /* MM4 / MM5 rooms are by game screen */
        const M4Layout *L = layout_of(stage);
        if (!L || page < 0 || page >= L->pages) return -1;
        page = (uint8_t)L->screen[page];
    }
    for (unsigned r = 0; r < g->nrooms; ++r)
        if (page >= room_def(stage, r)->first && page <= room_def(stage, r)->last) return (int)r;
    return -1;
}
static void set_palettes(int stage, int room)
{
    const Mm2Room *rm = room_def(stage, (unsigned)room);
    for (int p = 0; p < 2; ++p)
        for (int i = 0; i < 3; ++i) W(0x0379 + p * 4 + i, rm->pal[p][i]);
    W(0x46, 1);
}
static void load_room(int stage, int room)
{
    const Mm2Stage *g = stage_def(stage);
    const Mm2Room *rm = room_def(stage, (unsigned)room);
    if (game_of(stage) == 1) {
        /* MM1: the room's tiles from the MM1 PRG (bit 31: drawn with MM6's palette 0 / 1, whose
         * colour order is 0F 0F light dark: MM1 pixels 1 2 3 -> 2 3 1). Palettes: mm6_crossover1.c */
        for (unsigned t = 0; t < rm->ntiles; ++t) {
            const Mm2Tile *tl = TILE(rm->tiles + t);
            uint32_t off = tl->off & 0x7FFFFFFFu;
            if (off + 16u > MM1_PRG_SIZE) continue;
            uint8_t b[16];
            memcpy(b, s_mm1 + off, 16);
            if (tl->off >> 31)
                for (int r = 0; r < 8; ++r) {
                    uint8_t lo = b[r], hi = b[r + 8];
                    /* 1 (lo) -> 2 (hi), 2 (hi) -> 3 (both), 3 (both) -> 1 (lo) */
                    b[r] = hi; b[r + 8] = (uint8_t)(lo ^ hi);
                }
            for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + tl->tile * 16 + i), b[i]);
        }
        s_room = room;
        return;
    }
    if (laid_out(stage)) {                                /* MM4: tiles from the PRG; BG palettes are mm6_crossover4.c's */
        const uint8_t *src = game_of(stage) == 5 ? s_mm5 : s_mm4;   /* MM5: from the CHR-ROM (PRG + CHR, no header) */
        for (unsigned t = 0; t < rm->ntiles; ++t) {
            const Mm2Tile *tl = TILE(rm->tiles + t);
            for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + tl->tile * 16 + i), src[tl->off + (uint32_t)i]);
        }
        /* MM5: sprite rows 2-3 come from the room palette records (mm6_crossover5.c) */
        if (game_of(stage) == 4) set_palettes(stage, room);
        s_room = room;
        return;
    }
    if (game_of(stage) == 3) {
        /* MM3 rooms bring their own BG palette ($AA60 byte 1 = room data index,
         * 16 colours at $AA82 + 20 * index of the stage bank) */
        const uint8_t *bank = s_mm3 + (uint32_t)(stage - 8) * 0x2000u;
        const uint8_t *pal = stage == mm6_wily3h_guest() ? mm6x_mm3_bg_palette(MM6X_WILY3_FIRST + 3, R(0x57))   /* [H3] a refight: Wily 4's room */
                           : stage < 16 ? bank + 0x0A82 + 20u * bank[0x0A60 + 2 * room + 1]
                                        : mm6x_mm3_bg_palette(stage, rm->first);   /* [S3] endgame: its table bank */
        int change = 0;
        for (int i = 0; i < 16; ++i)
            if (R(0x0360 + i) != pal[i]) { W(0x0360 + i, pal[i]); change = 1; }
        if (change) W(0x46, 1);
        for (unsigned t = 0; t < rm->ntiles; ++t) {
            const Mm2Tile *tl = TILE(rm->tiles + t);
            for (int i = 0; i < 16; ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + tl->tile * 16 + i), s_mm3[tl->off + (uint32_t)i]);
        }
        set_palettes(stage, room);
        s_room = room;
        return;
    }
    for (int p = 0; p < 6 && rm->page[0] != WILY_NONE; ++p)
        for (int i = 0; i < 256; ++i) cyc_mod_chr_poke((uint16_t)(0x1A00 + p * 256 + i), s_mm2[rm->page[p] + (uint32_t)i]);
    for (unsigned l = 0; l < g->nlow; ++l)
        for (int i = 0; i < 16 && (rm->lowmask >> l & 1); ++i) cyc_mod_chr_poke((uint16_t)(0x1000 + g->low[l].tile * 16 + i), s_mm2[g->low[l].off + (uint32_t)i]);
    set_palettes(stage, room);
    s_room = room;
}

/* 3A:826F, Y = page: stage start and MM6's page-ahead loader. Our types have
 * no gfx id for it to read; instead the room is reloaded by on_frame (this
 * also restores the tiles after the boss intro and on a restart). */
static int on_page_chr(uint16_t addr)
{
    (void)addr;
    if (stage_now() < 0 || cyc_mod_isolated()) return 0;
    s_room = -1;
    return 1;
}
/* Gemini (crossover 10): a buster shot (types $09-$0F in slots 1-3) inside a
 * breakable block breaks it (MM3: 16 <= screen x < 240), is used up, and lets
 * out a block bug ($A1, at most 3). */
static void gemini_blocks(int k)
{
    for (int s = 1; s <= 3; ++s) {
        uint8_t t = R(O_TYPE + s);
        if (t < 0x09 || t > 0x0F) continue;
        int x = px(en_get_x(s)), y = px(en_get_y(s)), sx = x - CAM_X;
        if (sx < 16 || sx >= 240) continue;
        int c = mm6_crossover_switch_at(k, x, y, 2);
        if (c < 0) continue;
        mm6_crossover_switch(k, c);
        W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);
        if (en_count(k, 0xA1) < 3) en_spawn(k, 0xA1, (x & ~15) + 8, (y & ~15) + 8, 0);
    }
}
void en_open_proto_walls(int stage) { mm6_crossover_switch_group(stage, 1); }

/* MM4's RNG (fixed $C4D9, its background task, once a frame): carry = bit1($E4) ^
 * bit1($E5), then ROR $E4, $E5, $E6, $E7 with the carry chained. MM4 seeds $E4 = $88
 * at power-on; here an all-zero state (RAM cleared) gets the same seed. */
static const uint16_t k_rng4[4] = {EN_RNG4_E4, EN_RNG4_E5, EN_RNG4_E6, EN_RNG4_E7};
uint8_t en_rng4(int i) { return R(k_rng4[i & 3]); }
uint8_t en_rng4_mix(int a, int b, int st)
{
    uint8_t v = (uint8_t)(en_rng4(a) + en_rng4(b));
    if (st >= 0) W(k_rng4[st & 3], v);
    return v;
}
static void rng4_step(void)
{
    uint8_t e[4];
    for (int i = 0; i < 4; ++i) e[i] = en_rng4(i);
    if (!(e[0] | e[1] | e[2] | e[3])) e[0] = 0x88;
    unsigned c = ((e[0] ^ e[1]) >> 1) & 1;
    for (int i = 0; i < 4; ++i) { unsigned n = e[i] & 1; e[i] = (uint8_t)(e[i] >> 1 | c << 7); c = n; }
    for (int i = 0; i < 4; ++i) W(k_rng4[i], e[i]);
}

/* MM1's RNG (NMI): rng = ((temp_0D ^ rng) + frame_counter + carry) >> 1, 0-127, once a
 * frame. Kept in the stage RAM (EN1_RAM_RNG); temp_0D (a scratch byte of whatever ran
 * last) is the player's x subpixel here, the frame counter MM6's $F3, the carry 0. */
static void rng1_step(void)
{
    s_sram[EN1_RAM_RNG] = (uint8_t)((uint8_t)((R(O_XSUB) ^ s_sram[EN1_RAM_RNG]) + R(0xF3)) >> 1);
}
static int mm1_now(void) { int k = mm6_crossover_current(); return mm6x_is_game(k, 1) && s_sram_stage == k; }
uint8_t en1_rng(void) { return mm1_now() ? s_sram[EN1_RAM_RNG] : 0; }
int en1_random(int n) { return n > 0 ? en1_rng() % n : 0; }

/* 3F:E41C, object loop start: follow the camera into other rooms. */
/* MM2 BG palette animation (bank0F palette_anim_update; data = the stage bank's
 * palette block $BE00, Wily $BF00: anim target, counter, 32-byte palette, 4 x 16-byte frames).
 * Every counter + 1 frames the next of `target` frames is shown: Metal's gears and belts,
 * Heat's lava, Air's clouds, Bubble's waterfalls, Flash's glints, Wily 2 / 5.
 * Only the colours that differ between the frames are written, so room/boss palette edits of
 * the other colours stay. en_stage_ram bytes 14 (timer) and 15 (frame), as MM2's $56/$57. */
enum { EN2_RAM_PALT = 14, EN2_RAM_PALI = 15 };
static void mm2_pal_anim(int stage)
{
    int k = mm6x_mm2_stage(stage);
    if (!s_mm2 || k < 0) return;
    const uint8_t *blk = s_mm2 + (uint32_t)(k & 7) * 0x4000u + (k >= 8 ? 0x3F00u : 0x3E00u);
    unsigned target = blk[0], counter = blk[1];
    if (counter == 0 || counter == 0xFF || target == 0 || target > 4) return;
    if (++s_sram[EN2_RAM_PALT] <= counter) return;
    s_sram[EN2_RAM_PALT] = 0;
    if (++s_sram[EN2_RAM_PALI] >= target) s_sram[EN2_RAM_PALI] = 0;
    const uint8_t *fr = blk + 0x22 + 16u * s_sram[EN2_RAM_PALI];
    int change = 0;
    for (int i = 0; i < 16; ++i) {
        int varies = 0;
        for (unsigned f = 1; f < target; ++f) varies |= blk[0x22 + 16u * f + i] != blk[0x22 + i];
        if (varies && fr[i] != 0xFF && R(0x0360 + i) != fr[i]) { W(0x0360 + i, fr[i]); change = 1; }
    }
    if (change) W(0x46, 1);
}

static int on_frame(uint16_t addr)
{
    (void)addr;
    int stage = stage_now();
    if (stage < 0 || cyc_mod_isolated()) return 0;
    /* in play: a scroll object is loaded, or slot 0 is the player (a respawn in
     * the middle of a room has no scroll object; the boss intro uses slot 0) */
    if (R(O_TYPE + SCROLL_SLOT) != 0x80 && R(O_TYPE + 0) != 0x03 && R(O_TYPE + 0) != 0x04) return 0;
    /* $3F10 mirrors the backdrop $3F00 and MM6 writes it last: keep sprite colour 0
     * equal to the stage's backdrop (MM2 skies are not black) */
    if (R(0x0370) != R(0x0360)) { W(0x0370, R(0x0360)); W(0x46, 1); }
    int room = room_of(stage, page_now());
    if (room >= 0 && room != s_room) load_room(stage, room);
    if (s_sram_stage != stage) { memset(s_sram, 0, sizeof s_sram); s_sram_stage = (uint8_t)stage; }
    if (mm6_wily3h_guest() >= 0 || mm6_wily4h_guest() >= 0) return 0;   /* [H3] [H4] a refight: not his stage's gimmicks */
    if (stage == 10 || stage == MM6X_DOC3_FIRST + 1) gemini_blocks(stage);   /* [S3] Doc Gemini's blocks too */
    if (game_of(stage) == 2) mm2_pal_anim(stage);
    if (game_of(stage) == 1) {
        rng1_step();
        static void (*const k_tick1[6])(void) = {mm6_tick1_cut, mm6_tick1_ice, mm6_tick1_bomb, mm6_tick1_fire,
                                                  mm6_tick1_elec, mm6_tick1_guts};
        if (mm6x_mm1_stage(stage) < 6) k_tick1[stage - 32]();   /* [S1] Wily 1-4: no Robot Master stage tick */
    } else if (game_of(stage) == 5) {
        /* MM5's RNG is MM4's LFSR (fixed $DB49: the same bit1 ^ bit1 feedback and RORs, seed $88) */
        if (!R(0x067D)) rng4_step();
        if (!en_player_placed()) s_sram[EN5_RAM_FLIP] = 0;   /* MM5 clears $AF at a (re)start (1F:F406) */
        static void (*const k_tick5[8])(void) = {mm6_tick5_gravity, mm6_tick5_wave, mm6_tick5_stone, mm6_tick5_gyro,
                                                  mm6_tick5_star, mm6_tick5_charge, mm6_tick5_napalm, mm6_tick5_crystal};
        if (stage >= 24 && stage < 32) k_tick5[stage - 24]();   /* [S5] (the castle: none yet) */
    } else if (game_of(stage) == 4) {
        if (!R(0x067D)) rng4_step();                      /* not in MM6's attract demo (its $067E/$067F) */
        static void (*const k_tick4[8])(void) = {mm6_tick4_bright, mm6_tick4_toad, mm6_tick4_drill, mm6_tick4_pharaoh,
                                                  mm6_tick4_ring, mm6_tick4_dust, mm6_tick4_dive, mm6_tick4_skull};
        if (stage < 24) k_tick4[stage - 16]();            /* [S4] (the endgame: none yet) */
    } else if (game_of(stage) == 3 && stage < 16) {          /* ([S3] the endgame stages: none yet) */
        static void (*const k_tick[8])(void) = {mm6_tick3_needle, mm6_tick3_magnet, mm6_tick3_gemini, mm6_tick3_hard,
                                                 mm6_tick3_top, mm6_tick3_snake, mm6_tick3_spark, mm6_tick3_shadow};
        k_tick[stage - 8]();
    }
    return 0;
}

/* ---- object helpers ----------------------------------------------------- */
int32_t en_get_x(int s) { return (int32_t)((R(O_XPAGE + s) << 16) | (R(O_X + s) << 8) | R(O_XSUB + s)); }
int32_t en_get_y(int s) { return (int32_t)(((int8_t)R(O_YPAGE + s)) * 65536 + (R(O_Y + s) << 8) + R(O_YSUB + s)); }
static int16_t get16(int hi, int lo, int s) { return (int16_t)(R(hi + s) << 8 | R(lo + s)); }

static void load(Obj *o, int s, int stage, int local)
{
    memset(o, 0, sizeof *o);
    o->slot = s; o->stage = stage; o->local = local; o->kd = kind_of(stage, local);
    o->x = en_get_x(s); o->y = en_get_y(s);
    o->vx = get16(O_VX, O_VXSUB, s); o->vy = get16(O_VY, O_VYSUB, s);
    o->phase = R(O_PHASE + s); o->timer = R(O_TIMER + s); o->aux = R(O_AUX + s); o->hp = R(O_HP + s);
    o->right = (R(O_FLAGS + s) & 0x40) != 0;
    o->up = (R(O_FLAGS + s) & 0x80) != 0;
    o->cls = R(O_CLASS + s); o->hitbox = R(O_HITBOX + s);
    o->fs = -1;
}

static void set_frameset(int s, int stage, int fs)
{
    const StageSprites *st = &s_st[stage];
    uint16_t p = st->fs_ptr[fs];
    if (R(O_ANIM_LO + s) == (uint8_t)p && R(O_ANIM_HI + s) == (uint8_t)(p >> 8)) return;
    W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, p); W(O_ANIM_HI + s, p >> 8);
    W(O_ANIM_LEN + s, st->fs_len[fs]); W(O_ANIM_TIMER + s, 1);
}

/* MM4: the frame's tiles where CHR-RAM holds another tile in their place (ids shared by boss
 * anims never shown together, or in the rooms that need more than 96 tiles) */
static void show_tiles(const Obj *o)
{
    const StageSprites *st = &s_st[o->stage];
    int a = o->fs - st->fs_base[o->local];
    const uint8_t *rom = o->kd->game == 5 ? s_mm5 : s_mm4;
    if (!rom || a < 0 || a >= o->kd->frames) return;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x2000) return;
    const Mm2Frame *fr = FRAME(o->kd->frame + a);
    for (unsigned i = 0; i < fr->n; ++i) {
        unsigned sp = fr->spr + i;
        if (sp < MM4_SPR0 || (sp >= NS_STATIC && sp < MM6_EN4X_SBASE)) return;
        const uint8_t *src = rom + (sp >= MM6_EN5X_SBASE ? mm6_en5x_spr_off(sp) /* [D5a] */ : sp >= MM6_EN4X_SBASE ? mm6_en4x_spr_off(sp) : k_mm4_spr_off[sp - MM4_SPR0]);   /* [S4] */
        uint16_t at = (uint16_t)(0x1000 + SPR(sp)->chr * 16);
        if (memcmp(chr + at, src, 16))
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    }
}

/* [S1] MM1 Wily rooms that need more than 96 sprite tiles (mm6_enemies1x.c: the refight Robot Masters): the
 * frame's tiles written again where CHR-RAM holds another tile (MM1's palette 0 / 1 pixel order as load_room) */
static void show_tiles1(const Obj *o)
{
    const StageSprites *st = &s_st[o->stage];
    int a = o->fs - st->fs_base[o->local];
    if (!s_mm1 || a < 0 || a >= o->kd->frames || s_room < 0 || room_def(o->stage, (unsigned)s_room)->ntiles <= 96) return;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x2000) return;
    const Mm2Frame *fr = FRAME(o->kd->frame + a);
    for (unsigned i = 0; i < fr->n; ++i) {
        uint32_t key = mm6_en1x_spr_off(fr->spr + i), off = key & 0x7FFFFFFFu;
        if (!key || off + 16u > MM1_PRG_SIZE) continue;
        uint8_t b[16];
        memcpy(b, s_mm1 + off, 16);
        if (key >> 31)
            for (int r = 0; r < 8; ++r) { uint8_t lo = b[r], hi = b[r + 8]; b[r] = hi; b[r + 8] = (uint8_t)(lo ^ hi); }
        uint16_t at = (uint16_t)(0x1000 + SPR(fr->spr + i)->chr * 16);
        if (memcmp(chr + at, b, 16))
            for (int q = 0; q < 16; ++q) cyc_mod_chr_poke((uint16_t)(at + q), b[q]);
    }
}
/* [W3b] MM3 endgame rooms that need more than 96 sprite tiles (mm6_enemies3x.c: ids shared by
 * tiles of anims not shown together, e.g. the Wily Machine and the scene after it): the frame's
 * tiles written again where CHR-RAM holds another tile */
static void show_tiles3(const Obj *o)
{
    const StageSprites *st = &s_st[o->stage];
    int a = o->fs - st->fs_base[o->local];
    if (!s_mm3 || a < 0 || a >= o->kd->frames || s_room < 0 || room_def(o->stage, (unsigned)s_room)->ntiles <= 96) return;
    size_t len = 0;
    const uint8_t *chr = cyc_chr_ram(&len);
    if (!chr || len < 0x2000) return;
    const Mm2Frame *fr = FRAME(o->kd->frame + a);
    for (unsigned i = 0; i < fr->n; ++i) {
        uint32_t off = mm6_en3x_spr_off(fr->spr + i);
        if (!off) continue;
        const uint8_t *src = s_mm3 + off;
        uint16_t at = (uint16_t)(0x1000 + SPR(fr->spr + i)->chr * 16);
        if (memcmp(chr + at, src, 16))
            for (int b = 0; b < 16; ++b) cyc_mod_chr_poke((uint16_t)(at + b), src[b]);
    }
}

static const Mm2Anim *anim_of(const Obj *o, int id);
static void store(Obj *o)
{
    int s = o->slot;
    if (o->fate == 2) {                                   /* as 3F:E456 */
        W(O_TYPE + s, 0); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);
        return;
    }
    if (o->fate == 4) {                                   /* boss: 31:9A24 = JSR ED3E (rings) / JMP E456 */
        W(O_HP + s, o->stage >= 16 && !mm6x_is_mm3x(o->stage) ? 0xFF : 0); W(O_CLASS + s, 0);   /* MM4: an empty bar, as MM6's own deaths */
        W(O_BANK + s, 0x31); W(O_CONT_HI + s, 0x9A); W(O_CONT_LO + s, 0x24);
        return;
    }
    if (o->fate == 1 || o->fate == 3) {                   /* as 3A:81F0 with type $17 / $25 */
        const uint8_t *d = s_die[o->fate == 3];
        W(O_TYPE + s, o->fate == 1 ? 0x17 : 0x25);
        W(O_CONT_LO + s, d[0]); W(O_CONT_HI + s, d[1]); W(O_BANK + s, d[2]); W(O_SPRBANK + s, d[3]);
        W(O_FLAGS + s, 1);
        W(O_HP + s, 0xFF);                                /* as 3F:EA54 */
        static const uint16_t clr[] = {O_VYSUB, O_VY, O_PHASE, O_TIMER, O_CLASS, O_INBOX, O_YPAGE};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
        return;
    }
    if (o->fate == 5 || o->fate == 6 || o->fate == 7) {   /* small explosion, no drop / MM1's (small_explosion) */
        W(O_XPAGE + s, (uint8_t)(o->x >> 16)); W(O_X + s, (uint8_t)(o->x >> 8)); W(O_XSUB + s, (uint8_t)o->x);
        W(O_YPAGE + s, (uint8_t)(o->y >> 16)); W(O_Y + s, (uint8_t)(o->y >> 8)); W(O_YSUB + s, (uint8_t)o->y);
        static const uint16_t clr[] = {O_VXSUB, O_VX, O_VYSUB, O_VY, O_PHASE, O_TIMER, O_AUX, O_INBOX};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
        W(O_PHASE + s, o->fate == 7);                                    /* MM1: roll the drop at its end */
        W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);                         /* as type $17: the entry may come back */
        W(O_CLASS + s, o->fate == 6 && o->hitbox < 0x69 ? 0x10 : 0); W(O_HITBOX + s, o->hitbox);
        W(O_FLAGS + s, (R(O_FLAGS + s) & 0x20) | (o->right ? 0x40 : 0) | EXPL_FLAG);
        if (o->kd->game == 3 && anim_of(o, 0x71)) {
            Obj e = *o;
            en_anim(&e, 0x71, 0, 0);
            set_frameset(s, o->stage, e.fs);
        } else if (s_expl_len) {
            W(O_SPRBANK + s, EXPL_BANK);
            W(O_ANIM_PAIR + s, 0xFE); W(O_ANIM_LO + s, s_expl_ptr); W(O_ANIM_HI + s, s_expl_ptr >> 8);
            W(O_ANIM_LEN + s, s_expl_len); W(O_ANIM_TIMER + s, 1);
        } else W(O_FLAGS + s, R(O_FLAGS + s) | 1);
        return;
    }
    W(O_XPAGE + s, (uint8_t)(o->x >> 16)); W(O_X + s, (uint8_t)(o->x >> 8)); W(O_XSUB + s, (uint8_t)o->x);
    W(O_YPAGE + s, (uint8_t)(o->y >> 16)); W(O_Y + s, (uint8_t)(o->y >> 8)); W(O_YSUB + s, (uint8_t)o->y);
    W(O_VX + s, (uint8_t)(o->vx >> 8)); W(O_VXSUB + s, (uint8_t)o->vx);
    W(O_VY + s, (uint8_t)(o->vy >> 8)); W(O_VYSUB + s, (uint8_t)o->vy);
    W(O_PHASE + s, o->phase); W(O_TIMER + s, o->timer); W(O_AUX + s, o->aux); W(O_HP + s, o->hp);
    W(O_CLASS + s, o->cls); W(O_HITBOX + s, o->hitbox);
    if (o->fs >= 0) set_frameset(s, o->stage, o->fs);
    if (o->fs >= 0 && o->kd->game >= 4) show_tiles(o);
    if (o->fs >= 0 && o->kd->game == 3 && mm6x_is_mm3x(o->stage)) show_tiles3(o);   /* [W3b] */
    if (o->fs >= 0 && o->kd->game == 1 && mm6x_is_wily1(o->stage)) show_tiles1(o);   /* [S1] */
    int empty = o->fs >= 0 && s_st[o->stage].fs_empty[o->fs];
    uint8_t keep = o->kd->game == 5 ? 0x20 | EN5_STUN : o->kd->game == 1 ? 0x20 | EN1_ACT : 0x20;   /* MM5: the hit stun; MM1: activated */
    /* MM6's drawer (3F:E24B) takes only the low byte of x - camera, with no page check: an
     * object MM3 / MM4 / MM5 keep alive off the screen (en_offscreen's 72 / 48 px margins,
     * e.g. MM3's Pickelman Bull) drew wrapped onto the other side, where shots can't reach it.
     * An anchor off the camera's 256 px is hidden instead (its part still on the screen is lost). */
    int sx = px(o->x) - CAM_X, off = sx < 0 || sx > 255;
    W(O_FLAGS + s, (R(O_FLAGS + s) & keep) | (o->right ? 0x40 : 0) | (o->up ? 0x80 : 0) | (o->hidden || o->flash || empty || off ? 1 : 0));
}

/* ---- shared behaviour helpers ------------------------------------------- */
void en_player_pos(int *x, int *y) { *x = px(en_get_x(0)); *y = px(en_get_y(0)); }
/* MM6's restart (3E:CE04) makes slot 0 the teleport (type 3, entry 3B:8DE2) and spawns the
 * page's objects in that frame; the teleport's first run places him on the checkpoint page */
int en_player_placed(void)
{
    if (R(O_TYPE) == 0x03 && R(O_BANK) == 0x3B && R(O_CONT_HI) == 0x8D && R(O_CONT_LO) == 0xE2) return 0;
    int d = R(O_XPAGE) - R(0x57);
    return d >= 0 && d <= 1;
}
void en_face_player(Obj *o) { int x, y; en_player_pos(&x, &y); o->right = x > px(o->x); }
void en_hold(Obj *o, int a) { o->fs = s_st[o->stage].fs_base[o->local] + (a < o->kd->frames ? a : o->kd->frames - 1); }
void en_loop_all(Obj *o) { o->fs = s_st[o->stage].fs_base[o->local] + o->kd->frames; }
/* MM3 kinds: the kind's MM3 animation `id` (-1 if it has none) */
static const Mm2Anim *anim_of(const Obj *o, int id)
{
    for (unsigned i = 0; i < o->kd->nanims; ++i)
        if (ANIM(o->kd->anim + i)->id == id) return ANIM(o->kd->anim + i);
    return NULL;
}
int en_anim_frames(const Obj *o, int id) { const Mm2Anim *a = anim_of(o, id); return a ? a->n : 0; }
int en_anim_len(const Obj *o, int id)
{
    const Mm2Anim *a = anim_of(o, id);
    int n = 0;
    for (int i = 0; a && i < a->n; ++i) n += FRAME(o->kd->frame + a->first + i)->dur;
    return n;
}
void en_anim_hold(Obj *o, int id, int i)
{
    const Mm2Anim *a = anim_of(o, id);
    if (!a) return;
    if (i >= a->n) i = a->n - 1;
    en_hold(o, a->first + (i < 0 ? 0 : i));
}
/* t = frames since the animation started; loops, or holds the last frame when !loop */
void en_anim(Obj *o, int id, int t, int loop)
{
    const Mm2Anim *a = anim_of(o, id);
    if (!a) return;
    int len = en_anim_len(o, id);
    if (len <= 0) { en_hold(o, a->first); return; }
    if (t < 0) t = 0;
    if (loop) t %= len; else if (t >= len) { en_hold(o, a->first + a->n - 1); return; }
    for (int i = 0; i < a->n; ++i) {
        int d = FRAME(o->kd->frame + a->first + i)->dur;
        if (t < d) { en_hold(o, a->first + i); return; }
        t -= d;
    }
    en_hold(o, a->first + a->n - 1);
}

/* anim ids first..last, each shown for the kind's MM2 duration, on counter t */
void en_cycle(Obj *o, int first, int last, int t)
{
    int d = FRAME(o->kd->frame + first)->dur; if (d < 1) d = 1;
    en_hold(o, first + (t / d) % (last - first + 1));
}

int en_tile(int stage, int x, int y) { return mm6_crossover_mm2_tile(stage, x, y); }
int en_tile_here(const Obj *o, int dx, int dy) { return en_tile(o->stage, px(o->x) + dx, px(o->y) + dy); }
int en_hitbox(int w, int h)
{
    int best = 0x05, bd = 1 << 30;
    for (int i = 0; i < 0x69; ++i) {
        if (i == 0x00 || i == 0x19 || i == 0x4D) continue;
        int d = abs(s_hbw[i] - w / 2) + abs(s_hbh[i] - h / 2);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
int en_solid(int t) { return t == 1 || t == 5 || t == 3; }   /* 3: MM3 ladder top */

/* MM2's check_horiz_tile_collision + physics: move by the speeds; walls in the
 * direction of travel stop x, floors/ceilings stop y. Returns 1 on landing. */
int en_move_terrain(Obj *o, int hx, int hy)
{
    int landed = 0;
    int32_t nx = o->x + o->vx;
    if (o->vx) {
        int edge = px(nx) + (o->vx > 0 ? hx : -hx);
        if (en_solid(en_tile(o->stage, edge, px(o->y))) || en_solid(en_tile(o->stage, edge, px(o->y) - hy + 4)))
            nx = o->x;
    }
    o->x = nx;
    int32_t ny = o->y + o->vy;
    if (o->vy > 0) {
        int foot = px(ny) + hy;
        if (en_solid(en_tile(o->stage, px(o->x), foot))) {
            ny = (int32_t)((foot & ~15) - hy) << 8;
            o->vy = 0; landed = 1;
        }
    } else if (o->vy < 0 && en_solid(en_tile(o->stage, px(o->x), px(ny) - hy))) {
        ny = o->y; o->vy = 0;
    }
    o->y = ny;
    return landed;
}
void en_move_free(Obj *o) { o->x += o->vx; o->y += o->vy; }

/* ---- MM4 movers (fixed bank physics) -------------------------------------- */
void en_gravity4(Obj *o) { o->vy += 0x40; if (o->vy > 0x700) o->vy = 0x700; }
/* MM4's entity probes test collision bit 4 (the nibble's bit 0) for every probe: walls,
 * spikes ($3), the boss shutter ($5), Drill's $7 and Dust's $9 cells are solid; ladder
 * tops ($4), water and Pharaoh's quicksand ($C) are not. A switched cell (a broken Dust
 * block, an erased Ring bridge, ...) is what MM6's map says now. */
static int solid4_at(int stage, int x, int y)
{
    int c = en4_coll(stage, x, y), on = 0;
    if (c < 0 || (mm6_crossover_cell_at(stage, x, y, 0, &on) >= 0 && on)) return en_solid(en_tile(stage, x, y));
    return c & 1;
}
static int solid4(const Obj *o, int dx, int dy) { return solid4_at(o->stage, px(o->x) + dx, px(o->y) + dy); }
/* entity_player_collide ($F0F8, the gravity move): y by vy (+ = down), then the probe
 * row: falling, y + foot at each x; rising, y + head. Contact snaps (the probe row on the
 * tile's edge) and sets vy = +1.00 (entity_stop_y), else gravity. 1 landed, 2 ceiling. */
int en_fall4(Obj *o, int foot, int head, const int8_t *xs, int n)
{
    o->y += o->vy;
    int y = px(o->y), hit = 0;
    for (int i = 0; i < n && !hit; ++i)
        if (o->vy >= 0 ? solid4(o, xs[i], foot) : solid4(o, xs[i], head)) hit = 1;
    if (hit && o->vy >= 0) { o->y = (int32_t)(((y + foot) & ~15) - foot) << 8; o->vy = 0x100; return 1; }
    if (hit) { o->y = (int32_t)((((y + head) & ~15) + 16) - head) << 8; o->vy = 0x100; return 2; }
    en_gravity4(o);
    return 0;
}
/* entity_horiz_dispatch ($F3ED): x by vx, the wall probe column at x +- hx (rows ys);
 * a wall puts it back against the tile. 1 = wall. */
int en_walk4(Obj *o, int hx, const int8_t *ys, int n)
{
    if (!o->vx) return 0;
    o->x += o->vx;
    int e = o->vx > 0 ? hx : -hx;
    for (int i = 0; i < n; ++i)
        if (solid4(o, e, ys[i])) {
            int x = px(o->x) + e;
            o->x = (int32_t)(o->vx > 0 ? (x & ~15) - 1 - hx : (x | 15) + 1 + hx) << 8;
            return 1;
        }
    return 0;
}

/* ---- MM5 set-piece helpers (mm6_enemies_ai.h) ----------------------------- */
int en_rider(const Obj *o)
{
    int x, y; en_player_pos(&x, &y); (void)x;
    return R(O_INBOX + o->slot) == 0x20 && y < px(o->y);
}
void en_carry(const Obj *o, int on, int32_t x0, int32_t y0)
{
    if (!on || (o->x == x0 && o->y == y0)) return;
    if (o->x != x0) en_push_player(o->stage, (int)(o->x - x0));
    int32_t ny = en_get_y(0) + (o->y - y0);
    W(O_YPAGE, (uint8_t)(ny >> 16)); W(O_Y, (uint8_t)(ny >> 8)); W(O_YSUB, (uint8_t)ny);
}
/* the flip flag: en_stage_ram()[EN5_RAM_FLIP] (cleared with the stage RAM and on a restart) */
static int mm5_now(void) { int k = mm6_crossover_current(); return mm6x_is_game(k, 5); }
int en5_flipped(void) { return mm5_now() && s_sram[EN5_RAM_FLIP] != 0; }
void en5_set_flipped(int f) { if (mm5_now()) s_sram[EN5_RAM_FLIP] = f ? 1 : 0; }
/* MM5 E7B7 (gravity $40 down, landing on floors) / E9E1 + the flipped probes (gravity up,
 * "landing" on ceilings, yvel 01.00 = EA29): head / foot swap roles while o->up */
int en_fall5(Obj *o, int foot, int head, const int8_t *xs, int n)
{
    if (!o->up) return en_fall4(o, foot, head, xs, n);
    o->y += o->vy;
    int y = px(o->y), hit = 0;
    for (int i = 0; i < n && !hit; ++i)
        if (o->vy <= 0 ? solid4(o, xs[i], -foot) : solid4(o, xs[i], -head)) hit = 1;
    if (hit && o->vy <= 0) { o->y = (int32_t)((((y - foot) & ~15) + 16) + foot) << 8; o->vy = -0x100; return 1; }
    if (hit) { o->y = (int32_t)(((y - head) & ~15) - 1 + head) << 8; o->vy = -0x100; return 2; }
    o->vy -= 0x40; if (o->vy < -0x700) o->vy = -0x700;
    return 0;
}

/* ---- MM1 movers (bank 5 motion_tick / vertical_collision, fixed probes) ----- */
uint8_t en1_rd(unsigned bank, unsigned addr)
{
    if (!s_mm1) return 0;
    return addr >= 0xC000 ? s_mm1[0x1C000u + (addr & 0x3FFFu)] : s_mm1[(bank & 7u) * 0x4000u + (addr & 0x3FFFu)];
}
void en1_row_raw(int row, int *yvel, int *xvel)
{
    unsigned a = 0xF54Cu + (unsigned)(row & 0xFF);
    *yvel = (int16_t)(en1_rd(7, a) | en1_rd(7, a + 1) << 8);
    *xvel = (int16_t)(en1_rd(7, a + 2) | en1_rd(7, a + 3) << 8);
}
void en1_row(Obj *o, int row) { int y, x; en1_row_raw(row, &y, &x); o->vy = -y; o->vx = x; }
void en1_gravity(Obj *o) { o->vy += 0x40; if (o->vy > 0xC00) o->vy = 0xC00; }
/* MM1's collision class at a world px (sample_tile, fixed $CCB7: override records first,
 * then the stage's remapped class): 0 air, 1 solid, 2 ladder, 3 spikes, 4 solid (snow top),
 * 5 Ice's class 5, 6 Fire's class 6. A switched cell (appearing block on, Guts block lifted)
 * is what MM6's map says now; outside the screen: air. */
int en1_class(int stage, int x, int y)
{
    if (!mm6x_is_game(stage, 1) || x < 0 || y < 0 || y >= 240) return 0;
    int on = 0;
    if (mm6_crossover_cell_at(stage, x, y, 0, &on) >= 0 && on) return en_solid(en_tile(stage, x, y)) ? 1 : 0;
    int page = x >> 8, x16 = (x & 255) >> 4, y16 = y >> 4;
    int ov = mm6x1_override(mm6x_mm1_stage(stage), page, x16, y16, NULL);   /* [S1] 0-9 */
    if (ov == 1 || ov == 2) return 1;
    int c = mm6x1_cell(mm6x_mm1_stage(stage), page, x16, y16, NULL, NULL);
    return c < 0 ? 0 : c;
}
static int cls1(const Obj *o, int x, int y) { return en1_class(o->stage, x, y); }
int en1_frozen(const Obj *o) { return mm6_weapons_mm1_frozen(o->slot) != 0; }
int en1_motion(Obj *o, int flags, int hw, int hh)
{
    /* frozen by the Ice Slasher (MM1 ent_timer != 0): no x move, no vertical step; the
     * horizontal despawn stays (the framework's en_offscreen) */
    if (en1_frozen(o)) return 0;
    if (hw <= 0) hw = o->kd->hit_w / 2;
    if (hh <= 0) hh = o->kd->hit_h / 2;
    int r = 0;
    /* move_right / move_left: x by xvel along the facing; tile collide: the wall probe at
     * the leading edge, rows y - hh and y + hh - 1, class 1 only; pushed out to the tile */
    int32_t nx = o->right ? o->x + o->vx : o->x - o->vx;
    if (flags & EN1_F_TILE) {
        int y = px(o->y), e = o->right ? px(nx) + hw : px(nx) - hw;
        if (cls1(o, e, y - hh) == 1 || cls1(o, e, y + hh - 1) == 1) {
            int ex = o->right ? (e & ~15) - hw : (e & ~15) + 16 + hw;
            nx = (int32_t)ex << 8 | (nx & 0xFF);
            r |= EN1_WALL;
        }
    }
    o->x = nx;
    /* step_y_velocity: y -= yvel (here + vy); $E8-$FB or < 4 = the screen edge: despawn */
    int32_t ny = o->y + o->vy;
    int py = px(ny) & 0xFF;
    if ((py >= 0xE8 && py < 0xFC) || py < 4) { o->fate = 2; return r | EN1_GONE; }
    if (!(flags & (EN1_F_TILE | EN1_F_GRAVITY))) { o->y = ny; return r; }   /* a floater: y only */
    if (flags & EN1_F_TILE) {
        /* vertical_collision: rising (MM1 yvel >= 0) the head probe, falling the feet, at
         * x +- (hw - 1), classes 1 and 4; contact snaps to the tile and sets yvel FF.40 */
        int up = o->vy <= 0, pyv = py + (up ? -hh : hh), x = px(o->x);
        int c0 = cls1(o, x + hw - 1, pyv), c1 = cls1(o, x - hw + 1, pyv);
        if (c0 == 1 || c0 == 4 || c1 == 1 || c1 == 4) {
            o->y = (int32_t)(up ? (pyv & 0xF0) + 0x10 + hh : (pyv & 0xF0) - hh) << 8;
            o->vy = 0xC0;
            return r | EN1_LANDED | (up ? EN1_CEILING : 0);
        }
    }
    if (flags & EN1_F_GRAVITY) en1_gravity(o);
    o->y = ny;
    return r;
}
/* MM1 guarded_hit_clank (05:$AFA3): a shot that hits while closed is used up, sound $1D */
int en1_clank(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    mm6_music_mm1_sfx(0x1D);                                /* deflect_clank */
    return 1;
}
int en1_activated(const Obj *o) { return (R(O_FLAGS + o->slot) & EN1_ACT) != 0; }
void en1_set_activated(Obj *o, int on) { W(O_FLAGS + o->slot, on ? R(O_FLAGS + o->slot) | EN1_ACT : R(O_FLAGS + o->slot) & ~EN1_ACT); }

/* ---- MM4 terrain hooks (the gimmicks the stage step left to the AIs) ------- */
int en4_coll(int stage, int x, int y)
{
    if (stage >= 0 && stage == mm6_wily4h_guest()) stage = MM6X_WILY4_FIRST + 2;   /* [H4] a refight: Wily 3's arena */
    if (!mm6x_is_game(stage, 4) && !mm6x_is_game(stage, 5)) return -1;   /* MM1: step 3 if its AIs need it */
    if (x < 0 || y < 0 || y >= 240) return -1;
    if (mm6x_is_game(stage, 5)) return mm6x5_cell(mm6x_mm5_stage(stage), x >> 8, (x & 255) >> 4, y >> 4, NULL, NULL);   /* [S5] castle too */
    return mm6x4_cell(mm6x_mm4_stage(stage), x >> 8, (x & 255) >> 4, y >> 4, NULL, NULL);   /* [S4] */
}
/* bank (stage | $20) at $A000: $B500 layout of a screen, $A900 its 8x8 blocks,
 * $A500 the block's 4 metatiles, $A000-$A3FF their tiles, $A400 attribute */
int en4_metatile(int stage, int screen, int x16, int y16, uint8_t tiles[4], uint8_t *pal)
{
    if (!mm6x_is_game(stage, 4) && !mm6x_is_game(stage, 5)) return -1;   /* MM1: step 3 if its AIs need it */
    if (mm6x_is_game(stage, 5) && mm6x_mm5_stage(stage) >= 8)   /* [S5] the castle: two banks (mm6_crossover5.c) */
        return y16 > 14 ? -1 : mm6x5_screen_cell(mm6x_mm5_stage(stage), screen, x16, y16, tiles, pal);
    if (stage >= 24 && !mm6x_is_mm4x(stage)) {         /* [S4] */
        /* MM5 stage bank (= stage) at $A000: $A900 layout of a screen, $B600 + 64 layout its 8x8
         * blocks, $B200 the block's 4 metatiles, $AD00-$B0FF their tiles, $B100 attribute */
        if (!s_mm5 || screen < 0 || screen > 0x5F || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 14) return -1;
        const uint8_t *b = s_mm5 + (unsigned)(stage - 24) * 0x2000u;
        uint8_t blk = b[0x1600u + b[0x0900u + (unsigned)screen] * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1)];
        uint8_t mt = b[0x1200u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1)];
        if (tiles) for (int t = 0; t < 4; ++t) tiles[t] = b[0x0D00u + 0x100u * (unsigned)t + mt];
        if (pal) *pal = b[0x1100u + mt] & 3;
        return b[0x1100u + mt] >> 4;
    }
    if (!s_mm4 || stage < 16 || stage >= NSTAGES || screen < 0 || screen > 0x3F || x16 < 0 || x16 > 15 || y16 < 0 || y16 > 14) return -1;
    const uint8_t *b = s_mm4 + (unsigned)(mm6x_mm4_stage(stage) | 0x20) * 0x2000u;   /* [S4] */
    uint8_t blk = b[0x0900u + b[0x1500u + (unsigned)screen] * 64u + (unsigned)(y16 >> 1) * 8u + (unsigned)(x16 >> 1)];
    uint8_t mt = b[0x0500u + blk * 4u + (unsigned)(y16 & 1) * 2u + (unsigned)(x16 & 1)];
    if (tiles) for (int t = 0; t < 4; ++t) tiles[t] = b[0x100u * (unsigned)t + mt];
    if (pal) *pal = b[0x0400u + mt] & 3;
    return b[0x0400u + mt] >> 4;
}
/* [G1] 1: $2000 and $2400 show the same CIRAM page (MM6's horizontal mirroring: a room scrolls sideways inside
 * one nametable, columns wrapping at 256), 0: side by side (vertical mirroring: the next page is the other one) */
static int nt_wraps(const uint8_t *ci)
{
    for (int i = 0; i < 0x3C0; ++i)
        if (ci[i] != ci[0x400 + i]) return cyc_render_nametable((uint16_t)(0x2000 + i)) == cyc_render_nametable((uint16_t)(0x2400 + i));
    return 1;                                                 /* (the same bytes: either way) */
}
/* The camera page's nametable is $FA bit 0. Side by side (vertical mirroring), the next page is the other
 * nametable (as mm6_enemies_wood.c). [G1] Wrapping (horizontal mirroring, which MM6's stages use): the cell is
 * written at (x & 255) of the camera's nametable while its column is on screen (cell left edge in cam - 7 ..
 * cam + 248); a cell of the next page went into the other, unseen nametable before (H5, DM3 page 15). */
void en_put_cell(int x, int y, const uint8_t tiles[4], int pal)
{
    if (x < 0 || y < 0 || y >= 240 || cyc_mod_isolated()) return;
    size_t len = 0;
    const uint8_t *ci = cyc_ppu_ciram(&len);
    if (!ci || len < 0x800) return;
    int page = x >> 8, dp = page - R(0x57), cam = R(0x57) << 8 | R(0x56), cx = x & ~15;
    if (nt_wraps(ci)) { if (cx <= cam - 8 || cx > cam + 248) return; dp = 0; }   /* (the left and right edge part cells */
                                                              /* share a column: the one not under MM6's 8-px left mask) */
    else if (dp < 0 || dp > 1) return;                        /* not in either nametable now */
    size_t nt = (size_t)((R(0xFA) + dp) & 1) * 0x400u;
    int col = (x & 255) >> 4 << 1, row = y >> 4 << 1;
    cyc_mod_ciram_upload(nt + (size_t)row * 32 + (size_t)col, tiles, 2);
    cyc_mod_ciram_upload(nt + (size_t)(row + 1) * 32 + (size_t)col, tiles + 2, 2);
    size_t a = nt + 0x3C0u + (size_t)(y >> 5) * 8u + (size_t)((x & 255) >> 5);
    int sh = ((y & 16) ? 4 : 0) | ((x & 16) ? 2 : 0);
    uint8_t v = (uint8_t)((ci[a] & ~(3 << sh)) | (pal & 3) << sh);
    cyc_mod_ciram_upload(a, &v, 1);
}
/* MM4's player pushes (Toad's wind and currents, as MM2 player_handle_conveyor):
 * x by dx (8.8, + = right) as far as walls let him; not while MM6 knocks him back */
void en_push_player(int stage, int dx)
{
    if (!dx || R(0x95)) return;
    int x, y; en_player_pos(&x, &y);
    int dir = dx > 0 ? 1 : -1;
    for (int step = dx; step * dir > 0; step -= dir * 0x100) {
        int32_t nx = en_get_x(0) + step;
        int edge = px(nx) + 8 * dir, blocked = 0;
        for (int dy = -8; dy <= 8; dy += 8) blocked |= en_solid(en_tile(stage, edge, y + dy));
        if (blocked) continue;
        W(O_XPAGE, (uint8_t)(nx >> 16)); W(O_X, (uint8_t)(nx >> 8)); W(O_XSUB, (uint8_t)nx);
        return;
    }
}
void en_gravity(Obj *o) { o->vy += 0x41; if (o->vy > 0x700) o->vy = 0x700; }
void en_gravity3(Obj *o) { o->vy += 0x55; if (o->vy > 0x700) o->vy = 0x700; }

int en_trace(void) { return s_trace; }

/* as 3F:E485: off the camera's 256 px or above/below the screen */
int en_offscreen(const Obj *o)
{
    if (o->local == s_st[o->stage].boss) return 0;
    if (o->stage == MM6X_WILY5X_FIRST + 1 && o->kd->game == 5 && o->kd->type == 0x7C) return 0;   /* [W5a] Circring Q9's parts: its own culling (mm6_boss5w_circ.c) */
    if (mm6x_is_dark5(o->stage) && o->kd->game == 5 && (o->kd->type == 0xB3 || o->kd->type == 0xA2)) return 0;   /* [G1] Dark Men + children: MM5's end-of-frame culling in their own code */
    /* [D3] MM3's Doc Robots and their children: MM3's own culling (mm6_boss3d.c) */
    if (o->kd->game == 3 && o->kd->type >= 0x68 && o->kd->type <= 0x6F && R(O_BANK + o->slot) == 0x39) return 0;
    /* [H3] MM3 Wily 3's pushers ($8B-$8D, world coordinates) wrap inside their screen: kept */
    if (o->kd->game == 3 && o->kd->type >= 0x8B && o->kd->type <= 0x8D && (px(o->x) >> 8) == R(0x57)) return 0;
    int y = px(o->y), sx = px(o->x) - CAM_X;
    /* MM1 (motion_tick): gone when its x screen is not the camera's (the vertical exits are
     * en1_motion's); the Guts lifts ($2C) stay for the whole room (mm6_gimmick1.c) */
    /* [H1] and Wily 3's pushers ($2F / $30, mm6_set1.c: MM1 never culls them; they keep to the camera) */
    if (o->kd->game == 1) return o->kd->type != 0x2C && o->kd->type != 0x2F && o->kd->type != 0x30 && (sx < 0 || sx > 255);
    /* MM3 kinds whose spawn flags (bank $00 $A000 + type) have bit3 may be up to 72 px off screen;
     * MM4 (fixed $DB72): spawn flags bit3 48 px, types $20-$23 (Ring's bridges) 2 screens */
    int m = o->kd->game == 3 && s_mm3 && (s_mm3[o->kd->type] & 0x08) ? 72 : 0;
    if (o->kd->game == 4) m = o->kd->type >= 0x20 && o->kd->type <= 0x23 ? 512 : (o->kd->sflags & 0x08) ? 48 : 0;
    if (o->kd->game == 5) {                               /* MM5 fixed $DFC3: flags bit3 48 px; never: $4A $4B $78 $AB $BA */
        uint8_t t = o->kd->type;
        if (t == 0x4A || t == 0x4B || t == 0x78 || t == 0xAB || t == 0xBA) return 0;
        m = (o->kd->sflags & 0x08) ? 48 : 0;
    }
    return y < 0 || y >= 0xF8 || sx < 4 - m || sx > 255 + m;
}

static int take_hits(Obj *o);
/* Weapon hits from MM6's shots ($056C = weapon << 4 | damage). 1 = hurt, 2 = killed.
 * MM6_ENEMY_TRACE logs each hit: the shot byte and the hp before / after. */
int en_take_hits(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    int hp = o->hp, r = take_hits(o);
    if (s_trace && v && (r || hp != o->hp))
        fprintf(stderr, "[enemies] hit %s ($%02X) shot $%02X hp %d -> %d%s\n", o->kd->name, o->kd->type, v, hp, o->hp, r == 2 ? " killed" : "");
    return r;
}
static int take_hits(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    if (!v || v == 0x20 || v == 0x30 || v == 0x40) return 0;
    if (o->kd->game == 5 && (v >> 4) == 0xE) {
        /* MM5 1C:80B5: Water Wave / Star Crash ($32 = 1 / 9) whose table entry for the type has bit 7
         * delete it outright (F2C4: no explosion, no drop, $0438 = $FF so the list entry may come
         * back), before anything else: whatever its hp ($7F too), its shape or its stun (Star Crash's
         * shot goes too: its own file). The AI must let the shot reach it (a class shots hit while
         * that weapon is selected, e.g. the falling crystal $26 of mm6_enemies5_crystal.c). */
        int d5 = mm6_weapons_mm5_damage(o->kd->type, v), id = mm6_weapons_mm5_index();
        if (d5 >= 0 && (d5 & 0x80) && (id == 1 || id == 9)) { o->hp = 0; o->fate = 2; return 2; }
    }
    if ((R(O_CLASS + o->slot) >> 4) == 6 || R(O_CLASS + o->slot) == CLS_DEFLECT) return 0;   /* the class the shot met: shield */
    if (o->kd->game == 1) {
        /* MM1 (05:$BEC2 apply_weapon_damage): hp -= the type's table entry, plain subtraction
         * (20 hp; most entries 20 = one hit), sound $1B; a 0 entry is still a hit (the shot
         * is used up, nothing else). The buster: dmg1[0] per power unit (a full charge 3x);
         * MM1 weapons: their table (W's mm6_weapons_mm1_damage; the Ice Slasher's is all 0,
         * its freeze is W's); MM6 / MM2-MM5 weapons their damage in buster-shot units (the
         * smallest MM1 weapon damage when the buster does 0; 0 when every entry is 0). */
        int w = v >> 4, dmg, d1, b1 = buster1(o->kd), unit = b1;   /* (b1: the crossover balance) */
        for (int i = 1; i < 7 && !unit; ++i) if (o->kd->dmg1[i] && (!unit || o->kd->dmg1[i] < unit)) unit = o->kd->dmg1[i];
        if (v == 0x14) dmg = 2 * b1;
        else if (w == 1) dmg = b1 * (v & 0x0F);
        else if (w == 0xE && (d1 = mm6_weapons_mm1_damage(o->kd->type, v)) >= 0) dmg = d1;
        else if (w == 0xE && mm6_weapons_mm1_index() >= 0) dmg = o->kd->dmg1[mm6_weapons_mm1_index() & 7];
        else dmg = unit * (v & 0x0F);
        mm6_music_mm1_sfx(0x1B);
        if (!dmg) return 0;
        o->flash = 1;
        o->hp -= dmg;
        if (o->hp <= 0) { o->hp = 0; o->fate = 7; return 2; }
        return 1;
    }
    if (o->kd->game == 5) {
        /* MM5 (1C:809D): buster table nonzero = 1 damage, 3 with a full charge (MM6 power 3), 0 =
         * tink; MM5 weapons their table & $7F (bit 7 with Water Wave / Star Crash: above);
         * MM6 / MM2-MM4 weapons their own damage. A hit stuns for 8 frames (1C:818D, stun $05B8 = 8):
         * further hits do nothing meanwhile (O_FLAGS bits 2-3, EN5_STUN, counted down by the
         * framework every other frame). hp $7F: cannot be hurt. */
        int w = v >> 4, dmg = w == 1 ? ((v & 0x0F) >= 3 ? 3 : 1) : (v & 0x0F), d5;
        if (R(O_FLAGS + o->slot) & EN5_STUN) return 0;
        if (v == 0x14) dmg = 2;
        else if (w == 0xE && (d5 = mm6_weapons_mm5_damage(o->kd->type, v)) >= 0)
            dmg = d5 & 0x7F;
        if (!dmg || o->kd->hp >= 0x7F || (w == 1 && !o->kd->buster)) return 0;
        o->flash = 1; SOUND(0x35);
        W(O_FLAGS + o->slot, R(O_FLAGS + o->slot) | EN5_STUN);
        o->hp -= dmg;
        if (o->hp <= 0) {
            o->hp = 0;
            if (o->slot != 8 && mm6_weapons_mm5_gravity_kill(o->slot)) {   /* Gravity Hold: falls up (1D:B119) */
                o->phase = EN5_FALL_UP; o->timer = 0; o->vx = o->vy = 0; o->cls = 0;
                return 2;
            }
            o->fate = 1; return 2;
        }
        return 1;
    }
    if (o->kd->game == 4) {
        /* MM4 (3A:8097): real hp; the buster does MM4's buster damage per power unit (a full
         * charge = 3x), MM4 weapons their MM4 table damage, MM6 / MM2 / MM3 weapons their own
         * damage; 0 or hp $7F: no effect. No invulnerability: every hit counts. */
        int w = v >> 4, dmg = w == 1 ? o->kd->buster * (v & 0x0F) : (v & 0x0F), d4;
        if (v == 0x14) dmg = 2 * (o->kd->buster ? o->kd->buster : 1);
        else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(o->kd->type, v)) >= 0)
            dmg = d4 >= 0x80 ? 0 : d4;                        /* MM4 weapon ($FF: Flash Stopper's freeze) */
        if (!dmg || o->kd->hp >= 0x7F || (w == 1 && !o->kd->buster)) return 0;
        o->flash = 1; SOUND(0x35);
        o->hp -= dmg;
        if (o->hp <= 0) { o->hp = 0; o->fate = 1; return 2; }
        return 1;
    }
    if (o->kd->game == 3) {
        /* MM3: real hp; the buster does MM3's buster damage per power unit, MM6 and MM2 weapons their
         * own damage (MM3 weapon damage once they exist); buster damage 0 or hp $7F: no effect */
        int w = v >> 4, dmg = w == 1 ? o->kd->buster * (v & 0x0F) : (v & 0x0F), d3;
        if (v == 0x14) dmg = 2 * (o->kd->buster ? o->kd->buster : 1);
        else if (w == 0xE && (d3 = mm6_weapons_mm3_damage(o->kd->type, v)) >= 0)
            dmg = d3 == 0x58 ? 0 : d3;                        /* MM3 weapon: MM3's table ($58: Spark's freeze) */
        if (!dmg || o->kd->hp >= 0x7F || (w == 1 && !o->kd->buster)) return 0;
        o->flash = 1; SOUND(0x35);
        o->hp -= dmg;
        if (o->hp <= 0) { o->hp = 0; o->fate = 1; return 2; }
        return 1;
    }
    if ((v >> 4) == 1 && !o->kd->buster) return 0;           /* MM2: immune to the buster */
    int dmg = v & 0x0F, d2 = mm6_weapons_mm2_damage(o->kd->type, -1, v);
    { int tp = b2w_part_themed(o->kd->type, v); if (tp > 0) d2 = tp; }   /* [A] a fortress boss's part: the weakness chart */
    if (d2 == 0) return 0;                                    /* MM2 weapon that does nothing to it */
    if (d2 > 0) {
        /* MM2: 20 hp, damage doubled on Normal; ours: the buster hits it takes
         * (hp + 1 of them). As many hits as in MM2, rounded up. */
        int hits = (20 + 2 * d2 - 1) / (2 * d2), full = s_st[o->stage].hp[o->local] + 1;
        dmg = (full + hits - 1) / hits;
    }
    o->flash = 1; SOUND(0x35);
    o->hp -= dmg;
    if (o->hp < 0) { o->fate = 1; return 2; }
    return 1;
}

int en_count(int stage, uint8_t mm2)
{
    int local = local_of_mm2(stage, mm2), n = 0;
    if (local < 0) return 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s) n += R(O_TYPE + s) == k_types[local];
    return n;
}
/* A child object of MM2 kind mm2 at (x, y) world px; -1 when no slot is free. */
int en_spawn(int stage, uint8_t mm2, int x, int y, int right)
{
    int local = local_of_mm2(stage, mm2);
    if (local < 0) return -1;
    for (int s = LAST_SLOT; s >= FIRST_SLOT; --s) {
        if (R(O_TYPE + s)) continue;
        W(O_TYPE + s, k_types[local]); W(O_CONT_LO + s, 0); W(O_CONT_HI + s, 0x80); W(O_BANK + s, 0x39);
        W(O_SPRBANK + s, BANK_ALIAS(stage)); W(O_FLAGS + s, 1 | (right ? 0x40 : 0)); W(O_INDEX + s, 0xFF);
        static const uint16_t clr[] = {O_VXSUB, O_VX, O_VYSUB, O_VY, O_PHASE, O_TIMER, O_AUX, O_CLASS, O_INBOX, O_YPAGE, O_XSUB, O_YSUB};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
        W(O_XPAGE + s, x >> 8); W(O_X + s, x); W(O_Y + s, y);
        return s;
    }
    return -1;
}
void en_set_speed(int s, int vx, int vy)
{
    W(O_VX + s, vx >> 8); W(O_VXSUB + s, vx); W(O_VY + s, vy >> 8); W(O_VYSUB + s, vy);
}

/* ---- dispatch ----------------------------------------------------------- */
/* As 31:997D, the per-frame hit check of MM6's Robot Masters, with MM2's
 * damage: buster = MM2's buster damage x the shot's power (1, full charge 3),
 * the boss's own game's weapons its own tables; the weakness chart's pick from
 * each other game (mm6_weak.c, td) its themed damage; other weapons the buster
 * damage (Plant Barrier / Centaur Flash 0). After a damaging hit the
 * boss blinks and ignores hits for MM2's 18 frames ($0640). Death: fate 4.
 * Crossover balance (not from the games): MM1-MM3 Robot Masters take 1 per plain buster shot
 * (BB), 28 shots for the bar and 10 with full charges, as MM4 / MM5's do; their own games'
 * buster damage (b->dmg1[0], b->buster: 2-3 per shot) is not used. Weapons are unchanged; the
 * fallbacks that do "the buster's damage" do BB too, as MM4 / MM5's do. */
#define BB 1
static int boss_hits(Obj *o);
int en_boss_hits(Obj *o)
{
    uint8_t v = R(O_INBOX + o->slot);
    /* [B1c] a refight Robot Master on MM1's Wily stages (his kind $80 + mode): his own stage's rows,
     * iframes and chart picks (MM1: the mode's row; the refights keep the "MM1 Robot Masters" rows) */
    int st = o->stage;
    if (mm6x_is_wily1(st) && o->kd->game == 1 && o->kd->type >= 0x80 && o->kd->type < 0x86) o->stage = 32 + (o->kd->type - 0x80);
    int hp = o->hp, r = boss_hits(o);
    o->stage = st;
    if (s_trace && v && hp != o->hp)
        fprintf(stderr, "[enemies] boss hit stage %d shot $%02X hp %d -> %d%s\n", o->stage, v, hp, o->hp, r == 2 ? " killed" : "");
    return r;
}
static int boss_hits(Obj *o)
{
    const Mm2Boss *b = boss_def(o->stage);
    const int bg = game_of(o->stage);
    uint8_t v = R(O_INBOX + o->slot);
    W(O_INBOX + o->slot, 0);
    uint8_t t = R(0x0640);
    if (t) { W(0x0640, t - 1); o->flash = (t & 2) != 0; return 0; }
    if (!v || v == 0x20 || v == 0x30 || v == 0x40 || (o->cls >> 4) == 6 || o->cls == CLS_DEFLECT) return 0;   /* shields */
    int w = v >> 4, dmg;
    int td = mm6_weak_hit(o->stage, v);                       /* the chart's pick from another game (mm6_weak.c) */
    if (bg == 1) {
        /* MM1 (05:$A1xx boss hit, F:$FDEE + mode * 8): the buster dmg1[0] per shot (a full charge
         * 3x); MM1 weapons their dmg1 column (MM1 weapon id $5F); the chart's picks (td) their
         * themed damage; other MM6 / MM2-MM5 weapons the buster's (Plant Barrier / Centaur Flash
         * 0 unless a pick). A 0 entry still counts as a hit (MM1: iframes, sound, the shot used
         * up). After a hit MM1 ignores hits for its iframes (F:$C994: 30 or 63) and blinks. hp
         * as MM4 (MM1 hp - 1 in O_HP: 28 fills the bar; death when it goes negative). */
        int i1 = w == 0xE ? mm6_weapons_mm1_index() : -1;
        if (v == 0x14) dmg = 2 * BB;
        else if (w == 1) dmg = BB * ((v & 0x0F) >= 3 ? 3 : 1);
        else if (td >= 0) dmg = td;
        else if (i1 >= 0 && i1 < 8) dmg = b->dmg1[i1];
        else if (w == 0xE) dmg = BB;
        else dmg = (w == 0x9 || w == 0xC) ? 0 : BB;
        mm6_music_mm1_sfx(0x1B);
        W(0x0640, b->iframes ? b->iframes : 30); W(0x063F, 2); o->flash = 1;
        o->hp -= dmg;
        if (o->hp < 0) { o->hp = -1; o->fate = 4; return 2; }
        return dmg ? 1 : 0;
    }
    if (bg == 5) {
        /* MM5 (1C:809D, 1C:818D): buster 1 (a full charge 3); MM5 weapons their row of MM5's
         * table (b->dmg5 by MM5 weapon id; 0 = no effect); the chart's picks from the other
         * games (td) their themed damage; other MM6 / MM2-MM4 weapons the buster (Plant Barrier /
         * Centaur Flash 0 unless a pick). After a hit MM5 ignores hits for 48 frames (stun $30). hp as MM4's
         * (MM5 hp - 1 in O_HP: 28 fills the bar; death when it goes negative). */
        int i5 = w == 0xE ? mm6_weapons_mm5_index() : -1, d5;
        if (v == 0x14) dmg = 2;
        else if (w == 1) dmg = (v & 0x0F) >= 3 ? 3 : 1;
        else if (td >= 0) dmg = td;
        else if (i5 >= 0 && i5 < 13) dmg = b->dmg5[i5] & 0x7F;
        else if (w == 0xE && (d5 = mm6_weapons_mm5_damage(b->body, v)) >= 0) dmg = d5 & 0x7F;
        else if (w == 0xE) dmg = 1;
        else dmg = (w == 0x9 || w == 0xC) ? 0 : 1;
        if (!dmg) { SOUND(0x27); return 0; }
        SOUND(0x35); W(0x0640, 48); W(0x063F, 2); o->flash = 1;
        o->hp -= dmg;
        if (o->hp < 0) { o->hp = -1; o->fate = 4; return 2; }
        return 1;
    }
    if (bg == 4) {
        /* MM4 (3A:8097, L_830F): buster = MM4's buster damage per power unit; MM4 weapons
         * their row of MM4's table (b->dmg4; Flash Stopper's $FF = freeze, no damage);
         * the chart's picks (td) their themed damage; other MM6 / MM2 / MM3
         * weapons the buster (Plant Barrier / Centaur Flash 0 unless the weakness). After
         * a hit MM4 ignores hits for 48 frames (stun $30). 0 = no effect (tink). */
        int i4 = w == 0xE ? mm6_weapons_mm4_index() : -1, d4;
        if (v == 0x14) dmg = 2 * b->buster;
        else if (w == 1 || (v == 0xE1 && i4 == 0xC)) dmg = b->buster * (v & 0x0F);   /* (Flash Stopper's pellets: the buster) */
        else if (td >= 0) dmg = td;
        else if (i4 >= 0 && i4 < 14) dmg = b->dmg4[i4];
        else if (w == 0xE && (d4 = mm6_weapons_mm4_damage(b->body, v)) >= 0) dmg = d4;
        else if (w == 0xE) dmg = b->buster;
        else dmg = (w == 0x9 || w == 0xC) ? 0 : b->buster;
        if (dmg >= 0x80) dmg = 0;
        if (!dmg) { SOUND(0x27); return 0; }
        SOUND(0x35); W(0x0640, 48); W(0x063F, 2); o->flash = 1;
        /* MM6's bar (3E:CF4A) draws hp + 1 units ($1B = all 28; $1C would draw an 8th
         * tile and run on): the body's hp is MM4's minus 1, so it starts and fills at
         * MM4's 28 and dies when MM4's would reach 0 (MM2's bosses do the same) */
        o->hp -= dmg;
        if (o->hp < 0) { o->hp = -1; o->fate = 4; return 2; }
        return 1;
    }
    if (bg == 3) {
        /* MM3: buster = MM3's buster damage per power unit; the chart's picks (td) their
         * themed damage; other MM2 / MM4 / MM5 weapons the buster (Time Stopper 0);
         * other MM6 weapons the buster (Plant Barrier / Centaur Flash 0). 0 = no effect.
         * After a hit MM3 ignores hits for ~28 frames (hp |= $E0, 7 steps of 4). hp as MM4's
         * (MM3 hp - 1 in O_HP: 28 fills the bar; death when it goes negative, MM3's hp 0). */
        if (v == 0x14) dmg = 2 * BB;
        else if (w == 1) dmg = BB * (v & 0x0F);
        else if (td >= 0) dmg = td;
        else if (w == 0xE && mm6_weapons_mm3_index() >= 0) dmg = b->dmg3[mm6_weapons_mm3_index()];   /* MM3 weapon */
        else if (w == 0xE) {
            int m = mm6_weapons_selected();
            dmg = m == 6 ? 0 : m == 1 ? BB * ((v & 0x0F) >= 3 ? 3 : (v & 0x0F) ? (v & 0x0F) : 1) : BB;
        }
        else dmg = (w == 0x9 || w == 0xC) ? 0 : BB;
        if (!dmg) { SOUND(0x27); return 0; }
        SOUND(0x35); W(0x0640, 28); W(0x063F, 2); o->flash = 1;
        o->hp -= dmg;
        if (o->hp < 0) { o->hp = -1; o->fate = 4; return 2; }
        return 1;
    }
    if (v == 0x14) dmg = 2 * BB;                       /* Power punch */
    else if (w == 1) dmg = BB * (v & 0x0F);
    else if (td >= 0) dmg = td;
    else if (w == 0xE && (dmg = mm6_weapons_mm2_damage(-1, o->stage, v)) >= 0) {}   /* MM2 weapon: MM2's table */
    else dmg = (w == 0x9 || w == 0xC) ? 0 : BB;
    if (!dmg) return 0;
    SOUND(0x35); W(0x0640, 18); W(0x063F, 2); o->flash = 1;
    o->hp -= dmg;
    if (o->hp < 0) { o->hp = 0; o->fate = 4; return 2; }
    return 1;
}

AiFn mm6_boss3w(uint8_t type);                 /* [W3a] mm6_boss3w.c */
AiFn mm6_boss4w(uint8_t type);                 /* [K4a] mm6_boss4w.c */
AiFn mm6_boss5w(uint8_t type);                 /* [D5a] mm6_boss5w.c */
AiFn mm6_set3_ai(uint8_t type);                /* [H3] mm6_set3.c */
static AiFn ai3_for(uint8_t type)
{
    static AiFn (*const k_lookup[])(uint8_t) = {mm6_ai3_needle, mm6_ai3_magnet, mm6_ai3_gemini, mm6_ai3_hard,
                                               mm6_ai3_top, mm6_ai3_snake, mm6_ai3_spark, mm6_ai3_shadow,
                                               mm6_boss3_needle, mm6_boss3_magnet, mm6_boss3_gemini, mm6_boss3_hard,
                                               mm6_boss3_top, mm6_boss3_snake, mm6_boss3_spark, mm6_boss3_shadow,
                                               mm6_boss3w,         /* [W3a] MM3 fortress bosses (mm6_boss3w.h) */
                                               mm6_set3_ai,        /* [H3] endgame set pieces (mm6_set3.c) */
                                               mm6_boss3x_stub};   /* [S3] endgame bosses without an AI yet: last */
    for (unsigned i = 0; i < sizeof k_lookup / sizeof k_lookup[0]; ++i) {
        AiFn f = k_lookup[i](type);
        if (f) return f;
    }
    return NULL;
}
static AiFn ai_for(uint8_t mm2)
{
    /* one lookup per file; MM2 kinds are global, so each kind is implemented once */
    static AiFn (*const k_lookup[])(uint8_t) = {mm6_ai_heat, mm6_ai_air, mm6_ai_wood, mm6_ai_bubble, mm6_ai_quick, mm6_ai_metal,
        mm6_boss_heat, mm6_boss_air, mm6_boss_wood, mm6_boss_bubble, mm6_boss_quick, mm6_boss_flash, mm6_boss_metal, mm6_boss_crash,
        mm6_boss2w};   /* [B] MM2 Wily fortress bosses */
    for (unsigned i = 0; i < sizeof k_lookup / sizeof k_lookup[0]; ++i) {
        AiFn f = k_lookup[i](mm2);
        if (f) return f;
    }
    return NULL;
}
/* QA (MM6_MM4_IDLE=1): MM4 kinds without an AI are placed anyway, showing their first
 * anim in place (shootable with their MM4 hp, contact damage), to check positions, tiles
 * and palettes. Off by default: kinds without an AI are not spawned. */
static int s_idle4;
static void idle4(Obj *o)
{
    if (o->kd->nanims) en_anim(o, ANIM(o->kd->anim)->id, o->timer, 1);
    o->timer = (o->timer + 1) & 0xFF;
    en_take_hits(o);
}
/* MM4 platform placers: invisible solid blocks (spawn flags bit1, platform type 2): $01
 * (Dive, next to the mid-boss) is solid at once; $80 sub $37 (Toad, flags $96 = inert)
 * only once Escaroo's AI calls en4_placers_on() (MM4 clears their inert bit after his
 * intro). Phase 0 = inert, 1 = solid. MM6 class 5 with the nearest MM6 hitbox.
 * The other placed $80s are drawn parts (flags $94: inert, not solid): hidden until
 * en4_placers_on() wakes them, then their sub-type's anim (Dive's arena $7F / $81 / $83,
 * woken by the mid-boss $52; Ring's $0D waits for its pillar boss). aux = the sub-type. */
static int placed_sub(const Obj *o)
{
    /* the list entry's sub-type (Mm2Obj.secondary); entries at one spot are told apart by
     * list order: MM6 spawns them in that order (rising O_INDEX) */
    const M4Layout *L = layout_of(o->stage);
    int x = px(o->x), y = px(o->y), page = x >> 8, rank = 0, me = R(O_INDEX + o->slot);
    if (!L || page < 0 || page >= L->pages) return 0;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        if (s != o->slot && R(O_TYPE + s) == R(O_TYPE + o->slot) && px(en_get_x(s)) == x && px(en_get_y(s)) == y &&
            R(O_INDEX + s) < me) ++rank;
    const Mm2Stage *g = stage_def(o->stage);
    for (unsigned i = 0; i < g->nobj; ++i) {
        const Mm2Obj *m = obj_of(o->stage, i);
        if (m->type == o->kd->type && m->screen == (uint8_t)L->screen[page] && m->x == (x & 255) && m->y == y && !rank--) return m->secondary;
    }
    return 0;
}
static void placer4(Obj *o)
{
    o->hidden = 1;
    W(O_INBOX + o->slot, 0);
    if (o->kd->type == 0x80 && !o->aux) o->aux = placed_sub(o);
    if (o->kd->type == 0x80 && o->aux != 0x37 && en_anim_frames(o, o->aux)) {   /* a drawn part */
        o->cls = 0;
        if (o->phase) { o->hidden = 0; en_anim(o, o->aux, R(0xF3), 1); }
        return;
    }
    if (o->kd->type == 0x01) o->phase = 1;
    o->cls = o->phase ? 0x50 : 0;
    o->hitbox = (uint8_t)en_hitbox(o->kd->hit_w, o->kd->hit_h);
}
void en4_placers_on(int stage)
{
    if (!mm6x_is_game(stage, 4) && !mm6x_is_game(stage, 5)) return;
    for (int s = FIRST_SLOT; s <= LAST_SLOT; ++s)
        for (int i = 0; i < s_st[stage].nkinds; ++i)
            if (k_types[i] == R(O_TYPE + s) && kind_of(stage, i)->game == 4 &&
                (kind_of(stage, i)->type == 0x80 || kind_of(stage, i)->type == 0x01)) W(O_PHASE + s, 1);
}
/* MM4: one lookup per file, by MM4 type (each shared type is implemented once, in its
 * owner's file: tools/crossover/enemies/MM6_OBJECT_NOTES.md); bosses by routine type */
AiFn mm6_wily4h_ai(uint8_t type);              /* [H4] mm6_wily4h.c */
AiFn mm6_set4_ai(uint8_t type);                /* [H4] mm6_set4.c */
AiFn mm6_ai4x_enemies(uint8_t type);           /* [E4] mm6_enemies4x_ai.c */
static AiFn ai4_for(uint8_t type)
{
    static AiFn (*const k_lookup[])(uint8_t) = {mm6_ai4_bright, mm6_ai4_toad, mm6_ai4_drill, mm6_ai4_pharaoh,
                                               mm6_ai4_ring, mm6_ai4_dust, mm6_ai4_dive, mm6_ai4_skull,
                                               mm6_boss4_bright, mm6_boss4_toad, mm6_boss4_drill, mm6_boss4_pharaoh,
                                               mm6_boss4_ring, mm6_boss4_dust, mm6_boss4_dive, mm6_boss4_skull,
                                               mm6_wily4h_ai,   /* [H4] Wily 3's list pads / shells (mm6_wily4h.c) */
                                               mm6_set4_ai,     /* [H4] castle set pieces and enemies (mm6_set4.c) */
                                               mm6_ai4x_enemies,   /* [E4] castle-only enemies (mm6_enemies4x_ai.c) */
                                               mm6_boss4w,   /* [K4a] MM4 endgame bosses on the fortress base (mm6_boss4w.c) */
                                               mm6_boss4x_stub};   /* [S4] endgame bosses / set pieces without an AI yet: last */
    for (unsigned i = 0; i < sizeof k_lookup / sizeof k_lookup[0]; ++i) {
        AiFn f = k_lookup[i](type);
        if (f) return f;
    }
    if (type == 0x01 || type == 0x80) return placer4;
    if (!s_idle4) return NULL;
    for (int k = 16; k < 32; ++k) if (k_mm2_boss[k].body == type) return NULL;   /* not the Robot Masters */
    return idle4;
}
/* MM5 Beat plates ($B6 sub $79-$80, 1D:$ADED): no gravity, picked up on touch (MM5: player
 * state < 6 and the EF87 overlap; here MM6's pickup class 7 inbox), then gone for good: the
 * letter is W's (mm6_weapons_mm5_letter / _has_letter). aux = the sub-type. */
static int placed_sub(const Obj *o);
static void plate5(Obj *o)
{
    if (!o->aux) o->aux = placed_sub(o);
    int i = o->aux - 0x79;
    if (i < 0 || i > 7 || mm6_weapons_mm5_has_letter(i)) { o->fate = 2; return; }
    en_anim(o, o->aux, R(0xF3), 1);
    o->cls = 0;
    int x, y; en_player_pos(&x, &y);
    if (abs(x - px(o->x)) < 16 && abs(y - px(o->y)) < 20 && R(0x95) == 0) {   /* MM5 shape $00: [16, 20] */
        mm6_weapons_mm5_letter(i);                         /* (its sound too: MM5 $24) */
        o->fate = 2;
    }
}
static int s_idle5, s_idle1;
/* MM5: one lookup per file, by MM5 type (owners of shared types: MM6_OBJECT_NOTES.md section 11) */
static AiFn ai5_for(uint8_t type)
{
    static AiFn (*const k_lookup[])(uint8_t) = {mm6_ai5_gravity, mm6_ai5_wave, mm6_ai5_stone, mm6_ai5_gyro,
                                               mm6_ai5_star, mm6_ai5_charge, mm6_ai5_napalm, mm6_ai5_crystal,
                                               mm6_boss5_gravity, mm6_boss5_wave, mm6_boss5_stone, mm6_boss5_gyro,
                                               mm6_boss5_star, mm6_boss5_charge, mm6_boss5_napalm, mm6_boss5_crystal,
                                               mm6_boss5w};   /* [D5a] MM5 castle bosses / set pieces (mm6_boss5w.c) */
    for (unsigned i = 0; i < sizeof k_lookup / sizeof k_lookup[0]; ++i) {
        AiFn f = k_lookup[i](type);
        if (f) return f;
    }
    if (type == 0xB6) return plate5;
    if (!s_idle5) return NULL;
    for (int k = 24; k < 32; ++k) if (k_mm2_boss[k].body == type) return NULL;   /* not the Robot Masters */
    return idle4;
}
/* MM1 $FE activate record (spawner F:$D896): flags |= 8 (EN1_ACT) on every live object of
 * the record's type; type $1F also gets yvel 4.0 (up), type $09 anim_ctrl (O_TIMER) $40 and
 * yvel 4.0. The record spawns as pseudo kind $FE (secondary = the type) and goes at once. */
static void activate1(Obj *o)
{
    o->hidden = 1; o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int t = placed_sub(o), l = local_of_mm2(o->stage, (uint8_t)t);
    for (int s = FIRST_SLOT; s <= LAST_SLOT && l >= 0; ++s) {
        if (s == o->slot || R(O_TYPE + s) != k_types[l] || (R(O_FLAGS + s) & EXPL_FLAG)) continue;
        W(O_FLAGS + s, R(O_FLAGS + s) | EN1_ACT);
        if (t == 0x1F || t == 0x09) { W(O_VY + s, 0xFC); W(O_VYSUB + s, 0); }
        if (t == 0x09) W(O_TIMER + s, 0x40);
    }
    if (s_trace) fprintf(stderr, "[enemies] MM1 activate $%02X\n", t);
    o->fate = 2;
}
/* MM1 $42 Magnet Beam (Elec Man's stage): a pickup (MM1 flags $02, no gravity), touched
 * (the player's MM1 touch box +-7 x +-11 against its half-size) it is W's
 * (mm6_weapons_mm1_magnet_pickup: owned, energy full) and gone; already owned: gone. */
static void magnet1(Obj *o)
{
    if (mm6_weapons_mm1_magnet()) { o->fate = 2; return; }
    en_hold(o, (R(0xF3) >> 3) % o->kd->frames);
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    int x, y; en_player_pos(&x, &y);
    if (abs(x - px(o->x)) <= o->kd->hit_w / 2 + 7 && abs(y - px(o->y)) <= o->kd->hit_h / 2 + 11 && R(0x95) == 0) {
        mm6_weapons_mm1_magnet_pickup();
        o->fate = 2;
    }
}
/* MM1: one lookup per file, by MM1 type (bosses: the pseudo type $80 + stage); the stage
 * gimmicks that are objects (lifts, appearing blocks, flame pillars) are CS's */
AiFn mm6_boss1x_stub(uint8_t type);            /* [S1] mm6_boss1x_stub.c */
AiFn mm6_boss1x_refight(uint8_t type);         /* [S1] (a refight Robot Master on Wily 2 / 4: before the real ones) */
AiFn mm6_boss1w(uint8_t type);                 /* [B1a] mm6_boss1w.c: MM1 castle bosses (before the stand-ins) */
static AiFn ai1_for(uint8_t type)
{
    AiFn rf = mm6_boss1x_refight(type);
    if (rf) return rf;
    static AiFn (*const k_lookup[])(uint8_t) = {mm6_ai1_common, mm6_ai1_cut, mm6_ai1_ice, mm6_ai1_bomb, mm6_ai1_fire,
                                               mm6_ai1_elec, mm6_ai1_guts, mm6_ai1_gimmick,
                                               mm6_boss1_cut, mm6_boss1_ice, mm6_boss1_bomb, mm6_boss1_fire,
                                               mm6_boss1_elec, mm6_boss1_guts,
                                               mm6_boss1w,         /* [B1a] MM1 castle bosses */
                                               mm6_boss1x_stub};   /* [S1] Wily bosses / set pieces without an AI yet: last */
    for (unsigned i = 0; i < sizeof k_lookup / sizeof k_lookup[0]; ++i) {
        AiFn f = k_lookup[i](type);
        if (f) return f;
    }
    if (type == 0xFE) return activate1;
    if (type == 0x42) return magnet1;
    if (!s_idle1 || type >= 0x80) return NULL;            /* QA (MM6_MM1_IDLE=1): as MM6_MM4_IDLE, not the bosses */
    return idle4;
}
static AiFn kind_ai(const Mm2Kind *kd)
{
    return kd->game == 1 ? ai1_for(kd->type) : kd->game == 5 ? ai5_for(kd->type) : kd->game == 4 ? ai4_for(kd->type)
         : kd->game == 3 ? ai3_for(kd->type) : ai_for(kd->type);
}
static int has_ai_in(int stage, uint8_t type)
{
    int g = game_of(stage);
    return (g == 1 ? ai1_for(type) : g == 5 ? ai5_for(type) : g == 4 ? ai4_for(type) : g == 3 ? ai3_for(type) : ai_for(type)) != NULL;
}

static void init_obj(int s, int stage, int local)
{
    const Mm2Kind *kd = kind_of(stage, local);
    const StageSprites *st = &s_st[stage];
    if (R(O_INDEX + s) != 0xFF) {                             /* from the list: 81F0 leaves these stale */
        static const uint16_t clr[] = {O_VXSUB, O_VX, O_AUX, O_XSUB, O_YSUB};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
    }
    if (local == st->boss && s == 8) {                        /* the body, made by the intro object: all stale */
        static const uint16_t clr[] = {O_VXSUB, O_VX, O_VYSUB, O_VY, O_AUX, O_PHASE, O_TIMER, O_INBOX};
        for (unsigned i = 0; i < sizeof clr / sizeof clr[0]; ++i) W(clr[i] + s, 0);
    }
    W(O_SPRBANK + s, BANK_ALIAS(stage));
    W(O_HITBOX + s, st->hitbox[local]);
    if (local != st->boss) W(O_HP + s, st->hp[local]);       /* the boss keeps the filled bar ($1B) */
    int id = R(O_INDEX + s);
    if ((s_keep_hp[stage] >> local & 1) && id < 128 && s_list_hp[id]) W(O_HP + s, s_list_hp[id] - 1);   /* MM2: child hp */
    W(O_CLASS + s, kd->contact ? 0x10 | (kd->contact > 15 ? 15 : kd->contact) : 0);
    if (kd->game == 1 && local != st->boss) {
        /* MM1 (spawn_from_record F:$D9AD): flags 06:$A380 (bit2 shootable, bit1 contact; bit6 facing
         * right), velocity row 06:$A3C6, anim_ctrl 06:$A40C (here O_TIMER), hp 20. A child
         * (init_entity_slot F:$F67B: flags = the parent's facing | $02) only hurts. Class: shootable
         * and contact = 1, contact only = $D (shots pass), shootable only = 1 for 0, neither = 0. */
        int list = R(O_INDEX + s) != 0xFF, f = list ? kd->sflags : 0x02, c = kd->contact > 15 ? 15 : kd->contact;
        W(O_CLASS + s, (f & 0x04) ? 0x10 | ((f & 0x02) ? c : 0) : (f & 0x02) ? 0xD0 | c : 0);
        W(O_FLAGS + s, R(O_FLAGS + s) & ~EN1_ACT);
        if (list && kd->type < 0x4B) {
            int yv, xv;
            en1_row_raw(en1_rd(6, 0xA3C6u + kd->type), &yv, &xv);
            en_set_speed(s, xv, -yv);
            W(O_TIMER + s, en1_rd(6, 0xA40Cu + kd->type));
            W(O_FLAGS + s, (R(O_FLAGS + s) & ~0x40) | (f & 0x40));
        }
    }
    W(O_INBOX + s, 0);
    set_frameset(s, stage, st->fs_base[local]);
    W(O_CONT_LO + s, 3);                                      /* $8003: still MM6's idle loop */
}

/* MM6's boss intro object $93 in slot 8 (31:98AA) is about to start: it
 * draws the falling boss and the pose from slot 8's sprite bank (frameset
 * ids F1FC[0] / F204[0], reserved in build_stage) and runs its own frame
 * loop. The room CHR is loaded again: 3F:FA5F just queued Blizzard Man's. */
static void boss_intro(void)
{
    int stage = stage_now();
    /* (MM1: the boss kind's frames even before its AI exists: the room stays empty after the intro) */
    if (stage < 0 || (game_of(stage) == 1 ? s_st[stage].boss < 0 : mm6_enemies_boss_type(stage) < 0) || R(O_SPRBANK + 8) == BANK_ALIAS(stage)) return;
    W(O_SPRBANK + 8, BANK_ALIAS(stage));
    int room = room_of(stage, page_now());
    if (room >= 0) load_room(stage, room);
}
/* [H2] the intro's sprite bank and room CHR for slot 8 now (Wily 5's arena: its intro object
 * waits while Mega Man beams in, drawn before its first turn) */
void mm6_enemies_boss_intro(void) { if (R(O_TYPE + 8) == 0x93) boss_intro(); }
int mm6_enemies_boss_type(int stage)
{
    if (!s_built || stage < 0 || stage >= NSTAGES || !s_have[stage] || s_st[stage].boss < 0 || !has_ai_in(stage, k_mm2_boss[stage].body)) return -1;
    return k_types[s_st[stage].boss];
}
/* MM1: the boss kind's type even without an AI (the body made after the intro then goes at
 * once: no stock boss); other games as mm6_enemies_boss_type */
int mm6_enemies_boss_slot_type(int stage)
{
    if (!mm6x_is_game(stage, 1)) return mm6_enemies_boss_type(stage);
    if (!s_built || stage >= NSTAGES || !s_have[stage] || s_st[stage].boss < 0) return -1;
    return k_types[s_st[stage].boss];
}
const uint8_t *mm6_enemies_boss_palette(int stage) { return &boss_def(stage)->pal[0][0]; }
void mm6_enemies_boss_probe(int stage, int *x, int *y) { *x = boss_def(stage)->probe_x; *y = boss_def(stage)->probe_y; }

/* Fates 5 / 6 (store): one frame of the small explosion; gone at its end or
 * off screen (as $17's E485 test). The AI no longer runs. */
static int s_force_drop1 = -1;                                /* QA: MM6_MM1_DROP=<roll 0-99> */
static void small_explosion(int s, int stage, int local)
{
    int t = R(O_TIMER + s) + 1, len = EXPL_LEN;
    W(O_TIMER + s, t); W(O_INBOX + s, 0);
    Obj o;
    load(&o, s, stage, local);
    if (R(O_SPRBANK + s) != EXPL_BANK) {                       /* the kind's MM3 $71 */
        len = en_anim_len(&o, 0x71);
        en_anim(&o, 0x71, t, 0);
        if (o.fs >= 0) set_frameset(s, stage, o.fs);
        if (o.fs >= 0 && s_st[stage].fs_empty[o.fs]) W(O_FLAGS + s, R(O_FLAGS + s) | 1);
    }
    int sx = px(o.x) - CAM_X;
    if (t >= len && R(O_PHASE + s) == 1 && game_of(stage) == 1 && !R(O_YPAGE + s) && sx >= 0 && sx <= 255) {
        /* MM1's death drop (05:$BEE9, r = rng mod 100): < 12 none, 12-64 a bonus pearl (none
         * here), 65-79 small weapon, 80-94 small life, 95-96 large weapon, 97-98 large life,
         * 99 1-UP: the slot becomes that MM6 item as MM6's spawner (3A:81F0) and type $17's
         * drop make it (no list entry) */
        int n = s_force_drop1 >= 0 ? s_force_drop1 : en1_random(100), i = n < 65 ? -1 : n < 80 ? 0 : n < 95 ? 1 : n < 97 ? 2 : n < 99 ? 3 : 4;
        if (s_trace) fprintf(stderr, "[enemies] MM1 drop roll %d: %s\n", n, i < 0 ? "none" : "item");
        if (i >= 0) {
            const uint8_t *d = s_drop1[i];
            W(O_TYPE + s, k_drop1[i]);
            W(O_CONT_LO + s, d[0]); W(O_CONT_HI + s, d[1]); W(O_BANK + s, d[2]); W(O_SPRBANK + s, d[3]);
            W(O_FLAGS + s, 1); W(O_INDEX + s, 0xFF); W(O_HP + s, 0xFF);
            static const uint16_t clr[] = {O_VYSUB, O_VY, O_PHASE, O_TIMER, O_CLASS, O_INBOX, O_YPAGE};
            for (unsigned c = 0; c < sizeof clr / sizeof clr[0]; ++c) W(clr[c] + s, 0);
            return;
        }
    }
    if (t >= len || R(O_YPAGE + s) || sx < 4 || sx > 255) {
        memset(&o, 0, sizeof o); o.slot = s; o.fate = 2; store(&o);
    }
}

/* MM5: an enemy Gravity Hold killed (mm6_weapons_mm5_gravity_kill) falls up off the screen in
 * its last frame, drawn upside down, harmless (MM5 types $C6-$C8, 1D:B119) */
static void fall_up5(Obj *o)
{
    o->cls = 0;
    W(O_INBOX + o->slot, 0);
    o->up = 1;
    o->vx = 0;
    o->vy = o->vy - 0x40 < -0x700 ? -0x700 : o->vy - 0x40;
    en_move_free(o);
    if (px(o->y) < 8 || px(o->y) > 0xF0) o->fate = 2;
}

/* MM1's Ice Slasher freeze (ent_timer, W's mm6_weapons_mm1_frozen) does not stop MM1's AIs:
 * motion_tick neither moves a frozen object (en1_motion) nor does the renderer advance its
 * anim (F:$D2F8 skipped while ent_timer != 0), but its damage step and the AI run on; only
 * the AIs that start with frozen_check (05:$B2FB: the Met, Screw Bombers, Mambu, Blasters)
 * then do motion_tick alone (en1_frozen). So a frozen MM1 enemy's AI is called (not the
 * Robot Master, not the stage gimmicks of mm6_gimmick1.c, which keep W's stop). */
static int frozen1_runs(int s)
{
    int stage = stage_now(), local = s_local_of_type[R(O_TYPE + s)];
    if (!mm6x_is_game(stage, 1) || local < 0 || local >= s_st[stage].nkinds || local == s_st[stage].boss || R(O_BANK + s) != 0x39 ||
        !mm6_weapons_mm1_frozen(s)) return 0;
    const Mm2Kind *kd = kind_of(stage, local);
    return kd->game == 1 && kd->type < 0x80 && !mm6_ai1_gimmick(kd->type) && ai1_for(kd->type) != NULL;
}

/* 3F:E482, X = $8F = the object about to resume. */
static int run_slot(int s);
static int on_object(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    return run_slot(R(0x8F));
}
/* An object's update run now, from another object's AI (MM6's loop runs the slots descending: a
 * lower slot's object spawned into a higher slot is otherwise first run, and drawn, next frame).
 * $8F is the slot as while MM6's loop runs it. 1: it ran. */
int en_run_now(int s)
{
    if (cyc_mod_isolated() || !R(O_TYPE + s)) return 0;
    uint8_t cur = R(0x8F);
    W(0x8F, (uint8_t)s);
    int r = run_slot(s);
    W(0x8F, cur);
    return r;
}
static int run_slot(int s)
{
    if (s < FIRST_SLOT || s > LAST_SLOT) return 0;
    if (s == 8 && R(O_TYPE + s) == 0x93) {
        boss_intro();
        /* MM1 Elec Man: the floor over the ladder closes first (MM1 drops him in after it). The
         * object waits until the floor is closed, and the player gets no input meanwhile (MM1
         * runs the walk-in on demo input; slot 8 runs before the player reads the pad). */
        if (stage_now() == 36 && mm6x1_elec_floor_closed() == 0) {
            W(0x40, 0); W(0x42, 0); W(0x99, 0);
            return 1;
        }
        return 0;
    }
    int frozen1 = frozen1_runs(s);
    if (!frozen1 && mm6_weapons_freezes(s)) return 1;         /* Time Stopper */
    int local = s_local_of_type[R(O_TYPE + s)];
    if (local < 0 || R(O_BANK + s) != 0x39) return 0;        /* not ours, or a boss handed to 31:9A24 */
    int stage = stage_now();
    Obj o;
    if (stage < 0 || local >= s_st[stage].nkinds || !kind_ai(kind_of(stage, local))) {
        memset(&o, 0, sizeof o); o.slot = s; o.fate = 2; store(&o);
        return 1;
    }
    if (R(O_FLAGS + s) & EXPL_FLAG) { small_explosion(s, stage, local); return 1; }
    int fresh = !R(O_CONT_LO + s);
    /* MM4: on a checkpoint restart MM6 spawns the page's objects one frame before it
     * places the player (slot 0 is still where he died): an object starts once he is
     * on the camera's pages, so its first frame sees where he is (hidden till then) */
    if (fresh && laid_out(stage) && !en_player_placed()) { W(O_FLAGS + s, R(O_FLAGS + s) | 1); return 1; }
    /* MM1: no object runs while the player teleports in (READY and the beam: MM6's slot 0 is
     * the teleport, type 3): MM1 spawns the page's objects once he has landed (main loop
     * $8D = 1) and skips the whole world update while he is in teleport state 1 (05:$915E
     * main_world_update; its $06A1 / ent_timer hold). A new object stays hidden till then;
     * the stage gimmicks (mm6_gimmick1.c: lifts, blocks, pillars) are left as they are. */
    if (game_of(stage) == 1 && R(O_TYPE) == 0x03 && !mm6_ai1_gimmick(kind_of(stage, local)->type) && local != s_st[stage].boss) {
        if (fresh) W(O_FLAGS + s, R(O_FLAGS + s) | 1);
        return 1;
    }
    if (fresh) init_obj(s, stage, local);
    if (((stage >= 24 && stage < 32) || mm6x_is_mm5x(stage)) && (R(O_FLAGS + s) & EN5_STUN) && (R(0xF3) & 1))   /* MM5's 8-frame hit stun (~6 here) */   /* [G4] the castle's too (was never counted down: one hit made them unhurtable) */
        W(O_FLAGS + s, R(O_FLAGS + s) - 0x04);
    load(&o, s, stage, local);
    o.hp = (int8_t)R(O_HP + s);
    int id = R(O_INDEX + s);
    if (((stage >= 24 && stage < 32) || mm6x_is_mm5x(stage)) && s != 8 && o.phase == EN5_FALL_UP) fall_up5(&o);   /* Gravity Hold's kill, not the AI */   /* [G4] castle too */
    else kind_ai(o.kd)(&o);
    /* MM5 Robot Master stunned after a hit (1C:82C3 skips contact while the boss slot's stun is
     * set; here the 48 frames of $0640): no contact with the player. Class 1 -> A (shots still
     * used up, no contact), 6 -> 0 (no contact; shots pass) */
    if (stage >= 24 && stage < 32 && s == 8 && o.kd->type == k_mm2_boss[stage].body && R(0x0640) && !o.fate) {
        if (o.cls >> 4 == 1) o.cls = (uint8_t)(0xA0 | (o.cls & 0x0F));
        else if (o.cls >> 4 == 6) o.cls = 0;
    }
    if (!o.fate && en_offscreen(&o)) o.fate = 2;
    if ((s_keep_hp[stage] >> local & 1) && id < 128 && o.fate)   /* MM2: a secondary entity leaving keeps its hp */
        s_list_hp[id] = o.fate == 2 && o.hp >= 0 ? (uint8_t)(o.hp + 1) : 0;
    if (s_trace && (fresh || o.fate))
        fprintf(stderr, "[enemies] slot %02X $%02X %s at %d,%d%s\n", s, o.kd->type, fresh ? "spawned" : "", px(o.x), px(o.y),
                o.fate == 1 || o.fate == 7 ? " killed" : o.fate == 2 ? " removed" : "");
    store(&o);
    /* frozen MM1 object: MM1's renderer holds its anim; MM6 counts O_ANIM_TIMER down once a
     * frame after the AI (a looping frameset, en_loop_all), so put that frame back */
    if (frozen1 && !o.fate && R(O_TYPE + s) && R(O_ANIM_TIMER + s) < 0xFF) W(O_ANIM_TIMER + s, R(O_ANIM_TIMER + s) + 1);
    return 1;
}

/* 3E:C5F6 (wait A frames) from MM6's bar fill (3F:EF3F `LDA #$04 / JSR C5F6`, 28 steps):
 * an MM1 Robot Master's bar fills in MM1's 56 frames (boss_hp_fill_tick 7:F39B, +1 every
 * 2nd frame), so 2 frames a step. */
static uint16_t caller_of(const CycModRegs *r)
{
    uint16_t lo = R(0x100 + (uint8_t)(r->s + 1)), hi = R(0x100 + (uint8_t)(r->s + 2));
    return (uint16_t)((lo | hi << 8) + 1);
}
static int on_wait(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    int stage = stage_now();
    CycModRegs r; cyc_mod_regs(&r);
    if (!mm6x_is_game(stage, 1) || r.a != 4 || caller_of(&r) != 0xEF42) return 0;
    r.a = 2;
    cyc_mod_set_regs(&r);
    return 0;
}
/* ---- savestate: the room whose CHR is loaded ----------------------------- */
/* + the stage-tick RAM; + the kept hp per list entry (SS_LEN2, older states lack it) */
enum { SS_LEN = 2 + EN_STAGE_RAM, SS_LEN2 = SS_LEN + (int)sizeof s_list_hp };
static int ss_get(uint8_t *out, int cap)
{
    if (cap < SS_LEN2) return -1;
    out[0] = s_room < 0 ? 0xFF : (uint8_t)s_room;
    out[1] = s_sram_stage;
    memcpy(out + 2, s_sram, EN_STAGE_RAM);
    memcpy(out + SS_LEN, s_list_hp, sizeof s_list_hp);
    return SS_LEN2;
}
static int ss_valid(const uint8_t *in, int len) { return !len || (in && (len == 1 || len == SS_LEN || len == SS_LEN2)); }
static int ss_set(const uint8_t *in, int len)
{
    if (!ss_valid(in, len)) return 0;
    s_room = !len || in[0] == 0xFF ? -1 : in[0];
    memset(s_sram, 0, sizeof s_sram); s_sram_stage = 0xFF;
    memset(s_list_hp, 0, sizeof s_list_hp);
    if (len >= SS_LEN) { s_sram_stage = in[1]; memcpy(s_sram, in + 2, EN_STAGE_RAM); }
    if (len == SS_LEN2) memcpy(s_list_hp, in + SS_LEN, sizeof s_list_hp);
    return 1;
}
/* 3E:CE4A, MM6's stage setup clearing $0650-$066F / $0340-$035F: MM2 refills every
 * child hp on stage entry (game_init_fill_timers) */
static int on_stage_reset(uint16_t addr)
{
    (void)addr;
    if (!cyc_mod_isolated()) memset(s_list_hp, 0, sizeof s_list_hp);
    if (s_trace) fprintf(stderr, "[enemies] stage setup: kept hp cleared\n");
    return 0;
}

/* [worker T] one-way platforms (CLS_ONEWAY), and CLS_DEFLECT (no contact at all).
 * 38:8F96 is the player's handler
 * for a solid class (5 here), reached from his object pass (38:8EB9: Y = the
 * object's slot) after 3F:F726 measured the overlap: $EB / $EC x / y overlap,
 * $ED / $EE the signed push-out (- = the player is left of / above it). The
 * player's y speed is $05C8.$05B1 (+ = down). Returning 1 is the handler's RTS:
 * no contact. MM3 (check_platform_vertical): only a player who is not rising
 * and is above the platform's centre lands, pushed up by at most 8 px. */
static int on_platform(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    if (r.y >= 1 && r.y <= LAST_SLOT && R(O_CLASS + r.y) == CLS_DEFLECT) return 1;   /* no contact */
    if (r.y < 1 || r.y > LAST_SLOT || R(O_CLASS + r.y) != CLS_ONEWAY) return 0;
    if ((int8_t)R(0x05C8) < 0 || !((int8_t)R(0xEE) < 0)) return 1;
    uint8_t pen = R(0xEC);
    W(0xEB, 0xFF);                                            /* take the vertical case */
    W(0xEE, (uint8_t)-(pen > 8 ? 8 : pen));
    return 0;
}
/* 38:8F80, the player's hurt handler (38:8F72) after `AND #$0F` left the
 * contact damage in $04 (Y = the object's slot): MM6 keeps damage in the
 * class's low nibble, so kinds with more (MM2 Force Beam, MM4 $CF spike mine:
 * 28) are stored as 15; give them their full damage here. */
static int on_hurt(uint16_t addr)
{
    (void)addr;
    if (cyc_mod_isolated()) return 0;
    CycModRegs r; cyc_mod_regs(&r);
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || r.y < FIRST_SLOT || r.y > LAST_SLOT || R(0x04) != 15) return 0;
    uint8_t type = R(O_TYPE + r.y);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) {
            uint8_t c = kind_of(stage, i)->contact;
            if (c > 15) W(0x04, c);
            break;
        }
    return 0;
}
int en_oneway(Obj *o)
{
    int x, y; en_player_pos(&x, &y);
    int on = R(O_INBOX + o->slot) == 0x20 && y < px(o->y);
    W(O_INBOX + o->slot, 0);
    o->cls = CLS_ONEWAY;
    return on;
}

void mm6_enemies_enable(int on)
{
    on = on && s_built;
    nes_mod_set_function_hook_enabled("mm6.enemy.oneway", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.hurt", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.ai", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.chr", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.frame", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.reset", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.wait1", on);
    nes_mod_set_function_hook_enabled("mm6.enemy.hflip-clip", on);
}
/* 3F:E387 (the mirrored sprite path of MM6's object drawer, after a sprite was stored):
 * that path (E353) tests the y wrap with ROR / EOR (dy) / INY / BMI, and the INY clobbers
 * N, so a mirrored object's sprites past the screen top / bottom wrap around (the MM2
 * Press chain of a right-facing press near the top showed at the bottom). The other
 * three paths clip. Here a sprite whose y = $01 + dy left 0-255 is taken back: hidden,
 * the OAM pointer stepped back and Z cleared, as if the path had skipped it. */
static int on_hflip_part(uint16_t addr)
{
    (void)addr;
    CycModRegs r;
    cyc_mod_regs(&r);
    uint16_t dyp = (uint16_t)((cyc_mod_peek(0x0E) | cyc_mod_peek(0x0F) << 8) + (uint8_t)(r.y - 1));
    int y = cyc_mod_peek(0x01) + (int8_t)cyc_mod_peek(dyp);
    if (y >= 0 && y <= 0xFF) return 0;
    r.x = (uint8_t)(r.x - 4);
    cyc_mod_poke((uint16_t)(0x0200 + r.x), 0xF8);
    r.p &= (uint8_t)~0x02;                                   /* BEQ (OAM full) not taken */
    r.p = (uint8_t)((r.p & ~0x80) | (r.x & 0x80));
    cyc_mod_set_regs(&r);
    return 0;
}

void mm6_enemies_register(void)
{
    s_trace = getenv("MM6_ENEMY_TRACE") != NULL;
    s_idle4 = getenv("MM6_MM4_IDLE") != NULL;
    s_idle5 = getenv("MM6_MM5_IDLE") != NULL;
    s_idle1 = getenv("MM6_MM1_IDLE") != NULL;
    s_force_drop1 = getenv("MM6_MM1_DROP") ? atoi(getenv("MM6_MM1_DROP")) % 100 : -1;
    nes_mod_register_function_entry_plugin("mm6.enemy.ai", 0xE482, on_object);
    nes_mod_register_function_entry_plugin("mm6.enemy.chr", 0x826F, on_page_chr);
    nes_mod_register_function_entry_plugin("mm6.enemy.frame", 0xE41C, on_frame);
    nes_mod_register_function_entry_plugin("mm6.enemy.reset", 0xCE4A, on_stage_reset);
    nes_mod_register_function_entry_plugin("mm6.enemy.oneway", 0x8F96, on_platform);
    nes_mod_register_function_entry_plugin("mm6.enemy.hurt", 0x8F80, on_hurt);
    nes_mod_register_function_entry_plugin("mm6.enemy.wait1", 0xC5F6, on_wait);
    nes_mod_register_function_entry_plugin("mm6.enemy.hflip-clip", 0xE387, on_hflip_part);
    nes_mod_register_savestate_hook("mm6.enemies", ss_get, ss_set);
    nes_mod_register_savestate_validator("mm6.enemies", ss_valid);
}

int mm6_enemies_mm3_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) {
            /* children (bullets) run as their parent's kind and have no list index
             * ($FF, en_spawn): only a listed, shootable (1) or shot-bouncing (3, 6)
             * object is the enemy itself */
            int c = R(O_CLASS + slot) >> 4;
            if (i == s_st[stage].boss || kind_of(stage, i)->game != 3 || R(O_INDEX + slot) == 0xFF ||
                (c != 1 && c != 3 && c != 6)) return -1;
            return kind_of(stage, i)->type;
        }
    return -1;
}
/* [W3a] the kind type (MM2 / MM3 ... id) of whatever runs in slot, children included; -1 = none */
int en_slot_kind(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || slot < FIRST_SLOT || slot > LAST_SLOT || !R(O_TYPE + slot)) return -1;
    for (int i = 0; i < s_st[stage].nkinds; ++i) if (k_types[i] == R(O_TYPE + slot)) return kind_of(stage, i)->type;
    return -1;
}
int mm6_enemies_mm4_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 16 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) {
            int c = R(O_CLASS + slot) >> 4;               /* as mm6_enemies_mm3_type */
            if (i == s_st[stage].boss || kind_of(stage, i)->game != 4 || R(O_INDEX + slot) == 0xFF ||
                (c != 1 && c != 3 && c != 6)) return -1;
            return kind_of(stage, i)->type;
        }
    return -1;
}
int mm6_enemies_mm5_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 24 || stage >= 32 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) {
            int c = R(O_CLASS + slot) >> 4;               /* as mm6_enemies_mm3_type */
            if (i == s_st[stage].boss || kind_of(stage, i)->game != 5 || R(O_INDEX + slot) == 0xFF ||
                (c != 1 && c != 3 && c != 6)) return -1;
            return kind_of(stage, i)->type;
        }
    return -1;
}
int mm6_enemies_mm1_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 32 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) {
            /* MM1 children are real MM1 types (bullets too): any of our MM1 objects but the boss
             * and the pseudo kinds ($FE activator); the caller's table decides what a shot does */
            const Mm2Kind *kd = kind_of(stage, i);
            if (i == s_st[stage].boss || kd->game != 1 || kd->type > 0x4A) return -1;
            return kd->type;
        }
    return -1;
}
/* [A] the MM2 type of slot's kind, fortress boss kinds (> $77, mm6_boss2w.h) included; -1 none */
int mm6_enemies_mm2_kind_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) return kind_of(stage, i)->game != 2 ? -1 : kind_of(stage, i)->type;
    return -1;
}
int mm6_enemies_mm3_kind_type(int slot)   /* [D3] the MM3 type of the slot's kind, children and bosses too */
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) return kind_of(stage, i)->game != 3 ? -1 : kind_of(stage, i)->type;
    return -1;
}
int mm6_enemies_mm2_type(int slot)
{
    int stage = s_built ? stage_now() : -1;
    if (stage < 0 || slot < FIRST_SLOT || slot > LAST_SLOT) return -1;
    uint8_t type = R(O_TYPE + slot);
    for (int i = 0; i < s_st[stage].nkinds; ++i)
        if (k_types[i] == type) return i == s_st[stage].boss || kind_of(stage, i)->game != 2
                                       || kind_of(stage, i)->type > 0x77 ? -1 : kind_of(stage, i)->type;   /* [A] > $77: a fortress boss's own kind (mm6_boss2w.h), no MM2 enemy row */
    return -1;
}

/* [worker T] the stage's placements (mm6_crossover.c: Crash Bomber wall cells) */
int mm6_enemies_placement(int stage, int i, uint8_t *screen, uint8_t *x, uint8_t *y, uint8_t *type)
{
    if (stage < 0 || stage >= NSTAGES || i < 0 || (unsigned)i >= stage_def(stage)->nobj) return 0;
    const Mm2Obj *o = obj_of(stage, (unsigned)i);
    *screen = o->screen; *x = o->x; *y = o->y; *type = o->type;
    return 1;
}
