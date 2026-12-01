# clang-tidy and clang-format.
#
# clang-tidy runs while compiling targets (S1_ENABLE_CLANG_TIDY or
# s1_target_clang_tidy), with the .clang-tidy files of the sources.
#
# clang-format:
#   cmake --build <dir> --target format         reformats sources of s1 targets
#   cmake --build <dir> --target format-check   fails if any is not formatted
# S1_CLANG_FORMAT_ON_BUILD=ON reformats before every build of a target.  The
# style is the .clang-format of the sources.

include_guard(GLOBAL)

# Finds a clang tool, newest versioned names too (clang-tidy-20, ...).
function(_s1_find_clang_tool tool out_var)
  set(names ${tool})
  foreach(version RANGE 25 14 -1)
    list(APPEND names ${tool}-${version})
  endforeach()

  string(TOUPPER "${tool}" upper)
  string(REPLACE "-" "_" upper "${upper}")
  find_program(S1_${upper}_EXECUTABLE NAMES ${names}
    DOC "${tool} for the s1 helpers.")
  set(${out_var} "${S1_${upper}_EXECUTABLE}" PARENT_SCOPE)
endfunction()

# Runs clang-tidy when `target` is compiled.
#   s1_target_clang_tidy(<target> [WARNINGS_AS_ERRORS] [EXECUTABLE <path>]
#                        [CONFIG_FILE <file>] [EXTRA_ARGS <args>...])
function(s1_target_clang_tidy target)
  cmake_parse_arguments(PARSE_ARGV 1 arg "WARNINGS_AS_ERRORS"
    "EXECUTABLE;CONFIG_FILE" "EXTRA_ARGS")

  set(executable "${arg_EXECUTABLE}")
  if(NOT executable)
    _s1_find_clang_tool(clang-tidy executable)
  endif()
  if(NOT executable)
    message(WARNING "[s1]: clang-tidy not found, ${target} is built without it.")
    return()
  endif()

  set(command "${executable}" --quiet)
  if(arg_CONFIG_FILE)
    list(APPEND command "--config-file=${arg_CONFIG_FILE}")
  endif()
  if(arg_WARNINGS_AS_ERRORS)
    list(APPEND command "--warnings-as-errors=*")
  endif()
  list(APPEND command ${arg_EXTRA_ARGS})

  set_target_properties(${target} PROPERTIES
    C_CLANG_TIDY "${command}"
    CXX_CLANG_TIDY "${command}")
endfunction()

# Registers C / C++ sources of `target` for the format targets.
function(s1_target_clang_format target)
  get_target_property(sources ${target} SOURCES)
  get_target_property(source_dir ${target} SOURCE_DIR)
  if(NOT sources)
    return()
  endif()

  set(files "")
  foreach(source IN LISTS sources)
    # Sources of some configurations only are generator expressions.
    if(source MATCHES "^\\$<" OR NOT source MATCHES "\\.(c|cc|cpp|cxx|h|hh|hpp|hxx|inl|m|mm)$")
      continue()
    endif()
    cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${source_dir}" NORMALIZE)
    list(APPEND files "${source}")
  endforeach()

  set_property(GLOBAL APPEND PROPERTY S1_CLANG_FORMAT_FILES ${files})
  set_property(GLOBAL APPEND PROPERTY S1_CLANG_FORMAT_TARGETS ${target})
endfunction()

# Adds the format targets for sources registered so far: call it after all
# targets are added.
#   s1_add_clang_format_targets([FORMAT_TARGET format]
#                               [CHECK_TARGET format-check]
#                               [FORMAT_ON_BUILD ON|OFF] [EXECUTABLE <path>])
function(s1_add_clang_format_targets)
  cmake_parse_arguments(PARSE_ARGV 0 arg ""
    "FORMAT_TARGET;CHECK_TARGET;FORMAT_ON_BUILD;EXECUTABLE" "")
  if(NOT arg_FORMAT_TARGET)
    set(arg_FORMAT_TARGET format)
  endif()
  if(NOT arg_CHECK_TARGET)
    set(arg_CHECK_TARGET format-check)
  endif()
  if(NOT DEFINED arg_FORMAT_ON_BUILD)
    set(arg_FORMAT_ON_BUILD "${S1_CLANG_FORMAT_ON_BUILD}")
  endif()

  set(executable "${arg_EXECUTABLE}")
  if(NOT executable)
    _s1_find_clang_tool(clang-format executable)
  endif()
  if(NOT executable)
    message(STATUS "[s1]: clang-format not found, no ${arg_FORMAT_TARGET} targets.")
    return()
  endif()

  get_property(files GLOBAL PROPERTY S1_CLANG_FORMAT_FILES)
  if(NOT files)
    return()
  endif()
  list(REMOVE_DUPLICATES files)
  list(SORT files)

  # The list goes to a file: command lines of thousands of files are too
  # long for Windows.
  set(list_file "${CMAKE_BINARY_DIR}/s1/clang-format-files.txt")
  list(JOIN files "\n" content)
  file(CONFIGURE OUTPUT "${list_file}" CONTENT "${content}\n" @ONLY)

  set(script "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/scripts/S1RunClangFormat.cmake")
  add_custom_target(${arg_FORMAT_TARGET}
    COMMAND "${CMAKE_COMMAND}" "-DCLANG_FORMAT=${executable}"
      "-DFILE_LIST=${list_file}" -DMODE=fix -P "${script}"
    COMMENT "Formatting sources with clang-format"
    VERBATIM)
  add_custom_target(${arg_CHECK_TARGET}
    COMMAND "${CMAKE_COMMAND}" "-DCLANG_FORMAT=${executable}"
      "-DFILE_LIST=${list_file}" -DMODE=check -P "${script}"
    COMMENT "Checking source formatting with clang-format"
    VERBATIM)

  if(arg_FORMAT_ON_BUILD)
    get_property(targets GLOBAL PROPERTY S1_CLANG_FORMAT_TARGETS)
    foreach(target IN LISTS targets)
      add_dependencies(${target} ${arg_FORMAT_TARGET})
    endforeach()
  endif()
endfunction()
