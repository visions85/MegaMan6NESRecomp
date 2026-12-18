cmake_minimum_required(VERSION 3.20)
project(MegaManNESRemix C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(NESRECOMP_GAME_VERSION "0.2.0" CACHE STRING "Game release version")
set(NESRECOMP_ROOT "${CMAKE_SOURCE_DIR}/nesrecomp" CACHE PATH "NESRecomp checkout")
set(NESRECOMP_ROM "" CACHE FILEPATH "Original Mega Man 6 USA ROM")
if(NOT EXISTS "${NESRECOMP_ROM}")
    message(FATAL_ERROR "Supply -DNESRECOMP_ROM with your Mega Man 6 (USA) ROM")
endif()
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(mm6_art "${CMAKE_CURRENT_SOURCE_DIR}/mods/preloaded/packages/mega-man-6-usa.character.protoman/1.0.0/assets")
file(READ "${mm6_art}/protoman.png" MM6_PROTO_PNG_BYTES HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1,\n" MM6_PROTO_PNG_BYTES "${MM6_PROTO_PNG_BYTES}")
file(READ "${mm6_art}/jump-open.png" MM6_PROTO_JUMP_PNG_BYTES HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1,\n" MM6_PROTO_JUMP_PNG_BYTES "${MM6_PROTO_JUMP_PNG_BYTES}")
configure_file(src/mm6_proto_sheet.h.in "${CMAKE_CURRENT_BINARY_DIR}/mm6_proto_sheet.h" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${mm6_art}/protoman.png" "${mm6_art}/jump-open.png")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/rom_profile.py" "${NESRECOMP_ROM}"
    RESULT_VARIABLE profile_result OUTPUT_VARIABLE profile OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT profile_result EQUAL 0)
    message(FATAL_ERROR "Mega Man 6 ROM profile validation failed")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tools/rom_profile.py" "${NESRECOMP_ROM}")
include("${NESRECOMP_ROOT}/runner/cyc/project.cmake")
# Bundled CRT shaders: variants of shaders/crt.glsl.in, staged as assets/shaders/<name>.glsl
# (the launcher's Shader list). -DNESRECOMP_SHADER_PRESET_DIR=... still replaces them.
if(NOT NESRECOMP_SHADER_PRESET_DIR)
    set(mm6_shader_dir "${CMAKE_CURRENT_BINARY_DIR}/shader-presets")
    file(READ "${CMAKE_SOURCE_DIR}/shaders/crt.glsl.in" mm6_crt_template)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/shaders/crt.glsl.in")
    #        name             thin  wide  sharp mask dark  curved curve corner vign  glow  bright
    foreach(v "CRT_Classic      0.30  0.55  3.0   1    0.55  0      0.0   0.03   0.0   0.0   1.75"
              "CRT_Curved       0.30  0.55  3.0   1    0.55  1      0.12  0.04   0.25  0.08  1.75"
              "CRT_Consumer_TV  0.40  0.65  1.5   2    0.60  1      0.16  0.06   0.35  0.15  1.70"
              "CRT_PVM          0.22  0.45  5.0   1    0.70  0      0.0   0.03   0.0   0.05  1.90"
              "Scanlines        0.35  0.60  8.0   0    1.0   0      0.0   0.03   0.0   0.0   1.35")
        string(REGEX REPLACE " +" ";" v "${v}")
        list(GET v 0 name)
        list(GET v 1 thin)
        list(GET v 2 wide)
        list(GET v 3 sharp)
        list(GET v 4 mask)
        list(GET v 5 dark)
        list(GET v 6 curved)
        list(GET v 7 curve)
        list(GET v 8 corner)
        list(GET v 9 vign)
        list(GET v 10 glow)
        list(GET v 11 bright)
        if(glow STREQUAL "0.0")
            set(use_glow 0)
        else()
            set(use_glow 1)
        endif()
        string(CONCAT defines
            "#define SCAN_THIN ${thin}\n#define SCAN_WIDE ${wide}\n#define SHARPNESS ${sharp}\n"
            "#define MASK_TYPE ${mask}\n#define MASK_DARK ${dark}\n#define CURVED ${curved}\n"
            "#define CURVATURE ${curve}\n#define CORNER ${corner}\n#define VIGNETTE ${vign}\n"
            "#define USE_GLOW ${use_glow}\n#define GLOW ${glow}\n#define BRIGHTNESS ${bright}")
        string(REPLACE "@DEFINES@" "${defines}" text "${mm6_crt_template}")
        file(CONFIGURE OUTPUT "${mm6_shader_dir}/${name}.glsl" CONTENT "${text}" @ONLY)
    endforeach()
    set(NESRECOMP_SHADER_PRESET_DIR "${mm6_shader_dir}")
endif()
nesrecomp_add_cycle_game(MegaManNESRemix ROM "${NESRECOMP_ROM}"
    GAME_CONFIG "${CMAKE_SOURCE_DIR}/game.toml" SEED_FILE "${CMAKE_SOURCE_DIR}/cyc_seeds_usa.txt" GAME_ID "mega-man-6-usa"
    PLAYERS 2 GAME_BUTTONS 5 REGION NTSC BOXART "${CMAKE_SOURCE_DIR}/boxart.tga" WIDESCREEN
    HOST_EXTRAS "${CMAKE_SOURCE_DIR}/src/mm6_host.c" "${CMAKE_SOURCE_DIR}/src/mm6_net.c" "${CMAKE_SOURCE_DIR}/src/mm6_proto.c"
        "${CMAKE_SOURCE_DIR}/src/mm6_enemies5x.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_dark.c"   # [D5a] MM5 castle kinds, boss base, Dark Man 1 / 2
        "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_d5b.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_dark3.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_dark4.c" "${CMAKE_SOURCE_DIR}/src/mm6_set5_crusher.c"   # [D5b] Dark Man 3 / 4, the scene, the crusher
        "${CMAKE_SOURCE_DIR}/src/mm6_set5w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_ad.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_pets.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_circ.c"   # [W5a] Wily 1 / 2: Big Pets, Circring Q9, $AD, set pieces
        "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_press.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_wm5.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5w_scene.c"   # [W5b] Wily 3 / 4: the Wily Press, Wily Machine 5, the capsule, the final scene
        "${CMAKE_SOURCE_DIR}/src/mm6_enemies5x_e5.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5x_e5ai.c"   # [E5] MM5 castle ordinary enemies
        "${CMAKE_SOURCE_DIR}/src/mm6_pose5.c"   # [G1] MM5 player poses in scenes
        "${CMAKE_SOURCE_DIR}/src/mm6_view.c" "${CMAKE_SOURCE_DIR}/src/mm6_coop.c" "${CMAKE_SOURCE_DIR}/src/mm6_menu.c" "${CMAKE_SOURCE_DIR}/src/mm6_charge.c" "${CMAKE_SOURCE_DIR}/src/mm6_sprites.c" "${CMAKE_SOURCE_DIR}/src/mm6_world.c" "${CMAKE_SOURCE_DIR}/src/mm6_wide.c" "${CMAKE_SOURCE_DIR}/src/mm6_hud.c" "${CMAKE_SOURCE_DIR}/src/mm6_crossover.c" "${CMAKE_SOURCE_DIR}/src/mm6_crossover4.c" "${CMAKE_SOURCE_DIR}/src/mm6_crossover5.c" "${CMAKE_SOURCE_DIR}/src/mm6_crossover1.c" "${CMAKE_SOURCE_DIR}/src/mm6_gimmick1.c" "${CMAKE_SOURCE_DIR}/src/mm6_layer4.c" "${CMAKE_SOURCE_DIR}/src/mm6_select.c" "${CMAKE_SOURCE_DIR}/src/mm6_intro.c" "${CMAKE_SOURCE_DIR}/src/mm6_scene2.c" "${CMAKE_SOURCE_DIR}/src/mm6_ending2.c" "${CMAKE_SOURCE_DIR}/src/mm6_scene3.c" "${CMAKE_SOURCE_DIR}/src/mm6_ending3.c" "${CMAKE_SOURCE_DIR}/src/mm6_scene4.c" "${CMAKE_SOURCE_DIR}/src/mm6_ending4.c" "${CMAKE_SOURCE_DIR}/src/mm6_scene5.c" "${CMAKE_SOURCE_DIR}/src/mm6_ending5.c" "${CMAKE_SOURCE_DIR}/src/mm6_scene1.c" "${CMAKE_SOURCE_DIR}/src/mm6_ending1.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily1.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily5.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily5h.c" "${CMAKE_SOURCE_DIR}/src/mm6_set5.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1x.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1x_stub.c" "${CMAKE_SOURCE_DIR}/src/mm6_set1.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w_devil.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w_cwu.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w_copy.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpnfoe6.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpnfoe1.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w_refight.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1w_machine.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies.c" "${CMAKE_SOURCE_DIR}/src/mm6_bosses.c" "${CMAKE_SOURCE_DIR}/src/mm6_weapons.c" "${CMAKE_SOURCE_DIR}/src/mm6_save.c" "${CMAKE_SOURCE_DIR}/src/mm6_options.c" "${CMAKE_SOURCE_DIR}/src/mm6_title.c" "${CMAKE_SOURCE_DIR}/src/mm6_skip.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily2.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily3.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily3h.c" "${CMAKE_SOURCE_DIR}/src/mm6_hub.c" "${CMAKE_SOURCE_DIR}/src/mm6_set3.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3x.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3x_stub.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily4.c" "${CMAKE_SOURCE_DIR}/src/mm6_wily4h.c" "${CMAKE_SOURCE_DIR}/src/mm6_set4.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4x.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4x_ai.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4x_stub.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_metall.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_tako.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_roach.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_catcher.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_mothraya.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_square.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_wm4.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4w_capsule.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w_kamegoro.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w_devil.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w_holograph.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w_machine.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3w_gamma.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3d.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3d_a.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3d_b.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3d_door.c" "${CMAKE_SOURCE_DIR}/src/mm6_tanks.c" "${CMAKE_SOURCE_DIR}/src/mm6_water.c" "${CMAKE_SOURCE_DIR}/src/mm6_exit.c" "${CMAKE_SOURCE_DIR}/src/mm6_wname.c" "${CMAKE_SOURCE_DIR}/src/mm6_music.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_heat.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_air.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_wood.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_bubble.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_quick.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_flash.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_metal.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_crash.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn_items.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_needle.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_magnet.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_gemini.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_hard.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_top.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_snake.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_spark.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_shadow.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_coil.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_jet.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn3_marine.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_flash.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_rain.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_drill.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_pharaoh.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_ring.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_dust.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_dive.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_skull.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_wire.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn4_balloon.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_gravity.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_water.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_stone.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_gyro.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_star.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_charge.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_napalm.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_crystal.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_arrow.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn5_beat.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_cutter.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_arm.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_ice.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_bomb.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_fire.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_thunder.c" "${CMAKE_SOURCE_DIR}/src/mm6_wpn1_magnet.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_heat.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_air.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_wood.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_bubble.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_quick.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_flash.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_metal.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss_crash.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_heat.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_air.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_wood.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_bubble.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_quick.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies_metal.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_needle.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_magnet.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_gemini.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_hard.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_top.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_snake.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_spark.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies3_shadow.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_needle.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_magnet.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_gemini.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_hard.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_top.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_snake.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_spark.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss3_shadow.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_bright.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_toad.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_drill.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_pharaoh.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_ring.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_dust.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_dive.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies4_skull.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_bright.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_toad.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_drill.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_pharaoh.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_ring.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_dust.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_dive.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss4_skull.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_common.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_cut.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_ice.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_bomb.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_fire.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_elec.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies1_guts.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_cut.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_ice.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_bomb.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_fire.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_elec.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss1_guts.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_dragon.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_pico.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_guts.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_boobeam.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_alien.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss2w_machine.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies2w_drip.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies2w.c"
        "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_gravity.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_wave.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_stone.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_gyro.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_star.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_charge.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_napalm.c" "${CMAKE_SOURCE_DIR}/src/mm6_enemies5_crystal.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_gravity.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_wave.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_stone.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_gyro.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_star.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_charge.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_napalm.c" "${CMAKE_SOURCE_DIR}/src/mm6_boss5_crystal.c" "${CMAKE_SOURCE_DIR}/src/mm6_gravity5.c" "${CMAKE_SOURCE_DIR}/src/mm6_jetski5.c" "${CMAKE_SOURCE_DIR}/src/mm6_train5.c" "${CMAKE_SOURCE_DIR}/src/mm6_weak.c" "${CMAKE_SOURCE_DIR}/src/mm6_macos.c")
# Shared Mega Man content: the Proto Man atlas.
include("${NESRECOMP_ROOT}/content/megaman/megaman.cmake")
nesrecomp_megaman_content(MegaManNESRemix PROTOMAN_ATLAS)
target_include_directories(MegaManNESRemix PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src" "${CMAKE_CURRENT_BINARY_DIR}" "${NESRECOMP_ROOT}/runner/src")
# Online co-op: this title opts in to the engine's netplay.
nesrecomp_enable_recomp_net(MegaManNESRemix)
add_custom_command(TARGET MegaManNESRemix POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_SOURCE_DIR}/mods/preloaded" "$<TARGET_FILE_DIR:MegaManNESRemix>/mods")
