# Build settings: DCRT_<NAME>, and the names they had before (ILLBLEED_<NAME>,
# STILLBLEED_<NAME>), which scripts and build folders still pass.
#
#   dcrt_setting(DCRT_LTO OLD ILLBLEED_LTO DEFAULT OFF)
#
# afterwards DCRT_LTO holds the value: the DCRT_ name's when it is given (-D or
# in the cache), else the old name's, else the default.  When both are given
# the DCRT_ name wins, and the configure says so if they differ.  The old name
# is set to the same value, for a game's CMakeLists.txt that still reads it.
# Nothing is written into the cache: a value given by an old name can still be
# changed by either name later, and what was not given stays the default.
# (The switches of the running game have the same rule: runtime/include/dcrt_env.h.)
#
# ctest cmake_names (tests/cmake/test_names.cmake) checks it.
macro(dcrt_setting _dcrt_new)
  cmake_parse_arguments(_dcrt_s "" "OLD;DEFAULT" "" ${ARGN})
  if(DEFINED ${_dcrt_new})
    if(DEFINED ${_dcrt_s_OLD} AND NOT "${${_dcrt_s_OLD}}" STREQUAL "${${_dcrt_new}}")
      message(STATUS "${_dcrt_new}=${${_dcrt_new}} is used, not ${_dcrt_s_OLD}=${${_dcrt_s_OLD}} (its old name)")
    endif()
  elseif(DEFINED ${_dcrt_s_OLD})
    set(${_dcrt_new} "${${_dcrt_s_OLD}}")
  else()
    set(${_dcrt_new} "${_dcrt_s_DEFAULT}")
  endif()
  set(${_dcrt_s_OLD} "${${_dcrt_new}}")
endmacro()

# the Python that runs the translator's sound-driver step and the tests
macro(dcrt_find_python)
  if(NOT DCRT_PYTHON AND ILLBLEED_PYTHON)
    set(DCRT_PYTHON "${ILLBLEED_PYTHON}")
  endif()
  if(NOT DCRT_PYTHON)
    find_program(DCRT_PYTHON NAMES python3 python)
  endif()
  set(ILLBLEED_PYTHON "${DCRT_PYTHON}")   # (the name a game's CMakeLists.txt may still read)
endmacro()
