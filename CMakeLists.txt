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

set(GEN_DIR "${CMAKE_SOURCE_DIR}/build-gen" CACHE PATH "Directory holding the generated C (funcs.h, funcs_*.c, dispatch.c)")
option(SH4RT_TESTS_ONLY "Build only the runtime and its tests (no generated code needed)" OFF)

# ---- common compile flags for runtime + generated code ----
add_library(sh4_flags INTERFACE)
target_compile_definitions(sh4_flags INTERFACE _CRT_SECURE_NO_WARNINGS)
if(MSVC)
  # cl and clang-cl
  target_compile_options(sh4_flags INTERFACE /fp:precise /bigobj /W3
    $<$<CONFIG:Release>:/O2>)
  if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    target_compile_options(sh4_flags INTERFACE
      /clang:-fno-strict-aliasing /clang:-ffp-contract=off -Wno-overriding-option
      # guest FP runs under FPSCR.RM (round-to-zero by default): stop the optimiser
      # from folding or moving FP operations as if round-to-nearest applied
      /clang:-frounding-math
      -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable
      -Wno-unused-function)
  else()
    # 4102 unreferenced label, 4101/4189 unused local, 4505 unused static function
    target_compile_options(sh4_flags INTERFACE /wd4102 /wd4101 /wd4189 /wd4505 /fp:strict)
  endif()
else()
  target_compile_options(sh4_flags INTERFACE -fno-strict-aliasing -ffp-contract=off
    -Wno-unused-label -Wno-unused-variable -Wno-unused-but-set-variable -Wno-unused-function
    $<$<CONFIG:Release>:-O2>)
  if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    # same FP contract as the clang-cl branch (guest FP runs under FPSCR.RM)
    target_compile_options(sh4_flags INTERFACE -frounding-math -Wno-overriding-option)
  elseif(CMAKE_C_COMPILER_ID STREQUAL "GNU")
    # GCC (e.g. MSYS2): the same contract; untested by the project's gates
    target_compile_options(sh4_flags INTERFACE -frounding-math)
  else()
    message(FATAL_ERROR "C compiler ${CMAKE_C_COMPILER_ID} is not supported: guest FP needs -frounding-math "
                        "and -ffp-contract=off semantics (use clang-cl, clang or GCC)")
  endif()
endif()

# ---- reproducible output: the same sources and toolchain give the same exe ----
# No link timestamp in the PE header, and no build-directory paths in any
# __FILE__ string (the installer checks the player's exe against a known hash).
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  if(MSVC)
    add_compile_options(/Brepro "/clang:-ffile-prefix-map=${CMAKE_SOURCE_DIR}=."
                        "/clang:-ffile-prefix-map=${CMAKE_BINARY_DIR}=.")
    add_link_options(/Brepro)
  else()
    add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." "-ffile-prefix-map=${CMAKE_BINARY_DIR}=.")
  endif()
endif()
if(MINGW)
  add_link_options(-Wl,--no-insert-timestamp)
endif()

# ---- optional profile-guided optimisation and ThinLTO (clang-cl or llvm-mingw) ----
# ILLBLEED_PGO=GEN builds an instrumented exe (run it with LLVM_PROFILE_FILE
# set, merge with llvm-profdata); ILLBLEED_PGO=<file.profdata> uses a merged
# profile; ILLBLEED_LTO=ON links with ThinLTO (lld-link / ld.lld).  None of them
# changes behaviour: FP flags above are untouched (tools/pgo_build.py).
set(ILLBLEED_PGO "" CACHE STRING "GEN, or a .profdata file to optimise with")
# the updater's test hook (STILLBLEED_UPDATE_TEST_API, a local origin; STILLBLEED_UPDATE_TEST_STATE)
# in the whole runtime: for overlay screenshots of the update states only.  Never for a game or a release:
# test_updater has it on its own, and ctest updater_no_test_hook checks the game is built without it.
option(STILLBLEED_UPDATER_TEST "Compile the updater's test hook into the runtime (tests only)" OFF)
option(ILLBLEED_LTO "ThinLTO (clang-cl + lld-link, or llvm-mingw)" OFF)
if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
  set(_pgo_c "")
  if(ILLBLEED_PGO STREQUAL "GEN")
    set(_pgo_c /clang:-fprofile-instr-generate)
    execute_process(COMMAND "${CMAKE_C_COMPILER}" /clang:-print-resource-dir
                    OUTPUT_VARIABLE _res OUTPUT_STRIP_TRAILING_WHITESPACE)
    link_libraries("${_res}/lib/windows/clang_rt.profile-x86_64.lib")
  elseif(ILLBLEED_PGO)
    set(_pgo_c "/clang:-fprofile-instr-use=${ILLBLEED_PGO}" -Wno-profile-instr-unprofiled
               -Wno-profile-instr-out-of-date -Wno-backend-plugin)
  endif()
  if(ILLBLEED_LTO)
    list(APPEND _pgo_c -flto=thin)
    add_link_options(/opt:lldltojobs=6)
  endif()
  if(_pgo_c)
    target_compile_options(sh4_flags INTERFACE ${_pgo_c})
    set(ILLBLEED_EXTRA_CXX ${_pgo_c})
  endif()
elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
  # GNU-driver clang (llvm-mingw): the same options in GNU spelling
  set(_pgo_c "")
  if(ILLBLEED_PGO STREQUAL "GEN")
    set(_pgo_c -fprofile-instr-generate)
    add_link_options(-fprofile-instr-generate)
  elseif(ILLBLEED_PGO)
    set(_pgo_c "-fprofile-instr-use=${ILLBLEED_PGO}" -Wno-profile-instr-unprofiled
               -Wno-profile-instr-out-of-date -Wno-backend-plugin)
  endif()
  if(ILLBLEED_LTO)
    list(APPEND _pgo_c -flto=thin)
    add_link_options(-flto=thin -Wl,--thinlto-jobs=6)
  endif()
  if(_pgo_c)
    target_compile_options(sh4_flags INTERFACE ${_pgo_c})
    set(ILLBLEED_EXTRA_CXX ${_pgo_c})
  endif()
endif()

# ---- prebuilt runtime (optional) ----
# SH4RT_PREBUILT=<dir> links the game against a runtime built elsewhere:
# <dir>/lib (sh4rt, sh4rt_main, illbleed_overlay archives) and <dir>/include,
# as written by  cmake --install <runtime build> --component sh4rt --prefix <dir>.
# Only the game-derived code is compiled here then: the translated game
# (GEN_DIR) and the translated ARM7 driver.  The archives hold no game data.
set(SH4RT_PREBUILT "" CACHE PATH "Prebuilt runtime directory (lib/ + include/); empty: build the runtime")
if(WIN32)
  # the runtime's #pragma comment(lib) libraries, named for linkers that ignore it (mingw)
  # advapi32, shell32: bug reports (registry, opening the issue form)
  # winhttp, bcrypt: the updater (runtime/src/updater.c: HTTPS, SHA-256)
  set(SH4RT_SYSLIBS ole32 winmm dbghelp advapi32 shell32 winhttp bcrypt)
  set(SH4RT_OVERLAY_SYSLIBS user32 gdi32 imm32 dwmapi)
else()
  set(SH4RT_SYSLIBS m)
  set(SH4RT_OVERLAY_SYSLIBS "")
endif()
if(SH4RT_PREBUILT)
  if(NOT EXISTS "${SH4RT_PREBUILT}/sh4rt_prebuilt.cmake")
    message(FATAL_ERROR "SH4RT_PREBUILT=${SH4RT_PREBUILT} has no sh4rt_prebuilt.cmake "
                        "(cmake --install <build> --component sh4rt --prefix <dir>)")
  endif()
  include("${SH4RT_PREBUILT}/sh4rt_prebuilt.cmake")
  # object files and ThinLTO bitcode only link with the toolchain that made them
  if(NOT SH4RT_PREBUILT_COMPILER STREQUAL "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION} ${CMAKE_C_SIMULATE_ID}")
    message(FATAL_ERROR "the prebuilt runtime was built with ${SH4RT_PREBUILT_COMPILER}; this is "
                        "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION} ${CMAKE_C_SIMULATE_ID}")
  endif()
  if(NOT SH4RT_PREBUILT_LTO STREQUAL "${ILLBLEED_LTO}")
    message(WARNING "the prebuilt runtime was built with ILLBLEED_LTO=${SH4RT_PREBUILT_LTO}, this build has ${ILLBLEED_LTO}")
  endif()
endif()

# ---- runtime ----
# Every runtime/src/*.c except main.c goes into the library, so new device
# modules need no CMake edits (re-run configure to pick them up).  main.c is
# its own small library (sh4rt_main), so the game executable is only the
# translated code plus libraries.
file(GLOB SH4RT_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/runtime/src/*.c")
list(FILTER SH4RT_SOURCES EXCLUDE REGEX ".*/main\\.c$")
# The ARM7 sound driver, translated to C at build time from the user's game
# files (recomp/arm7_recomp.py; runtime/include/arm7x.h).  Without the file
# the generated image is empty and the ARM7 is interpreted.  It is game-derived,
# so it is its own library (illbleed_arm7x), never part of sh4rt.
find_program(ILLBLEED_PYTHON NAMES python3 python)
set(ARM7_DRIVER "${CMAKE_SOURCE_DIR}/extracted/files/AMAZON/MANATEE.DRV" CACHE FILEPATH
    "ARM7 sound driver translated at build time (interpreted only if missing)")
set(ARM7X_SRC "${CMAKE_BINARY_DIR}/arm7x/arm7x_driver.c")
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/arm7x")
set(_arm7x_deps "${CMAKE_SOURCE_DIR}/recomp/arm7_recomp.py" "${CMAKE_SOURCE_DIR}/config/arm7_entries.txt")
if(EXISTS "${ARM7_DRIVER}")
  list(APPEND _arm7x_deps "${ARM7_DRIVER}")
endif()
add_custom_command(OUTPUT "${ARM7X_SRC}"
  COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/recomp/arm7_recomp.py" --drv "${ARM7_DRIVER}"
          --entries "${CMAKE_SOURCE_DIR}/config/arm7_entries.txt" --out "${ARM7X_SRC}"
  DEPENDS ${_arm7x_deps}
  COMMENT "Translating the ARM7 sound driver")
add_library(illbleed_arm7x STATIC "${ARM7X_SRC}")
target_link_libraries(illbleed_arm7x PRIVATE sh4_flags)
if(SH4RT_PREBUILT)
  target_include_directories(illbleed_arm7x PRIVATE "${SH4RT_PREBUILT}/include")
else()
  target_include_directories(illbleed_arm7x PRIVATE runtime/include runtime/src)
endif()

# the UTF-8 process code page manifest (runtime/src/utf8.rc, review M2) for
# illbleed.exe and stillbleed-setup.exe; the prebuilt runtime ships it as
# lib/illbleed_manifest.o for the installer's link of the player's build
if(WIN32)
  add_library(illbleed_manifest OBJECT runtime/src/utf8.rc)
endif()
if(SH4RT_PREBUILT)
  set(_pkg_libs sh4rt sh4rt_main)
  if(WIN32)
    list(APPEND _pkg_libs illbleed_overlay)
  endif()
  foreach(_lib ${_pkg_libs})
    set(_f "${SH4RT_PREBUILT}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}${_lib}${CMAKE_STATIC_LIBRARY_SUFFIX}")
    if(NOT EXISTS "${_f}")
      message(FATAL_ERROR "prebuilt runtime: ${_f} is missing")
    endif()
    add_library(${_lib} STATIC IMPORTED)
    set_target_properties(${_lib} PROPERTIES IMPORTED_LOCATION "${_f}")
  endforeach()
  set_target_properties(sh4rt PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${SH4RT_PREBUILT}/include")
  target_link_libraries(sh4rt INTERFACE sh4_flags illbleed_arm7x ${SH4RT_PREBUILT_SYSLIBS})
  if(WIN32)
    target_link_libraries(sh4rt INTERFACE illbleed_overlay)
    target_link_libraries(illbleed_overlay INTERFACE ${SH4RT_PREBUILT_OVERLAY_SYSLIBS})
  endif()
  target_link_libraries(sh4rt_main INTERFACE sh4rt)
else()
# The STILLBLEED version (git describe; bug reports, runtime/include/bugreport.h),
# regenerated at every build, rewritten only when it changes (cmake/version.cmake).
set(STILLBLEED_VERSION "" CACHE STRING "Version text to bake in instead of git describe")
set(STILLBLEED_COMMIT "" CACHE STRING "The commit to record instead of git rev-parse (make_release passes it)")
set(VERSION_SRC "${CMAKE_BINARY_DIR}/version/stillbleed_version.c")
add_custom_target(stillbleed_version
  COMMAND "${CMAKE_COMMAND}" -DSRC=${CMAKE_SOURCE_DIR} -DOUT=${VERSION_SRC} "-DOVERRIDE=${STILLBLEED_VERSION}"
          "-DCOMMIT=${STILLBLEED_COMMIT}"
          -P "${CMAKE_SOURCE_DIR}/cmake/version.cmake"
  BYPRODUCTS "${VERSION_SRC}"
  COMMENT "STILLBLEED version")
# libchdr (BSD-3, third_party/libchdr) for .chd images (runtime/src/discimg.c),
# compiled into the runtime archive
include(third_party/libchdr/libchdr.cmake)
set_source_files_properties(${LIBCHDR_SOURCES} PROPERTIES
  INCLUDE_DIRECTORIES "${LIBCHDR_INCLUDES}" COMPILE_DEFINITIONS "${LIBCHDR_DEFINES}"
  COMPILE_OPTIONS "${LIBCHDR_COPTS}")
# The software renderer runs no guest FP: it renders under MXCSR 0x1F80 (round
# to nearest) on every thread, set by pvr_soft.c itself, so it is compiled
# without -frounding-math (constrained FP held back its optimisation: about 4%).
# Contraction stays off (no FMA), so every operation, and the picture, is the
# same bit for bit.  No -msse4.1: Windows 10 runs on CPUs without it, and it
# gained only about 2% more.
if(CMAKE_C_COMPILER_ID MATCHES "Clang")
  if(MSVC)
    set_source_files_properties(runtime/src/pvr_soft.c PROPERTIES COMPILE_OPTIONS "/clang:-fno-rounding-math")
  else()
    set_source_files_properties(runtime/src/pvr_soft.c PROPERTIES COMPILE_OPTIONS "-fno-rounding-math")
  endif()
  # ...and without the PGO profile: the training runs the Vulkan renderer, so
  # every pvr_soft.c function has a zero count and would be optimised as cold
  # (the release build's software renderer was slower than a plain build).
  # Without a profile it is optimised as in a plain build.
  if(ILLBLEED_PGO AND NOT ILLBLEED_PGO STREQUAL "GEN")
    if(MSVC)
      set_property(SOURCE runtime/src/pvr_soft.c APPEND PROPERTY COMPILE_OPTIONS "/clang:-fno-profile-instr-use")
    else()
      set_property(SOURCE runtime/src/pvr_soft.c APPEND PROPERTY COMPILE_OPTIONS "-fno-profile-instr-use")
    endif()
  endif()
endif()
add_library(sh4rt STATIC ${SH4RT_SOURCES} "${VERSION_SRC}" ${LIBCHDR_SOURCES})
add_dependencies(sh4rt stillbleed_version)
target_include_directories(sh4rt PRIVATE third_party/libchdr/include)
# the updater unpacks a release zip with the same miniz (runtime/src/updater.c)
target_include_directories(sh4rt PRIVATE third_party/libchdr/deps/miniz-3.1.2)
if(STILLBLEED_UPDATER_TEST)
  target_compile_definitions(sh4rt PRIVATE STILLBLEED_UPDATER_TEST)
endif()
# the translated driver resolves arm7x_builtin_image at link time (not in the archive)
target_link_libraries(sh4rt PUBLIC illbleed_arm7x)
add_library(sh4rt_main STATIC runtime/src/main.c)
target_link_libraries(sh4rt_main PUBLIC sh4rt)
target_include_directories(sh4rt PUBLIC runtime/include)
target_include_directories(sh4rt PRIVATE runtime/src)
# Vulkan headers (Apache-2.0 OR MIT, third_party/vulkan) for pvr_vk.c; the
# loader vulkan-1.dll is opened at run time, so no SDK or import library.
target_include_directories(sh4rt PRIVATE third_party/vulkan/include)
target_link_libraries(sh4rt PUBLIC sh4_flags)
# In-game overlay menu (runtime/src/overlay*.cpp) with Dear ImGui (MIT,
# third_party/imgui): its own library and flags.  It calls back into sh4rt
# and sh4rt calls it (the MSVC-style linker resolves across both).
if(WIN32)
  file(GLOB OVERLAY_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/runtime/src/*.cpp")
  add_library(illbleed_overlay STATIC ${OVERLAY_SOURCES}
    third_party/imgui/imgui.cpp third_party/imgui/imgui_draw.cpp third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp third_party/imgui/backends/imgui_impl_win32.cpp
    third_party/imgui/backends/imgui_impl_vulkan.cpp)
  target_include_directories(illbleed_overlay PRIVATE runtime/include runtime/src third_party/imgui third_party/vulkan/include)
  # the first-launch screen's update-check row (runtime/include/updater.h)
  target_compile_definitions(illbleed_overlay PRIVATE STILLBLEED_UPDATER)
  target_compile_definitions(illbleed_overlay PRIVATE _CRT_SECURE_NO_WARNINGS IMGUI_IMPL_VULKAN_NO_PROTOTYPES
                             IMGUI_IMPL_WIN32_DISABLE_GAMEPAD IMGUI_DISABLE_DEMO_WINDOWS NOMINMAX)
  if(MSVC)
    target_compile_options(illbleed_overlay PRIVATE $<$<CONFIG:Release>:/O2> /EHsc ${ILLBLEED_EXTRA_CXX})
  else()
    target_compile_options(illbleed_overlay PRIVATE $<$<CONFIG:Release>:-O2> ${ILLBLEED_EXTRA_CXX})
  endif()
  target_link_libraries(sh4rt PUBLIC illbleed_overlay)
  target_link_libraries(illbleed_overlay PUBLIC ${SH4RT_OVERLAY_SYSLIBS})
endif()
target_link_libraries(sh4rt PUBLIC ${SH4RT_SYSLIBS})

# the prebuilt-runtime package: cmake --install <build> --component sh4rt --prefix <dir>
string(REPLACE ";" " " _syslibs "${SH4RT_SYSLIBS}")
string(REPLACE ";" " " _ovlibs "${SH4RT_OVERLAY_SYSLIBS}")
# The profile by its hash, never by its path: this file ships in the release
# package, and a path would carry the build machine's folders and user name.
if(ILLBLEED_PGO STREQUAL "GEN")
  set(_pgo_rec "GEN")
elseif(ILLBLEED_PGO)
  file(SHA256 "${ILLBLEED_PGO}" _pgo_sha)
  set(_pgo_rec "sha256:${_pgo_sha}")
else()
  set(_pgo_rec "OFF")
endif()
file(WRITE "${CMAKE_BINARY_DIR}/sh4rt_prebuilt.cmake"
  "# written by CMakeLists.txt: what the prebuilt runtime in this directory was built with\n"
  "set(SH4RT_PREBUILT_COMPILER \"${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION} ${CMAKE_C_SIMULATE_ID}\")\n"
  "set(SH4RT_PREBUILT_LTO \"${ILLBLEED_LTO}\")\n"
  "set(SH4RT_PREBUILT_PGO \"${_pgo_rec}\")\n"
  "set(SH4RT_PREBUILT_SYSLIBS ${_syslibs})\n"
  "set(SH4RT_PREBUILT_OVERLAY_SYSLIBS ${_ovlibs})\n")
set(_pkg_libs sh4rt sh4rt_main)
if(TARGET illbleed_overlay)
  list(APPEND _pkg_libs illbleed_overlay)
endif()
install(TARGETS ${_pkg_libs} ARCHIVE DESTINATION lib COMPONENT sh4rt)
file(GLOB _pkg_headers "${CMAKE_SOURCE_DIR}/runtime/include/*.h")
install(FILES ${_pkg_headers} runtime/src/arm7_exec.h DESTINATION include COMPONENT sh4rt)
install(FILES "${CMAKE_BINARY_DIR}/sh4rt_prebuilt.cmake" DESTINATION . COMPONENT sh4rt)
# the UTF-8 manifest object, for the installer's link (see illbleed_manifest)
if(WIN32)
  install(FILES $<TARGET_OBJECTS:illbleed_manifest> DESTINATION lib RENAME illbleed_manifest.o COMPONENT sh4rt)
endif()

# ---- the release's installer (tools/setup): stillbleed-setup.exe (the builder
#      core, a console program) and STILLBLEED.exe (the stub with the setup
#      window).  No game code or data in either. ----
if(WIN32)
  set(_chdr_no_miniz ${LIBCHDR_SOURCES})
  list(FILTER _chdr_no_miniz EXCLUDE REGEX "miniz\\.c$")
  add_executable(stillbleed-setup tools/setup/setup.c tools/setup/util.c tools/setup/cacheclean.c tools/setup/disc.c tools/setup/vmuicon.c
                 runtime/src/discimg.c runtime/src/discdata.c runtime/src/bugreport_fmt.c tools/setup/miniz_setup.c runtime/src/utf8.rc
                 ${_chdr_no_miniz})
  if(MSVC)
    target_link_options(stillbleed-setup PRIVATE /MANIFEST:NO)   # utf8.rc carries the manifest
  endif()
  target_include_directories(stillbleed-setup PRIVATE runtime/include tools/setup ${LIBCHDR_INCLUDES})
  set_source_files_properties(tools/setup/miniz_setup.c PROPERTIES COMPILE_OPTIONS "${LIBCHDR_COPTS}")
  target_compile_definitions(stillbleed-setup PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(stillbleed-setup PRIVATE bcrypt urlmon wininet shell32 ole32)
  add_executable(STILLBLEED WIN32 tools/setup/stub.c tools/setup/util.c tools/setup/cacheclean.c
                 tools/setup/install.c tools/setup/theme.c runtime/src/bugreport_fmt.c tools/setup/stub.rc)
  target_include_directories(STILLBLEED PRIVATE tools/setup runtime/include)
  target_compile_definitions(STILLBLEED PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(STILLBLEED PRIVATE bcrypt comctl32 comdlg32 shell32 ole32 uxtheme dwmapi advapi32)
  if(MINGW)
    target_link_options(STILLBLEED PRIVATE -municode)
  elseif(MSVC)
    target_link_options(STILLBLEED PRIVATE /MANIFEST:NO)   # stub.rc carries the manifest
  endif()
endif()
endif()   # SH4RT_PREBUILT
if(MINGW)
  # self-contained exe: libc++ and libunwind linked in (only system DLLs and the UCRT)
  add_link_options(-static)
endif()

enable_testing()
if(NOT SH4RT_PREBUILT)
# ---- tests (no generated code required: stub_funcs.c supplies an empty table) ----
add_executable(test_helpers runtime/tests/test_helpers.c runtime/tests/stub_funcs.c)
target_link_libraries(test_helpers PRIVATE sh4rt)
add_test(NAME test_helpers COMMAND test_helpers)
endif()

# ---- game executable ----
if(NOT SH4RT_TESTS_ONLY)
  if(NOT EXISTS "${GEN_DIR}/funcs.h")
    message(FATAL_ERROR "GEN_DIR=${GEN_DIR} has no funcs.h; run the recompiler first, "
                        "pass -DGEN_DIR=<dir>, or configure with -DSH4RT_TESTS_ONLY=ON")
  endif()
  file(GLOB GEN_SOURCES CONFIGURE_DEPENDS "${GEN_DIR}/*.c")
  # compiled once, linked into the game and into test_gdfs
  add_library(illbleed_gen OBJECT ${GEN_SOURCES})
  target_include_directories(illbleed_gen PRIVATE "${GEN_DIR}")
  target_link_libraries(illbleed_gen PRIVATE sh4rt)
  add_executable(illbleed $<TARGET_OBJECTS:illbleed_gen>)
  target_link_libraries(illbleed PRIVATE sh4rt_main sh4rt)
  if(WIN32)
    target_sources(illbleed PRIVATE $<TARGET_OBJECTS:illbleed_manifest>)
    if(MSVC)
      target_link_options(illbleed PRIVATE /MANIFEST:NO)   # utf8.rc carries the manifest
    endif()
  endif()
  # golden guest-state hashes along boot_to_gameplay (tools/golden.py; SKIPs
  # without extracted/files/1ST_READ.BIN)
  find_program(ILLBLEED_PYTHON NAMES python3 python)
  if(ILLBLEED_PYTHON)
    add_test(NAME golden_boot_to_gameplay
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/golden.py" --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(golden_boot_to_gameplay PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # the same hashes in other time zones (east, west and a half-hour zone):
    # the guest must never see the host's zone (1.0.0's setup boot check
    # failed for players outside the zone its reference was recorded in)
    foreach(tz "JST-9" "PST8PDT" "NST3:30NDT")
      string(REGEX REPLACE "[^A-Za-z0-9]" "_" tzname "${tz}")
      add_test(NAME golden_tz_${tzname}
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/golden.py" --exe $<TARGET_FILE:illbleed>)
      set_tests_properties(golden_tz_${tzname} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600 ENVIRONMENT "TZ=${tz}")
    endforeach()
    # every config/extra_functions.txt entry is in GEN_DIR's functions.txt,
    # so none of the run-time-found routines falls back to the interpreter
    add_test(NAME extra_functions_translated
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/check_extra_functions.py" "${GEN_DIR}")
    set_tests_properties(extra_functions_translated PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 60)
    # save-state round trip: save at the title and in the park, load, same
    # hashes at vblank 1100 (tools/savestate_roundtrip.py; SKIPs likewise)
    add_test(NAME savestate_roundtrip
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/savestate_roundtrip.py"
                     --exe $<TARGET_FILE:illbleed> --at 150,960 --hash 1100)
    set_tests_properties(savestate_roundtrip PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # the quick menu's Quick save / Quick load are F5 / F9: same safe point, same
    # hashes after loading either save (tools/quickmenu_equiv.py; SKIPs likewise)
    add_test(NAME quickmenu_equiv
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/quickmenu_equiv.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(quickmenu_equiv PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
    # the quick menu driven by keys: a row's question opened with A / Enter / Space
    # stays up, Shift+F1 over it, a slider clicked from a value off its steps, a
    # quick save that fails (tools/quickmenu_keys_check.py; SKIPs likewise)
    add_test(NAME quickmenu_keys
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/quickmenu_keys_check.py"
                     --exe $<TARGET_FILE:illbleed>)
    set_tests_properties(quickmenu_keys PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
    # ILLBLEED_WINDOW=0 opens no window and changes no display mode even with
    # exclusive fullscreen requested (tools/headless_check.py; SKIPs likewise)
    if(WIN32)
      add_test(NAME headless_no_window
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/headless_check.py"
                       $<TARGET_FILE:illbleed> "${CMAKE_SOURCE_DIR}/extracted/files/1ST_READ.BIN")
      set_tests_properties(headless_no_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
      # settings saved on every way out: the first-launch answer, Quit, exit()
      # with Settings open, Ctrl+Break, a killed process (the autosave), an
      # unwritable path (tools/settings_exit_check.py; SKIPs likewise)
      add_test(NAME settings_exit
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/settings_exit_check.py"
                       --exe $<TARGET_FILE:illbleed>)
      set_tests_properties(settings_exit PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
      # a crash leaves its address, stack and a minidump in the log
      # (tools/crash_report_check.py, ILLBLEED_TEST_CRASH_AT; SKIPs likewise)
      add_test(NAME crash_report
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/crash_report_check.py"
                       --exe $<TARGET_FILE:illbleed>)
      set_tests_properties(crash_report PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
      # a touch screen's tap works as a click in the menus (the first-launch
      # question, a Settings row, Close; tools/touch_tap_check.py; SKIPs likewise)
      add_test(NAME touch_tap
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/touch_tap_check.py"
                       --exe $<TARGET_FILE:illbleed>)
      set_tests_properties(touch_tap PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
      # two memory cards: the game's save screen offers card B1 and saving to
      # it writes vmu_b1.bin (tools/vmucards_check.py; SKIPs likewise)
      add_test(NAME vmucards_save_b1
               COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/vmucards_check.py"
                       $<TARGET_FILE:illbleed> "${CMAKE_SOURCE_DIR}/extracted/files/1ST_READ.BIN")
      set_tests_properties(vmucards_save_b1 PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 960)
    endif()
  endif()
endif()

# the runtime's own tests need the runtime's sources (not with SH4RT_PREBUILT)
if(NOT SH4RT_PREBUILT)
# ---- GD-ROM image + BIOS syscall HLE test (args: [disc.gdi] [extracted/files]; SKIPs without an image) ----
add_executable(test_gdrom runtime/tests/test_gdrom.c runtime/tests/stub_funcs.c)
target_link_libraries(test_gdrom PRIVATE sh4rt)
add_test(NAME test_gdrom COMMAND test_gdrom "" "${CMAKE_SOURCE_DIR}/extracted/files")
set_tests_properties(test_gdrom PROPERTIES SKIP_RETURN_CODE 77)

# ---- Maple bus test (controller, VMU, Jump Pack frames; scratch VMU image in the build dir) ----
add_executable(test_maple runtime/tests/test_maple.c runtime/tests/stub_funcs.c)
target_link_libraries(test_maple PRIVATE sh4rt)
add_test(NAME test_maple COMMAND test_maple)
# the memory-card filesystem and Settings > Saves' card management (synthetic
# cards, plus a read-only look at testdata/vmu_after_clear.bin; scratch in the build dir)
add_executable(test_vmufs runtime/tests/test_vmufs.c runtime/tests/stub_funcs.c)
target_link_libraries(test_vmufs PRIVATE sh4rt)
add_test(NAME test_vmufs COMMAND test_vmufs "${CMAKE_SOURCE_DIR}/testdata/vmu_after_clear.bin")
set_tests_properties(test_vmufs PROPERTIES TIMEOUT 120)
# the pad's reader and motor threads over fake XInput functions (no real pad)
add_executable(test_padthreads runtime/tests/test_padthreads.c runtime/tests/stub_funcs.c)
target_link_libraries(test_padthreads PRIVATE sh4rt)
add_test(NAME test_padthreads COMMAND test_padthreads)
set_tests_properties(test_padthreads PROPERTIES TIMEOUT 60)

add_executable(test_stallwatch runtime/tests/test_stallwatch.c runtime/tests/stub_funcs.c)
target_link_libraries(test_stallwatch PRIVATE sh4rt)
add_test(NAME test_stallwatch COMMAND test_stallwatch)
set_tests_properties(test_stallwatch PROPERTIES TIMEOUT 60)
# input scripts (ILLBLEED_INPUT_SCRIPT / ILLBLEED_INPUT_RECORD): parser, scheduler, recorder
add_executable(test_input_script runtime/tests/test_input_script.c runtime/tests/stub_funcs.c)
target_link_libraries(test_input_script PRIVATE sh4rt)
add_test(NAME test_input_script COMMAND test_input_script)
# the updater: versions, SHA256SUMS.txt, release JSON, zip names, URLs (no network)
# its own updater.c with the test hook (the linker then never takes the runtime's copy)
add_executable(test_updater runtime/tests/test_updater.c runtime/tests/stub_funcs.c runtime/src/updater.c)
target_compile_definitions(test_updater PRIVATE STILLBLEED_UPDATER_TEST)
target_include_directories(test_updater PRIVATE runtime/src third_party/libchdr/deps/miniz-3.1.2)
target_link_libraries(test_updater PRIVATE sh4rt)
add_test(NAME test_updater COMMAND test_updater "${CMAKE_SOURCE_DIR}/tests/updater")
# its download, verification and unpacking against a local HTTP server (127.0.0.1 only)
if(WIN32)
  add_test(NAME test_update_flow
           COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/updater/test_update_flow.py"
                   --tool $<TARGET_FILE:test_updater> --work "${CMAKE_BINARY_DIR}/test_update_flow")
  set_tests_properties(test_update_flow PROPERTIES TIMEOUT 300)
endif()
# the game (and so a release) is built without the updater's test hook
if(NOT STILLBLEED_UPDATER_TEST)
  set(_hook_files "$<TARGET_FILE:sh4rt>")
  if(TARGET illbleed)
    set(_hook_files "$<TARGET_FILE:illbleed>;${_hook_files}")
  endif()
  add_test(NAME updater_no_test_hook
           COMMAND ${CMAKE_COMMAND} "-DFILES=${_hook_files}"
                   -P "${CMAKE_SOURCE_DIR}/tests/updater/no_test_hook.cmake")
endif()
# settings presets (Original / Enhanced / Custom), ini migration, first launch
add_executable(test_settings runtime/tests/test_settings.c runtime/tests/stub_funcs.c)
target_link_libraries(test_settings PRIVATE sh4rt)
add_test(NAME test_settings COMMAND test_settings)
# reproducible builds: no two runtime/src files define a static function with
# one name (tools/check_static_names.py; docs/DEVELOPING.md "Reproducible builds")
find_program(ILLBLEED_PYTHON NAMES python3 python)
if(ILLBLEED_PYTHON)
  add_test(NAME static_names_unique
           COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/check_static_names.py"
                   "${CMAKE_SOURCE_DIR}/runtime/src")
  set_tests_properties(static_names_unique PROPERTIES TIMEOUT 60)
  # the assists' three lists (Settings' page, the gameplay notice, the quick
  # menu's table in game_illbleed.c) name the same assists in the same order
  add_test(NAME assists_lists_agree COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tools/assists_lists_check.py")
  set_tests_properties(assists_lists_agree PROPERTIES TIMEOUT 60)
endif()

# the pad's Back shortcuts: Settings on a clean release, a chord closes it again, L withheld
add_executable(test_padcombo runtime/tests/test_padcombo.c runtime/tests/stub_funcs.c)
target_link_libraries(test_padcombo PRIVATE sh4rt)
add_test(NAME test_padcombo COMMAND test_padcombo)

# renderer / presenter choice and the Vulkan crash guard (rendersel.c)
add_executable(test_rendersel runtime/tests/test_rendersel.c runtime/src/rendersel.c)
target_include_directories(test_rendersel PRIVATE runtime/include)
add_test(NAME test_rendersel COMMAND test_rendersel)
if(WIN32)
  # the Direct3D 11 presenter offscreen (hidden window, hardware and WARP)
  add_executable(test_d3d11 runtime/tests/test_d3d11.c runtime/tests/stub_funcs.c)
  target_link_libraries(test_d3d11 PRIVATE sh4rt)
  add_test(NAME test_d3d11 COMMAND test_d3d11)
  set_tests_properties(test_d3d11 PROPERTIES TIMEOUT 120)
endif()
if(MSVC)
  # runtime/src/d3d11_abi.h against the Windows SDK's d3d11.h / dxgi1_6.h (the
  # runtime does not use llvm-mingw's Wine-derived ones); compile-time checks, MSVC/clang-cl only
  add_executable(test_d3d11_abi runtime/tests/test_d3d11_abi.c)
  target_include_directories(test_d3d11_abi PRIVATE runtime/src)
  add_test(NAME test_d3d11_abi COMMAND test_d3d11_abi)
endif()

add_executable(test_kbm runtime/tests/test_kbm.c runtime/tests/stub_funcs.c)
target_link_libraries(test_kbm PRIVATE sh4rt)
add_test(NAME test_kbm COMMAND test_kbm)

add_executable(test_titlereset runtime/tests/test_titlereset.c runtime/tests/stub_funcs.c)
target_link_libraries(test_titlereset PRIVATE sh4rt)
add_test(NAME test_titlereset COMMAND test_titlereset)

add_executable(test_menujump runtime/tests/test_menujump.c runtime/tests/stub_funcs.c)
target_link_libraries(test_menujump PRIVATE sh4rt)
add_test(NAME test_menujump COMMAND test_menujump)
add_executable(test_mapzoom runtime/tests/test_mapzoom.c runtime/tests/stub_funcs.c)
target_link_libraries(test_mapzoom PRIVATE sh4rt)
add_test(NAME test_mapzoom COMMAND test_mapzoom)
add_executable(test_minigame runtime/tests/test_minigame.c runtime/tests/stub_funcs.c)
target_link_libraries(test_minigame PRIVATE sh4rt)
add_test(NAME test_minigame COMMAND test_minigame)
# bug reports: path redaction, system.txt formatters, the PNG encoder
add_executable(test_bugreport runtime/tests/test_bugreport.c runtime/tests/stub_funcs.c)
target_link_libraries(test_bugreport PRIVATE sh4rt)
add_test(NAME test_bugreport COMMAND test_bugreport)
# save states: the quick-save backup rotation and its failure paths
add_executable(test_savestate runtime/tests/test_savestate.c runtime/tests/stub_funcs.c)
target_link_libraries(test_savestate PRIVATE sh4rt)
add_test(NAME test_savestate COMMAND test_savestate)
# disc images: malformed .gdi, .cue and .chd files are refused cleanly (synthetic files in the build dir)
add_executable(test_discimg runtime/tests/test_discimg.c runtime/tests/stub_funcs.c)
target_link_libraries(test_discimg PRIVATE sh4rt)
add_test(NAME test_discimg COMMAND test_discimg)
# the installed game data reads byte for byte what the disc image reads: a
# synthetic image always, the player's disc (every sector, .gdi and a .cue
# beside it) when extracted/disc_image.txt names one (else SKIP); writes
# about 1.2 GB into the build dir for a moment
add_executable(test_discdata runtime/tests/test_discdata.c runtime/tests/stub_funcs.c)
target_link_libraries(test_discdata PRIVATE sh4rt)
add_test(NAME test_discdata COMMAND test_discdata "${CMAKE_BINARY_DIR}" WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
set_tests_properties(test_discdata PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
# the session log keeps writing its file while the original output never reads
add_executable(test_logfile runtime/tests/test_logfile.c runtime/tests/stub_funcs.c)
target_link_libraries(test_logfile PRIVATE sh4rt)
add_test(NAME test_logfile COMMAND test_logfile)
set_tests_properties(test_logfile PROPERTIES TIMEOUT 120)
# the installer's build-cache clear: path refusals (roots, profile, LOCALAPPDATA),
# the launcher's folder kept, junctions removed as links (scratch folders in the build dir)
if(WIN32)
  add_executable(test_setup_cache tools/setup/test_cacheclean.c tools/setup/cacheclean.c tools/setup/util.c)
  target_include_directories(test_setup_cache PRIVATE tools/setup)
  target_compile_definitions(test_setup_cache PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(test_setup_cache PRIVATE bcrypt)
  add_test(NAME test_setup_cache COMMAND test_setup_cache "${CMAKE_BINARY_DIR}/test_setup_cache")
  # the installer's VMU-icon-to-ICO converter and icon locator, on a made-up
  # icon and a synthetic boot file (no game data)
  add_executable(test_setup_vmuicon tools/setup/test_vmuicon.c tools/setup/vmuicon.c tools/setup/miniz_setup.c)
  target_include_directories(test_setup_vmuicon PRIVATE tools/setup ${LIBCHDR_INCLUDES})
  target_compile_definitions(test_setup_vmuicon PRIVATE _CRT_SECURE_NO_WARNINGS)
  add_test(NAME test_setup_vmuicon COMMAND test_setup_vmuicon)
  # the setup window's install folder checks, in-place detection, the
  # Installed apps entry's values and the uninstall's keep-saves selection
  # (scratch folders in the build dir; no registry, no shortcuts)
  add_executable(test_setup_install tools/setup/test_install.c tools/setup/install.c tools/setup/util.c)
  target_include_directories(test_setup_install PRIVATE tools/setup)
  target_compile_definitions(test_setup_install PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
  target_link_libraries(test_setup_install PRIVATE bcrypt shell32 ole32 advapi32)
  add_test(NAME test_setup_install COMMAND test_setup_install "${CMAKE_BINARY_DIR}/test_setup_install")
endif()
# the installer's disc and game-data paths (review 4 A-2, A-3, A-7) on a
# synthetic disc, with a stand-in for the built game (no game data, no compiler,
# no network; everything under the build dir)
if(WIN32 AND TARGET stillbleed-setup AND ILLBLEED_PYTHON)
  add_executable(test_setup_fakegame tools/setup/test_fakegame.c)
  target_compile_definitions(test_setup_fakegame PRIVATE _CRT_SECURE_NO_WARNINGS)
  add_test(NAME test_setup_flow
           COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/setup/test_setup_flow.py"
                   --setup $<TARGET_FILE:stillbleed-setup> --fakegame $<TARGET_FILE:test_setup_fakegame>
                   --work "${CMAKE_BINARY_DIR}/test_setup_flow")
  set_tests_properties(test_setup_flow PROPERTIES TIMEOUT 600)
  # STILLBLEED.exe --apply-update (the in-game updater's install: backup, the new
  # setup, the swap, the check, the rollback) with a stand-in setup, on a made-up install
  if(TARGET STILLBLEED)
    add_executable(test_setup_fakesetup tools/setup/test_fakesetup.c)
    target_compile_definitions(test_setup_fakesetup PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(MINGW)
      target_link_options(test_setup_fakesetup PRIVATE -municode)   # wmain
    endif()
    add_test(NAME test_apply_update
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/updater/test_apply_update.py"
                     --stub $<TARGET_FILE:STILLBLEED> --fakesetup $<TARGET_FILE:test_setup_fakesetup>
                     --work "${CMAKE_BINARY_DIR}/test_apply_update")
    set_tests_properties(test_apply_update PROPERTIES TIMEOUT 300)
    # STILLBLEED.exe --headless --install-dir / --uninstall (the setup window's
    # flows without a window): a copy into another folder, shortcuts, the
    # Installed apps entry (a test key under HKCU, removed again), the update
    # of an install, the uninstall keeping or deleting the saves (the window's
    # pages as PNGs: STILLBLEED.exe --ui-shot <dir>, by hand; it opens windows)
    add_test(NAME test_install_flow
             COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/setup/test_install_flow.py"
                     --stub $<TARGET_FILE:STILLBLEED> --fakesetup $<TARGET_FILE:test_setup_fakesetup>
                     --work "${CMAKE_BINARY_DIR}/test_install_flow")
    set_tests_properties(test_install_flow PROPERTIES TIMEOUT 300)
  endif()
endif()
# the release gate's and make_release's own checks (review 4 A-7, A-8, A-9):
# the disc choice, link removal, promote's order, the release folder check,
# the commit in the build info; no build, everything under the build dir
if(WIN32 AND ILLBLEED_PYTHON)
  add_test(NAME test_gate
           COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/gate/test_gate.py"
                   --work "${CMAKE_BINARY_DIR}/test_gate" --cmake "${CMAKE_COMMAND}")
  set_tests_properties(test_gate PROPERTIES TIMEOUT 120)
endif()

# ---- translated gdFs against the GD-ROM HLE (links the game's generated
#      objects; args: <1ST_READ.BIN> [disc.gdi] [extracted/files]; SKIPs (77)
#      without a disc image) ----
if(NOT SH4RT_TESTS_ONLY)
  add_executable(test_gdfs runtime/tests/test_gdfs.c $<TARGET_OBJECTS:illbleed_gen>)
  target_include_directories(test_gdfs PRIVATE "${GEN_DIR}")
  target_link_libraries(test_gdfs PRIVATE sh4rt)
  add_test(NAME test_gdfs COMMAND test_gdfs "${CMAKE_SOURCE_DIR}/extracted/files/1ST_READ.BIN" ""
           "${CMAKE_SOURCE_DIR}/extracted/files")
  set_tests_properties(test_gdfs PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600)
endif()

# ---- ARM7 (AICA sound CPU) interpreter test ----
add_executable(test_arm7 runtime/tests/test_arm7.c runtime/tests/stub_funcs.c)
target_link_libraries(test_arm7 PRIVATE sh4rt)
add_test(NAME test_arm7 COMMAND test_arm7)
# ARM7 translation vs interpreter (and the lockstep check) on a synthetic
# program, generated and translated at build time (no game data)
set(_arm7x_t "${CMAKE_BINARY_DIR}/arm7x/arm7x_test")
add_custom_command(OUTPUT "${_arm7x_t}_image.c"
  COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/tests/arm7x/make_test_image.py" "${_arm7x_t}.bin" "${_arm7x_t}_entries.txt"
  COMMAND "${ILLBLEED_PYTHON}" -I "${CMAKE_SOURCE_DIR}/recomp/arm7_recomp.py" --raw --drv "${_arm7x_t}.bin"
          --entries "${_arm7x_t}_entries.txt" --out "${_arm7x_t}_image.c" --symbol arm7x_test_image
  DEPENDS "${CMAKE_SOURCE_DIR}/tests/arm7x/make_test_image.py" "${CMAKE_SOURCE_DIR}/recomp/arm7_recomp.py"
  COMMENT "Translating the ARM7 test program")
add_executable(test_arm7x runtime/tests/test_arm7x.c "${_arm7x_t}_image.c" runtime/tests/stub_funcs.c)
target_include_directories(test_arm7x PRIVATE runtime/src)
target_link_libraries(test_arm7x PRIVATE sh4rt)
add_test(NAME test_arm7x COMMAND test_arm7x)
# AICA registers/timers/voices + MANATEE.DRV boot on the ARM7 (exits 77, skipped, without the file)
add_executable(test_aica runtime/tests/test_aica.c runtime/tests/stub_funcs.c)
target_link_libraries(test_aica PRIVATE sh4rt)
add_test(NAME test_aica COMMAND test_aica "${CMAKE_SOURCE_DIR}/extracted/files/AMAZON/MANATEE.DRV")
set_tests_properties(test_aica PROPERTIES SKIP_RETURN_CODE 77)
# menu sounds (ui_sound.h): the built-in set, the mix, the volume, the off
# setting, the SAMPLE.MLT parser (the player's file when there is one)
add_executable(test_ui_sound runtime/tests/test_ui_sound.c runtime/tests/stub_funcs.c)
target_include_directories(test_ui_sound PRIVATE runtime/src)
target_link_libraries(test_ui_sound PRIVATE sh4rt)
add_test(NAME test_ui_sound COMMAND test_ui_sound "${CMAKE_SOURCE_DIR}/extracted/files/AMAZON/SAMPLE.MLT")
set_tests_properties(test_ui_sound PROPERTIES SKIP_RETURN_CODE 77)   # no extracted disc: the built-in part passed

# ---- PowerVR2: TA decoder, render list, software rasteriser, framebuffer/scan-out ----
add_executable(test_ta runtime/tests/test_ta.c runtime/tests/stub_funcs.c)
target_link_libraries(test_ta PRIVATE sh4rt)
add_test(NAME test_ta COMMAND test_ta)
# texture decoder: per-format fast loops vs the per-texel reference on random
# VRAM, every format; VRAM write generations
add_executable(test_texdecode runtime/tests/test_texdecode.c runtime/tests/stub_funcs.c)
target_link_libraries(test_texdecode PRIVATE sh4rt)
add_test(NAME test_texdecode COMMAND test_texdecode)
# display modes: mode choice, automatic internal resolution, Alt+Enter and the
# windowed / borderless / exclusive state machine with fake display operations
add_executable(test_display runtime/tests/test_display.c runtime/src/display_modes.c)
target_include_directories(test_display PRIVATE runtime/include)
add_test(NAME test_display COMMAND test_display)
# GPU (Vulkan) vs software backend on test_ta's scenes, saved as render lists
# by test_ta; SKIPs (passes) without a Vulkan 1.3 device.  Also takes
# directories of game render lists (ILLBLEED_RLIST_DUMP) by hand.
add_executable(test_gpu runtime/tests/test_gpu.c runtime/tests/stub_funcs.c)
target_link_libraries(test_gpu PRIVATE sh4rt)
add_test(NAME test_ta_rlists COMMAND test_ta --rlist-dir "${CMAKE_BINARY_DIR}/ta_rlists")
set_tests_properties(test_ta_rlists PROPERTIES FIXTURES_SETUP ta_rlists)
add_test(NAME test_gpu COMMAND test_gpu --check "${CMAKE_BINARY_DIR}/ta_rlists")
set_tests_properties(test_gpu PROPERTIES FIXTURES_REQUIRED ta_rlists SKIP_RETURN_CODE 77)
add_test(NAME test_gpu_synthetic COMMAND test_gpu --check --synthetic --out "${CMAKE_BINARY_DIR}/gpu_synthetic")
set_tests_properties(test_gpu_synthetic PROPERTIES SKIP_RETURN_CODE 77)
# the per-pixel lists grow when the old and the new buffer never fit at once
# (pvr_vk.c oit_ensure's test hook): the old one is freed, the new size made
# alone, and the synthetic translucency scenes still match their oracle
add_test(NAME test_gpu_oit_grow_alone COMMAND test_gpu --check --synthetic --out "${CMAKE_BINARY_DIR}/gpu_oit_grow_alone")
set_tests_properties(test_gpu_oit_grow_alone PROPERTIES SKIP_RETURN_CODE 77 ENVIRONMENT "ILLBLEED_VK_TEST_OIT_GROW_FAIL=1"
                     PASS_REGULAR_EXPRESSION "per-pixel lists of [0-9]+ fragments made after the old"
                     FAIL_REGULAR_EXPRESSION "cannot allocate per-pixel lists;translucency dropped;[1-9][0-9]* failures")
# the presenter's display gamma: shader = table, identity (bit-identical) at 1.00
add_test(NAME test_gpu_present COMMAND test_gpu --present)
set_tests_properties(test_gpu_present PROPERTIES SKIP_RETURN_CODE 77)

# ---- SH-4 interpreter fallback (own function table, no stub_funcs.c) ----
add_executable(test_interp runtime/tests/test_interp.c)
target_link_libraries(test_interp PRIVATE sh4rt)
add_test(NAME test_interp COMMAND test_interp)
# ---- shadow checker on store-queue code: faithful and faulty translated twins,
#      the ILLBLEED_SHADOW_FAULT=sq positive control, replay (own function table) ----
add_executable(test_shadow runtime/tests/test_shadow.c)
target_link_libraries(test_shadow PRIVATE sh4rt)
add_test(NAME test_shadow COMMAND test_shadow "${CMAKE_BINARY_DIR}/test_shadow_out")
endif()   # NOT SH4RT_PREBUILT

# The tests that start the game or run its translated code with the runtime
# are headless by themselves: a plain `ctest` (no variables set by hand) never
# opens a window, polls the pad or keyboard, or opens the sound device.  Their
# scripts may set more (golden.py starts from an ILLBLEED_-free environment).
# The other tests are left alone on purpose: test_kbm, test_padcombo and the
# like check host-input and window behaviour that these variables turn off,
# and set what they need themselves (test_maple, test_aica).
set(ILLBLEED_HEADLESS_ENV "ILLBLEED_WINDOW=0;ILLBLEED_HOST_INPUT=0;ILLBLEED_AUDIO=null")
foreach(_t golden_boot_to_gameplay savestate_roundtrip quickmenu_equiv quickmenu_keys headless_no_window vmucards_save_b1 test_gdfs)
  if(TEST ${_t})
    set_property(TEST ${_t} APPEND PROPERTY ENVIRONMENT ${ILLBLEED_HEADLESS_ENV})
  endif()
endforeach()
