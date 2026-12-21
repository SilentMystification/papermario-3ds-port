cmake_minimum_required(VERSION 3.13)
project(pm_3ds C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)

set(DECOMP "${CMAKE_CURRENT_SOURCE_DIR}/..")

# ASSETS S4 (lite build, OFF by default: the default build is unchanged). PM_NOASSET=ON with PM_LITE_DIR (made by
# 3ds/tools/romfill_gen.py --lite): the lite folder comes first in the include path and in the assembler .incbin path, so the vtx arrays
# and the INCLUDE_IMG / INCLUDE_PAL binaries are zero stubs of the same size. pm_romfill.c fills them from the ROM at boot.
option(PM_NOASSET "ASSETS S4 lite build: zero stubs for the ROM asset arrays, filled at boot" OFF)
set(PM_LITE_DIR "" CACHE PATH "folder made by romfill_gen.py --lite")
if(PM_NOASSET)
    if(NOT PM_LITE_DIR OR NOT EXISTS "${PM_LITE_DIR}/assets/us")
        message(FATAL_ERROR "PM_NOASSET needs PM_LITE_DIR (python3 3ds/tools/romfill_gen.py --lite <dir>)")
    endif()
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wa,-I${PM_LITE_DIR}>)
    add_compile_definitions(PM_NOASSET=1)
    include_directories(BEFORE ${PM_LITE_DIR}/assets/us)
endif()

# LINKFAST: -g1 (after the toolchain -g, the last level wins) keeps function names and line tables for decode_dump.py and
# entcap.py. FACT (oracle FASTLOOP, 84 objects): debug bytes -g 10.3 MB, -g1 0.42 MB, .text equal. The link reads 391 MB at -g.
add_compile_options(-O2 -g1 -fsigned-char -fno-strict-aliasing -fwrapv -ffunction-sections -fdata-sections)
add_compile_options($<$<COMPILE_LANGUAGE:C>:-Dnullptr=NULL> $<$<COMPILE_LANGUAGE:C>:-Wa,-I${DECOMP}>)
add_compile_definitions(
    TARGET_3DS
    VERSION_US
    VERSION=us
    F3DEX_GBI_2
    _LANGUAGE_C
    _MIPS_SZLONG=32
)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/stub_include
    ${DECOMP}/include
    ${DECOMP}/src
    ${DECOMP}/assets/us
    ${DECOMP}/ver/us/build/include
)

include(effects.cmake)
include(battle.cmake)

set(GAME_SRC
    ${DECOMP}/src/main.c
    ${DECOMP}/src/main_loop.c
    ${DECOMP}/src/game_modes.c
    ${DECOMP}/src/game_states.c
    ${DECOMP}/src/state_startup.c
    ${DECOMP}/src/state_logos.c
    ${DECOMP}/src/startup_screen_fading.c
    ${DECOMP}/src/heap.c
    ${DECOMP}/src/heaps3.c
    ${DECOMP}/src/43F0.c
    ${DECOMP}/src/input.c
    ${DECOMP}/src/cam_main.c
    ${DECOMP}/src/cam_math.c
    ${DECOMP}/src/cam_mode_interp.c
    ${DECOMP}/src/screen_overlays.c
    ${DECOMP}/src/curtains.c
    ${DECOMP}/src/npc_follow.c
    ${DECOMP}/src/entity/Shadow.c
    ${DECOMP}/src/screen_render_util.c
    ${DECOMP}/src/cam_mode_minimal.c
    ${DECOMP}/src/cam_mode_no_interp.c
    ${DECOMP}/src/cam_mode_unused_ahead.c
    ${DECOMP}/src/cam_mode_unused_leading.c
    ${DECOMP}/src/cam_mode_unused_radial.c
    ${DECOMP}/src/cam_mode_zone_interp.c
    ${DECOMP}/src/state_intro.c
    ${DECOMP}/src/model.c
    ${DECOMP}/src/model_clear_render_tasks.c
    ${DECOMP}/src/texture_memory.c
    ${DECOMP}/src/os/guOrtho.c
    ${DECOMP}/src/os/lookathil.c
    ${DECOMP}/src/os/frustum.c
    ${DECOMP}/src/os/position.c
    ${DECOMP}/src/os/sqrtf.c
    ${DECOMP}/src/os/perspective.c
    ${DECOMP}/src/os/guRotate.c
    ${DECOMP}/src/os/lookatref.c
    ${DECOMP}/src/os/guMtxXFML.c
    ${DECOMP}/src/os/sins.c
    ${DECOMP}/src/os/coss.c
    ${DECOMP}/src/worker.c
    ${DECOMP}/src/evt/evt.c
    ${DECOMP}/src/evt/script_list.c
    ${DECOMP}/src/evt/cam_api.c
    ${DECOMP}/src/evt/model_api.c
    ${DECOMP}/src/evt/map_api.c
    ${DECOMP}/src/world/script_api/enter_exit.c
    ${DECOMP}/src/evt/audio_api.c
    ${DECOMP}/src/heaps.c
    ${DECOMP}/src/heaps2.c
    ${DECOMP}/src/main_pre.c
    ${DECOMP}/src/38F00.c
    ${DECOMP}/src/rumble.c
    ${DECOMP}/src/background.c
    ${DECOMP}/src/background_gfx.c
    ${DECOMP}/src/evt/virtual_entity.c
    ${DECOMP}/src/audio/ambience.c
    ${DECOMP}/src/audio/bgm_control.c
    ${DECOMP}/src/audio/bgm_player.c
    ${DECOMP}/src/audio/load_banks.c
    ${DECOMP}/src/audio/mseq_player.c
    ${DECOMP}/src/audio/sfx_control.c
    ${DECOMP}/src/audio/sfx_player.c
    ${DECOMP}/src/audio/snd_interface.c
    ${DECOMP}/src/audio/core/engine.c
    ${DECOMP}/src/audio/core/dsp_voice.c
    ${DECOMP}/src/audio/core/pull_voice.c
    ${DECOMP}/src/audio/core/reverb.c
    ${DECOMP}/src/audio/core/syn_driver.c
    ${DECOMP}/src/audio/core/system.c
    ${DECOMP}/src/audio/core/tables.c
    ${DECOMP}/src/audio/core/voice.c
    ${DECOMP}/src/enemy_ai.c
    ${DECOMP}/src/effects.c
    ${DECOMP}/src/effect_utils.c
    ${DECOMP}/src/evt/fx_api.c
    ${EFFECT_SRC}
    ${DECOMP}/src/25AF0.c
    ${DECOMP}/src/evt/f8f60_len_1560.c
    ${DECOMP}/src/evt/npc_api.c
    ${DECOMP}/src/encounter_api.c
    ${DECOMP}/src/npc.c
    ${DECOMP}/src/npc_collision.c
    ${DECOMP}/src/sprite.c
    ${DECOMP}/src/101b90_len_8f0.c
    ${DECOMP}/src/imgfx.c
    ${DECOMP}/src/msg.c
    ${DECOMP}/src/msg_draw.c
    ${DECOMP}/src/msg_data.c
    ${DECOMP}/src/77480.c
    ${DECOMP}/src/encounter.c
    ${DECOMP}/src/evt/player_api.c
    ${DECOMP}/src/world/script_api/rooms.c
    ${DECOMP}/src/entity/Block.c
    ${DECOMP}/src/entity/SimpleSpring.c
    ${DECOMP}/src/entity/model/SimpleSpring_anim.c
    ${DECOMP}/src/entity/ShatteringBlock.c
    ${DECOMP}/src/entity/ShatteringBlock_common.c
    ${DECOMP}/src/entity/model/ScriptSpring_anim.c
    ${DECOMP}/src/entity/default/BombableRock.c
    ${DECOMP}/src/collision.c
    ${DECOMP}/src/state_map_transitions.c
    ${DECOMP}/src/os/nusys/nucontrmbforcestopend.c
    ${DECOMP}/src/os/nusys/nucontrmbforcestop.c
    ${DECOMP}/src/os/nusys/nucontrmbcheck.c
    ${DECOMP}/src/os/nusys/nucontrmbmodeset.c
    ${DECOMP}/src/os/nusys/nucontrmbstart.c
    ${DECOMP}/src/world/partners.c
    ${DECOMP}/src/world_use_item.c
    ${DECOMP}/src/world/partner/goombario.c
    ${DECOMP}/src/world/partner/kooper.c
    ${DECOMP}/src/world/partner/bombette.c
    ${DECOMP}/src/world/partner/parakarry.c
    ${DECOMP}/src/world/partner/goompa.c
    ${DECOMP}/src/world/partner/watt.c
    ${DECOMP}/src/world/partner/sushie.c
    ${DECOMP}/src/world/partner/lakilester.c
    ${DECOMP}/src/world/partner/bow.c
    ${DECOMP}/src/world/partner/goombaria.c
    ${DECOMP}/src/world/partner/twink.c
    ${DECOMP}/src/world/actions.c
    ${DECOMP}/src/world/action/hammer.c
    ${DECOMP}/src/world/action/hit_fire.c
    ${DECOMP}/src/world/action/hit_lava.c
    ${DECOMP}/src/world/action/idle.c
    ${DECOMP}/src/world/action/jump.c
    ${DECOMP}/src/world/action/knockback.c
    ${DECOMP}/src/world/action/land.c
    ${DECOMP}/src/world/action/misc.c
    ${DECOMP}/src/world/action/slide.c
    ${DECOMP}/src/world/action/sneaky_parasol.c
    ${DECOMP}/src/world/action/spin.c
    ${DECOMP}/src/world/action/spin_jump.c
    ${DECOMP}/src/world/action/step_up.c
    ${DECOMP}/src/world/action/tornado_jump.c
    ${DECOMP}/src/world/action/use_munchlesia.c
    ${DECOMP}/src/world/action/use_spinning_flower.c
    ${DECOMP}/src/world/action/use_tweester.c
    ${DECOMP}/src/world/action/walk.c
    ${DECOMP}/src/7B440.c
    ${DECOMP}/src/7BB60.c
    ${DECOMP}/src/7E9D0.c
    ${DECOMP}/src/entity.c
    ${DECOMP}/src/entity_model.c
    ${DECOMP}/src/animator.c
    ${DECOMP}/src/trigger.c
    ${DECOMP}/src/hud_element.c
    ${DECOMP}/src/global_hud_scripts.c
    ${DECOMP}/src/5B320.c
    ${DECOMP}/src/msg_img.c
    ${DECOMP}/src/evt/msg_api.c
    ${DECOMP}/src/draw_box.c
    ${DECOMP}/src/draw_img_util.c
    ${DECOMP}/src/speech_bubble.c
    ${DECOMP}/src/inspect_icon.c
    ${DECOMP}/src/i_spy.c
    ${DECOMP}/src/pulse_stone.c
    ${DECOMP}/src/windows.c
    ${DECOMP}/src/status_star_shimmer.c
    ${DECOMP}/src/inventory.c
    ${DECOMP}/src/status_icons.c
    ${DECOMP}/src/item_entity.c
    ${DECOMP}/src/sprite_shading.c
    ${DECOMP}/src/evt/demo_api.c
    ${DECOMP}/src/evt/item_api.c
    ${DECOMP}/src/vars_access.c
    ${DECOMP}/src/world/area_kmr/kmr_20/bed.c
    ${DECOMP}/src/world/area_kmr/kmr_20/records.c
    ${DECOMP}/src/world/area_kmr/kmr_20/bushes.c
    ${DECOMP}/src/world/area_kmr/kmr_20/documents.c
    ${DECOMP}/src/world/area_kmr/kmr_20/entity.c
    ${DECOMP}/src/world/area_kmr/kmr_20/main.c
    ${DECOMP}/src/world/area_kmr/kmr_20/music.c
    ${DECOMP}/src/world/area_kmr/kmr_20/npc.c
    ${DECOMP}/src/world/area_kmr/kmr_20/npc_epilogue.c
    ${DECOMP}/src/world/area_kmr/kmr_20/npc_intro.c
    ${DECOMP}/src/world/area_kmr/kmr_20/npc_scenes.c
    ${DECOMP}/src/world/area_kmr/kmr_20/rooms.c
    ${DECOMP}/src/world/area_kmr/kmr_20/settings.c
    ${DECOMP}/src/world/area_kmr/kmr_20/trees.c
    ${DECOMP}/src/world/area_osr/osr_00/main.c
    ${DECOMP}/src/world/area_osr/osr_00/music.c
    ${DECOMP}/src/world/area_osr/osr_00/npc_intro.c
    ${DECOMP}/src/world/area_osr/osr_00/npc_epilogue.c
    ${DECOMP}/src/world/area_osr/osr_00/scenes.c
    ${DECOMP}/src/world/area_osr/osr_00/settings.c
    ${DECOMP}/src/world/area_kkj/kkj_00/main.c
    ${DECOMP}/src/world/area_kkj/kkj_00/music.c
    ${DECOMP}/src/world/area_kkj/kkj_00/npc_intro.c
    ${DECOMP}/src/world/area_kkj/kkj_00/npc_ending.c
    ${DECOMP}/src/world/area_kkj/kkj_00/scene_intro.c
    ${DECOMP}/src/world/area_kkj/kkj_00/scene_ending.c
    ${DECOMP}/src/world/area_kkj/kkj_00/settings.c
    ${DECOMP}/src/world/area_hos/hos_05/intro.c
    ${DECOMP}/src/world/area_hos/hos_05/main.c
    ${DECOMP}/src/world/area_hos/hos_05/misc.c
    ${DECOMP}/src/world/area_hos/hos_05/model_fx.c
    ${DECOMP}/src/world/area_hos/hos_05/music.c
    ${DECOMP}/src/world/area_hos/hos_05/narrator.c
    ${DECOMP}/src/world/area_hos/hos_05/npc.c
    ${DECOMP}/src/world/area_hos/hos_05/settings.c
    ${DECOMP}/src/world/area_hos/hos_05/star_ship.c
    ${DECOMP}/src/world/area_kmr/kmr_02/settings.c
    ${DECOMP}/src/world/area_kmr/kmr_02/music.c
    ${DECOMP}/src/world/area_kmr/kmr_02/main.c
    ${DECOMP}/src/world/area_kmr/kmr_02/npc.c
    ${DECOMP}/src/world/area_kmr/kmr_02/rooms_1.c
    ${DECOMP}/src/world/area_kmr/kmr_02/entity.c
    ${DECOMP}/src/world/area_kmr/kmr_02/rooms_2.c
    ${DECOMP}/src/world/area_kmr/kmr_02/kammy.c
    ${DECOMP}/src/world/area_kmr/kmr_02/foliage.c
    ${DECOMP}/src/world/area_kmr/kmr_02/images.c
    ${DECOMP}/src/world/area_mac/mac_00/settings.c
    ${DECOMP}/src/world/area_mac/mac_00/music.c
    ${DECOMP}/src/world/area_mac/mac_00/main.c
    ${DECOMP}/src/world/area_mac/mac_00/entity.c
    ${DECOMP}/src/world/area_mac/mac_00/rooms.c
    ${DECOMP}/src/world/area_mac/mac_00/npc.c
    ${DECOMP}/src/world/area_mac/mac_00/shop.c
    ${DECOMP}/src/world/area_mac/mac_00/music_mix.c
    ${DECOMP}/src/world/area_mac/mac_00/demo.c
    ${DECOMP}/src/world/area_mac/mac_00/water_gfx.c
    ${DECOMP}/src/world/area_mac/mac_00/shared_npc.c
    ${DECOMP}/src/world/area_mac/mac_00/intro_npc.c
    ${DECOMP}/src/world/area_mac/mac_00/intro.c
    ${DECOMP}/src/world/area_mac/mac_00/epilogue_npc.c
    ${DECOMP}/src/world/area_mac/mac_00/epilogue.c
    ${DECOMP}/src/world/world.c
    ${DECOMP}/src/entity/model/Hammer1Block.c
    ${DECOMP}/src/entity/model/BrickBlock.c
    ${DECOMP}/src/entity/model/Hammer3Block.c
    ${DECOMP}/src/entity/model/ScriptSpring_gfx.c
    ${DECOMP}/src/entity/model/ShatteringBrickBlock.c
    ${DECOMP}/src/entity/model/ShatteringHammer1Block.c
    ${DECOMP}/src/entity/model/ShatteringHammer2Block.c
    ${DECOMP}/src/entity/model/ShatteringHammer3Block.c
    ${DECOMP}/src/entity/model/BombableRock.c
    ${DECOMP}/src/entity/jan_iwa/Plants1.c
    ${DECOMP}/src/entity/model/CymbalPlant_anim.c
    ${DECOMP}/src/entity/model/CymbalPlant_gfx.c
    ${DECOMP}/src/entity/model/PinkFlower_anim.c
    ${DECOMP}/src/entity/model/PinkFlower_gfx.c
    ${DECOMP}/src/entity/model/SpinningFlower.c
    ${DECOMP}/src/entity/BlueWarpPipe.c
    ${DECOMP}/src/entity/model/BlueWarpPipe.c
    ${DECOMP}/src/entity/SaveBlock.c
    ${DECOMP}/src/entity/model/SaveBlock.c
    ${DECOMP}/src/entity/HiddenPanel.c
    ${DECOMP}/src/entity/model/HiddenPanel.c
    ${DECOMP}/src/world/script_api/shops.c
    ${DECOMP}/src/fio.c
    ${DECOMP}/src/8a860_len_3f30.c
    ${DECOMP}/src/world/surfaces.c
    ${DECOMP}/src/world/menus.c
    ${DECOMP}/src/state_pause.c
    ${DECOMP}/src/state_title_screen.c
    ${DECOMP}/src/state_file_select.c
    ${DECOMP}/src/state_world.c
    ${DECOMP}/src/filemenu/filemenu_common.c
    ${DECOMP}/src/filemenu/filemenu_main.c
    ${DECOMP}/src/filemenu/filemenu_yesno.c
    ${DECOMP}/src/filemenu/filemenu_info.c
    ${DECOMP}/src/filemenu/filemenu_options.c
    ${DECOMP}/src/filemenu/filemenu_createfile.c
    ${DECOMP}/src/filemenu/filemenu_gfx.c
    ${DECOMP}/src/filemenu/filemenu_msg.c
    ${DECOMP}/src/filemenu/filemenu_styles.c
    ${DECOMP}/src/menu_hud_scripts.c
    ${DECOMP}/src/os/nusys/nupireadromoverlay.c
    ${DECOMP}/src/pause/pause_main.c
    ${DECOMP}/src/pause/pause_tabs.c
    ${DECOMP}/src/pause/pause_stats.c
    ${DECOMP}/src/pause/pause_badges.c
    ${DECOMP}/src/pause/pause_items.c
    ${DECOMP}/src/pause/pause_partners.c
    ${DECOMP}/src/pause/pause_spirits.c
    ${DECOMP}/src/pause/pause_map.c
    ${DECOMP}/src/pause/pause_gfx.c
    ${DECOMP}/src/pause/pause_styles.c
    ${BATTLE_SRC}
)
# S30: every map. maps.cmake and map_syms.lds come from tools/gen_map_sources.py. The real world.c is built whole with its real gAreas.
# S30b: all maps are linked, no guard.
include(maps.cmake)
foreach(a ${MAP_AREAS})
    list(APPEND MAP_SRC ${MAP_SRC_${a}})
endforeach()
list(REMOVE_ITEM MAP_SRC ${GAME_SRC})
list(APPEND GAME_SRC ${MAP_SRC})
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/maps.cmake)
set(GAME_TU ${GAME_SRC} "${CMAKE_CURRENT_SOURCE_DIR}/src/game_stubs.c")
set_source_files_properties(${GAME_TU} PROPERTIES COMPILE_OPTIONS "-w;-Wno-error=implicit-function-declaration;-Wno-return-mismatch;-Wno-int-conversion;-Wno-incompatible-pointer-types;-fno-delete-null-pointer-checks;-fno-aggressive-loop-optimizations")
# H06c: the game reads decomp data in source order (display lists, EvtScripts, tables, strings, scripts with no End, gfx arrays read on into the next array).
# GCC emits variables in reverse order without -fno-toplevel-reorder. With it, -fdata-sections keeps the sections in source order and --gc-sections still drops unused data.
# One rule for all decomp game code, no per-file list. The port layer (3ds/src) is not in GAME_SRC.
set_property(SOURCE ${GAME_SRC} APPEND PROPERTY COMPILE_OPTIONS -fno-toplevel-reorder)
# C2J: effect display lists run on into the next array by adjacency (fire_breath D_09000B88 has no end command, D_09000BA8 follows). --gc-sections dropped the unreferenced
# next array and the list ran into vertex data. The effect gfx files keep one data section each, so a file stays whole when any symbol of it is used.
file(GLOB EFFECT_GFX_SRC ${DECOMP}/src/effects/gfx/*.c)
set_property(SOURCE ${EFFECT_GFX_SRC} APPEND PROPERTY COMPILE_OPTIONS -fno-data-sections)
# heaps.c: the 32 KB gMapShapeData and the 16 KB D_80200000 are not defined for the port (TARGET_3DS, see heaps.c). pm_map.c defines the real ones.
set_property(SOURCE ${DECOMP}/src/world/partners.c APPEND PROPERTY COMPILE_OPTIONS -include common.h)
file(GLOB PAUSE_SRC ${DECOMP}/src/pause/pause_*.c)
set_property(SOURCE ${PAUSE_SRC} APPEND PROPERTY COMPILE_OPTIONS -include common.h)

ctr_add_shader_library(pm_shader4 shaders/pm4.v.pica) # pm4: raw Vtx, matrix palette (the CPU-vertex program pm.v.pica was removed with the CPU path)
dkp_add_embedded_binary_library(pm_shader4_lib pm_shader4)
ctr_add_shader_library(pm_shader5 shaders/pm5.v.pica) # GV5: lighting, texgen and fog (its own DVLB: the uniform space of pm4 and pm5 does not fit together)
dkp_add_embedded_binary_library(pm_shader5_lib pm_shader5)

# REGDIR3: PORT_SRC is the glob of src/*.c, so a new port file needs no edit here. Out of the glob: pm_fncov.c (census lane
# only, added below with PM_FNCOV). map_restore_table.c and nd_gfx_tab.c are generated by
# build.sh before cmake runs, so the glob sees them.
file(GLOB PORT_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.c)
list(REMOVE_ITEM PORT_SRC
    # census lane only: added with PM_FNCOV below
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_fncov.c
    # PROF4 lane only: added with PM_FPROF below
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_fprof.c
    # ASSETS S4 lite build only: added below with PM_NOASSET
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_romfill.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/romfill_tab.c
    ${CMAKE_CURRENT_SOURCE_DIR}/src/romfill_dst.c
)
if(PM_NOASSET)
    list(APPEND PORT_SRC src/pm_romfill.c src/romfill_tab.c src/romfill_dst.c)
endif()

# CORE2-1: every non-static snd_* function of snd_interface.c is wrapped (src/pm_audio_gate.c joins the audio job first). A new
# snd_* function without a wrapper in pm_audio_gate.c fails the link (undefined __wrap_).
file(STRINGS ${DECOMP}/src/audio/snd_interface.c SND_DEF_LINES REGEX "^[A-Za-z][A-Za-z0-9_* ]* snd_[A-Za-z0-9_]+[(].*[)] {")
foreach(line ${SND_DEF_LINES})
    if(NOT line MATCHES "^static")
        string(REGEX MATCH "snd_[A-Za-z0-9_]+" fn "${line}")
        list(APPEND SND_GATE_WRAPS "-Wl,--wrap=${fn}")
    endif()
endforeach()

file(STRINGS ${DECOMP}/src/effect_shims.yaml EFFECT_SHIM_LINES REGEX "^- shim_")
foreach(line ${EFFECT_SHIM_LINES})
    string(REGEX REPLACE "^- shim_" "" fn "${line}")
    if(NOT fn STREQUAL "NULL")
        list(APPEND EFFECT_SHIM_DEFSYMS "-Wl,--defsym,shim_${fn}=${fn}")
    endif()
endforeach()

# The decomp assumes 4-byte enums. arm-none-eabi-gcc makes enums as small as possible, so an AuResult that holds a
# song name (0x31303120) was cut to one byte. Files that include libctru or citro3d keep the default, because
# those libraries were built with it and their structures hold enums.
set(PM_NO_SHORT_ENUM_SRC ${PORT_SRC} ${GAME_SRC})
list(REMOVE_DUPLICATES PM_NO_SHORT_ENUM_SRC)
list(REMOVE_ITEM PM_NO_SHORT_ENUM_SRC src/pm_main.c src/pm_mem.c src/pm_log.c src/pm_flash.c src/pm_wdog.c src/pm_input.c src/pm_gpu.c src/pm_gpu_ui.c src/pm_gpu_rect.c src/pm_tex.c src/pm_audio.c src/pm_au2.c src/pm_dspaud.c src/pm_romload.c)
set_property(SOURCE ${PM_NO_SHORT_ENUM_SRC} APPEND PROPERTY COMPILE_OPTIONS -fno-short-enums)
# S103, hw_guidelines rule 1: cold code outside the hot span (the census, warp and sweep test drivers, the debug game hooks, fxtest): size over speed.
set_property(SOURCE src/nd_seam.c src/nd_cen.c src/pm_warp.c src/pm_sweep.c src/pm_dbg_game.c src/pm_fxtest.c src/pm_romload.c APPEND PROPERTY COMPILE_OPTIONS -Os)
# ASSETS5: the shape converter (run on the console too) and its float code: no fused multiply-add, so the ARM result is the PC result (build.sh SH_CMD).
set_property(SOURCE src/nd_shape_conv.c src/nd_seam.c src/nd_dlc.c APPEND PROPERTY COMPILE_OPTIONS -ffp-contract=off)
set_property(SOURCE src/pm_gpu.c src/pm_tex.c src/nd_comb.c src/nd_model.c src/pm_comb.c src/nd_shape.c src/nd_ent.c src/nd_walk.c src/nd_geom.c src/nd_rect.c src/pm_gpu_rect.c src/nd_tmpl.c src/nd_set.c src/nd_recs.c src/nd_emit.c src/pm_keymiss.c src/pm_dpcen.c APPEND PROPERTY COMPILE_OPTIONS -Os)

# HC0 census lane (PM_FNCOV=ON, tools only; build.sh PM_FNCOV=1 PM_LANE=<L>): the draw TUs get -finstrument-functions, and
# src/pm_fncov.c counts the calls per function (switch fncov=<frame>). Off in the normal build: no flag, no file.
option(PM_FNCOV "HC0 census lane: call counts of the draw TUs" OFF)
option(PM_FPROF "PROF4 lane: exclusive cycles per function per core" OFF)
if(PM_FNCOV AND PM_FPROF)
    message(FATAL_ERROR "PM_FNCOV and PM_FPROF are separate lanes")
endif()
if(PM_FNCOV OR PM_FPROF)
    file(GLOB FNCOV_TUS ${CMAKE_CURRENT_SOURCE_DIR}/src/nd_*.c ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_gpu*.c ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_tex.c ${CMAKE_CURRENT_SOURCE_DIR}/src/pm_comb.c)
    # COVMAP: game files listed in tools/cov.d/<row>.txt (lines starting src/) join the census lane.
    file(GLOB COV_LISTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/tools/cov.d/*.txt)
    foreach(cl ${COV_LISTS})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${cl})
        file(STRINGS ${cl} cov_files REGEX "^src/")
        foreach(cf ${cov_files})
            list(APPEND FNCOV_TUS ${DECOMP}/${cf})
        endforeach()
    endforeach()
endif()
if(PM_FNCOV)
    set_property(SOURCE ${FNCOV_TUS} APPEND PROPERTY COMPILE_OPTIONS -finstrument-functions)
    list(APPEND PORT_SRC src/pm_fncov.c)
    add_compile_definitions(PM_FNCOV=1)
endif()
# PROF4 lane (PM_FPROF=ON, build.sh PM_FPROF=1 PM_LANE=<L>): same TU list; src/pm_fprof.c times the functions (switch fprofd=<1..8>).
# tools/fprof_exclude.txt: function names (one per line) that stay inside their caller's time.
if(PM_FPROF)
    set(FP_FLAGS -finstrument-functions -finstrument-functions-exclude-file-list=include/,3ds/include/,devkitPro)
    set(FP_EXC ${CMAKE_CURRENT_SOURCE_DIR}/tools/fprof_exclude.txt)
    if(EXISTS ${FP_EXC})
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${FP_EXC})
        file(STRINGS ${FP_EXC} fp_names REGEX "^[A-Za-z_]")
        list(JOIN fp_names "," fp_list)
        if(fp_list)
            list(APPEND FP_FLAGS -finstrument-functions-exclude-function-list=${fp_list})
        endif()
    endif()
    set_property(SOURCE ${FNCOV_TUS} APPEND PROPERTY COMPILE_OPTIONS ${FP_FLAGS})
    list(APPEND PORT_SRC src/pm_fprof.c)
    add_compile_definitions(PM_FPROF=1)
endif()
add_executable(pm_3ds
    ${PORT_SRC}
    ${GAME_SRC}
)
target_include_directories(pm_3ds PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
# MS01: 3dsx.ld of devkitPro with the map statics blocks (INCLUDE of ld/map_restore.ld, made by tools/gen_map_restore.py). gcc finds it
# through -B before its own copy: the 3dsx.specs link spec names 3dsx.ld.
set(MS_LD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ld)
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/ld/3dsx.ld.in ${CMAKE_BINARY_DIR}/ldscripts/3dsx.ld @ONLY)
target_link_options(pm_3ds PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/map_syms.lds -B${CMAKE_BINARY_DIR}/ldscripts/ -Wl,--gc-sections -Wl,-Map,${CMAKE_BINARY_DIR}/pm_3ds.map -Wl,--no-enum-size-warning
    -Wl,--wrap=set_game_mode -Wl,--wrap=load_map_by_IDs -Wl,--wrap=load_battle_section -Wl,--wrap=dma_copy -Wl,--wrap=load_asset_by_name -Wl,--wrap=update_enter_map_screen_overlay -Wl,--wrap=nuPiReadRomOverlay
    -Wl,--wrap=step_game_loop -Wl,--wrap=gfx_draw_frame -Wl,--wrap=gfx_task_background -Wl,--wrap=appendGfx_darkness_stencil
    -Wl,--wrap=_heap_create -Wl,--wrap=linearAlloc -Wl,--wrap=linearMemAlign -Wl,--wrap=linearFree -Wl,--wrap=linearRealloc -Wl,--wrap=GX_ProcessCommandList -Wl,--wrap=gfxFlushBuffers
    ${SND_GATE_WRAPS}
    -Wl,--defsym,heap_battleHead=gFrameBuf2
    -Wl,--defsym,sprite_shading_profiles_ROM_START=0x315B80
    -Wl,--defsym,sprite_shading_profiles_data_ROM_START=0x315D50
    # partner overlays are linked in. Each range is empty (START == END, in the image) so dma_copy copies nothing.
    -Wl,--defsym,world_partner_goombario_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_goombario_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_goombario_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_kooper_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_kooper_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_kooper_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_bombette_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_bombette_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_bombette_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_parakarry_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_parakarry_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_parakarry_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_goompa_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_goompa_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_goompa_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_watt_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_watt_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_watt_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_sushie_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_sushie_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_sushie_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_lakilester_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_lakilester_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_lakilester_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_bow_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_bow_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_bow_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_goombaria_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_goombaria_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_goombaria_VRAM=gPartnerStatus
    -Wl,--defsym,world_partner_twink_ROM_START=gPartnerStatus
    -Wl,--defsym,world_partner_twink_ROM_END=gPartnerStatus
    -Wl,--defsym,world_partner_twink_VRAM=gPartnerStatus
    -Wl,--defsym,world_use_item_ROM_START=gPartnerStatus
    -Wl,--defsym,world_use_item_ROM_END=gPartnerStatus
    # P01: pause overlay code and its image data (INCLUDE_IMG in menu_hud_scripts.c) are linked in place, so every range
    # is empty and nothing is read from the ROM. Do not give these a real ROM offset: dma_copy would then copy ROM bytes
    # over gPartnerStatus (the VRAM target).
    -Wl,--defsym,ui_images_filemenu_pause_ROM_START=gPartnerStatus
    -Wl,--defsym,ui_images_filemenu_pause_ROM_END=gPartnerStatus
    -Wl,--defsym,ui_images_filemenu_pause_VRAM=gPartnerStatus
    -Wl,--defsym,pause_ROM_START=gPartnerStatus
    -Wl,--defsym,pause_ROM_END=gPartnerStatus
    -Wl,--defsym,pause_VRAM=gPartnerStatus
    -Wl,--defsym,pause_TEXT_START=gPartnerStatus
    -Wl,--defsym,pause_TEXT_END=gPartnerStatus
    -Wl,--defsym,pause_DATA_START=gPartnerStatus
    -Wl,--defsym,pause_RODATA_END=gPartnerStatus
    -Wl,--defsym,pause_BSS_START=gPartnerStatus
    -Wl,--defsym,pause_BSS_END=gPartnerStatus
    # S17: filemenu overlay is linked in place (same as pause). Empty ranges, nothing is read from the ROM.
    -Wl,--defsym,filemenu_ROM_START=gPartnerStatus
    -Wl,--defsym,filemenu_ROM_END=gPartnerStatus
    -Wl,--defsym,filemenu_VRAM=gPartnerStatus
    -Wl,--defsym,filemenu_TEXT_START=gPartnerStatus
    -Wl,--defsym,filemenu_TEXT_END=gPartnerStatus
    -Wl,--defsym,filemenu_DATA_START=gPartnerStatus
    -Wl,--defsym,filemenu_RODATA_END=gPartnerStatus
    -Wl,--defsym,filemenu_BSS_START=gPartnerStatus
    -Wl,--defsym,filemenu_BSS_END=gPartnerStatus
    # S30: ver/us/undefined_syms.txt line 9 (real decomp alias, used by the flo maps)
    -Wl,--defsym,fx_sun_undeclared=fx_sun
    # effect_shims.yaml entries are asm jumps through effectFuncs in the N64 build. Here each one is an alias of the real function.
    ${EFFECT_SHIM_DEFSYMS})
# BEHAVFIX: the ranges above are one value, so the pause, file menu and partner overlays with statics to reset get their
# own empty range: the start of their zeroed block (stub_include/ovl_tags.h). It must be an address inside the image, because
# 3dsxtool makes a relocation of every use (a plain number there stops the 3dsx load). A later --defsym replaces the earlier one.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/stub_include/ovl_tags.h OVL_TAG_LINES REGEX "^/[*] PM_OVL_DEFSYM ")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/stub_include/ovl_tags.h)
foreach(line ${OVL_TAG_LINES})
    string(REGEX REPLACE ".*PM_OVL_DEFSYM ([a-z_]+).*" "\\1" seg "${line}")
    target_link_options(pm_3ds PRIVATE -Wl,--defsym,${seg}_ROM_START=__ov_${seg}_b0 -Wl,--defsym,${seg}_ROM_END=__ov_${seg}_b0)
endforeach()
set_target_properties(pm_3ds PROPERTIES LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/map_syms.lds;${CMAKE_CURRENT_SOURCE_DIR}/ld/3dsx.ld.in;${CMAKE_CURRENT_SOURCE_DIR}/ld/hot_order.ld;${CMAKE_CURRENT_SOURCE_DIR}/ld/map_restore.ld;${CMAKE_CURRENT_SOURCE_DIR}/ld/map_restore_bss.ld")
target_link_libraries(pm_3ds pm_shader4_lib pm_shader5_lib citro3d ctru m)

# HC4f2: build.sh gen_shapes fills /out/romfs/shape. LINKFAST: build.sh copies it into the build volume (/work/romfs, checked by
# romfs.sha1): 3dsxtool reads it in 0.6 s there, 4.5 s from the C:\ bind mount (FACT oracle FASTLOOP).
ctr_create_3dsx(pm_3ds SMDH "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.smdh" ROMFS /work/romfs)
# R2: the footer key of the decomp version (build.sh PM_REGION_KEY from region_key.sh; default US). PM_REGION_STR is the header default.
set(PM_REGION_KEY "US" CACHE STRING "footer region key of the build: US, PAL, JP or CN")
add_compile_definitions(PM_REGION_STR="${PM_REGION_KEY}")
# CONCOL: the build number comes from build.sh (-DPM_BUILD_NUM). It is not part of the title names.
if(NOT PM_BUILD_NUM)
    set(PM_BUILD_NUM "dev")
endif()
# ICON: LOCAL ONLY. build.sh writes /out/disc_art/icon.png (Twink wink frame) only with PM_DISC_ICON=1; else LaunchIcon.png.
set(PM_ICON_PNG "${DECOMP}/LaunchIcon.png")
if(EXISTS "/out/disc_art/icon.png")
    set(PM_ICON_PNG "/out/disc_art/icon.png")
endif()
ctr_generate_smdh("${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.smdh"
    NAME "Paper Mario 64 3D"
    DESCRIPTION "Paper Mario 64 3D"
    AUTHOR "Dadrewster569"
    ICON "${PM_ICON_PNG}"
)
# The installed title (CIA): HOME Menu and FBI show the name and the description.
ctr_generate_smdh("${CMAKE_CURRENT_BINARY_DIR}/pm_3ds_cia.smdh"
    NAME "Paper Mario 64 3D"
    DESCRIPTION "Paper Mario 64 3D"
    AUTHOR "Dadrewster569"
    ICON "${PM_ICON_PNG}"
)

# CTRDK: ctr-devkit (git submodule libs/ctr-devkit, MIT). devupdate is the network CIA updater for development builds:
# pm_main.c starts it only when the launch has the switch word `devupdate` (see docs/CTR_DEVKIT.md). PM_DEVKIT=0
# (build.sh: PM_DEVKIT=0 sh 3ds/build.sh) builds without any kit code. The kit's crash module is not linked: pm_main.c keeps its
# own crash handler (see the doc). The libraries are built here from the kit's sources, not through the kit's top level
# CMakeLists, so the build needs only libs/ctr-devkit/{include,devupdate,cmake}.
if(NOT DEFINED PM_DEVKIT)
    set(PM_DEVKIT 1)
endif()
set(PM_CTRDK "${DECOMP}/libs/ctr-devkit")
if(PM_DEVKIT AND NOT EXISTS "${PM_CTRDK}/devupdate/devupdate.c")
    message(FATAL_ERROR "ctr-devkit: libs/ctr-devkit is empty. Run: git submodule update --init libs/ctr-devkit (or build a release with PM_DEVKIT=0)")
endif()
if(PM_DEVKIT)
    add_library(ctrdk_devupdate STATIC
        "${PM_CTRDK}/devupdate/devupdate.c" "${PM_CTRDK}/devupdate/exitprims.c" "${PM_CTRDK}/devupdate/files.c"
        "${PM_CTRDK}/devupdate/proto.c" "${PM_CTRDK}/devupdate/queue.c" "${PM_CTRDK}/devupdate/view.c"
        "${PM_CTRDK}/devupdate/screen.c" "${PM_CTRDK}/devupdate/dump_cmd.c" "${PM_CTRDK}/crash/fbtext.c"
        "${PM_CTRDK}/dump/dump.c" "${PM_CTRDK}/dump/parts.c")
    # the kit's own include path only: the directory-wide decomp include folders and defines do not apply to it
    set_target_properties(ctrdk_devupdate PROPERTIES INCLUDE_DIRECTORIES "${PM_CTRDK}/include" COMPILE_DEFINITIONS "")
    target_compile_options(ctrdk_devupdate PRIVATE -O2 -g1 -Wall -Wextra -Wno-unused-parameter -ffunction-sections -fdata-sections)
    target_link_libraries(ctrdk_devupdate PUBLIC ctru m)
    target_include_directories(pm_3ds PRIVATE "${PM_CTRDK}/include")
    # HANGDUMP: dump/dump.c and dump/parts.c are in ctrdk_devupdate (the one library: no second copy of the dump module)
    target_link_libraries(pm_3ds ctrdk_devupdate)
    target_compile_definitions(pm_3ds PRIVATE PM_DEVKIT=1)

    # The CIA (makerom + bannertool, in the build image): the same ELF and romfs as the 3dsx. Unique ID 0xFD960 (title
    # 000400000FD96000) is owner-chosen homebrew range; the kit examples use 0xFD888/0xFD889/0xFD88C, TTYD 0xFD886/0xFD887.
    # PM_HEADER (build.sh, default n3ds): n3ds = rsf/pm64.rsf (New 3DS header, unique ID 0xFD960, pm_3ds.cia);
    # o3ds = rsf/pm64_o3ds.rsf (legacy header, no New 3DS keys, unique ID 0xFD961 = title 000400000FD96100, pm_3ds_o3ds.cia).
    # Both CIAs install side by side. The ELF and romfs are the same for both.
    set(PM_HEADER "n3ds" CACHE STRING "CIA header: n3ds (New 3DS keys) or o3ds (legacy header)")
    if(PM_HEADER STREQUAL "n3ds")
        set(PM_CIA_RSF "${CMAKE_CURRENT_SOURCE_DIR}/rsf/pm64.rsf")
        set(PM_CIA_CODE "CTR-P-PM64")
        set(PM_CIA_UID "0xFD960")
        set(PM_CIA_FILE "pm_3ds.cia")
    elseif(PM_HEADER STREQUAL "o3ds")
        set(PM_CIA_RSF "${CMAKE_CURRENT_SOURCE_DIR}/rsf/pm64_o3ds.rsf")
        set(PM_CIA_CODE "CTR-P-PM6O")
        set(PM_CIA_UID "0xFD961")
        set(PM_CIA_FILE "pm_3ds_o3ds.cia")
    else()
        message(FATAL_ERROR "PM_HEADER must be n3ds or o3ds (got ${PM_HEADER})")
    endif()
    find_program(PM_MAKEROM makerom)
    find_program(PM_BANNERTOOL bannertool)
    if(PM_MAKEROM AND PM_BANNERTOOL)
        set(PM_ART "${PM_CTRDK}/cmake/art")
        # The banner picture: build.sh writes /out/disc_art/banner.png (the game's title logo, or the kit placeholder).
        set(PM_BANNER_PNG "${PM_ART}/banner.png")
        if(EXISTS "/out/disc_art/banner.png")
            set(PM_BANNER_PNG "/out/disc_art/banner.png")
        endif()
        # JINGLE: the tune is the chapter song when build.sh wrote /out/disc_art/banner.wav (the kit chime otherwise).
        set(PM_BANNER_WAV "${PM_ART}/banner.wav")
        if(EXISTS "/out/disc_art/banner.wav")
            set(PM_BANNER_WAV "/out/disc_art/banner.wav")
        endif()
        add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.bnr"
            COMMAND "${PM_BANNERTOOL}" makebanner -i "${PM_BANNER_PNG}" -a "${PM_BANNER_WAV}" -o "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.bnr"
            DEPENDS "${PM_BANNER_PNG}" "${PM_BANNER_WAV}" VERBATIM)
        add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${PM_CIA_FILE}"
            COMMAND "${PM_MAKEROM}" -f cia -o "${CMAKE_CURRENT_BINARY_DIR}/${PM_CIA_FILE}" -target t -exefslogo
                -elf "$<TARGET_FILE:pm_3ds>" -rsf "${PM_CIA_RSF}"
                -icon "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds_cia.smdh" -banner "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.bnr"
                "-DAPP_TITLE=PM64" "-DAPP_PRODUCT_CODE=${PM_CIA_CODE}" "-DAPP_UNIQUE_ID=${PM_CIA_UID}"
                "-DAPP_ROMFS_ROOT=/work/romfs"
            DEPENDS pm_3ds "${PM_CIA_RSF}" "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds_cia.smdh" "${CMAKE_CURRENT_BINARY_DIR}/pm_3ds.bnr"
            VERBATIM COMMENT "Building pm_3ds.cia")
        add_custom_target(pm_3ds_cia ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/${PM_CIA_FILE}")
    else()
        message(STATUS "ctr-devkit: makerom or bannertool not found, no CIA")
    endif()
endif()
