/* MM1 / MM2 / MM3 / MM4 / MM5 music for their stages (mm6_music.c): that game's own sound driver, run
 * isolated each frame, rendered on an audio-only 2A03 voice. */
#ifndef MM6_MUSIC_H
#define MM6_MUSIC_H
#include <stddef.h>
#include <stdint.h>
void mm6_music_register(void);
void mm6_music_enable(int mm2, int mm3);
void mm6_music_frame(void);                            /* host frame_end */
void mm6_music_mix(int16_t *samples, size_t count);    /* host audio_mix */
void mm6_music_mm3(uint8_t track);                     /* an MM3 track requested by an MM3 stage object */
void mm6_music_mm5_sfx(uint8_t id);                    /* an MM5 sound effect / driver command from an MM5 stage */
void mm6_music_mm1_sfx(uint8_t id);
void mm6_music_mm2(uint8_t id);                        /* an MM2 track / sound / driver command from an MM2 scene (mm6_scene2.c) */                    /* an MM1 sound effect ($11-$32) / $FE from an MM1 stage */
void mm6_music_mm3_scene(uint8_t id);                  /* an MM3 track / sound / command from an MM3 scene (mm6_scene3.c) */
void mm6_music_mm4_scene(uint8_t id);                  /* [C4] an MM4 track / sound / command from an MM4 scene (mm6_scene4.c) */
void mm6_music_mm5_scene(uint8_t id);                  /* [C5] an MM5 track / sound / command from an MM5 scene (mm6_scene5.c) */
void mm6_music_mm4_track(uint8_t track);               /* [final] an MM4 track started now on an MM4 stage (castle boss music), not through MM6's $DC */
void mm6_music_mm5_track(uint8_t track);               /* [G3] an MM5 track started now on an MM5 stage (castle boss music), not through MM6's $DC */
void mm6_music_mm1_scene(uint8_t id);                  /* [C1] an MM1 track / sound / command from an MM1 scene (mm6_scene1.c) */
void mm6_music_select_open(int page);                   /* [SEL] stage select built (3F:F100) on this page */
void mm6_music_select_page(int old_page, int page);    /* [SEL] stage select page flipped */
#endif
