# Runs clang-format over the files listed in FILE_LIST.
#
#   cmake -DCLANG_FORMAT=<exe> -DFILE_LIST=<file> -DMODE=fix|check -P S1RunClangFormat.cmake

cmake_minimum_required(VERSION 3.28...4.2)

foreach(var CLANG_FORMAT FILE_LIST MODE)
  if(NOT ${var})
    message(FATAL_ERROR "S1RunClangFormat: ${var} is required.")
  endif()
endforeach()

if(MODE STREQUAL "fix")
  set(mode_args -i)
elseif(MODE STREQUAL "check")
  set(mode_args --dry-run --Werror)
else()
  message(FATAL_ERROR "S1RunClangFormat: MODE must be fix or check, not '${MODE}'.")
endif()

file(STRINGS "${FILE_LIST}" files)

# Batches keep command lines short.
set(batch "")
set(failed FALSE)
list(LENGTH files count)
set(index 0)
foreach(file IN LISTS files)
  list(APPEND batch "${file}")
  math(EXPR index "${index} + 1")
  list(LENGTH batch batch_size)
  if(batch_size EQUAL 64 OR index EQUAL count)
    execute_process(
      COMMAND "${CLANG_FORMAT}" ${mode_args} --style=file ${batch}
      RESULT_VARIABLE result)
    if(NOT result EQUAL 0)
      set(failed TRUE)
    endif()
    set(batch "")
  endif()
endforeach()

if(failed)
  if(MODE STREQUAL "check")
    message(FATAL_ERROR "Sources are not formatted, run the 'format' target.")
  endif()
  message(FATAL_ERROR "clang-format failed.")
endif()
