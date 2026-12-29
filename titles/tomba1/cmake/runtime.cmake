# Tomba! 1's runtime library, linked into the Tomba product (tomba::Catalog), its tests and its
# identity check.

get_filename_component(TOMBA1_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(TOMBA1_EXECUTABLE
    "${CMAKE_SOURCE_DIR}/scratch/bin/tomba1/SCUS_942.36"
    CACHE FILEPATH "Identity-checked Tomba! 1 USA executable")

if(NOT TARGET psxport)
  message(FATAL_ERROR "Tomba! 1 scaffold requires the shared psxport library target")
endif()
if(NOT TARGET oracle_trace)
  add_subdirectory(
    "${PSXPORT_DIR}/tools/oracle"
    "${CMAKE_BINARY_DIR}/tomba1_oracle_build"
    EXCLUDE_FROM_ALL)
endif()

add_library(
  tomba1_runtime STATIC
  "${TOMBA1_ROOT}/game/assets/gam_file.cpp"
  "${TOMBA1_ROOT}/game/assets/title_art.cpp"
  "${TOMBA1_ROOT}/game/core/boot/cd_native_startup.cpp"
  "${TOMBA1_ROOT}/game/core/state/context.cpp"
  "${TOMBA1_ROOT}/game/core/state/title_state.cpp"
  "${TOMBA1_ROOT}/game/core/debug/dev_life_loss.cpp"
  "${TOMBA1_ROOT}/game/core/debug/dev_camera_limit.cpp"
  "${TOMBA1_ROOT}/game/core/debug/dev_warp.cpp"
  "${TOMBA1_ROOT}/game/core/debug/debug_menu.cpp"
  "${TOMBA1_ROOT}/game/core/frame/screen_skip.cpp"
  "${TOMBA1_ROOT}/game/core/input/controls.cpp"
  "${TOMBA1_ROOT}/game/core/input/pad_mode.cpp"
  "${TOMBA1_ROOT}/game/core/menu/game_options.cpp"
  "${TOMBA1_ROOT}/game/core/menu/options_menu.cpp"
  "${TOMBA1_ROOT}/game/core/save/area_autosave.cpp"
  "${TOMBA1_ROOT}/game/core/save/save_file.cpp"
  "${TOMBA1_ROOT}/game/core/save/save_pages.cpp"
  "${TOMBA1_ROOT}/game/core/save/title_continue.cpp"
  "${TOMBA1_ROOT}/game/core/frame/frame_driver.cpp"
  "${TOMBA1_ROOT}/game/core/task/disc_loader.cpp"
  "${TOMBA1_ROOT}/game/core/task/guest_task_slots.cpp"
  "${TOMBA1_ROOT}/game/core/boot/native_boot.cpp"
  "${TOMBA1_ROOT}/game/core/frame/stream_field_turn.cpp"
  "${TOMBA1_ROOT}/game/core/boot/sync_native.cpp"
  "${TOMBA1_ROOT}/game/core/entry/overlay_natives.cpp"
  "${TOMBA1_ROOT}/game/core/entry/runtime.cpp"
  "${TOMBA1_ROOT}/game/core/entry/identity.cpp"
  "${TOMBA1_ROOT}/game/render/backdrop_ring.cpp"
  "${TOMBA1_ROOT}/game/render/card_pages.cpp"
  "${TOMBA1_ROOT}/game/render/event_title.cpp"
  "${TOMBA1_ROOT}/game/render/hud_anchor.cpp"
  "${TOMBA1_ROOT}/game/render/loading_card.cpp"
  "${TOMBA1_ROOT}/game/render/area_model_blocks.cpp"
  "${TOMBA1_ROOT}/game/render/area_model_ends.cpp"
  "${TOMBA1_ROOT}/game/render/area_model_polygons.cpp"
  "${TOMBA1_ROOT}/game/render/front_wall.cpp"
  "${TOMBA1_ROOT}/game/render/room_view.cpp"
  "${TOMBA1_ROOT}/game/render/object_cull.cpp"
  "${TOMBA1_ROOT}/game/render/mesh_chunk.cpp"
  "${TOMBA1_ROOT}/game/render/mesh_draw.cpp"
  "${TOMBA1_ROOT}/game/render/overhead_room.cpp"
  "${TOMBA1_ROOT}/game/render/overlay_sprite_groups.cpp"
  "${TOMBA1_ROOT}/game/render/packet_pool.cpp"
  "${TOMBA1_ROOT}/game/render/painted_room.cpp"
  "${TOMBA1_ROOT}/game/render/sprite_frame.cpp"
  "${TOMBA1_ROOT}/game/render/sprite_parts.cpp")
psxport_add_menu_skin(tomba1_runtime NAME tomba1 DIR "${TOMBA1_ROOT}/assets/menu")
set_target_properties(tomba1_runtime PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON)
# The catalog includes only tomba1/game/core/entry/ (tomba1::Runtime, the identity) through titles/;
# every other concept directory is private to the library and to Tomba! 1's own tests.
set(TOMBA1_PRIVATE_INCLUDE_DIRS
    "${TOMBA1_ROOT}/game/core/state"
    "${TOMBA1_ROOT}/game/core/debug"
    "${TOMBA1_ROOT}/game/core/frame"
    "${TOMBA1_ROOT}/game/core/input"
    "${TOMBA1_ROOT}/game/core/menu"
    "${TOMBA1_ROOT}/game/core/save"
    "${TOMBA1_ROOT}/game/core/boot"
    "${TOMBA1_ROOT}/game/core/task"
    "${TOMBA1_ROOT}/game/render")
target_include_directories(tomba1_runtime PUBLIC "${TOMBA1_ROOT}/.."
                                          PRIVATE ${TOMBA1_PRIVATE_INCLUDE_DIRS})
target_link_libraries(tomba1_runtime PUBLIC psxport)

# The catalog identity: the executable facts live in executable.json and reach the code only here.
file(READ "${TOMBA1_ROOT}/executable.json" TOMBA1_MANIFEST)
string(JSON TOMBA1_TITLE GET "${TOMBA1_MANIFEST}" title)
string(JSON TOMBA1_EXECUTABLE_NAME GET "${TOMBA1_MANIFEST}" disc_executable)
string(JSON TOMBA1_FILE_SIZE GET "${TOMBA1_MANIFEST}" file_size)
string(JSON TOMBA1_SHA256 GET "${TOMBA1_MANIFEST}" sha256)
set(TOMBA1_IDENTITY_DEFINITIONS
  "TOMBA1_TITLE=\"${TOMBA1_TITLE}\""
  "TOMBA1_EXECUTABLE_NAME=\"${TOMBA1_EXECUTABLE_NAME}\""
  "TOMBA1_FILE_SIZE=${TOMBA1_FILE_SIZE}u"
  "TOMBA1_SHA256=\"${TOMBA1_SHA256}\"")
foreach(fact IN ITEMS entry global_pointer text_address text_size stack_address stack_size)
  string(JSON value GET "${TOMBA1_MANIFEST}" ps_exe "${fact}")
  string(TOUPPER "${fact}" fact_upper)
  list(APPEND TOMBA1_IDENTITY_DEFINITIONS "TOMBA1_${fact_upper}=${value}u")
endforeach()
set_source_files_properties(
  "${TOMBA1_ROOT}/game/core/entry/identity.cpp"
  PROPERTIES COMPILE_DEFINITIONS "${TOMBA1_IDENTITY_DEFINITIONS}")
