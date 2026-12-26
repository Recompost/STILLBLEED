cmake_minimum_required(VERSION 3.20)
# the overlay menu (Dear ImGui) is C++: use the C compiler's clang-cl for it too
if(CMAKE_C_COMPILER MATCHES "clang-cl" AND NOT CMAKE_CXX_COMPILER)
  set(CMAKE_CXX_COMPILER "${CMAKE_C_COMPILER}")
endif()
project(illbleed_recomp LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---- the shared runtime (dc-runtime: translator, runtime, third_party, shared
#      tools and its CMake package).  Illbleed's own modules stay here in
#      runtime/src and runtime/tests.  How a game uses the package:
#      dc-runtime's docs/DEVELOPING.md "Building a game with dc-runtime". ----
set(DC_RUNTIME_DIR "${CMAKE_SOURCE_DIR}/dc-runtime" CACHE PATH "The dc-runtime checkout")
if(NOT EXISTS "${DC_RUNTIME_DIR}/cmake/dcrt.cmake")
  message(FATAL_ERROR "DC_RUNTIME_DIR=${DC_RUNTIME_DIR} has no runtime package (cmake/dcrt.cmake): "
                      "pass -DDC_RUNTIME_DIR=<a dc-runtime checkout>")
endif()
include("${DC_RUNTIME_DIR}/cmake/dcrt.cmake")

set(GEN_DIR "${CMAKE_SOURCE_DIR}/build-gen" CACHE PATH "Directory holding the generated C (funcs.h, funcs_*.c, dispatch.c)")
# the translator's and the sound driver's config (config/: seeds, hooks,
# arm7_driver.txt ...) and the extracted disc; both may point elsewhere
set(GAME_CONFIG_DIR "${CMAKE_SOURCE_DIR}/config" CACHE PATH "The game's config folder")
set(EXTRACTED_DIR "${CMAKE_SOURCE_DIR}/extracted" CACHE PATH "The game's extracted disc (files/1ST_READ.BIN ...)")

# ---- the runtime with Illbleed's modules (game_illbleed.c, cheats.c,
#      freecam.c, ...) and the installer ----
dcrt_runtime(CONFIG_DIR "${GAME_CONFIG_DIR}" EXTRACTED_DIR "${EXTRACTED_DIR}"
             SOURCE_DIRS "${CMAKE_SOURCE_DIR}/runtime/src"
             PACKAGE_JSON "${CMAKE_SOURCE_DIR}/config/package.json")   # the installer's names

# the ARM7 driver check (dc-runtime cmake/arm7_driver.cmake): Illbleed takes MANATEE.DRV
add_test(NAME arm7_driver_check_illbleed_manatee
         COMMAND "${CMAKE_COMMAND}" "-DGAME_CONFIG_DIR=${CMAKE_SOURCE_DIR}/config"
                 -DARM7_DRIVER=x/files/AMAZON/MANATEE.DRV -P "${RT}/cmake/arm7_driver.cmake")

# ---- game executable (illbleed.exe, the name every tool and test uses) ----
dcrt_add_game_executable(illbleed GEN_DIR "${GEN_DIR}")
if(NOT SH4RT_TESTS_ONLY AND DCRT_PYTHON)
  # golden guest-state hashes along boot_to_gameplay (tools/golden.py; SKIPs
  # without extracted/files/1ST_READ.BIN)
  add_test(NAME golden_boot_to_gameplay
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/golden.py" --exe $<TARGET_FILE:illbleed>)
  set_tests_properties(golden_boot_to_gameplay PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
  # the same hashes in other time zones (east, west and a half-hour zone):
  # the guest must never see the host's zone (1.0.0's setup boot check
  # failed for players outside the zone its reference was recorded in)
  foreach(tz "JST-9" "PST8PDT" "NST3:30NDT")
    string(REGEX REPLACE "[^A-Za-z0-9]" "_" tzname "${tz}")
    add_test(NAME golden_tz_${tzname}
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/golden.py" --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(golden_tz_${tzname} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600 ENVIRONMENT "TZ=${tz}")
  endforeach()
  # every config/extra_functions.txt entry is in GEN_DIR's functions.txt,
  # so none of the run-time-found routines falls back to the interpreter
  add_test(NAME extra_functions_translated
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/check_extra_functions.py" "${GEN_DIR}")
  set_tests_properties(extra_functions_translated PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
  # save-state round trip: save at the title and in the park, load, same
  # hashes at vblank 1100 (tools/savestate_roundtrip.py; SKIPs likewise)
  add_test(NAME savestate_roundtrip
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/savestate_roundtrip.py"
                   --exe $<TARGET_FILE:illbleed> --at 150,960 --hash 1100)
  set_tests_properties(savestate_roundtrip PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
  # the quick menu's Quick save / Quick load are F5 / F9: same safe point, same
  # hashes after loading either save (tools/quickmenu_equiv.py; SKIPs likewise)
  add_test(NAME quickmenu_equiv
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/quickmenu_equiv.py"
                   --exe $<TARGET_FILE:illbleed>)
  set_tests_properties(quickmenu_equiv PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  # the quick menu driven by keys: a row's question opened with A / Enter / Space
  # stays up, Shift+F1 over it, a slider clicked from a value off its steps, a
  # quick save that fails (tools/quickmenu_keys_check.py; SKIPs likewise)
  add_test(NAME quickmenu_keys
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/quickmenu_keys_check.py"
                   --exe $<TARGET_FILE:illbleed>)
  set_tests_properties(quickmenu_keys PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
  # the quick menu's list goes round on a fresh press: Up on Resume is Quit
  # game, Down on Quit game is Resume; held, key repeat stops at the end
  # (Resume / Quit game) and never goes round; Up from Quit is Title screen
  # (greyed at boot); the Camera column goes round the same way.  qm_wrap with
  # the keyboard, qm_wrap_pad with the pad's D-pad and left stick
  # (tools/route_check.py; SKIPs likewise)
  add_test(NAME qm_wrap
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/route_check.py" --exe $<TARGET_FILE:illbleed>
                   --script "${CMAKE_SOURCE_DIR}/tools/input_scripts/qm_boot.txt" --timeout 300
                   --env "ILLBLEED_OVERLAY_CLICKS=600:quick;610:key=Up;612:key=Down;614:qmfocus=Quick load;615:keyhold=Up,60;617:qmfocus=Controls;618:keyhold=Down,60;620:key=Up;622:qmfocus=Camera / movement;623:qmright;624:key=Up;625:key=Down;626:key=Down;627:keyhold=Up,60;630:close"
                   --expect "v610 quick menu row \"Quit game\", column row 0$" --expect "v612 quick menu row \"Resume\""
                   --expect "v615 quick menu row \"Resume\"" --expect "v618 quick menu row \"Quit game\""
                   --expect "v620 quick menu row \"Title screen\"" --expect "v623 quick menu column 2$"
                   --expect "v624 quick menu row \"Camera / movement\", column row 6$"
                   --expect "v625 quick menu row \"Camera / movement\", column row 0$"
                   --expect "v627 quick menu row \"Camera / movement\", column row 0$" --expect "v627 quick menu column 2$"
                   --expect "v630 close -> menu closed")
  set_tests_properties(qm_wrap PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400)
  add_test(NAME qm_wrap_pad
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/route_check.py" --exe $<TARGET_FILE:illbleed>
                   --script "${CMAKE_SOURCE_DIR}/tools/input_scripts/qm_boot.txt" --timeout 300
                   --env "ILLBLEED_OVERLAY_CLICKS=600:quick;610:key=PadUp;612:key=PadDown;614:qmfocus=Quick load;615:keyhold=PadUp,60;617:qmfocus=Controls;618:keyhold=PadDown,60;620:key=StickUp;622:key=StickDown;623:key=StickDown;625:qmfocus=Quick load;626:keyhold=StickUp,60;627:qmfocus=Camera / movement;628:qmright;629:key=PadUp;630:close"
                   --expect "v610 quick menu row \"Quit game\", column row 0$" --expect "v612 quick menu row \"Resume\""
                   --expect "v615 quick menu row \"Resume\"" --expect "v618 quick menu row \"Quit game\""
                   --expect "v620 quick menu row \"Title screen\"" --expect "v622 quick menu row \"Quit game\""
                   --expect "v623 quick menu row \"Resume\"" --expect "v626 quick menu row \"Resume\""
                   --expect "v629 quick menu row \"Camera / movement\", column row 6$"
                   --expect "v630 close -> menu closed")
  set_tests_properties(qm_wrap_pad PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 400)
  if(WIN32)
    # the quick menu's "Update to v<latest>" row against a local fake release:
    # there only once a check the player asked for found a newer version, the
    # list still goes round, one confirm, then the download and the install;
    # never without a check, never in a launcher's install (SKIPs without
    # -DDCRT_UPDATER_TEST=ON, which a release never has)
    add_test(NAME qm_update_row
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/updater/test_qm_update.py" --exe $<TARGET_FILE:illbleed>
                     --bin "${EXTRACTED_DIR}/files/1ST_READ.BIN" --work "${CMAKE_BINARY_DIR}/qm_update_row"
                     --product STILLBLEED --stub STILLBLEED.exe --setup stillbleed-setup.exe)
    set_tests_properties(qm_update_row PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  endif()
  if(WIN32)
    # ILLBLEED_WINDOW=0 opens no window and changes no display mode even with
    # exclusive fullscreen requested (tools/headless_check.py; SKIPs likewise)
    add_test(NAME headless_no_window
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/headless_check.py"
                     $<TARGET_FILE:illbleed> "${EXTRACTED_DIR}/files/1ST_READ.BIN")
    set_tests_properties(headless_no_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # settings saved on every way out: the first-launch answer, Quit, exit()
    # with Settings open, Ctrl+Break, a killed process (the autosave), an
    # unwritable path (tools/settings_exit_check.py; SKIPs likewise)
    add_test(NAME settings_exit
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/settings_exit_check.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(settings_exit PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
    # a crash leaves its address, stack and a minidump in the log
    # (tools/crash_report_check.py, ILLBLEED_TEST_CRASH_AT; SKIPs likewise)
    add_test(NAME crash_report
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/crash_report_check.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(crash_report PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # a touch screen's tap works as a click in the menus (the first-launch
    # question, a Settings row, Close; tools/touch_tap_check.py; SKIPs likewise)
    add_test(NAME touch_tap
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/touch_tap_check.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(touch_tap PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # two memory cards: the game's save screen offers card B1 and saving to
    # it writes vmu_b1.bin (tools/vmucards_check.py; SKIPs likewise)
    add_test(NAME vmucards_save_b1
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/vmucards_check.py"
                     $<TARGET_FILE:illbleed> "${EXTRACTED_DIR}/files/1ST_READ.BIN")
    set_tests_properties(vmucards_save_b1 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 960)
    # a quick load on the save screen's page with the slots loses no slot
    # (tools/card_quickload_check.py; SKIPs likewise)
    add_test(NAME card_quickload
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/card_quickload_check.py"
                     $<TARGET_FILE:illbleed> "${EXTRACTED_DIR}/files/1ST_READ.BIN")
    set_tests_properties(card_quickload PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 960)
    # the pipeline cache across versions: an older version's file (the old
    # format, other shaders) keeps its key list and the warm-up builds them;
    # another key layout is ignored; setup's --build-pipelines lists them all
    # (tools/pipecache_check.py; --old-exe adds 1.1.1's own file; SKIPs
    # without the game files or a Vulkan device)
    add_test(NAME pipecache_versions
             COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/pipecache_check.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(pipecache_versions PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  endif()
endif()

# ---- the runtime's own tests (dc-runtime cmake/dcrt_tests.cmake), here with
#      Illbleed registered ----
dcrt_runtime_tests()

# ---- Illbleed's own modules' tests, and this repository's tools' checks
#      (not with SH4RT_PREBUILT: no runtime sources) ----
if(NOT SH4RT_PREBUILT)
foreach(_t cheats mapzoom menujump minigame)
  add_executable(test_${_t} runtime/tests/test_${_t}.c ${RT}/runtime/tests/stub_funcs.c)
  target_include_directories(test_${_t} PRIVATE ${SH4RT_SRC_DIRS})
  target_link_libraries(test_${_t} PRIVATE sh4rt)
  add_test(NAME test_${_t} COMMAND test_${_t})
endforeach()

# the registration and the rules (games.c, ill_pad.c): the boot file, every
# flag and hook, an unknown disc's menus, the fight test, the title state
add_executable(test_illbleed runtime/tests/test_illbleed.c ${RT}/runtime/tests/stub_funcs.c)
target_include_directories(test_illbleed PRIVATE ${SH4RT_SRC_DIRS} ${RT}/runtime/tests "${CMAKE_BINARY_DIR}/product")
target_link_libraries(test_illbleed PRIVATE sh4rt)
add_test(NAME test_illbleed COMMAND test_illbleed)

# Illbleed's own menu sounds (ui_sound_game.c): the SAMPLE.MLT parser, and the
# player's file when there is one
add_executable(test_ui_sound_game runtime/tests/test_ui_sound_game.c ${RT}/runtime/tests/stub_funcs.c)
target_include_directories(test_ui_sound_game PRIVATE ${SH4RT_SRC_DIRS})
target_link_libraries(test_ui_sound_game PRIVATE sh4rt)
add_test(NAME test_ui_sound_game COMMAND test_ui_sound_game "${EXTRACTED_DIR}/files/AMAZON/SAMPLE.MLT")

# ---- translated gdFs against the GD-ROM HLE (links the game's generated
#      objects; args: <1ST_READ.BIN> [disc.gdi] [extracted/files]; SKIPs (77)
#      without a disc image) ----
if(NOT SH4RT_TESTS_ONLY)
  add_executable(test_gdfs runtime/tests/test_gdfs.c $<TARGET_OBJECTS:illbleed_gen>)
  target_include_directories(test_gdfs PRIVATE "${GEN_DIR}")
  target_link_libraries(test_gdfs PRIVATE sh4rt)
  add_test(NAME test_gdfs COMMAND test_gdfs "${EXTRACTED_DIR}/files/1ST_READ.BIN" "" "${EXTRACTED_DIR}/files")
  set_tests_properties(test_gdfs PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
endif()

if(DCRT_PYTHON)
  # reproducible builds: no two runtime/src files define a static function
  # with one name, the runtime's and this repository's together
  # (tools/check_static_names.py)
  add_test(NAME static_names_unique
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/check_static_names.py"
                   "${RT}/runtime/src" "${CMAKE_SOURCE_DIR}/runtime/src")
  set_tests_properties(static_names_unique PROPERTIES TIMEOUT 60)
  # the assists' lists (Settings' own list and the gameplay notice, both the
  # runtime's overlay.cpp) name the same assists in the same order
  add_test(NAME assists_lists_agree COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/assists_lists_check.py"
                                            "${RT}/runtime/src/overlay.cpp")
  set_tests_properties(assists_lists_agree PROPERTIES TIMEOUT 60)
endif()

# the release gate's and make_release's own checks (review 4 A-7, A-8, A-9):
# the disc choice, link removal, promote's order, the release folder check,
# the commit in the build info; no build, everything under the build dir
if(WIN32 AND DCRT_PYTHON)
  add_test(NAME test_gate
           COMMAND "${DCRT_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/gate/test_gate.py"
                   --work "${CMAKE_BINARY_DIR}/test_gate" --cmake "${CMAKE_COMMAND}"
                   --version-cmake "${RT}/cmake/version.cmake")
  set_tests_properties(test_gate PROPERTIES TIMEOUT 120)
endif()
endif()   # NOT SH4RT_PREBUILT

# the tests that start the game run headless (dc-runtime dcrt_headless_tests)
dcrt_headless_tests(golden_boot_to_gameplay savestate_roundtrip quickmenu_equiv quickmenu_keys qm_wrap qm_wrap_pad
                    headless_no_window
                    vmucards_save_b1 pipecache_versions test_gdfs)
