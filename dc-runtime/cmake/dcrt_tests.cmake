# dc-runtime's own tests (runtime/tests, tools/setup, tests/, the probe-disc
# oracle): none needs translated code or a disc.  In this repository's own build
# (no game: DCRT_TESTS_NO_GAME) the sections about a game's own texts, presets
# and keys are left out, each with a line saying so (runtime/tests/test_game.h);
# a game's build without them fails instead.  Some take a player's file when
# there is one (extracted/files under DCRT_EXTRACTED_DIR) and SKIP (77) without.
# Included by cmake/dcrt.cmake; a game calls dcrt_runtime_tests() after its
# executable (dcrt_add_game_executable), so updater_no_test_hook checks that
# exe too.  Tests that need a game's own modules or files stay in the game's
# repository (another game: test_d2wide, test_d2_text, test_ui_sound_d2, ...), and so do
# the checks run by the game repository's tools (static_names_unique,
# game_split, ...).  With SH4RT_PREBUILT there are no runtime sources: no tests.
macro(dcrt_runtime_tests)
if(NOT SH4RT_PREBUILT)
# ---- tests (no generated code required: stub_funcs.c supplies an empty table) ----
if(DCRT_NO_GAME)
  target_compile_definitions(sh4rt INTERFACE DCRT_TESTS_NO_GAME)
endif()
# the game registry with a made-up game (it supplies its own sh4rt_registry)
add_executable(test_registry ${RT}/runtime/tests/test_registry.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_registry PRIVATE sh4rt)
add_test(NAME test_registry COMMAND test_registry)

add_executable(test_helpers ${RT}/runtime/tests/test_helpers.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_helpers PRIVATE sh4rt)
add_test(NAME test_helpers COMMAND test_helpers)

# ---- GD-ROM image + BIOS syscall HLE test (args: [disc.gdi] [extracted/files]; SKIPs without an image) ----
add_executable(test_gdrom ${RT}/runtime/tests/test_gdrom.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_gdrom PRIVATE sh4rt)
add_test(NAME test_gdrom COMMAND test_gdrom "" "${DCRT_EXTRACTED_DIR}/files")
set_tests_properties(test_gdrom PROPERTIES SKIP_RETURN_CODE 77)

# ---- VMU save icon of a game other than Illbleed (saveicon.c; synthetic data) ----
add_executable(test_saveicon ${RT}/runtime/tests/test_saveicon.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_saveicon PRIVATE sh4rt)
add_test(NAME test_saveicon COMMAND test_saveicon)
# ---- files of the player's disc for host features: the icon as a file, menu sounds (synthetic data) ----
add_executable(test_discfile ${RT}/runtime/tests/test_discfile.c ${RT}/runtime/tests/stub_funcs.c)
target_include_directories(test_discfile PRIVATE ${SH4RT_SRC_DIRS})
target_link_libraries(test_discfile PRIVATE sh4rt)
add_test(NAME test_discfile COMMAND test_discfile)

# ---- "Smooth out the original's slowdowns" (framepace.c): the lightened cost and the interval rule ----
add_executable(test_framepace ${RT}/runtime/tests/test_framepace.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_framepace PRIVATE sh4rt)
add_test(NAME test_framepace COMMAND test_framepace)
add_executable(test_shown ${RT}/runtime/tests/test_shown.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_shown PRIVATE sh4rt)
add_test(NAME test_shown COMMAND test_shown)
add_executable(test_bghold ${RT}/runtime/tests/test_bghold.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_bghold PRIVATE sh4rt)
add_test(NAME test_bghold COMMAND test_bghold)

# ---- Maple bus test (controller, VMU, Jump Pack frames; scratch VMU image in the build dir) ----
add_executable(test_maple ${RT}/runtime/tests/test_maple.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_maple PRIVATE sh4rt)
add_test(NAME test_maple COMMAND test_maple)
# the memory-card filesystem and Settings > Saves' card management (synthetic
# cards, plus a read-only look at testdata/vmu_after_clear.bin; scratch in the build dir)
add_executable(test_vmufs ${RT}/runtime/tests/test_vmufs.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_vmufs PRIVATE sh4rt)
add_test(NAME test_vmufs COMMAND test_vmufs "${CMAKE_SOURCE_DIR}/testdata/vmu_after_clear.bin")
set_tests_properties(test_vmufs PROPERTIES TIMEOUT 120)
# the pad's reader and motor threads over fake XInput functions (no real pad)
add_executable(test_padthreads ${RT}/runtime/tests/test_padthreads.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_padthreads PRIVATE sh4rt)
add_test(NAME test_padthreads COMMAND test_padthreads)
set_tests_properties(test_padthreads PROPERTIES TIMEOUT 60)

add_executable(test_stallwatch ${RT}/runtime/tests/test_stallwatch.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_stallwatch PRIVATE sh4rt)
add_test(NAME test_stallwatch COMMAND test_stallwatch)
set_tests_properties(test_stallwatch PROPERTIES TIMEOUT 60)
# input scripts (DCRT_INPUT_SCRIPT / DCRT_INPUT_RECORD): parser, scheduler, recorder
add_executable(test_input_script ${RT}/runtime/tests/test_input_script.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_input_script PRIVATE sh4rt)
add_test(NAME test_input_script COMMAND test_input_script)
# the switches' names (dcrt_env.h: DCRT_X, else the two old prefixes),
# and the control: the same test built without the old names must fail
add_executable(test_env ${RT}/runtime/tests/test_env.c)
target_include_directories(test_env PRIVATE ${RT}/runtime/include)
target_compile_definitions(test_env PRIVATE _CRT_SECURE_NO_WARNINGS)
add_test(NAME test_env COMMAND test_env)
add_executable(test_env_noalias ${RT}/runtime/tests/test_env.c)
target_include_directories(test_env_noalias PRIVATE ${RT}/runtime/include)
target_compile_definitions(test_env_noalias PRIVATE _CRT_SECURE_NO_WARNINGS DCRT_ENV_PREFIXES=1)
add_test(NAME test_env_control COMMAND test_env_noalias)
set_tests_properties(test_env_control PROPERTIES PASS_REGULAR_EXPRESSION "FAIL [^\n]*old")
# the build settings' names (cmake/dcrt_names.cmake), the same rule
add_test(NAME cmake_names COMMAND "${CMAKE_COMMAND}" "-DRT=${RT}" -P "${RT}/tests/cmake/test_names.cmake")
# every registered game names all its files; the runtime's code names no game
add_executable(test_names ${RT}/runtime/tests/test_names.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_names PRIVATE sh4rt)
add_test(NAME test_names COMMAND test_names)
if(DCRT_PYTHON)
  add_test(NAME names_neutral COMMAND "${DCRT_PYTHON}" -I "${RT}/tools/check_names.py")
endif()

# the updater: versions, SHA256SUMS.txt, release JSON, zip names, URLs (no network)
# its own updater.c with the test hook (the linker then never takes the runtime's copy)
add_executable(test_updater ${RT}/runtime/tests/test_updater.c ${RT}/runtime/tests/stub_funcs.c ${RT}/runtime/src/updater.c)
target_compile_definitions(test_updater PRIVATE DCRT_UPDATER_TEST)
target_include_directories(test_updater PRIVATE ${SH4RT_SRC_DIRS} ${RT}/third_party/libchdr/deps/miniz-3.1.2)
target_link_libraries(test_updater PRIVATE sh4rt)
add_test(NAME test_updater COMMAND test_updater "${RT}/tests/updater")
# its download, verification and unpacking against a local HTTP server (127.0.0.1 only)
if(WIN32)
  add_test(NAME test_update_flow
           COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/updater/test_update_flow.py"
                   --tool $<TARGET_FILE:test_updater> --work "${CMAKE_BINARY_DIR}/test_update_flow")
  set_tests_properties(test_update_flow PROPERTIES TIMEOUT 300)
endif()
# the game (and so a release) is built without the updater's test hook
if(NOT DCRT_UPDATER_TEST)
  set(_hook_files "$<TARGET_FILE:sh4rt>")
  if(DCRT_GAME_TARGET)
    if(TARGET ${DCRT_GAME_TARGET})
      set(_hook_files "$<TARGET_FILE:${DCRT_GAME_TARGET}>;${_hook_files}")
    endif()
  endif()
  add_test(NAME updater_no_test_hook
           COMMAND ${CMAKE_COMMAND} "-DFILES=${_hook_files}"
                   -P "${RT}/tests/updater/no_test_hook.cmake")
endif()
# settings presets (Original / Enhanced / Custom), ini migration, first launch
add_executable(test_settings ${RT}/runtime/tests/test_settings.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_settings PRIVATE sh4rt)
add_test(NAME test_settings COMMAND test_settings)
# the stack-drift check at the safe points (stackdrift.c, coverage.h)
add_executable(test_stackdrift ${RT}/runtime/tests/test_stackdrift.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_stackdrift PRIVATE sh4rt)
add_test(NAME test_stackdrift COMMAND test_stackdrift)
if(WIN32)
  # Settings help text: every row of another game's Settings screen has its description
  # (overlay.cpp overlay_settings_rows), Illbleed-only rows are not on another game's
  add_executable(test_settings_help ${RT}/runtime/tests/test_settings_help.c ${RT}/runtime/tests/stub_funcs.c)
  target_link_libraries(test_settings_help PRIVATE sh4rt)
  add_test(NAME test_settings_help COMMAND test_settings_help)
  set_tests_properties(test_settings_help PROPERTIES TIMEOUT 60 ENVIRONMENT "DCRT_INI=none")
endif()

# the pad's Back shortcuts: Settings on a clean release, a chord closes it again, L withheld
add_executable(test_padcombo ${RT}/runtime/tests/test_padcombo.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_padcombo PRIVATE sh4rt)
add_test(NAME test_padcombo COMMAND test_padcombo)

# files with the runtime's first names, for a game with names of its own
if(WIN32)
  add_executable(test_oldnames ${RT}/runtime/tests/test_oldnames.c ${RT}/runtime/tests/stub_funcs.c)
  target_link_libraries(test_oldnames PRIVATE sh4rt)
  add_test(NAME test_oldnames COMMAND test_oldnames)
endif()

# renderer / presenter choice and the Vulkan crash guard (rendersel.c)
add_executable(test_rendersel ${RT}/runtime/tests/test_rendersel.c ${RT}/runtime/src/rendersel.c)
target_include_directories(test_rendersel PRIVATE ${SH4RT_INCLUDE_DIRS})
add_test(NAME test_rendersel COMMAND test_rendersel)
# one copy of a game per settings file (oneinstance.c)
add_executable(test_oneinstance ${RT}/runtime/tests/test_oneinstance.c ${RT}/runtime/src/oneinstance.c)
target_include_directories(test_oneinstance PRIVATE ${SH4RT_INCLUDE_DIRS})
if(WIN32)
  target_link_libraries(test_oneinstance PRIVATE user32)
endif()
add_test(NAME test_oneinstance COMMAND test_oneinstance)
if(WIN32)
  # the Direct3D 11 presenter offscreen (hidden window, hardware and WARP)
  add_executable(test_d3d11 ${RT}/runtime/tests/test_d3d11.c ${RT}/runtime/tests/stub_funcs.c)
  target_link_libraries(test_d3d11 PRIVATE sh4rt)
  add_test(NAME test_d3d11 COMMAND test_d3d11)
  set_tests_properties(test_d3d11 PROPERTIES TIMEOUT 120)
endif()
if(MSVC)
  # runtime/src/d3d11_abi.h against the Windows SDK's d3d11.h / dxgi1_6.h (the
  # runtime does not use llvm-mingw's Wine-derived ones); compile-time checks, MSVC/clang-cl only
  add_executable(test_d3d11_abi ${RT}/runtime/tests/test_d3d11_abi.c)
  target_include_directories(test_d3d11_abi PRIVATE ${SH4RT_SRC_DIRS})
  add_test(NAME test_d3d11_abi COMMAND test_d3d11_abi)
endif()

add_executable(test_kbm ${RT}/runtime/tests/test_kbm.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_kbm PRIVATE sh4rt)
add_test(NAME test_kbm COMMAND test_kbm)

add_executable(test_titlereset ${RT}/runtime/tests/test_titlereset.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_titlereset PRIVATE sh4rt)
add_test(NAME test_titlereset COMMAND test_titlereset)
# bug reports: path redaction, system.txt formatters, the PNG encoder
add_executable(test_bugreport ${RT}/runtime/tests/test_bugreport.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_bugreport PRIVATE sh4rt)
add_test(NAME test_bugreport COMMAND test_bugreport)
# the bug report's replay tape (replay.h): order, several polls a vblank, text round trip, limits
add_executable(test_replay ${RT}/runtime/tests/test_replay.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_replay PRIVATE sh4rt)
add_test(NAME test_replay COMMAND test_replay)
# save states: the quick-save backup rotation and its failure paths
add_executable(test_savestate ${RT}/runtime/tests/test_savestate.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_savestate PRIVATE sh4rt)
add_test(NAME test_savestate COMMAND test_savestate)
# disc images: malformed .gdi, .cue and .chd files are refused cleanly (synthetic files in the build dir)
add_executable(test_discimg ${RT}/runtime/tests/test_discimg.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_discimg PRIVATE sh4rt)
add_test(NAME test_discimg COMMAND test_discimg)
# the installed game data reads byte for byte what the disc image reads: a
# synthetic image always, the player's disc (every sector, .gdi and a .cue
# beside it) when extracted/disc_image.txt names one (else SKIP); writes
# about 1.2 GB into the build dir for a moment
add_executable(test_discdata ${RT}/runtime/tests/test_discdata.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_discdata PRIVATE sh4rt)
add_test(NAME test_discdata COMMAND test_discdata "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(test_discdata PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
# the session log keeps writing its file while the original output never reads
add_executable(test_logfile ${RT}/runtime/tests/test_logfile.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_logfile PRIVATE sh4rt)
add_test(NAME test_logfile COMMAND test_logfile)
set_tests_properties(test_logfile PROPERTIES TIMEOUT 120)
# the watchdog's signs of a game that stopped (SR.BL held, calls to no code, no renders)
add_executable(test_watchdog ${RT}/runtime/tests/test_watchdog.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_watchdog PRIVATE sh4rt)
add_test(NAME test_watchdog COMMAND test_watchdog)
# the installer's build-cache clear: path refusals (roots, profile, LOCALAPPDATA),
# the launcher's folder kept, junctions removed as links (scratch folders in the build dir)
if(WIN32)
  add_executable(test_setup_cache ${RT}/tools/setup/test_cacheclean.c ${RT}/tools/setup/cacheclean.c ${RT}/tools/setup/util.c)
  target_include_directories(test_setup_cache PRIVATE ${RT}/runtime/include ${RT}/tools/setup)
  target_compile_definitions(test_setup_cache PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(test_setup_cache PRIVATE bcrypt)
  add_test(NAME test_setup_cache COMMAND test_setup_cache "${CMAKE_BINARY_DIR}/test_setup_cache")
  # the installer's VMU-icon-to-ICO converter and icon locator, on a made-up
  # icon and a synthetic boot file (no game data); a game adds its own boot
  # file's case (another game: test_setup_vmuicon_d2_boot)
  add_executable(test_setup_vmuicon ${RT}/tools/setup/test_vmuicon.c ${RT}/tools/setup/vmuicon.c ${RT}/tools/setup/miniz_setup.c)
  target_include_directories(test_setup_vmuicon PRIVATE ${RT}/runtime/include ${RT}/tools/setup ${LIBCHDR_INCLUDES})
  target_compile_definitions(test_setup_vmuicon PRIVATE _CRT_SECURE_NO_WARNINGS)
  add_test(NAME test_setup_vmuicon COMMAND test_setup_vmuicon)
  # the setup window's install folder checks, in-place detection, the
  # Installed apps entry's values and the uninstall's keep-saves selection
  # (scratch folders in the build dir; no registry, no shortcuts)
  add_executable(test_setup_install ${RT}/tools/setup/test_install.c ${RT}/tools/setup/install.c ${RT}/tools/setup/util.c)
  target_include_directories(test_setup_install PRIVATE ${RT}/runtime/include ${RT}/tools/setup)
  target_compile_definitions(test_setup_install PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(test_setup_install PRIVATE bcrypt shell32 ole32 advapi32)
  add_test(NAME test_setup_install COMMAND test_setup_install "${CMAKE_BINARY_DIR}/test_setup_install")
endif()
# the installer's disc and game-data paths (review 4 A-2, A-3, A-7) on a
# synthetic disc, with a stand-in for the built game (no game data, no compiler,
# no network; everything under the build dir)
if(WIN32 AND TARGET dcrt-setup AND DCRT_PYTHON)
  add_executable(test_setup_fakegame ${RT}/tools/setup/test_fakegame.c)
  target_include_directories(test_setup_fakegame PRIVATE ${RT}/runtime/include)
  target_compile_definitions(test_setup_fakegame PRIVATE _CRT_SECURE_NO_WARNINGS)
  add_test(NAME test_setup_flow
           COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/setup/test_setup_flow.py"
                   --setup $<TARGET_FILE:dcrt-setup> --fakegame $<TARGET_FILE:test_setup_fakegame>
                   --work "${CMAKE_BINARY_DIR}/test_setup_flow")
  set_tests_properties(test_setup_flow PROPERTIES TIMEOUT 600)
  # a game on several discs (another game): the set found beside disc 1, every disc
  # checked and installed, a wrong or missing disc refused (fake two-disc set)
  add_test(NAME test_setup_set
           COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/setup/test_setup_set.py"
                   --setup $<TARGET_FILE:dcrt-setup-hooks> --work "${CMAKE_BINARY_DIR}/test_setup_set")
  set_tests_properties(test_setup_set PROPERTIES TIMEOUT 600)
  # the shipped setups are built without the test hooks (the -hooks copies,
  # the positive control, have them)
  set(_setups "$<TARGET_FILE:dcrt-setup>")
  set(_hooked "$<TARGET_FILE:dcrt-setup-hooks>")
  if(TARGET game-setup)
    list(APPEND _setups "$<TARGET_FILE:game-setup>")
    list(APPEND _hooked "$<TARGET_FILE:game-setup-hooks>")
  endif()
  add_test(NAME setup_no_test_hook
           COMMAND ${CMAKE_COMMAND} "-DFILES=${_setups}" "-DHOOKED=${_hooked}"
                   -P "${RT}/tests/setup/no_test_hook.cmake")
  if(TARGET game-setup)   # the same with the game's own names (its package descriptor)
    add_test(NAME test_setup_set_game
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/setup/test_setup_set.py"
                     --setup $<TARGET_FILE:game-setup-hooks> --work "${CMAKE_BINARY_DIR}/test_setup_set_game"
                     --game-exe "${DCRT_GAME_EXE_NAME}")
    set_tests_properties(test_setup_set_game PROPERTIES TIMEOUT 600)
  endif()
  # <stub> --apply-update (the in-game updater's install: backup, the new
  # setup, the swap, the check, the rollback) with a stand-in setup, on a made-up install
  if(TARGET dcrt-stub)
    add_executable(test_setup_fakesetup ${RT}/tools/setup/test_fakesetup.c)
    target_include_directories(test_setup_fakesetup PRIVATE ${RT}/runtime/include)
    target_compile_definitions(test_setup_fakesetup PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(MINGW)
      target_link_options(test_setup_fakesetup PRIVATE -municode)   # wmain
    endif()
    add_test(NAME test_apply_update
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/updater/test_apply_update.py"
                     --stub $<TARGET_FILE:dcrt-stub> --fakesetup $<TARGET_FILE:test_setup_fakesetup>
                     --work "${CMAKE_BINARY_DIR}/test_apply_update")
    set_tests_properties(test_apply_update PROPERTIES TIMEOUT 300)
    # <stub> --headless --install-dir / --uninstall (the setup window's
    # flows without a window): a copy into another folder, shortcuts, the
    # Installed apps entry (a test key under HKCU, removed again), the update
    # of an install, the uninstall keeping or deleting the saves (the window's
    # pages as PNGs: <stub> --ui-shot <dir>, by hand; it opens windows)
    add_test(NAME test_install_flow
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/setup/test_install_flow.py"
                     --stub $<TARGET_FILE:dcrt-stub-hooks> --fakesetup $<TARGET_FILE:test_setup_fakesetup>
                     --work "${CMAKE_BINARY_DIR}/test_install_flow")
    set_tests_properties(test_install_flow PROPERTIES TIMEOUT 300)
    if(TARGET game-stub AND DCRT_PACKAGE_HAS_OLD)   # an install with the game's earlier names, upgraded
      add_test(NAME test_old_names
               COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/setup/test_old_names.py"
                       --stub $<TARGET_FILE:game-stub-hooks> --fakesetup $<TARGET_FILE:test_setup_fakesetup>
                       --package "${DCRT_PACKAGE_JSON}" --work "${CMAKE_BINARY_DIR}/test_old_names")
      set_tests_properties(test_old_names PROPERTIES TIMEOUT 300)
    endif()
    # the shipped stubs without their test hooks (the -hooks copies have them)
    set(_stubs "$<TARGET_FILE:dcrt-stub>")
    set(_stubs_hooked "$<TARGET_FILE:dcrt-stub-hooks>")
    if(TARGET game-stub)
      list(APPEND _stubs "$<TARGET_FILE:game-stub>")
      list(APPEND _stubs_hooked "$<TARGET_FILE:game-stub-hooks>")
    endif()
    add_test(NAME setup_no_test_hook_stub
             COMMAND ${CMAKE_COMMAND} "-DFILES=${_stubs}" "-DHOOKED=${_stubs_hooked}"
                     "-DHOOKS=DCRT_TEST_UNINSTALL_KEY;DCRT_TEST_OLD_UNINSTALL_KEY;DCRT_TEST_SHORTCUTS"
                     -P "${RT}/tests/setup/no_test_hook.cmake")
  endif()
endif()

# ---- ARM7 (AICA sound CPU) interpreter test ----
add_executable(test_arm7 ${RT}/runtime/tests/test_arm7.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_arm7 PRIVATE sh4rt)
add_test(NAME test_arm7 COMMAND test_arm7)
# ARM7 translation vs interpreter (and the lockstep check) on a synthetic
# program, generated and translated at build time (no game data)
set(_arm7x_t "${CMAKE_BINARY_DIR}/arm7x/arm7x_test")
add_custom_command(OUTPUT "${_arm7x_t}_image.c"
  COMMAND "${DCRT_PYTHON}" -I "${RT}/tests/arm7x/make_test_image.py" "${_arm7x_t}.bin" "${_arm7x_t}_entries.txt"
  COMMAND "${DCRT_PYTHON}" -I "${RT}/recomp/arm7_recomp.py" --raw --drv "${_arm7x_t}.bin"
          --entries "${_arm7x_t}_entries.txt" --out "${_arm7x_t}_image.c" --symbol arm7x_test_image
  DEPENDS "${RT}/tests/arm7x/make_test_image.py" "${RT}/recomp/arm7_recomp.py"
  COMMENT "Translating the ARM7 test program")
add_executable(test_arm7x ${RT}/runtime/tests/test_arm7x.c "${_arm7x_t}_image.c" ${RT}/runtime/tests/stub_funcs.c)
target_include_directories(test_arm7x PRIVATE ${SH4RT_SRC_DIRS})
target_link_libraries(test_arm7x PRIVATE sh4rt)
add_test(NAME test_arm7x COMMAND test_arm7x)
# AICA registers/timers/voices + MANATEE.DRV boot on the ARM7 (exits 77, skipped, without the file)
add_executable(test_aica ${RT}/runtime/tests/test_aica.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_aica PRIVATE sh4rt)
add_test(NAME test_aica COMMAND test_aica "${DCRT_EXTRACTED_DIR}/files/AMAZON/MANATEE.DRV")
set_tests_properties(test_aica PROPERTIES SKIP_RETURN_CODE 77)
# menu sounds (ui_sound.h): the built-in set, the mix, the volume, the off
# setting, the SAMPLE.MLT parser (the player's file when there is one)
add_executable(test_ui_sound ${RT}/runtime/tests/test_ui_sound.c ${RT}/runtime/tests/stub_funcs.c)
target_include_directories(test_ui_sound PRIVATE ${SH4RT_SRC_DIRS})
target_link_libraries(test_ui_sound PRIVATE sh4rt)
add_test(NAME test_ui_sound COMMAND test_ui_sound)

# ---- PowerVR2: TA decoder, render list, software rasteriser, framebuffer/scan-out ----
add_executable(test_ta ${RT}/runtime/tests/test_ta.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_ta PRIVATE sh4rt)
add_test(NAME test_ta COMMAND test_ta)
# texture decoder: per-format fast loops vs the per-texel reference on random
# VRAM, every format; VRAM write generations
add_executable(test_texdecode ${RT}/runtime/tests/test_texdecode.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_texdecode PRIVATE sh4rt)
add_test(NAME test_texdecode COMMAND test_texdecode)
# display modes: mode choice, automatic internal resolution, Alt+Enter and the
# windowed / borderless / exclusive state machine with fake display operations
add_executable(test_display ${RT}/runtime/tests/test_display.c ${RT}/runtime/src/display_modes.c)
target_include_directories(test_display PRIVATE ${SH4RT_INCLUDE_DIRS})
add_test(NAME test_display COMMAND test_display)
# the pipeline cache file across versions (pipecache.h): keys kept over a
# shader change, dropped for another key layout, old files read
add_executable(test_pipecache ${RT}/runtime/tests/test_pipecache.c ${RT}/runtime/src/pipecache.c)
target_include_directories(test_pipecache PRIVATE ${SH4RT_INCLUDE_DIRS})
add_test(NAME test_pipecache COMMAND test_pipecache)
# GPU (Vulkan) vs software backend on test_ta's scenes, saved as render lists
# by test_ta; SKIPs (passes) without a Vulkan 1.3 device.  Also takes
# directories of game render lists (DCRT_RLIST_DUMP) by hand.
add_executable(test_gpu ${RT}/runtime/tests/test_gpu.c ${RT}/runtime/tests/stub_funcs.c)
target_link_libraries(test_gpu PRIVATE sh4rt)
add_test(NAME test_ta_rlists COMMAND test_ta --rlist-dir "${CMAKE_BINARY_DIR}/ta_rlists")
set_tests_properties(test_ta_rlists PROPERTIES FIXTURES_SETUP ta_rlists)
add_test(NAME test_gpu COMMAND test_gpu --check "${CMAKE_BINARY_DIR}/ta_rlists")
set_tests_properties(test_gpu PROPERTIES FIXTURES_REQUIRED ta_rlists SKIP_RETURN_CODE 77)
add_test(NAME test_gpu_synthetic COMMAND test_gpu --check --out "${CMAKE_BINARY_DIR}/gpu_synthetic" --synthetic)   # (--out first: the options are taken in order)
set_tests_properties(test_gpu_synthetic PROPERTIES SKIP_RETURN_CODE 77)
# the per-pixel lists grow when the old and the new buffer never fit at once
# (pvr_vk.c oit_ensure's test hook): the old one is freed, the new size made
# alone, and the synthetic translucency scenes still match their oracle
add_test(NAME test_gpu_oit_grow_alone COMMAND test_gpu --check --out "${CMAKE_BINARY_DIR}/gpu_oit_grow_alone" --synthetic)   # (--out first: the options are taken in order)
set_tests_properties(test_gpu_oit_grow_alone PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "DCRT_VK_TEST_OIT_GROW_FAIL=1"
                     PASS_REGULAR_EXPRESSION "per-pixel lists of [0-9]+ fragments made after the old"
                     FAIL_REGULAR_EXPRESSION "cannot allocate per-pixel lists;translucency dropped;[1-9][0-9]* failures")
# the per-pixel lists grow with deferred renders in flight (test_gpu
# run_oit_grow): the old buffer retired and freed on the worker, no wait for
# the GPU on the render thread, every picture bit-identical; and the same with
# DCRT_VK_RETIRE=0 (the wait-and-free path, as up to 0.5.3).  By hand:
# test_gpu --scale 7 --grow-mib 1184 --oit-grow (the owner's 900 -> 1,184 MiB)
add_test(NAME test_gpu_oit_grow COMMAND test_gpu --check --oit-grow)
set_tests_properties(test_gpu_oit_grow PROPERTIES SKIP_RETURN_CODE 77
                     PASS_REGULAR_EXPRESSION "per-pixel lists grown from [0-9.]+ to [0-9.]+ MiB: [0-9.]+ ms on the render thread \\(allocation [0-9.]+ ms, no wait for the GPU\\)"
                     FAIL_REGULAR_EXPRESSION "FAIL;wait-and-free path;[1-9][0-9]* failures")
add_test(NAME test_gpu_oit_grow_wait COMMAND test_gpu --check --oit-grow)
set_tests_properties(test_gpu_oit_grow_wait PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "DCRT_VK_RETIRE=0"
                     PASS_REGULAR_EXPRESSION "the wait for the idle GPU and the free included"
                     FAIL_REGULAR_EXPRESSION "FAIL;[1-9][0-9]* failures")
# old + new never fit at once (the test hook) with renders in flight: the
# wait-and-free fallback, logged, pictures still bit-identical
add_test(NAME test_gpu_oit_grow_fallback COMMAND test_gpu --check --oit-grow)
set_tests_properties(test_gpu_oit_grow_fallback PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "DCRT_VK_TEST_OIT_GROW_FAIL=1"
                     PASS_REGULAR_EXPRESSION "old \\+ new did not fit at once: the wait-and-free path"
                     FAIL_REGULAR_EXPRESSION "FAIL;[1-9][0-9]* failures")
# an overflowed render drawn again with later renders in flight into its slot
# (test_gpu run_oit_redo; code review 1 M1): one redraw, into the scratch
# slot, every readback its own scene's, each slot its newest picture
add_test(NAME test_gpu_oit_redo COMMAND test_gpu --check --oit-redo)
set_tests_properties(test_gpu_oit_redo PROPERTIES SKIP_RETURN_CODE 77
                     PASS_REGULAR_EXPRESSION "round 2: 2 renders in flight over slots 0 / 1, the first overflowed: 1 redraw\\(s\\), 0 into the scratch"
                     FAIL_REGULAR_EXPRESSION "FAIL;[1-9][0-9]* failures")
# the presenter's display gamma: shader = table, identity (bit-identical) at 1.00
add_test(NAME test_gpu_present COMMAND test_gpu --present)
set_tests_properties(test_gpu_present PROPERTIES SKIP_RETURN_CODE 77)

# ---- SH-4 interpreter fallback (own function table, no stub_funcs.c) ----
add_executable(test_interp ${RT}/runtime/tests/test_interp.c)
target_link_libraries(test_interp PRIVATE sh4rt)
add_test(NAME test_interp COMMAND test_interp)
# ---- shadow checker on store-queue code: faithful and faulty translated twins,
#      the DCRT_SHADOW_FAULT=sq positive control, replay (own function table) ----
add_executable(test_shadow ${RT}/runtime/tests/test_shadow.c)
target_link_libraries(test_shadow PRIVATE sh4rt)
add_test(NAME test_shadow COMMAND test_shadow "${CMAKE_BINARY_DIR}/test_shadow_out")
endif()   # NOT SH4RT_PREBUILT

# ---- hardware oracle: probe discs 6-10 run through this runtime and compared with
#      what the owner's Dreamcast produced (tools/dc_timing_probe/oracle.py; README
#      "Hardware oracle").  Fails only on a NEW difference from the console; known
#      ones are listed with their the findings fix-list item in oracle_expect.json (disc
#      10's with hardware-probes.md's "p10.N").  The console's raw read-outs
#      (results/*_payload.dat) are not in every copy: no tests without them. ----
file(GLOB _payloads "${RT}/tools/dc_timing_probe/results/*_payload.dat")
if(NOT _payloads)
  message(STATUS "hardware oracle: no raw read-outs here, its tests are left out")
elseif(NOT SH4RT_PREBUILT AND DCRT_PYTHON)
  add_executable(probe_harness ${RT}/tools/dc_timing_probe/harness/probe_harness.c ${RT}/runtime/tests/stub_funcs.c)
  target_compile_definitions(probe_harness PRIVATE PROBE_HARNESS_WITH_SH4RT)
  target_link_libraries(probe_harness PRIVATE sh4rt)
  # disc 10 (ARM7 / AICA timing, TA sizes, render-done times) has no pictures: the
  # software renderer only
  add_test(NAME oracle_probe10
           COMMAND "${DCRT_PYTHON}" -I "${RT}/tools/dc_timing_probe/oracle.py"
                   --disc 10 --harness $<TARGET_FILE:probe_harness> --work "${CMAKE_BINARY_DIR}/oracle")
  set_tests_properties(oracle_probe10 PROPERTIES TIMEOUT 300 LABELS oracle PROCESSORS 1
                       ENVIRONMENT "${DCRT_HEADLESS_ENV};DCRT_INI=none;DCRT_RENDERER=software;DCRT_PVR_THREADS=1;DCRT_TEX_THREADS=1")
  foreach(_disc 6 7 8 9)
    add_test(NAME oracle_probe${_disc}
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tools/dc_timing_probe/oracle.py"
                     --disc ${_disc} --harness $<TARGET_FILE:probe_harness> --work "${CMAKE_BINARY_DIR}/oracle")
    set_tests_properties(oracle_probe${_disc} PROPERTIES TIMEOUT 300 LABELS oracle PROCESSORS 1
                         ENVIRONMENT "${DCRT_HEADLESS_ENV};DCRT_INI=none;DCRT_RENDERER=software;DCRT_PVR_THREADS=1;DCRT_TEX_THREADS=1")
    # the same discs through the Vulkan renderer (1x, no MSAA, per-pixel
    # translucency on), against its own record of known differences
    # (oracle_expect.json "differ_vulkan"); skipped without a Vulkan device
    add_test(NAME oracle_vk_probe${_disc}
             COMMAND "${DCRT_PYTHON}" -I "${RT}/tools/dc_timing_probe/oracle.py"
                     --disc ${_disc} --harness $<TARGET_FILE:probe_harness> --work "${CMAKE_BINARY_DIR}/oracle"
                     --renderer vulkan)
    set_tests_properties(oracle_vk_probe${_disc} PROPERTIES TIMEOUT 300 LABELS "oracle;vulkan" PROCESSORS 1
                         SKIP_RETURN_CODE 77
                         ENVIRONMENT "${DCRT_HEADLESS_ENV};DCRT_INI=none;DCRT_PVR_THREADS=1;DCRT_TEX_THREADS=1")
  endforeach()
endif()
endmacro()
