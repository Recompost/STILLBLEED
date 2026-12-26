# dc-runtime's CMake package: everything a game build shares.
#
# A game's CMakeLists.txt declares the game and calls these (docs/DEVELOPING.md,
# "Building a game with dc-runtime"):
#
#   project(<anything> LANGUAGES C CXX)
#   include(<dc-runtime>/cmake/dcrt.cmake)
#   dcrt_runtime(GAME d2 CONFIG_DIR ${CMAKE_SOURCE_DIR}/config/d2
#                SOURCE_DIRS ${CMAKE_SOURCE_DIR}/runtime/src
#                INCLUDE_DIRS ${CMAKE_SOURCE_DIR}/runtime/include
#                PACKAGE_JSON ${CMAKE_SOURCE_DIR}/config/package.json)
#   dcrt_add_game_executable(<game> GEN_DIR ${GEN_DIR})
#   ... the game's own tests ...
#   dcrt_runtime_tests()
#   dcrt_headless_tests(<the game's tests that start the game>)
#
# Everything runs in the caller's directory (include and macros, never
# add_subdirectory), so the object files, archive members and link lines are
# the ones a single CMakeLists.txt gave: the libraries and the exe stay byte
# for byte the same (reproducible builds, lesson "Reproducible builds").
#
# Variables a game may read after dcrt_runtime(): RT (this checkout),
# SH4RT_INCLUDE_DIRS, SH4RT_SRC_DIRS (the runtime's and the game's),
# DCRT_PYTHON, DCRT_HEADLESS_ENV, DCRT_EXTRACTED_DIR, GAME_CONFIG_DIR.
# The build settings are DCRT_PGO, DCRT_LTO, DCRT_SDL2, DCRT_VERSION, DCRT_COMMIT
# and DCRT_UPDATER_TEST; the names they had before still work (dcrt_names.cmake).

if(NOT DEFINED DC_RUNTIME_DIR)
  get_filename_component(DC_RUNTIME_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
endif()
set(RT "${DC_RUNTIME_DIR}")
include("${CMAKE_CURRENT_LIST_DIR}/dcrt_names.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/arm7_driver.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/dcrt_tests.cmake")

# The runtime's and the game's files of one kind as one list in the order a
# single folder had (by file name), so the libraries' members, and the exe,
# are laid out as before the split
function(sh4rt_glob_by_name out)
  set(_keyed "")
  foreach(_pat ${ARGN})
    file(GLOB _found CONFIGURE_DEPENDS "${_pat}")
    foreach(_f ${_found})
      get_filename_component(_n "${_f}" NAME)
      list(APPEND _keyed "${_n} ${_f}")
    endforeach()
  endforeach()
  list(SORT _keyed)
  set(_files "")
  foreach(_k ${_keyed})
    string(FIND "${_k}" " " _sp)
    math(EXPR _sp "${_sp} + 1")
    string(SUBSTRING "${_k}" ${_sp} -1 _f)
    list(APPEND _files "${_f}")
  endforeach()
  set(${out} "${_files}" PARENT_SCOPE)
endfunction()

# dcrt_runtime(
#   [GAME <id>]              the game GEN_DIR was translated for (recomp.py --game;
#                            version.cmake, the ARM7 driver check's message)
#   [CONFIG_DIR <dir>]       the game's config: arm7_driver.txt, arm7_entries.txt.
#                            Without it (the runtime alone) no driver is named and
#                            the ARM7 is interpreted
#   [SOURCE_DIRS <dir>...]   the game's runtime/src: its *.c go into sh4rt and its
#                            *.cpp into the overlay, ordered with the runtime's by
#                            file name
#   [INCLUDE_DIRS <dir>...]  the game's runtime/include
#   [EXTRACTED_DIR <dir>]    the game's extracted disc (default ${CMAKE_SOURCE_DIR}/extracted)
#   [VERSION_SOURCE_DIR <dir>] the repository whose version is baked in (default
#                            ${CMAKE_SOURCE_DIR})
#   [PACKAGE_JSON <file>]    the game's package descriptor: its own setup and stub
#                            (game-setup, game-stub) with its names
#   [NO_GAME]                this repository's own build (its CMakeLists.txt) only:
#                            SOURCE_DIRS is runtime/nogame (an empty registry), and
#                            the runtime tests leave out what is about a game)
# Builds: sh4_flags, sh4rt, sh4rt_main, dcrt_overlay, dcrt_arm7x,
# dcrt_manifest, the version, the prebuilt-runtime package, and the
# installer (dcrt-setup, dcrt-stub, their -hooks test copies).
macro(dcrt_runtime)
  cmake_parse_arguments(DCRT "NO_GAME" "GAME;CONFIG_DIR;EXTRACTED_DIR;VERSION_SOURCE_DIR;PACKAGE_JSON"
                        "SOURCE_DIRS;INCLUDE_DIRS" ${ARGN})
  if(NOT DCRT_EXTRACTED_DIR)
    set(DCRT_EXTRACTED_DIR "${CMAKE_SOURCE_DIR}/extracted")
  endif()
  if(NOT DCRT_VERSION_SOURCE_DIR)
    set(DCRT_VERSION_SOURCE_DIR "${CMAKE_SOURCE_DIR}")
  endif()
  set(GAME_CONFIG_DIR "${DCRT_CONFIG_DIR}")
  set(SH4RT_INCLUDE_DIRS "${RT}/runtime/include" ${DCRT_INCLUDE_DIRS})
  set(SH4RT_SRC_DIRS "${RT}/runtime/src" ${DCRT_SOURCE_DIRS})
  set(_dcrt_c_globs "")
  set(_dcrt_cpp_globs "")
  set(_dcrt_h_globs "")
  foreach(_d ${SH4RT_SRC_DIRS})
    list(APPEND _dcrt_c_globs "${_d}/*.c")
    list(APPEND _dcrt_cpp_globs "${_d}/*.cpp")
  endforeach()
  foreach(_d ${SH4RT_INCLUDE_DIRS})
    list(APPEND _dcrt_h_globs "${_d}/*.h")
  endforeach()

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

  if(NINTENDO_SWITCH)
    # newlib hides its POSIX calls (fseeko, fileno, ...) under -std=c11
    target_compile_definitions(sh4_flags INTERFACE _GNU_SOURCE)
  endif()

  # ---- reproducible output: the same sources and toolchain give the same exe ----
  # No link timestamp in the PE header, and no build-directory paths in any
  # __FILE__ string (the installer checks the player's exe against a known hash).
  if(CMAKE_C_COMPILER_ID MATCHES "Clang")
    if(MSVC)
      # the runtime submodule maps to "." as well (its files keep the names they had
      # before the split: ./runtime/src/x.c); clang tries the longest prefix first
      add_compile_options(/Brepro "/clang:-ffile-prefix-map=${CMAKE_SOURCE_DIR}=."
                          "/clang:-ffile-prefix-map=${CMAKE_BINARY_DIR}=." "/clang:-ffile-prefix-map=${RT}=.")
      add_link_options(/Brepro)
    else()
      add_compile_options("-ffile-prefix-map=${CMAKE_SOURCE_DIR}=." "-ffile-prefix-map=${CMAKE_BINARY_DIR}=."
                          "-ffile-prefix-map=${RT}=.")
    endif()
  endif()
  if(MINGW)
    add_link_options(-Wl,--no-insert-timestamp)
  endif()

  # ---- optional profile-guided optimisation and ThinLTO (clang-cl or llvm-mingw) ----
  # DCRT_PGO=GEN builds an instrumented exe (run it with LLVM_PROFILE_FILE
  # set, merge with llvm-profdata); DCRT_PGO=<file.profdata> uses a merged
  # profile; DCRT_LTO=ON links with ThinLTO (lld-link / ld.lld).  None of them
  # changes behaviour: FP flags above are untouched (tools/pgo_build.py).
  dcrt_setting(DCRT_PGO OLD ILLBLEED_PGO DEFAULT "")   # GEN, or a .profdata file to optimise with
  # the updater's test hook (DCRT_UPDATE_TEST_API, a local origin; DCRT_UPDATE_TEST_STATE)
  # in the whole runtime: for overlay screenshots of the update states only.  Never for a game or a release:
  # test_updater has it on its own, and ctest updater_no_test_hook checks the game is built without it.
  dcrt_setting(DCRT_UPDATER_TEST OLD STILLBLEED_UPDATER_TEST DEFAULT OFF)
  dcrt_setting(DCRT_LTO OLD ILLBLEED_LTO DEFAULT OFF)
  # The profile's content is part of every command line: objects do not depend on
  # the file otherwise, and a new profile left old ones in place, which the
  # link-time optimiser refuses ("conflicting ProfileSummary").
  set(_pgo_id "")
  if(DCRT_PGO AND NOT DCRT_PGO STREQUAL "GEN")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${DCRT_PGO}")
    file(SHA256 "${DCRT_PGO}" _pgo_id)
    string(SUBSTRING "${_pgo_id}" 0 12 _pgo_id)
    set(_pgo_id "-DDCRT_PROFILE_${_pgo_id}")
  endif()
  if(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
    set(_pgo_c "")
    if(DCRT_PGO STREQUAL "GEN")
      set(_pgo_c /clang:-fprofile-instr-generate)
      execute_process(COMMAND "${CMAKE_C_COMPILER}" /clang:-print-resource-dir
                      OUTPUT_VARIABLE _res OUTPUT_STRIP_TRAILING_WHITESPACE)
      link_libraries("${_res}/lib/windows/clang_rt.profile-x86_64.lib")
    elseif(DCRT_PGO)
      set(_pgo_c "/clang:-fprofile-instr-use=${DCRT_PGO}" -Wno-profile-instr-unprofiled
                 -Wno-profile-instr-out-of-date -Wno-backend-plugin ${_pgo_id})
    endif()
    if(DCRT_LTO)
      list(APPEND _pgo_c -flto=thin)
      add_link_options(/opt:lldltojobs=6)
    endif()
    if(_pgo_c)
      target_compile_options(sh4_flags INTERFACE ${_pgo_c})
      set(DCRT_EXTRA_CXX ${_pgo_c})
    endif()
  elseif(CMAKE_C_COMPILER_ID MATCHES "Clang")
    # GNU-driver clang (llvm-mingw): the same options in GNU spelling
    set(_pgo_c "")
    if(DCRT_PGO STREQUAL "GEN")
      set(_pgo_c -fprofile-instr-generate)
      add_link_options(-fprofile-instr-generate)
    elseif(DCRT_PGO)
      set(_pgo_c "-fprofile-instr-use=${DCRT_PGO}" -Wno-profile-instr-unprofiled
                 -Wno-profile-instr-out-of-date -Wno-backend-plugin ${_pgo_id})
    endif()
    if(DCRT_LTO)
      list(APPEND _pgo_c -flto=thin)
      add_link_options(-flto=thin -Wl,--thinlto-jobs=6)
    endif()
    if(_pgo_c)
      target_compile_options(sh4_flags INTERFACE ${_pgo_c})
      set(DCRT_EXTRA_CXX ${_pgo_c})
    endif()
  endif()

  # ---- prebuilt runtime (optional) ----
  # SH4RT_PREBUILT=<dir> links the game against a runtime built elsewhere:
  # <dir>/lib (sh4rt, sh4rt_main, dcrt_overlay archives) and <dir>/include,
  # as written by  cmake --install <runtime build> --component sh4rt --prefix <dir>.
  # Only the game-derived code is compiled here then: the translated game
  # (GEN_DIR) and the translated ARM7 driver.  The archives hold no game data.
  set(SH4RT_PREBUILT "" CACHE PATH "Prebuilt runtime directory (lib/ + include/); empty: build the runtime")
  if(WIN32)
    # the runtime's #pragma comment(lib) libraries, named for linkers that ignore it (mingw)
    # advapi32, shell32: bug reports (registry, opening the issue form)
    # winhttp, bcrypt: the updater (runtime/src/updater.c: HTTPS, SHA-256)
    # dwmapi: the display clock (runtime/src/display_clock.c: sync to display)
    set(SH4RT_SYSLIBS ole32 winmm dbghelp advapi32 shell32 winhttp bcrypt dwmapi)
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
    if(NOT SH4RT_PREBUILT_LTO STREQUAL "${DCRT_LTO}")
      message(WARNING "the prebuilt runtime was built with DCRT_LTO=${SH4RT_PREBUILT_LTO}, this build has ${DCRT_LTO}")
    endif()
  endif()

  # ---- runtime ----
  # Every runtime/src/*.c except main.c goes into the library, so new device
  # modules need no CMake edits (re-run configure to pick them up).  main.c is
  # its own small library (sh4rt_main), so the game executable is only the
  # translated code plus libraries.
  sh4rt_glob_by_name(SH4RT_SOURCES ${_dcrt_c_globs})
  list(FILTER SH4RT_SOURCES EXCLUDE REGEX ".*/main\\.c$")
  if(NINTENDO_SWITCH)
    # docs/PORTABILITY.md step 5: the software renderer first; the Vulkan
    # renderer (and the overlay, C++ on Win32 + Vulkan) are Windows-only for now
    list(FILTER SH4RT_SOURCES EXCLUDE REGEX ".*/pvr_vk\\.c$")
  endif()
  # The ARM7 sound driver, translated to C at build time from the user's game
  # files (recomp/arm7_recomp.py; runtime/include/arm7x.h).  Without the file
  # the generated image is empty and the ARM7 is interpreted.  It is game-derived,
  # so it is its own library (dcrt_arm7x), never part of sh4rt.
  dcrt_find_python()
  # The game's driver is named in <game config>/arm7_driver.txt (a path under
  # extracted/files/: Illbleed AMAZON/MANATEE.DRV, another game DOLPHIN.DRV); a driver of
  # another name fails here (cmake/arm7_driver.cmake: a another game build once picked
  # Illbleed's MANATEE.DRV without a word).
  if(GAME_CONFIG_DIR)
    arm7_driver_want("${GAME_CONFIG_DIR}" _arm7_want)
    set(ARM7_DRIVER "${DCRT_EXTRACTED_DIR}/files/${_arm7_want}" CACHE FILEPATH
        "ARM7 sound driver translated at build time (interpreted only if missing)")
    arm7_driver_check("${GAME_CONFIG_DIR}" "${ARM7_DRIVER}" "${DCRT_GAME}")
    set(ARM7_ENTRIES "${GAME_CONFIG_DIR}/arm7_entries.txt" CACHE FILEPATH
        "The driver's entry points behind indirect jumps (another game: config/d2/arm7_entries.txt)")
  else()
    # the runtime alone: no game, no driver (an empty image; the ARM7 is interpreted)
    set(ARM7_DRIVER "${CMAKE_BINARY_DIR}/arm7x/no_driver.bin" CACHE FILEPATH
        "ARM7 sound driver translated at build time (interpreted only if missing)")   # (a file that is never there)
    set(ARM7_ENTRIES "${CMAKE_BINARY_DIR}/arm7x/no_entries.txt" CACHE FILEPATH
        "The driver's entry points behind indirect jumps")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/arm7x")
    if(NOT EXISTS "${ARM7_ENTRIES}")
      file(WRITE "${ARM7_ENTRIES}" "# no game: no ARM7 driver\n")
    endif()
  endif()
  if(NOT EXISTS "${ARM7_DRIVER}" AND NOT SH4RT_TESTS_ONLY)
    message(WARNING "ARM7_DRIVER=${ARM7_DRIVER} does not exist: the sound driver will only be interpreted "
                    "(slower; arm7x logs 0 of 0 chunks valid)")
  endif()
  set(ARM7X_SRC "${CMAKE_BINARY_DIR}/arm7x/arm7x_driver.c")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/arm7x")
  set(_arm7x_deps "${RT}/recomp/arm7_recomp.py" "${ARM7_ENTRIES}")
  if(EXISTS "${ARM7_DRIVER}")
    list(APPEND _arm7x_deps "${ARM7_DRIVER}")
  endif()
  add_custom_command(OUTPUT "${ARM7X_SRC}"
    COMMAND "${DCRT_PYTHON}" -I "${RT}/recomp/arm7_recomp.py" --drv "${ARM7_DRIVER}"
            --entries "${ARM7_ENTRIES}" --out "${ARM7X_SRC}"
    DEPENDS ${_arm7x_deps}
    COMMENT "Translating the ARM7 sound driver")
  add_library(dcrt_arm7x STATIC "${ARM7X_SRC}")
  target_link_libraries(dcrt_arm7x PRIVATE sh4_flags)
  if(SH4RT_PREBUILT)
    target_include_directories(dcrt_arm7x PRIVATE "${SH4RT_PREBUILT}/include")
  else()
    target_include_directories(dcrt_arm7x PRIVATE ${SH4RT_INCLUDE_DIRS} ${SH4RT_SRC_DIRS})
  endif()

  # the UTF-8 process code page manifest (runtime/src/utf8.rc, review M2) for
  # the game and its setup; the prebuilt runtime ships it as
  # lib/game_manifest.o for the installer's link of the player's build
  if(WIN32)
    add_library(dcrt_manifest OBJECT ${RT}/runtime/src/utf8.rc)
  endif()
  if(SH4RT_PREBUILT)
    set(_pkg_libs sh4rt sh4rt_main)
    if(WIN32)
      list(APPEND _pkg_libs dcrt_overlay)
    endif()
    foreach(_lib ${_pkg_libs})
      string(REPLACE dcrt_overlay game_overlay _libfile "${_lib}")   # (its file name, as below)
      set(_f "${SH4RT_PREBUILT}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}${_libfile}${CMAKE_STATIC_LIBRARY_SUFFIX}")
      if(NOT EXISTS "${_f}")
        message(FATAL_ERROR "prebuilt runtime: ${_f} is missing")
      endif()
      add_library(${_lib} STATIC IMPORTED)
      set_target_properties(${_lib} PROPERTIES IMPORTED_LOCATION "${_f}")
    endforeach()
    set_target_properties(sh4rt PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${SH4RT_PREBUILT}/include")
    target_link_libraries(sh4rt INTERFACE sh4_flags dcrt_arm7x ${SH4RT_PREBUILT_SYSLIBS})
    if(WIN32)
      target_link_libraries(sh4rt INTERFACE dcrt_overlay)
      target_link_libraries(dcrt_overlay INTERFACE ${SH4RT_PREBUILT_OVERLAY_SYSLIBS})
    endif()
    target_link_libraries(sh4rt_main INTERFACE sh4rt)
  else()
    _dcrt_build_runtime()
    _dcrt_setup_targets()
  endif()   # SH4RT_PREBUILT
  if(MINGW)
    # self-contained exe: libc++ and libunwind linked in (only system DLLs and the UCRT)
    add_link_options(-static)
  endif()
  enable_testing()
endmacro()

# sh4rt, sh4rt_main, dcrt_overlay, the version and the prebuilt-runtime
# package (dcrt_runtime without SH4RT_PREBUILT)
macro(_dcrt_build_runtime)
  # The game's version (git describe; bug reports, runtime/include/bugreport.h),
  # regenerated at every build, rewritten only when it changes (cmake/version.cmake).
  dcrt_setting(DCRT_VERSION OLD STILLBLEED_VERSION DEFAULT "")   # version text to bake in instead of git describe
  dcrt_setting(DCRT_COMMIT OLD STILLBLEED_COMMIT DEFAULT "")     # the commit to record instead of git rev-parse (a release build passes it)
  set(VERSION_SRC "${CMAKE_BINARY_DIR}/version/dcrt_version.c")
  # What the build is (the [game] log line, a bug report's system.txt, and the
  # exe's bytes as "SH4RT-BUILD: ...", which tools/game2_package.py and the play-test
  # gate read): the toolchain, ThinLTO, and the PGO profile by the first 8 hex of
  # its SHA-256 (never its path).
  if(MINGW)
    set(_flavor "llvm-mingw ${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}")
  elseif(MSVC AND CMAKE_C_COMPILER_ID STREQUAL "Clang")
    set(_flavor "clang-cl ${CMAKE_C_COMPILER_VERSION}")
  else()
    set(_flavor "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}")
  endif()
  if(DCRT_LTO)
    string(APPEND _flavor ", ThinLTO")
  else()
    string(APPEND _flavor ", no LTO")
  endif()
  if(DCRT_PGO STREQUAL "GEN")
    string(APPEND _flavor ", PGO instrumented")
  elseif(DCRT_PGO)
    file(SHA256 "${DCRT_PGO}" _flavor_pgo)
    string(SUBSTRING "${_flavor_pgo}" 0 8 _flavor_pgo)
    string(APPEND _flavor ", PGO ${_flavor_pgo}")
  else()
    string(APPEND _flavor ", no PGO")
  endif()
  add_custom_target(dcrt_version
    COMMAND "${CMAKE_COMMAND}" -DSRC=${DCRT_VERSION_SOURCE_DIR} -DOUT=${VERSION_SRC} "-DOVERRIDE=${DCRT_VERSION}"
            "-DGAME=${DCRT_GAME}" "-DCOMMIT=${DCRT_COMMIT}" "-DFLAVOR=${_flavor}"
            -P "${RT}/cmake/version.cmake"
    BYPRODUCTS "${VERSION_SRC}"
    COMMENT "The game's version")
  # libchdr (BSD-3, third_party/libchdr) for .chd images (runtime/src/discimg.c),
  # compiled into the runtime archive
  include(${RT}/third_party/libchdr/libchdr.cmake)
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
      set_source_files_properties(${RT}/runtime/src/pvr_soft.c PROPERTIES COMPILE_OPTIONS "/clang:-fno-rounding-math")
    else()
      set_source_files_properties(${RT}/runtime/src/pvr_soft.c PROPERTIES COMPILE_OPTIONS "-fno-rounding-math")
    endif()
    # ...and without the PGO profile: the training runs the Vulkan renderer, so
    # every pvr_soft.c function has a zero count and would be optimised as cold
    # (the release build's software renderer was slower than a plain build).
    # Without a profile it is optimised as in a plain build.
    if(DCRT_PGO AND NOT DCRT_PGO STREQUAL "GEN")
      if(MSVC)
        set_property(SOURCE ${RT}/runtime/src/pvr_soft.c APPEND PROPERTY COMPILE_OPTIONS "/clang:-fno-profile-instr-use")
      else()
        set_property(SOURCE ${RT}/runtime/src/pvr_soft.c APPEND PROPERTY COMPILE_OPTIONS "-fno-profile-instr-use")
      endif()
    endif()
  endif()
  add_library(sh4rt STATIC ${SH4RT_SOURCES} "${VERSION_SRC}" ${LIBCHDR_SOURCES})
  add_dependencies(sh4rt dcrt_version)
  target_compile_definitions(sh4rt PRIVATE DCRT_ENV_SHARED)   # one copy: dcrt_env.c
  target_include_directories(sh4rt PRIVATE ${RT}/third_party/libchdr/include)
  # the updater unpacks a release zip with the same miniz (runtime/src/updater.c)
  target_include_directories(sh4rt PRIVATE ${RT}/third_party/libchdr/deps/miniz-3.1.2)
  if(DCRT_UPDATER_TEST)
    target_compile_definitions(sh4rt PRIVATE DCRT_UPDATER_TEST)
  endif()
  # the translated driver resolves arm7x_builtin_image at link time (not in the archive)
  target_link_libraries(sh4rt PUBLIC dcrt_arm7x)
  add_library(sh4rt_main STATIC ${RT}/runtime/src/main.c)
  target_link_libraries(sh4rt_main PUBLIC sh4rt)
  target_compile_definitions(sh4rt_main PRIVATE DCRT_ENV_SHARED)
  target_include_directories(sh4rt PUBLIC ${SH4RT_INCLUDE_DIRS})
  target_include_directories(sh4rt PRIVATE ${SH4RT_SRC_DIRS})
  # Vulkan headers (Apache-2.0 OR MIT, third_party/vulkan) for pvr_vk.c; the
  # loader vulkan-1.dll is opened at run time, so no SDK or import library.
  target_include_directories(sh4rt PRIVATE ${RT}/third_party/vulkan/include)
  target_link_libraries(sh4rt PUBLIC sh4_flags)
  # In-game overlay menu (runtime/src/overlay*.cpp) with Dear ImGui (MIT,
  # third_party/imgui): its own library and flags.  It calls back into sh4rt
  # and sh4rt calls it (the MSVC-style linker resolves across both).
  if(WIN32)
    sh4rt_glob_by_name(OVERLAY_SOURCES ${_dcrt_cpp_globs})
    add_library(dcrt_overlay STATIC ${OVERLAY_SOURCES}
      ${RT}/third_party/imgui/imgui.cpp ${RT}/third_party/imgui/imgui_draw.cpp ${RT}/third_party/imgui/imgui_tables.cpp
      ${RT}/third_party/imgui/imgui_widgets.cpp ${RT}/third_party/imgui/backends/imgui_impl_win32.cpp
      ${RT}/third_party/imgui/backends/imgui_impl_vulkan.cpp)
    set_target_properties(dcrt_overlay PROPERTIES OUTPUT_NAME game_overlay)
    target_include_directories(dcrt_overlay PRIVATE ${SH4RT_INCLUDE_DIRS} ${SH4RT_SRC_DIRS} ${RT}/third_party/imgui ${RT}/third_party/vulkan/include)
    # the first-launch screen's update-check row (runtime/include/updater.h)
    target_compile_definitions(dcrt_overlay PRIVATE DCRT_UPDATER DCRT_ENV_SHARED)
    target_compile_definitions(dcrt_overlay PRIVATE _CRT_SECURE_NO_WARNINGS IMGUI_IMPL_VULKAN_NO_PROTOTYPES
                               IMGUI_IMPL_WIN32_DISABLE_GAMEPAD IMGUI_DISABLE_DEMO_WINDOWS NOMINMAX)
    if(MSVC)
      target_compile_options(dcrt_overlay PRIVATE $<$<CONFIG:Release>:/O2> /EHsc ${DCRT_EXTRA_CXX})
    else()
      target_compile_options(dcrt_overlay PRIVATE $<$<CONFIG:Release>:-O2> ${DCRT_EXTRA_CXX})
    endif()
    target_link_libraries(sh4rt PUBLIC dcrt_overlay)
    target_link_libraries(dcrt_overlay PUBLIC ${SH4RT_OVERLAY_SYSLIBS})
  endif()
  target_link_libraries(sh4rt PUBLIC ${SH4RT_SYSLIBS})
  # SDL2 (zlib licence) audio and pad backends (docs/PORTABILITY.md, step 4):
  # the default off Windows.  On Windows only on request, to test them before
  # the Switch: -DDCRT_SDL2=ON -DSDL2_DIR=<SDL2-devel-2.x-VC>/cmake, then
  # DCRT_AUDIO=sdl / DCRT_PAD=sdl at run time.  WASAPI and XInput stay
  # the Windows default, and a build without it is unchanged.
  if(WIN32)
    dcrt_setting(DCRT_SDL2 OLD ILLBLEED_SDL2 DEFAULT OFF)
  else()
    dcrt_setting(DCRT_SDL2 OLD ILLBLEED_SDL2 DEFAULT ON)
  endif()
  if(DCRT_SDL2)
    find_package(SDL2 REQUIRED CONFIG)
    target_compile_definitions(sh4rt PRIVATE SH4RT_HAVE_SDL2)
    target_link_libraries(sh4rt PUBLIC SDL2::SDL2)
    if(WIN32)   # SDL2.dll beside the executables of this build
      get_target_property(_sdl2_dll SDL2::SDL2 IMPORTED_LOCATION)
      if(_sdl2_dll)
        file(COPY "${_sdl2_dll}" DESTINATION "${CMAKE_BINARY_DIR}")
      endif()
    endif()
  endif()

  # the prebuilt-runtime package: cmake --install <build> --component sh4rt --prefix <dir>
  string(REPLACE ";" " " _syslibs "${SH4RT_SYSLIBS}")
  string(REPLACE ";" " " _ovlibs "${SH4RT_OVERLAY_SYSLIBS}")
  # The profile by its hash, never by its path: this file ships in the release
  # package, and a path would carry the build machine's folders and user name.
  if(DCRT_PGO STREQUAL "GEN")
    set(_pgo_rec "GEN")
  elseif(DCRT_PGO)
    file(SHA256 "${DCRT_PGO}" _pgo_sha)
    set(_pgo_rec "sha256:${_pgo_sha}")
  else()
    set(_pgo_rec "OFF")
  endif()
  file(WRITE "${CMAKE_BINARY_DIR}/sh4rt_prebuilt.cmake"
    "# written by CMakeLists.txt: what the prebuilt runtime in this directory was built with\n"
    "set(SH4RT_PREBUILT_COMPILER \"${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION} ${CMAKE_C_SIMULATE_ID}\")\n"
    "set(SH4RT_PREBUILT_LTO \"${DCRT_LTO}\")\n"
    "set(SH4RT_PREBUILT_PGO \"${_pgo_rec}\")\n"
    "set(SH4RT_PREBUILT_SYSLIBS ${_syslibs})\n"
    "set(SH4RT_PREBUILT_OVERLAY_SYSLIBS ${_ovlibs})\n")
  set(_pkg_libs sh4rt sh4rt_main)
  if(TARGET dcrt_overlay)
    list(APPEND _pkg_libs dcrt_overlay)
  endif()
  install(TARGETS ${_pkg_libs} ARCHIVE DESTINATION lib COMPONENT sh4rt)
  file(GLOB _pkg_headers ${_dcrt_h_globs})
  install(FILES ${_pkg_headers} ${RT}/runtime/src/arm7_exec.h DESTINATION include COMPONENT sh4rt)
  install(FILES "${CMAKE_BINARY_DIR}/sh4rt_prebuilt.cmake" DESTINATION . COMPONENT sh4rt)
  # the UTF-8 manifest object, for the installer's link (see dcrt_manifest)
  if(WIN32)
    install(FILES $<TARGET_OBJECTS:dcrt_manifest> DESTINATION lib RENAME game_manifest.o COMPONENT sh4rt)
  endif()
endmacro()

# ---- the release's installer (tools/setup): the setup exe (the builder
#      core, a console program) and the stub (the release's top exe, with the setup
#      window).  No game code or data in either. ----
macro(_dcrt_setup_targets)
  if(WIN32)
    set(_chdr_no_miniz ${LIBCHDR_SOURCES})
    list(FILTER _chdr_no_miniz EXCLUDE REGEX "miniz\\.c$")
    add_executable(dcrt-setup ${RT}/tools/setup/setup.c ${RT}/tools/setup/util.c ${RT}/tools/setup/cacheclean.c ${RT}/tools/setup/disc.c ${RT}/tools/setup/vmuicon.c
                   ${RT}/runtime/src/discimg.c ${RT}/runtime/src/discdata.c ${RT}/runtime/src/bugreport_fmt.c ${RT}/tools/setup/miniz_setup.c ${RT}/runtime/src/utf8.rc
                   ${_chdr_no_miniz})
    if(MSVC)
      target_link_options(dcrt-setup PRIVATE /MANIFEST:NO)   # utf8.rc carries the manifest
    endif()
    target_include_directories(dcrt-setup PRIVATE ${SH4RT_INCLUDE_DIRS} ${RT}/tools/setup ${LIBCHDR_INCLUDES})
    set_source_files_properties(${RT}/tools/setup/miniz_setup.c PROPERTIES COMPILE_OPTIONS "${LIBCHDR_COPTS}")
    target_compile_definitions(dcrt-setup PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
    target_link_libraries(dcrt-setup PRIVATE bcrypt urlmon wininet shell32 ole32)
    add_executable(dcrt-stub WIN32 ${RT}/tools/setup/stub.c ${RT}/tools/setup/util.c ${RT}/tools/setup/cacheclean.c
                   ${RT}/tools/setup/install.c ${RT}/tools/setup/theme.c ${RT}/runtime/src/bugreport_fmt.c ${RT}/tools/setup/stub.rc)
    target_include_directories(dcrt-stub PRIVATE ${RT}/tools/setup ${SH4RT_INCLUDE_DIRS})
    target_compile_definitions(dcrt-stub PRIVATE _CRT_SECURE_NO_WARNINGS UNICODE _UNICODE)
    target_link_libraries(dcrt-stub PRIVATE bcrypt comctl32 comdlg32 shell32 ole32 uxtheme dwmapi advapi32)
    if(MINGW)
      target_link_options(dcrt-stub PRIVATE -municode)
    elseif(MSVC)
      target_link_options(dcrt-stub PRIVATE /MANIFEST:NO)   # stub.rc carries the manifest
    endif()
    # The product's names (tools/setup/product.h): dcrt-setup and
    # dcrt-stub have the neutral ones (the setup tests run on them).  A game with
    # a package descriptor (dcrt_runtime PACKAGE_JSON, e.g.
    # config/<game>/package.json) also gets its own pair, game-setup and
    # game-stub, with its names (written into product_game.h) and its file
    # names (another game: its setup_exe, stub_exe); tools/make_release.py --game <game>
    # packages those.
    set_target_properties(dcrt-setup PROPERTIES OUTPUT_NAME "dcgame-setup")
    set_target_properties(dcrt-stub PROPERTIES OUTPUT_NAME "DCGame")
    set(DCRT_GAME_EXE_NAME "")
    if(DCRT_PACKAGE_JSON AND EXISTS "${DCRT_PACKAGE_JSON}")
      _dcrt_game_setup_targets("${DCRT_PACKAGE_JSON}")
    endif()
    # The setup's test hooks (DCRT_TEST_FREE_BYTES, DCRT_TEST_DATA_FAIL:
    # tests/setup/test_setup_set.py) are compiled only into test copies,
    # <setup>-hooks, built under setup-test\ with the shipped file names; the
    # shipped setups never honour them (ctest setup_no_test_hook; code review
    # another game-2b point 4).  The stubs' (DCRT_TEST_UNINSTALL_KEY,
    # DCRT_TEST_SHORTCUTS: tests/setup/test_install_flow.py) likewise:
    # <stub>-hooks under setup-test\.
    foreach(_from dcrt-setup game-setup dcrt-stub game-stub)
      if(TARGET ${_from})
        get_target_property(_win ${_from} WIN32_EXECUTABLE)
        get_target_property(_srcs ${_from} SOURCES)
        get_target_property(_incs ${_from} INCLUDE_DIRECTORIES)
        get_target_property(_defs ${_from} COMPILE_DEFINITIONS)
        get_target_property(_libs ${_from} LINK_LIBRARIES)
        get_target_property(_lopts ${_from} LINK_OPTIONS)
        get_target_property(_oname ${_from} OUTPUT_NAME)
        if(NOT _oname)
          set(_oname ${_from})
        endif()
        if(_win)
          add_executable(${_from}-hooks WIN32 ${_srcs})
        else()
          add_executable(${_from}-hooks ${_srcs})
        endif()
        target_include_directories(${_from}-hooks PRIVATE ${_incs})
        target_compile_definitions(${_from}-hooks PRIVATE SETUP_TEST_HOOKS ${_defs})
        target_link_libraries(${_from}-hooks PRIVATE ${_libs})
        if(_lopts)
          target_link_options(${_from}-hooks PRIVATE ${_lopts})
        endif()
        set_target_properties(${_from}-hooks PROPERTIES OUTPUT_NAME "${_oname}"
                              RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/setup-test")
      endif()
    endforeach()
  endif()
endmacro()

# game-setup and game-stub: copies of dcrt-setup and dcrt-stub with the
# game's names from its package descriptor (product_game.h)
macro(_dcrt_game_setup_targets _pkg_desc)
  file(READ "${_pkg_desc}" _pkg_json)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_pkg_desc}")
  set(_pkg_h "/* written by CMakeLists.txt from ${DCRT_GAME}/package.json: do not edit */\n")
  foreach(_kv "PRODUCT_NAME;name" "PRODUCT_GAME;game" "PRODUCT_DISC_DESC;disc_desc" "PRODUCT_STUB_EXE;stub_exe"
              "PRODUCT_SETUP_EXE;setup_exe" "PRODUCT_GAME_EXE;game_exe" "PRODUCT_PUBLISHER;publisher"
              "PRODUCT_DIR;dir" "PRODUCT_INSTALL_MANIFEST;install_manifest" "PRODUCT_WCLASS;window_class"
              "PRODUCT_DATA_NAME;data_name" "PRODUCT_DATA_EXTRA;data_extra" "PRODUCT_INI;ini_name"
              "PRODUCT_PIPELINES;pipelines_name" "PRODUCT_OLD_NAME;old;name" "PRODUCT_OLD_DIR;old;dir"
              "PRODUCT_OLD_STUB_EXE;old;stub_exe" "PRODUCT_OLD_SETUP_EXE;old;setup_exe"
              "PRODUCT_OLD_GAME_EXE;old;game_exe" "PRODUCT_OLD_INSTALL_MANIFEST;old;install_manifest")
    list(POP_FRONT _kv _mac)
    list(GET _kv 0 _top)
    if(_top STREQUAL "old")   # a product that never had other names leaves the key out
      string(JSON _val ERROR_VARIABLE _val_err GET "${_pkg_json}" "old")
      if(_val_err)
        continue()
      endif()
    endif()
    string(JSON _val GET "${_pkg_json}" ${_kv})
    string(APPEND _pkg_h "#define ${_mac} \"${_val}\"\n")
  endforeach()
  string(JSON _val ERROR_VARIABLE _val_err GET "${_pkg_json}" "old")
  set(DCRT_PACKAGE_HAS_OLD ON)   # (ctest test_old_names)
  if(_val_err)
    set(DCRT_PACKAGE_HAS_OLD OFF)
  endif()
  string(JSON _val GET "${_pkg_json}" "discs")
  string(APPEND _pkg_h "#define PRODUCT_DISCS ${_val}\n")
  string(JSON _val GET "${_pkg_json}" "setup_exe")
  string(REGEX REPLACE "\\.exe$" "" _val "${_val}")
  string(APPEND _pkg_h "#define PRODUCT_SETUP_CMD \"${_val}\"\n")
  string(JSON _repo GET "${_pkg_json}" "repo")
  # a placeholder repository (OWNER/...: no public repository yet) gives
  # no support link: the Installed apps entry has no URLInfoAbout
  if(_repo STREQUAL "" OR _repo MATCHES "^OWNER/")
    string(APPEND _pkg_h "#define PRODUCT_URL \"\"\n")
  else()
    string(APPEND _pkg_h "#define PRODUCT_URL \"https://github.com/${_repo}\"\n")
    string(JSON _tcrepo ERROR_VARIABLE _tcrepo_err GET "${_pkg_json}" "toolchain_repo")   # where the compiler zip is; else the game's own
    if(_tcrepo_err)
      set(_tcrepo "${_repo}")
    endif()
    string(APPEND _pkg_h "#define PRODUCT_TOOLCHAIN_REPO \"${_tcrepo}\"\n")
  endif()
  # update_repo "" (as the runtime's game_text): no update check box or question in setup
  string(JSON _upd ERROR_VARIABLE _upd_err GET "${_pkg_json}" "update_repo")
  if(NOT _upd_err AND _upd STREQUAL "")
    string(APPEND _pkg_h "#define PRODUCT_UPDATES 0\n")
  endif()
  # vmu_icon: where setup finds the game's VMU save icon (product.h): "vms" =
  # the save code's VMS descriptions (another game), else the save file name it sits in
  # front of; without the key none (the default icon)
  string(JSON _vicon ERROR_VARIABLE _vicon_err GET "${_pkg_json}" "vmu_icon")
  if(NOT _vicon_err AND _vicon STREQUAL "vms")
    string(APPEND _pkg_h "#define PRODUCT_ICON_VMS 1\n")
  elseif(NOT _vicon_err AND NOT _vicon STREQUAL "")
    string(APPEND _pkg_h "#define PRODUCT_SAVE_NAME \"${_vicon}\"\n")
  endif()
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/product")
  file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/product/product_game.h" CONTENT "${_pkg_h}")
  string(JSON _stub GET "${_pkg_json}" "stub_exe")
  string(JSON _setup GET "${_pkg_json}" "setup_exe")
  string(JSON DCRT_GAME_EXE_NAME GET "${_pkg_json}" "game_exe")
  string(REGEX REPLACE "\\.exe$" "" _stub "${_stub}")
  string(REGEX REPLACE "\\.exe$" "" _setup "${_setup}")
  foreach(_pair "game-setup;dcrt-setup" "game-stub;dcrt-stub")
    list(GET _pair 0 _t)
    list(GET _pair 1 _from)
    get_target_property(_srcs ${_from} SOURCES)
    get_target_property(_incs ${_from} INCLUDE_DIRECTORIES)
    get_target_property(_defs ${_from} COMPILE_DEFINITIONS)
    get_target_property(_libs ${_from} LINK_LIBRARIES)
    get_target_property(_lopts ${_from} LINK_OPTIONS)
    if(_t STREQUAL "game-stub")
      add_executable(${_t} WIN32 ${_srcs})
    else()
      add_executable(${_t} ${_srcs})
    endif()
    target_include_directories(${_t} PRIVATE "${CMAKE_BINARY_DIR}/product" ${_incs})
    target_compile_definitions(${_t} PRIVATE PRODUCT_GAME_HEADER ${_defs})
    target_link_libraries(${_t} PRIVATE ${_libs})
    if(_lopts)
      target_link_options(${_t} PRIVATE ${_lopts})
    endif()
  endforeach()
  set_target_properties(game-setup PROPERTIES OUTPUT_NAME "${_setup}")
  set_target_properties(game-stub PROPERTIES OUTPUT_NAME "${_stub}")
endmacro()

# dcrt_add_game_executable(<target> GEN_DIR <dir> [NRO_NAME <name>] [NRO_AUTHOR <a>] [NRO_VERSION <v>])
# The game's executable from the translated C in GEN_DIR (funcs.h, funcs_*.c,
# dispatch.c): <target>_gen (an OBJECT library, compiled once; a game's own
# tests may link $<TARGET_OBJECTS:<target>_gen>) and <target>, linked with
# sh4rt_main and sh4rt.  Sets DCRT_GAME_TARGET (ctest updater_no_test_hook
# checks that exe too).  Does nothing with SH4RT_TESTS_ONLY.
function(dcrt_add_game_executable name)
  cmake_parse_arguments(_g "" "GEN_DIR;NRO_NAME;NRO_AUTHOR;NRO_VERSION" "" ${ARGN})
  if(SH4RT_TESTS_ONLY)
    return()
  endif()
  if(NOT _g_NRO_NAME)
    set(_g_NRO_NAME "${name}")
  endif()
  if(NOT _g_NRO_AUTHOR)
    set(_g_NRO_AUTHOR "Recompost")
  endif()
  if(NOT _g_NRO_VERSION)
    set(_g_NRO_VERSION "0.0.1")
  endif()
  if(NOT EXISTS "${_g_GEN_DIR}/funcs.h")
    message(FATAL_ERROR "GEN_DIR=${_g_GEN_DIR} has no funcs.h; run the recompiler first, "
                        "pass -DGEN_DIR=<dir>, or configure with -DSH4RT_TESTS_ONLY=ON")
  endif()
  file(GLOB GEN_SOURCES CONFIGURE_DEPENDS "${_g_GEN_DIR}/*.c")
  # compiled once, linked into the game and into the game's tests that need it
  add_library(${name}_gen OBJECT ${GEN_SOURCES})
  target_include_directories(${name}_gen PRIVATE "${_g_GEN_DIR}")
  target_link_libraries(${name}_gen PRIVATE sh4rt)
  add_executable(${name} $<TARGET_OBJECTS:${name}_gen>)
  target_link_libraries(${name} PRIVATE sh4rt_main sh4rt)
  if(NINTENDO_SWITCH)
    target_link_libraries(${name} PRIVATE deko3d)   # pvr_dk.c (libdeko3d.a, in libnx's portlib folder)
  endif()
  if(NINTENDO_SWITCH)
    # homebrew .nro (docs/PORTABILITY.md step 5); run in Ryujinx with
    # Ryujinx.exe --no-gui <name>.nro
    nx_generate_nacp(${name}.nacp NAME "${_g_NRO_NAME}" AUTHOR "${_g_NRO_AUTHOR}" VERSION "${_g_NRO_VERSION}")
    nx_create_nro(${name} NACP ${name}.nacp)
  endif()
  if(WIN32)
    target_sources(${name} PRIVATE $<TARGET_OBJECTS:dcrt_manifest>)
    if(MSVC)
      target_link_options(${name} PRIVATE /MANIFEST:NO)   # utf8.rc carries the manifest
    endif()
  endif()
  set(DCRT_GAME_TARGET ${name} PARENT_SCOPE)
endfunction()

# The tests that start the game or run its translated code with the runtime
# are headless by themselves: a plain `ctest` (no variables set by hand) never
# opens a window, polls the pad or keyboard, or opens the sound device.  Their
# scripts may set more, by either name (dcrt_env.h): these are given by the old
# names on purpose, which count less, so whatever a script sets wins.
# The other tests are left alone on purpose: test_kbm, test_padcombo and the
# like check host-input and window behaviour that these variables turn off,
# and set what they need themselves (test_maple, test_aica).
set(DCRT_HEADLESS_ENV "ILLBLEED_WINDOW=0;ILLBLEED_HOST_INPUT=0;ILLBLEED_AUDIO=null")
set(ILLBLEED_HEADLESS_ENV "${DCRT_HEADLESS_ENV}")   # (the variable's old name, for a game's CMakeLists.txt)
# dcrt_headless_tests(<test>...): those of the named tests that exist get
# DCRT_HEADLESS_ENV
function(dcrt_headless_tests)
  foreach(_t ${ARGN})
    if(TEST ${_t})
      set_property(TEST ${_t} APPEND PROPERTY ENVIRONMENT ${DCRT_HEADLESS_ENV})
    endif()
  endforeach()
endfunction()
