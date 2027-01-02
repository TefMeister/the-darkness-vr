# darknessrecomp - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(darknessrecomp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Sources
set(DARKNESSRECOMP_SOURCES
    src/main.cpp
    src/vr_viewport_probe.cpp
    src/vr_bridge.cpp
    src/vr_quest_controls.cpp
    src/bridge/bridge.c
    src/vr_devmenu_unlock.cpp
    src/vr_xr_head.cpp
    src/vr_skin_probe.cpp
    src/vr_hand_ik.cpp
    src/vr_hand_pose.cpp
    src/vr_hand_poser_link.cpp
    src/vr_gun_poses.cpp
    src/vr_wide_view.cpp
    src/vr_plain_clear.cpp
    src/vr_no_velocity.cpp
    src/vr_mem_probe.cpp
    src/vr_menu_quit.cpp
    src/vr_begone.cpp
    src/vr_shot_aim.cpp
    src/vr_snake_view.cpp
    src/vr_snake_watch.cpp
    src/vr_gun_dock.cpp
    src/vr_gun_parts.cpp
    src/vr_part_move_logic.cpp
    src/vr_pose_keys_logic.cpp
    src/vr_gun_model.cpp
    src/vr_gun_model_logic.cpp
    src/vr_left_mag.cpp
    src/vr_left_rounds.cpp
    src/vr_layer.cpp
    src/vr_voice_fx.cpp
    src/vr_rest.cpp
    src/vr_cores.cpp
    src/vr_mono.cpp
    src/vr_gun_table.cpp
    src/vr_gun_lineup.cpp
    src/vr_gun_aim.cpp
    src/vr_body_turn.cpp
    src/vr_body_turn_logic.cpp
    src/vr_one_gun.cpp
    src/vr_zones_link.cpp
    src/vr_evp_link.cpp
    src/vr_holster_logic.cpp
    src/vr_carried_logic.cpp
    src/vr_slots_logic.cpp
    src/vr_holsters.cpp
    src/vr_pair.cpp
    src/vr_give_logic.cpp
    src/vr_give.cpp
    src/vr_reload_logic.cpp
    src/vr_hand_reload.cpp
    src/vr_hud_probe.cpp
    src/vr_hud_draws.cpp
    src/vr_hud_anchor.cpp
    src/vr_wheel_logic.cpp
    src/vr_wheel_draw.cpp
    src/vr_wheels.cpp
    src/vr_heads_logic.cpp
    src/vr_two_hand_logic.cpp
    src/vr_heads.cpp
    src/vr_body_touch_logic.cpp
    src/vr_body_touch.cpp
    src/vr_fingers_logic.cpp
    src/vr_fingers.cpp
    src/vr_spheres_logic.cpp
    src/vr_spheres.cpp
    src/vr_solids.cpp
    src/vr_body_logic.cpp
    src/vr_body.cpp
    src/vr_shot_clock_logic.cpp
    src/vr_shot_clock.cpp
    src/vr_muzzle_flash.cpp
    src/vr_lean_logic.cpp
    src/vr_lean.cpp
    src/vr_lean_body.cpp
    src/vr_pointers.cpp
    src/vr_gunplay.cpp
    src/vr_fire_rate.cpp
    src/vr_gun_sounds.cpp
    src/vr_journal.cpp
    src/vr_heads_react_logic.cpp
    src/vr_heads_react.cpp
)

if(WIN32)
    add_executable(darknessrecomp WIN32 ${DARKNESSRECOMP_SOURCES})
else()
    add_executable(darknessrecomp ${DARKNESSRECOMP_SOURCES})
endif()

rexglue_setup_target(darknessrecomp)
