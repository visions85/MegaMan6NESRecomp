/* [E5] The ordinary enemies of Mega Man 5's castle stages (crossover 68-75 = MM5 stages $08-$0F), registered
 * with D5a's castle framework (mm6_enemies5x.h: en5x_e5_kind) and, for the castle-only types, run by the AIs in
 * mm6_enemies5x_e5ai.c (through mm6_boss5w's per-worker lookup b5w_e5_ai).
 *
 * Most castle enemies are MM5 Robot Master stage types whose AIs already exist (src/mm6_enemies5_<stage>.c,
 * found by type through mm6_enemies.c ai5_for). A castle kind is built by the framework from the MM5 ROM (spawn
 * code: hp 1B:$9C82, shape 1B:$9B62, flags 1B:$9A42, sub 1B:$9BF2; contact 1C:$85C3 + type; buster bank 0 $A800
 * + type); here each type only lists the anims its AI shows besides the spawn anim: the same set the Robot
 * Master stages' generated kinds hold (gen_enemy_data.py mm5_data: the type's own anims, every descendant's from
 * the research JSONs, and mm5_extra_anims.json), each with the type whose anim bank (fixed $E33B[type]) holds it.
 * Those are MM5 type and sub-type ids (decoded numbers), not ROM bytes.
 *
 * Ownership of the castle spawn lists (every type, all eight stages): tools/crossover/HANDOFF.md "Done
 * (2026-12-17, E5)". Codes >= $C0 on the lists are palette / CHR commands (no object): their 1B:$9AD2 entries
 * ($81 $90 $C0 $C1 $CA $CC $CE) are never claimed here. */
#include "mm6_enemies5x.h"
#include "mm6_enemies5x_e5.h"
#include "mm6_crossover.h"
#include <stddef.h>

/* type, count, (anim bank type, sub) pairs */
typedef struct { uint8_t type, n, a[10][2]; } E5Anims;
static const E5Anims k_anims[] = {
    {0x12, 2, {{0x12, 0x2F}, {0x12, 0x30}}},                                             /* gyro: diver */
    {0x13, 5, {{0x13, 0x27}, {0x13, 0x28}, {0x14, 0x2B}, {0x13, 0x29}, {0x01, 0x2A}}},   /* crystal: bomber */
    {0x16, 3, {{0x16, 0x49}, {0x16, 0x37}, {0x16, 0x38}}},                               /* napalm: hopper */
    {0x17, 1, {{0x17, 0x2E}}},                                                           /* stone: floor roller */
    {0x19, 4, {{0x19, 0x31}, {0x19, 0x32}, {0x19, 0x34}, {0x1A, 0x33}}},                 /* charge: flier */
    {0x1B, 4, {{0x1B, 0x43}, {0x1B, 0x44}, {0x1B, 0x45}, {0x1C, 0x46}}},                 /* napalm: gunner */
    {0x1D, 10, {{0x1D, 0x26}, {0x1D, 0x36}, {0x1D, 0x25}, {0x2F, 0x42}, {0x55, 0x78}, {0x55, 0x7B}, {0x55, 0x9D},
                {0x55, 0x3F}, {0x55, 0x40}, {0x55, 0x41}}},                              /* charge: walker */
    {0x20, 4, {{0x20, 0x39}, {0x20, 0x3A}, {0x01, 0x3B}, {0x01, 0x42}}},                 /* gravity: big jumper */
    {0x21, 9, {{0x21, 0x3C}, {0x21, 0x3D}, {0x21, 0x3E}, {0x55, 0x78}, {0x55, 0x7B}, {0x55, 0x9D}, {0x55, 0x3F},
               {0x55, 0x40}, {0x55, 0x41}}},                                             /* napalm: gunship */
    {0x28, 2, {{0x28, 0x53}, {0x29, 0x54}}},                                             /* gravity: pod */
    {0x2A, 5, {{0x2A, 0x4D}, {0x2A, 0x7D}, {0x2D, 0x5A}, {0x2D, 0x96}, {0x2D, 0x7C}}},   /* crystal: shooter */
    {0x2B, 2, {{0x2B, 0x56}, {0x2B, 0x57}}},                                             /* stone: cannon */
    {0x2E, 1, {{0x2E, 0x52}}},                                                           /* stone: drop lift */
    {0x31, 4, {{0x31, 0x01}, {0x32, 0x02}, {0x32, 0x03}, {0x32, 0x04}}},                 /* crystal: triple */
    {0x3B, 3, {{0x3B, 0x6C}, {0x3B, 0x6D}, {0x3C, 0x6E}}},                               /* star: capsule jumper */
    {0x3D, 2, {{0x3D, 0x06}, {0x3D, 0x05}}},                                             /* wave: crawler ($05: W1's codes) */
    {0x3E, 2, {{0x3E, 0x6F}, {0x3F, 0x70}}},                                             /* star: catapult */
    {0x50, 3, {{0x50, 0x72}, {0x50, 0x73}, {0x50, 0x85}}},                               /* stone: hard hat */
    {0x53, 3, {{0x53, 0x74}, {0x53, 0x75}, {0x53, 0x76}}},                               /* stone: rising walker */
    {0x54, 7, {{0x54, 0x77}, {0x55, 0x78}, {0x55, 0x7B}, {0x55, 0x9D}, {0x55, 0x3F}, {0x55, 0x40}, {0x55, 0x41}}},   /* gyro: patrol */
    {0x56, 8, {{0x56, 0x79}, {0x56, 0x7A}, {0x56, 0x7B}, {0x55, 0x78}, {0x55, 0x9D}, {0x55, 0x3F}, {0x55, 0x40},
               {0x55, 0x41}}},                                                           /* stone: homing pod */
    {0x5D, 3, {{0x5D, 0xAE}, {0x5D, 0x87}, {0x52, 0x88}}},                               /* gyro: dispenser */
    {0x60, 2, {{0x60, 0x89}, {0x61, 0x8A}}},                                             /* gravity: pop-up gun */
    {0x63, 5, {{0x63, 0x1D}, {0x63, 0x1E}, {0x63, 0x1F}, {0x8C, 0x42}, {0x01, 0x3B}}},   /* stone: dropper ($42: its blast $8C's) */
    {0x64, 4, {{0x64, 0x96}, {0x64, 0x97}, {0x65, 0x9E}, {0x9B, 0x9F}}},                 /* wave: shot-reactive turret */
    {0x66, 2, {{0x66, 0x86}, {0x66, 0x1C}}},                                             /* gravity: diver */
    {0x68, 1, {{0x68, 0x92}}},                                                           /* stone: homing flier */
    {0x9C, 7, {{0x9C, 0x89}, {0x9C, 0x8A}, {0x9C, 0x8B}, {0x9D, 0x8C}, {0x9D, 0x8D}, {0x9D, 0x8E}, {0x9D, 0x8F}}},   /* star: crawling cannon */
};

int en5x_e5_kind(int k, int type, En5xAnim *x, int cap)
{
    if (!mm6x_is_mm5x(k)) return -1;
    int n = e5_castle_kind(k, type, x, cap);                      /* the castle-only types (mm6_enemies5x_e5ai.c) */
    if (n >= 0) return n;
    for (unsigned i = 0; i < sizeof k_anims / sizeof k_anims[0]; ++i) {
        if (k_anims[i].type != type) continue;
        int m = 0;
        for (int j = 0; j < k_anims[i].n && m < cap; ++j, ++m) {
            x[m].type = k_anims[i].a[j][0]; x[m].sub = k_anims[i].a[j][1]; x[m].id = k_anims[i].a[j][1];
        }
        return m;
    }
    return -1;
}
