# googletest based tests.
#
#   s1_add_cxx_test(<name>
#     SOURCES <file>...
#     [SUBJECT <target>]               what is tested: its build options (see
#                                      S1CxxTargets.cmake) are used, libraries
#                                      are linked
#     [NO_SUBJECT_BUILD_OPTIONS]       link the subject only
#     [LINK_LIBRARIES <target>...]
#     [PRIVATE_DEFINITIONS / PRIVATE_INCLUDE_DIRECTORIES /
#      PRIVATE_COMPILE_OPTIONS <values>...]
#     [NO_GTEST_MAIN]                  the test has its own main()
#     [SANITIZERS <name>...]           default S1_SANITIZERS, like the subject
#     [TIMEOUT <seconds>] [DISCOVERY_TIMEOUT <seconds>] [LABELS <label>...]
#     [WORKING_DIRECTORY <dir>])
#
# Tests of executables can not link them: list the sources the test needs.
#
# googletest comes from S1_GTEST_SOURCE_DIR (sources, built with the same
# runtime and sanitizers as the tests) or find_package(GTest).

include_guard(GLOBAL)

include(S1CxxTargets)

# Makes GTest::gtest and GTest::gtest_main available.
#   s1_provide_gtest([SOURCE_DIR <dir>] [MSVC_STATIC_RUNTIME ON|OFF]
#                    [SANITIZERS <name>...])
function(s1_provide_gtest)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "SOURCE_DIR;MSVC_STATIC_RUNTIME" "SANITIZERS")
  if(TARGET GTest::gtest)
    return()
  endif()

  if(NOT DEFINED arg_SOURCE_DIR)
    set(arg_SOURCE_DIR "${S1_GTEST_SOURCE_DIR}")
  endif()
  if(NOT DEFINED arg_MSVC_STATIC_RUNTIME)
    set(arg_MSVC_STATIC_RUNTIME "${S1_MSVC_STATIC_RUNTIME}")
  endif()
  if("SANITIZERS" IN_LIST arg_KEYWORDS_MISSING_VALUES)
    set(arg_SANITIZERS "")
  elseif(NOT DEFINED arg_SANITIZERS)
    set(arg_SANITIZERS ${S1_SANITIZERS})
  endif()

  if(arg_SOURCE_DIR)
    if(NOT EXISTS "${arg_SOURCE_DIR}/CMakeLists.txt")
      message(FATAL_ERROR
        "[s1]: No googletest sources in ${arg_SOURCE_DIR}.  Check out the "
        "submodule, fix S1_GTEST_SOURCE_DIR or set S1_BUILD_TESTS=OFF.")
    endif()

    # Variables of this function only: googletest options (CMP0077) and the
    # runtime of our targets, so googletest links without LNK2038 mismatches.
    set(INSTALL_GTEST OFF)
    set(BUILD_GMOCK OFF)
    if(arg_MSVC_STATIC_RUNTIME)
      set(gtest_force_shared_crt OFF)
      set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    else()
      set(gtest_force_shared_crt ON)
      set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()

    add_subdirectory("${arg_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/googletest"
      EXCLUDE_FROM_ALL SYSTEM)

    # Sanitizers that need everything instrumented (memory, thread) give
    # false positives otherwise.
    foreach(target gtest gtest_main)
      s1_target_sanitizers(${target} SANITIZERS ${arg_SANITIZERS}
        FATAL ${S1_SANITIZERS_FATAL})
    endforeach()
  else()
    find_package(GTest CONFIG QUIET)
    if(NOT GTest_FOUND)
      find_package(GTest QUIET)
    endif()
    if(NOT TARGET GTest::gtest)
      message(FATAL_ERROR
        "[s1]: googletest not found.  Install it, set S1_GTEST_SOURCE_DIR to "
        "its sources or set S1_BUILD_TESTS=OFF.")
    endif()
  endif()
endfunction()

function(s1_add_cxx_test name)
  cmake_parse_arguments(PARSE_ARGV 1 arg
    "NO_SUBJECT_BUILD_OPTIONS;NO_GTEST_MAIN"
    "SUBJECT;TIMEOUT;DISCOVERY_TIMEOUT;WORKING_DIRECTORY"
    "SOURCES;LINK_LIBRARIES;LABELS;SANITIZERS;PRIVATE_DEFINITIONS;PRIVATE_INCLUDE_DIRECTORIES;PRIVATE_COMPILE_OPTIONS")
  if(arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "[s1]: ${name}: unknown arguments ${arg_UNPARSED_ARGUMENTS}.")
  endif()
  if(NOT arg_TIMEOUT)
    set(arg_TIMEOUT 300)
  endif()
  if(NOT arg_DISCOVERY_TIMEOUT)
    set(arg_DISCOVERY_TIMEOUT 120)
  endif()
  if(NOT arg_WORKING_DIRECTORY)
    set(arg_WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")
  endif()

  set(sanitizers "")
  if("SANITIZERS" IN_LIST arg_KEYWORDS_MISSING_VALUES)
    set(sanitizers SANITIZERS)
  elseif(DEFINED arg_SANITIZERS)
    set(sanitizers SANITIZERS ${arg_SANITIZERS})
  endif()

  s1_provide_gtest()

  _s1_add_cxx_target(EXECUTABLE ${name}
    SOURCES ${arg_SOURCES}
    PRIVATE_DEFINITIONS ${arg_PRIVATE_DEFINITIONS}
    PRIVATE_INCLUDE_DIRECTORIES ${arg_PRIVATE_INCLUDE_DIRECTORIES}
    PRIVATE_COMPILE_OPTIONS ${arg_PRIVATE_COMPILE_OPTIONS}
    ${sanitizers}
    NO_INSTALL)

  if(arg_SUBJECT)
    _s1_real_target(${arg_SUBJECT} subject)
    if(NOT arg_NO_SUBJECT_BUILD_OPTIONS)
      get_target_property(subject_options ${subject} S1_BUILD_OPTIONS)
      if(subject_options)
        target_link_libraries(${name} PRIVATE ${subject_options})
      endif()

      # Same symbol visibility and language mode as the subject.
      foreach(property CXX_VISIBILITY_PRESET VISIBILITY_INLINES_HIDDEN CXX_EXTENSIONS)
        get_target_property(value ${subject} ${property})
        if(NOT value STREQUAL "value-NOTFOUND")
          set_target_properties(${name} PROPERTIES ${property} "${value}")
        endif()
      endforeach()
    endif()

    # The runtimes must match, MSVC does not link /MT with /MD (LNK2038).
    get_target_property(runtime ${subject} MSVC_RUNTIME_LIBRARY)
    if(runtime)
      set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY "${runtime}")
    endif()

    get_target_property(type ${subject} TYPE)
    if(type MATCHES "^(STATIC|SHARED|OBJECT|MODULE|INTERFACE)_LIBRARY$")
      target_link_libraries(${name} PRIVATE ${subject})
    endif()
  endif()

  if(arg_NO_GTEST_MAIN)
    target_link_libraries(${name} PRIVATE GTest::gtest)
  else()
    target_link_libraries(${name} PRIVATE GTest::gtest_main)
  endif()
  target_link_libraries(${name} PRIVATE ${arg_LINK_LIBRARIES})

  include(GoogleTest)
  # PRE_TEST: listing tests runs the executable, at test time, not at build
  # time: builds of other architectures and slow sanitizer builds work.
  gtest_discover_tests(${name}
    DISCOVERY_MODE PRE_TEST
    DISCOVERY_TIMEOUT ${arg_DISCOVERY_TIMEOUT}
    WORKING_DIRECTORY "${arg_WORKING_DIRECTORY}"
    PROPERTIES TIMEOUT ${arg_TIMEOUT} LABELS "${arg_LABELS}")
endfunction()
