# Project versions from the commit history, like vpc's own version:
# <major>.<minor>.<patch>.<number of commits>.
#
#   s1_project_version(<out var>
#     [BASE <major>[.<minor>[.<patch>]]]   default 1.0.0
#     [OVERRIDE <version>]                 used as is when not empty, for
#                                          builds of source archives or CI
#     [SOURCE_DIR <dir>]                   default CMAKE_CURRENT_SOURCE_DIR
#     [REV_LIST_ARGS <args>...])           default HEAD
#
# The tweak is `git rev-list --count <REV_LIST_ARGS>` in SOURCE_DIR, 0 without
# Git or a repository (source archives).  Works before project(): call it to
# get the VERSION of project().

include_guard(GLOBAL)

function(s1_project_version out_var)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "BASE;OVERRIDE;SOURCE_DIR" "REV_LIST_ARGS")

  if(arg_OVERRIDE)
    if(NOT arg_OVERRIDE MATCHES "^[0-9]+(\\.[0-9]+)?(\\.[0-9]+)?(\\.[0-9]+)?$")
      message(FATAL_ERROR
        "[s1]: Version '${arg_OVERRIDE}' is not major[.minor[.patch[.tweak]]].")
    endif()
    set(${out_var} "${arg_OVERRIDE}" PARENT_SCOPE)
    return()
  endif()

  if(NOT arg_BASE)
    set(arg_BASE 1.0.0)
  endif()
  if(NOT arg_BASE MATCHES "^([0-9]+)(\\.([0-9]+))?(\\.([0-9]+))?$")
    message(FATAL_ERROR "[s1]: BASE '${arg_BASE}' is not major[.minor[.patch]].")
  endif()
  set(major "${CMAKE_MATCH_1}")
  set(minor "${CMAKE_MATCH_3}")
  set(patch "${CMAKE_MATCH_5}")
  if(minor STREQUAL "")
    set(minor 0)
  endif()
  if(patch STREQUAL "")
    set(patch 0)
  endif()

  if(NOT arg_SOURCE_DIR)
    set(arg_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  endif()
  if(NOT arg_REV_LIST_ARGS)
    set(arg_REV_LIST_ARGS HEAD)
  endif()

  set(tweak 0)
  find_package(Git QUIET)
  if(GIT_FOUND)
    execute_process(
      COMMAND "${GIT_EXECUTABLE}" rev-list --count ${arg_REV_LIST_ARGS}
      WORKING_DIRECTORY "${arg_SOURCE_DIR}"
      OUTPUT_VARIABLE count
      RESULT_VARIABLE result
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET)
    if(result EQUAL 0 AND count MATCHES "^[0-9]+$")
      set(tweak "${count}")
    else()
      message(STATUS "[s1]: No Git history in ${arg_SOURCE_DIR}, version tweak is 0.")
    endif()
  else()
    message(STATUS "[s1]: Git not found, version tweak is 0.")
  endif()

  set(${out_var} "${major}.${minor}.${patch}.${tweak}" PARENT_SCOPE)
endfunction()
