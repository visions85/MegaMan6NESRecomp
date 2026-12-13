/* [D3] Mega Man 3's Doc Robots ($68-$6F) in the four Doc stages (crossover 44-47).
 *
 * Research: tools/crossover/mm3/MM3_ENDGAME_BOSSES.md section 2; MM3 code: bank $1D
 * main_doc_robot_intro ($B6E8), bank $04 (Flash, Wood, Crash, Metal) and bank $05 (Heat, Bubble,
 * Quick, Air) of the disassembly. Built on W3a's base (mm6_boss3w.h: MM3 damage rows by routine,
 * 28-frame window, slot-8 bar, input lock, MM3 RNG, MM3 entity probes).
 *
 * Files: mm6_boss3d.c (lookup, intro, morph, hits, the two exits, CHR / palette, Flash's stars and
 * freeze, Air's wind, the intro-screen skip), mm6_boss3d_a.c (bank $04 Docs), mm6_boss3d_b.c
 * (bank $05 Docs).
 *
 * RAM (no C statics): the body runs in slot 8; Obj.phase = 0 (spawned), 1 (intro), $40 | MM3 status
 * low nibble (fight); Obj.timer = ent_timer; Obj.vx = MM3 xvel (magnitude, moved per facing);
 * Obj.vy = -MM3 yvel; Obj.right = the sprite's hflip (MM3 flags bit 6). The rest is en_stage_ram()
 * (16 bytes, free on the Doc stages: D3_SR_*). Children are the same type, Obj.phase = $80 | role (bits 0-3) | the child's
 * own flags (bits 4-6).
 */
#ifndef MM6_BOSS3D_H
#define MM6_BOSS3D_H
#include "mm6_boss3w.h"

/* the eight Docs by MM3 type - $68 (= MM3's intro table order) */
enum { D3_FLASH, D3_BUBBLE, D3_QUICK, D3_WOOD, D3_CRASH, D3_AIR, D3_METAL, D3_HEAT };
/* en_stage_ram() bytes on a Doc stage */
enum {
    D3_SR_ST,       /* 0 nothing, 1 intro, 2 fight, 3 first Doc's death (stage continues), 4 second's */
    D3_SR_AID, D3_SR_AST, D3_SR_ATK,       /* body: MM3 anim id, anim state, anim tick */
    D3_SR_V1, D3_SR_V2, D3_SR_V3,          /* body: ent_var1-3 */
    D3_SR_FACE,     /* body: ent_facing (1 right, 2 left) */
    D3_SR_STARS,    /* Flash's time stop: 1 = stars shown, player parked */
    D3_SR_STAR_T, D3_SR_STAR_N,            /* the stars' 30-frame cycle */
    D3_SR_PARK_B, D3_SR_PARK_H, D3_SR_PARK_L,   /* the player's continuation while parked */
    D3_SR_WIND,     /* Air's $36: 0 none, 1 right, 2 left */
    D3_SR_WSPD,     /* Air's $37/$38 >> 4 (the push speed in 1/16 px) */
};
/* not Flash: the entry carry record (d3_entry_carry), in Flash's parking byte */
#define D3_SR_RUNC D3_SR_PARK_L
enum { D3_FACE_R = 1, D3_FACE_L = 2 };
#define D3_CHILD 0x80

uint8_t *d3_sr(void);
/* MM3 entity primitives on the body (o = slot 8) */
void d3_anim(int id);                       /* reset_sprite_anim */
int d3_anim_looped(void);                   /* ent_anim_frame | ent_anim_state == 0 */
void d3_anim_force(void);                   /* wood_force_anim_tick: state 1, tick 0 */
int d3_face(void);                          /* ent_facing */
void d3_set_face(int f);
void d3_face_player(Obj *o);                /* face_player (ent_facing only) */
void d3_hflip(Obj *o);                      /* set_sprite_hflip: from ent_facing */
int d3_move_facing(Obj *o, int collide);    /* move_right/left(_collide) by ent_facing at o->vx; 1 wall */
int d3_xdist(const Obj *o, int *right);     /* entity_x_dist_to_player (8-bit), *right = carry */
int d3_ydist(const Obj *o, int *below);     /* entity_y_dist_to_player */
uint16_t d3_div16(uint8_t hi, uint8_t lo, uint16_t d);   /* divide_16bit ($01:$00 / $03:$02) */
uint8_t d3_div8(uint8_t n, uint8_t d, uint8_t *rem);      /* divide_8bit */
/* calc_homing_velocity at speed (8.8) toward (tx, ty) world px from o: sets o->vx / o->vy signed
 * (MM6 sign), returns MM3's direction bits ($0C: 1 right, 2 left, 4 below, 8 above) */
int d3_homing(Obj *o, int speed, int tx, int ty);
/* a child of the body: same type, role, MM3 anim; slot or -1. Draw mirror = the body's hflip. */
int d3_child(Obj *o, int role, int x, int y);
int d3_children(const Obj *o, int role);    /* live children of a role */
/* the carry the Doc's routine is entered with: process_sprites' `cpy prg_bank` (game_loop sets $1D;
 * each entity's routine selects its bank). 1 when the entity run just before it (MM3: the live child
 * in the highest slot, below the body in $1F; MM6 runs slots down, so the first child run this frame,
 * recorded in D3_SR_RUNC) has the body's bank ($Ax/$Bx), else 0. */
int d3_entry_carry(const Obj *o);
/* MM3 hitbox byte + routine -> o->cls / o->hitbox (bit 7 contact, 6 shootable, 5 reflects) */
void d3_box(Obj *o, uint8_t hb, int routine);

/* the Docs' AIs (fight states): touched = a weapon reached the body this frame (MM3's $8003 carry) */
typedef void (*D3Fight)(Obj *o, int touched);
typedef void (*D3ChildFn)(Obj *o);
void d3_flash(Obj *o, int touched);
void d3_wood(Obj *o, int touched);
void d3_crash(Obj *o, int touched);
void d3_metal(Obj *o, int touched);
void d3_bubble(Obj *o, int touched);
void d3_quick(Obj *o, int touched);
void d3_air(Obj *o, int touched);
void d3_heat(Obj *o, int touched);
void d3_child_a(Obj *o);                    /* bank $04 children */
void d3_child_b(Obj *o);                    /* bank $05 children */
/* child roles (Obj.phase & $3F): FIGURE is the intro's mini figure */
enum { R_FIGURE = 1, R_FLASH_SHOT, R_WOOD_SHIELD, R_WOOD_UP, R_WOOD_FALL, R_CRASH_BOMB, R_METAL_BLADE,
       R_HEAT_FIRE, R_BUBBLE_LEAD, R_BUBBLE_PELLET, R_QUICK_BOOM, R_AIR_TORNADO };
/* Flash's time stop (mm6_boss3d.c) */
void d3_freeze(int on);
/* mm6_boss3d_door.c: MM3's shutters (frame end; hooks) */
void mm6_boss3d_door_frame(int k);
int mm6_boss3d_door_busy(void);
void mm6_boss3d_door_enable(int on);
void mm6_boss3d_door_register(void);
int d3_frozen(void);

/* ---- outside (mm6_crossover.c, mm6_enemies3x.c, mm6_boss3w.c) ---- */
AiFn mm6_boss3d(uint8_t type);              /* the Doc AI for MM3 type $68-$6F, else NULL */
int mm6_boss3d_anims(int type, uint8_t *ids, int cap);   /* the kind's MM3 anim ids (bank $15) */
int mm6_boss3d_routine(int slot);   /* the live MM3 routine of a Doc / Doc projectile in slot, -1 = none */
void mm6_boss3d_frame(int k);               /* once a frame on a Doc stage */
void mm6_boss3d_register(void);
void mm6_boss3d_enable(int on);
#endif
