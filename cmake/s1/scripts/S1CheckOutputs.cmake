# Fails when a custom build step did not write its outputs.
#
#   cmake -DSTEP=<description> -P S1CheckOutputs.cmake -- <output>...

cmake_minimum_required(VERSION 3.28...4.2)

set(outputs "")
set(after_dashes FALSE)
math(EXPR last "${CMAKE_ARGC} - 1")
foreach(i RANGE 0 ${last})
  if(after_dashes)
    list(APPEND outputs "${CMAKE_ARGV${i}}")
  elseif(CMAKE_ARGV${i} STREQUAL "--")
    set(after_dashes TRUE)
  endif()
endforeach()

if(NOT outputs)
  message(FATAL_ERROR "S1CheckOutputs: no outputs after --.")
endif()

set(missing "")
foreach(output IN LISTS outputs)
  if(NOT EXISTS "${output}")
    list(APPEND missing "${output}")
  endif()
endforeach()

if(missing)
  list(JOIN missing "\n  " missing)
  message(FATAL_ERROR "${STEP} did not write:\n  ${missing}")
endif()
