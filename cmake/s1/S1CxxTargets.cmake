# C / C++ targets.
#
#   s1_add_cxx_executable(<name> <arguments>)
#   s1_add_cxx_static_library(<name> <arguments>)
#   s1_add_cxx_shared_library(<name> <arguments>)
#   s1_add_cxx_object_library(<name> <arguments>)
#
# Arguments (all optional but SOURCES):
#
#   SOURCES <file>...
#   PRIVATE_DEFINITIONS / PUBLIC_DEFINITIONS / INTERFACE_DEFINITIONS <define>...
#   PRIVATE_INCLUDE_DIRECTORIES / PUBLIC_... / INTERFACE_... <dir>...
#   PRIVATE_COMPILE_OPTIONS / PUBLIC_... / INTERFACE_... <option>...
#   PRIVATE_LINK_OPTIONS / PUBLIC_... / INTERFACE_... <option>...
#   PRIVATE_LINK_LIBRARIES / PUBLIC_... / INTERFACE_... <target>...
#   PRIVATE_LINK_DIRECTORIES <dir>...    for libraries linked by name
#   PRIVATE_COMPILE_FEATURES / PUBLIC_COMPILE_FEATURES <feature>...
#   FRAMEWORKS <name or path>...         macOS frameworks to link
#   FORCE_INCLUDES <header>...           included before every source
#   CXX_STANDARD <17|20|...>             cxx_std_<N> compile feature, default
#                                        S1_CXX_STANDARD
#   CXX_EXTENSIONS ON|OFF                -std=gnu++N or -std=c++N
#   VISIBILITY hidden|default            symbol visibility (inlines too)
#   OUTPUT_NAME <name> OUTPUT_PREFIX <p> OUTPUT_SUFFIX <s>
#   NO_OUTPUT_PREFIX NO_OUTPUT_SUFFIX    empty prefix / suffix
#   VPC_OUTPUT_NAME / VPC_OUTPUT_PREFIX / VPC_OUTPUT_SUFFIX,
#   VPC_NO_OUTPUT_PREFIX / VPC_NO_OUTPUT_SUFFIX
#                                        file name of the VPC scripts, used
#                                        for executables, and for libraries
#                                        with OUTPUT_NAMING VPC
#   OUTPUT_NAMING PLATFORM|VPC           default S1_OUTPUT_NAMING
#   VERSION <x.y.z> SOVERSION <x>        shared library versions, default
#                                        S1_LIBRARY_VERSION (or else
#                                        PROJECT_VERSION) / _SOVERSION
#   NO_VERSION                           no version for this library
#   WARNINGS_AS_ERRORS                   unless S1_WARNINGS_AS_ERRORS is OFF
#   INTERPROCEDURAL_OPTIMIZATION_CONFIGS <config>...
#                                        link time optimization (LTCG, LTO)
#                                        in these configurations, unless
#                                        S1_INTERPROCEDURAL_OPTIMIZATION is
#                                        OFF or the compiler has none
#   WIN32_EXECUTABLE                     Windows GUI subsystem
#   SANITIZERS <name>...                 default S1_SANITIZERS, empty: none
#   CLANG_TIDY ON|OFF                    default S1_ENABLE_CLANG_TIDY
#   NO_CLANG_FORMAT                      keep sources out of the format target
#   MSVC_STATIC_RUNTIME ON|OFF           default S1_MSVC_STATIC_RUNTIME
#   POSITION_INDEPENDENT_CODE ON|OFF     default ON for libraries
#   RUNTIME_OUTPUT_DIRECTORY <dir>       default S1_RUNTIME_OUTPUT_DIRECTORY
#   ALIAS_NAMESPACE <ns::>               default s1::, alias <ns::><name>
#   EXPORT_NAME <name>                   name in the package, default <name>
#   INSTALL_INCLUDE_DIRECTORY <dir>      include dir of installed consumers
#   NO_INSTALL                           not installed, not in the package
#   INSTALL_RUNTIME_DESTINATION <dir>    where executables, DLLs and shared
#                                        libraries are installed, default bin
#                                        (DLLs, executables) / lib
#   INSTALL_ARCHIVE_DESTINATION <dir>    static and import libraries, lib
#   FOLDER <folder>                      IDE folder
#   EXCLUDE_FROM_ALL
#
# The PRIVATE definitions, include directories, compile options, features and
# force includes are on an INTERFACE target too, <name>_build_options.
# s1_add_cxx_test links it, so tests are compiled like what they test.

include_guard(GLOBAL)

include(S1Sanitizers)
include(S1CodeQuality)

# Makes non generator expression relative paths absolute.
function(_s1_absolute_paths out_var)
  set(result "")
  foreach(path IN LISTS ARGN)
    if(NOT path MATCHES "^\\$<" AND NOT IS_ABSOLUTE "${path}")
      cmake_path(ABSOLUTE_PATH path BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
    endif()
    list(APPEND result "${path}")
  endforeach()
  set(${out_var} "${result}" PARENT_SCOPE)
endfunction()

# Whether the compilers of the project can do link time optimization.  Checked
# once (check_ipo_supported builds a test project).
function(_s1_interprocedural_optimization_supported out_var)
  get_property(checked GLOBAL PROPERTY S1_IPO_CHECKED)
  if(NOT checked)
    get_property(languages GLOBAL PROPERTY ENABLED_LANGUAGES)
    list(FILTER languages INCLUDE REGEX "^(C|CXX)$")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT supported OUTPUT output LANGUAGES ${languages})
    if(NOT supported)
      message(STATUS
        "[s1]: No link time optimization with this compiler, built without it.")
    endif()
    set_property(GLOBAL PROPERTY S1_IPO_CHECKED ON)
    set_property(GLOBAL PROPERTY S1_IPO_SUPPORTED "${supported}")
  endif()
  get_property(supported GLOBAL PROPERTY S1_IPO_SUPPORTED)
  set(${out_var} "${supported}" PARENT_SCOPE)
endfunction()

# Real name of a target that may be an alias.
function(_s1_real_target target out_var)
  if(NOT TARGET ${target})
    message(FATAL_ERROR "[s1]: '${target}' is not a target.")
  endif()
  get_target_property(aliased ${target} ALIASED_TARGET)
  if(aliased)
    set(${out_var} "${aliased}" PARENT_SCOPE)
  else()
    set(${out_var} "${target}" PARENT_SCOPE)
  endif()
endfunction()

# Static libraries put their private dependencies in their link interface
# ($<LINK_ONLY:...>).  Imported targets made by s1_add_imported_library are
# not in any package: use them in the build tree only.
function(_s1_link_items target scope out_var)
  get_target_property(type ${target} TYPE)
  set(items "")
  foreach(item IN LISTS ARGN)
    if((type STREQUAL "STATIC_LIBRARY" OR type STREQUAL "OBJECT_LIBRARY") AND
       TARGET ${item})
      get_target_property(local_import ${item} S1_LOCAL_IMPORT)
      if(local_import)
        set(item "$<BUILD_INTERFACE:${item}>")
      endif()
    endif()
    list(APPEND items "${item}")
  endforeach()
  set(${out_var} "${items}" PARENT_SCOPE)
endfunction()

# The implementation of the s1_add_cxx_* functions.
function(_s1_add_cxx_target kind name)
  set(options
    WARNINGS_AS_ERRORS WIN32_EXECUTABLE NO_INSTALL NO_CLANG_FORMAT
    NO_OUTPUT_PREFIX NO_OUTPUT_SUFFIX EXCLUDE_FROM_ALL
    VPC_NO_OUTPUT_PREFIX VPC_NO_OUTPUT_SUFFIX NO_VERSION)
  set(one_value
    ALIAS_NAMESPACE EXPORT_NAME OUTPUT_NAME OUTPUT_PREFIX OUTPUT_SUFFIX
    VPC_OUTPUT_NAME VPC_OUTPUT_PREFIX VPC_OUTPUT_SUFFIX OUTPUT_NAMING
    VERSION SOVERSION
    VISIBILITY CXX_STANDARD CXX_EXTENSIONS MSVC_STATIC_RUNTIME POSITION_INDEPENDENT_CODE
    RUNTIME_OUTPUT_DIRECTORY INSTALL_INCLUDE_DIRECTORY CLANG_TIDY FOLDER
    INSTALL_RUNTIME_DESTINATION INSTALL_ARCHIVE_DESTINATION)
  set(multi_value
    SOURCES FRAMEWORKS FORCE_INCLUDES SANITIZERS
    PRIVATE_DEFINITIONS PUBLIC_DEFINITIONS INTERFACE_DEFINITIONS
    PRIVATE_INCLUDE_DIRECTORIES PUBLIC_INCLUDE_DIRECTORIES
    INTERFACE_INCLUDE_DIRECTORIES
    PRIVATE_COMPILE_OPTIONS PUBLIC_COMPILE_OPTIONS INTERFACE_COMPILE_OPTIONS
    PRIVATE_LINK_OPTIONS PUBLIC_LINK_OPTIONS INTERFACE_LINK_OPTIONS
    PRIVATE_LINK_LIBRARIES PUBLIC_LINK_LIBRARIES INTERFACE_LINK_LIBRARIES
    PRIVATE_LINK_DIRECTORIES
    PRIVATE_COMPILE_FEATURES PUBLIC_COMPILE_FEATURES
    INTERPROCEDURAL_OPTIMIZATION_CONFIGS)
  cmake_parse_arguments(PARSE_ARGV 2 arg
    "${options}" "${one_value}" "${multi_value}")

  if(arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "[s1]: ${name}: unknown arguments ${arg_UNPARSED_ARGUMENTS}.")
  endif()

  # Defaults from the S1_* options.
  if(NOT DEFINED arg_ALIAS_NAMESPACE)
    set(arg_ALIAS_NAMESPACE "s1::")
  endif()
  if("SANITIZERS" IN_LIST arg_KEYWORDS_MISSING_VALUES)
    set(arg_SANITIZERS "")
  elseif(NOT DEFINED arg_SANITIZERS)
    set(arg_SANITIZERS ${S1_SANITIZERS})
  endif()
  if(NOT DEFINED arg_CLANG_TIDY)
    set(arg_CLANG_TIDY "${S1_ENABLE_CLANG_TIDY}")
  endif()
  if(NOT DEFINED arg_MSVC_STATIC_RUNTIME)
    set(arg_MSVC_STATIC_RUNTIME "${S1_MSVC_STATIC_RUNTIME}")
  endif()
  if(NOT DEFINED arg_RUNTIME_OUTPUT_DIRECTORY)
    set(arg_RUNTIME_OUTPUT_DIRECTORY "${S1_RUNTIME_OUTPUT_DIRECTORY}")
  endif()
  if(NOT DEFINED arg_POSITION_INDEPENDENT_CODE)
    set(arg_POSITION_INDEPENDENT_CODE ON)
  endif()
  if(NOT DEFINED arg_INSTALL_INCLUDE_DIRECTORY)
    set(arg_INSTALL_INCLUDE_DIRECTORY include)
  endif()

  set(exclude "")
  if(arg_EXCLUDE_FROM_ALL)
    set(exclude EXCLUDE_FROM_ALL)
  endif()

  if(kind STREQUAL "EXECUTABLE")
    set(win32 "")
    if(arg_WIN32_EXECUTABLE)
      set(win32 WIN32)
    endif()
    add_executable(${name} ${win32} ${exclude})
    if(arg_ALIAS_NAMESPACE)
      add_executable(${arg_ALIAS_NAMESPACE}${name} ALIAS ${name})
    endif()
  else()
    add_library(${name} ${kind} ${exclude})
    if(arg_ALIAS_NAMESPACE)
      add_library(${arg_ALIAS_NAMESPACE}${name} ALIAS ${name})
    endif()
    if(NOT kind STREQUAL "SHARED")
      set_target_properties(${name} PROPERTIES
        POSITION_INDEPENDENT_CODE ${arg_POSITION_INDEPENDENT_CODE})
    endif()
  endif()

  target_sources(${name} PRIVATE ${arg_SOURCES})

  # Private build settings.  The same settings are on <name>_build_options,
  # an INTERFACE target tests link to be compiled like the target.  The target
  # does not link it: static libraries put private dependencies into their
  # link interface, and exports would need it.
  _s1_absolute_paths(private_includes ${arg_PRIVATE_INCLUDE_DIRECTORIES})
  _s1_absolute_paths(force_includes ${arg_FORCE_INCLUDES})
  set(force_include_options "")
  foreach(header IN LISTS force_includes)
    if(MSVC OR CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
      list(APPEND force_include_options "/FI${header}")
    else()
      list(APPEND force_include_options "SHELL:-include \"${header}\"")
    endif()
  endforeach()
  set(private_features ${arg_PRIVATE_COMPILE_FEATURES})
  if(NOT DEFINED arg_CXX_STANDARD)
    set(arg_CXX_STANDARD "${S1_CXX_STANDARD}")
  endif()
  if(arg_CXX_STANDARD)
    list(APPEND private_features cxx_std_${arg_CXX_STANDARD})
  endif()

  set(build_options ${name}_build_options)
  add_library(${build_options} INTERFACE)
  foreach(scope_target IN ITEMS "${name}|PRIVATE" "${build_options}|INTERFACE")
    string(REPLACE "|" ";" scope_target "${scope_target}")
    list(GET scope_target 0 target)
    list(GET scope_target 1 scope)
    target_include_directories(${target} ${scope} ${private_includes})
    target_compile_definitions(${target} ${scope} ${arg_PRIVATE_DEFINITIONS})
    target_compile_options(${target} ${scope}
      ${arg_PRIVATE_COMPILE_OPTIONS} ${force_include_options})
    target_compile_features(${target} ${scope} ${private_features})
  endforeach()
  set_target_properties(${name} PROPERTIES S1_BUILD_OPTIONS ${build_options})

  # Public and interface usage requirements.
  _s1_absolute_paths(public_includes ${arg_PUBLIC_INCLUDE_DIRECTORIES})
  _s1_absolute_paths(interface_includes ${arg_INTERFACE_INCLUDE_DIRECTORIES})
  foreach(scope PUBLIC INTERFACE)
    string(TOLOWER "${scope}" lower)
    set(includes "")
    foreach(include IN LISTS ${lower}_includes)
      if(include MATCHES "^\\$<")
        list(APPEND includes "${include}")
      else()
        list(APPEND includes "$<BUILD_INTERFACE:${include}>")
      endif()
    endforeach()
    if(includes)
      list(APPEND includes "$<INSTALL_INTERFACE:${arg_INSTALL_INCLUDE_DIRECTORY}>")
      target_include_directories(${name} ${scope} ${includes})
    endif()
    target_compile_definitions(${name} ${scope} ${arg_${scope}_DEFINITIONS})
    target_compile_options(${name} ${scope} ${arg_${scope}_COMPILE_OPTIONS})
    target_link_options(${name} ${scope} ${arg_${scope}_LINK_OPTIONS})
  endforeach()
  target_compile_features(${name} PUBLIC ${arg_PUBLIC_COMPILE_FEATURES})
  target_link_options(${name} PRIVATE ${arg_PRIVATE_LINK_OPTIONS})
  _s1_absolute_paths(link_directories ${arg_PRIVATE_LINK_DIRECTORIES})
  target_link_directories(${name} PRIVATE ${link_directories})

  foreach(scope PRIVATE PUBLIC INTERFACE)
    _s1_link_items(${name} ${scope} items ${arg_${scope}_LINK_LIBRARIES})
    target_link_libraries(${name} ${scope} ${items})
  endforeach()

  if(APPLE)
    foreach(framework IN LISTS arg_FRAMEWORKS)
      if(framework MATCHES "/" AND NOT IS_ABSOLUTE "${framework}")
        cmake_path(ABSOLUTE_PATH framework
          BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
      endif()
      target_link_libraries(${name} PRIVATE "$<LINK_LIBRARY:FRAMEWORK,${framework}>")
    endforeach()
  endif()

  # Output file names.  PLATFORM: what the platform uses for libraries
  # (libtier1.a, libengine.so, libengine.dylib, engine.dll).  VPC: the names
  # of the scripts (tier164.a, engine64.so).  Source loads its modules by the
  # VPC names (Sys_LoadModule("engine" DLL_EXT_STRING)), see
  # docs/cmake-generator.md.
  if(NOT DEFINED arg_OUTPUT_NAMING)
    set(arg_OUTPUT_NAMING "${S1_OUTPUT_NAMING}")
  endif()
  string(TOUPPER "${arg_OUTPUT_NAMING}" arg_OUTPUT_NAMING)
  if(NOT arg_OUTPUT_NAMING MATCHES "^(PLATFORM|VPC)$")
    message(FATAL_ERROR
      "[s1]: ${name}: OUTPUT_NAMING is '${arg_OUTPUT_NAMING}', not PLATFORM or VPC.")
  endif()
  # Executables keep the names of the scripts: people and scripts run them.
  if(arg_OUTPUT_NAMING STREQUAL "VPC" OR kind STREQUAL "EXECUTABLE")
    foreach(part NAME PREFIX SUFFIX)
      if(NOT DEFINED arg_OUTPUT_${part} AND DEFINED arg_VPC_OUTPUT_${part})
        set(arg_OUTPUT_${part} "${arg_VPC_OUTPUT_${part}}")
      endif()
    endforeach()
    if(arg_VPC_NO_OUTPUT_PREFIX AND NOT DEFINED arg_OUTPUT_PREFIX)
      set(arg_NO_OUTPUT_PREFIX ON)
    endif()
    if(arg_VPC_NO_OUTPUT_SUFFIX AND NOT DEFINED arg_OUTPUT_SUFFIX)
      set(arg_NO_OUTPUT_SUFFIX ON)
    endif()
  endif()

  if(arg_OUTPUT_NAME)
    set_target_properties(${name} PROPERTIES OUTPUT_NAME "${arg_OUTPUT_NAME}")
  endif()
  if(arg_NO_OUTPUT_PREFIX)
    set_target_properties(${name} PROPERTIES PREFIX "")
  elseif(DEFINED arg_OUTPUT_PREFIX)
    set_target_properties(${name} PROPERTIES PREFIX "${arg_OUTPUT_PREFIX}")
  endif()
  if(arg_NO_OUTPUT_SUFFIX)
    set_target_properties(${name} PROPERTIES SUFFIX "")
  elseif(DEFINED arg_OUTPUT_SUFFIX)
    set_target_properties(${name} PROPERTIES SUFFIX "${arg_OUTPUT_SUFFIX}")
  endif()

  # Shared library versions: libengine.so.1.2.3 + libengine.so.1 (SONAME)
  # + libengine.so on Linux, libengine.1.dylib on macOS, the image version of
  # the DLL on Windows.
  if(kind STREQUAL "SHARED" AND NOT arg_NO_VERSION)
    if(NOT DEFINED arg_VERSION)
      set(arg_VERSION "${S1_LIBRARY_VERSION}")
      # The version of the closest project(), if it has one.
      if(arg_VERSION STREQUAL "")
        set(arg_VERSION "${PROJECT_VERSION}")
      endif()
    endif()
    if(arg_VERSION MATCHES "^([Oo][Ff][Ff]|[Nn][Oo][Nn][Ee])$")
      set(arg_VERSION "")
    endif()
    if(NOT DEFINED arg_SOVERSION)
      set(arg_SOVERSION "${S1_LIBRARY_SOVERSION}")
    endif()
    if(arg_VERSION)
      if(NOT arg_VERSION MATCHES "^[0-9]+(\\.[0-9]+)*$")
        message(FATAL_ERROR "[s1]: ${name}: VERSION '${arg_VERSION}' is not x[.y[.z]].")
      endif()
      set_target_properties(${name} PROPERTIES VERSION "${arg_VERSION}")
      if(NOT arg_SOVERSION)
        string(REGEX MATCH "^[0-9]+" arg_SOVERSION "${arg_VERSION}")
      endif()
    endif()
    if(arg_SOVERSION)
      set_target_properties(${name} PROPERTIES SOVERSION "${arg_SOVERSION}")
    endif()
  endif()

  # Executables and DLLs in one directory: Windows finds DLLs next to the
  # executable only.
  if(arg_RUNTIME_OUTPUT_DIRECTORY)
    set_target_properties(${name} PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${arg_RUNTIME_OUTPUT_DIRECTORY}")
  endif()

  if(arg_VISIBILITY)
    if(NOT arg_VISIBILITY MATCHES "^(hidden|default|protected|internal)$")
      message(FATAL_ERROR "[s1]: ${name}: unknown VISIBILITY '${arg_VISIBILITY}'.")
    endif()
    set_target_properties(${name} PROPERTIES
      C_VISIBILITY_PRESET ${arg_VISIBILITY}
      CXX_VISIBILITY_PRESET ${arg_VISIBILITY}
      OBJC_VISIBILITY_PRESET ${arg_VISIBILITY}
      OBJCXX_VISIBILITY_PRESET ${arg_VISIBILITY})
    if(arg_VISIBILITY STREQUAL "hidden")
      set_target_properties(${name} PROPERTIES VISIBILITY_INLINES_HIDDEN ON)
    endif()
  endif()

  if(arg_INTERPROCEDURAL_OPTIMIZATION_CONFIGS AND S1_INTERPROCEDURAL_OPTIMIZATION)
    _s1_interprocedural_optimization_supported(supported)
    if(supported)
      foreach(config IN LISTS arg_INTERPROCEDURAL_OPTIMIZATION_CONFIGS)
        string(TOUPPER "${config}" config)
        set_target_properties(${name} PROPERTIES
          INTERPROCEDURAL_OPTIMIZATION_${config} ON)
      endforeach()
    endif()
  endif()

  if(DEFINED arg_CXX_EXTENSIONS)
    set_target_properties(${name} PROPERTIES CXX_EXTENSIONS ${arg_CXX_EXTENSIONS})
  endif()

  if(arg_WARNINGS_AS_ERRORS AND S1_WARNINGS_AS_ERRORS)
    set_target_properties(${name} PROPERTIES COMPILE_WARNING_AS_ERROR ON)
  endif()

  if(arg_MSVC_STATIC_RUNTIME)
    set(runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  else()
    set(runtime "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
  endif()
  set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY "${runtime}")

  if(arg_EXPORT_NAME)
    set_target_properties(${name} PROPERTIES EXPORT_NAME "${arg_EXPORT_NAME}")
  endif()
  if(arg_FOLDER)
    set_target_properties(${name} PROPERTIES FOLDER "${arg_FOLDER}")
  endif()

  s1_target_sanitizers(${name} SANITIZERS ${arg_SANITIZERS} FATAL ${S1_SANITIZERS_FATAL})

  if(arg_CLANG_TIDY)
    set(tidy_args "")
    if(S1_CLANG_TIDY_WARNINGS_AS_ERRORS)
      set(tidy_args WARNINGS_AS_ERRORS)
    endif()
    s1_target_clang_tidy(${name} ${tidy_args})
  endif()
  if(NOT arg_NO_CLANG_FORMAT)
    s1_target_clang_format(${name})
  endif()

  if(NOT arg_NO_INSTALL)
    set_property(GLOBAL APPEND PROPERTY S1_INSTALL_TARGETS ${name})
    # s1_install_package reads them.
    foreach(kind RUNTIME ARCHIVE)
      if(arg_INSTALL_${kind}_DESTINATION)
        set_target_properties(${name} PROPERTIES
          S1_INSTALL_${kind}_DESTINATION "${arg_INSTALL_${kind}_DESTINATION}")
      endif()
    endforeach()
  endif()
endfunction()

function(s1_add_cxx_executable name)
  _s1_add_cxx_target(EXECUTABLE ${name} ${ARGN})
endfunction()

function(s1_add_cxx_static_library name)
  _s1_add_cxx_target(STATIC ${name} ${ARGN})
endfunction()

function(s1_add_cxx_shared_library name)
  _s1_add_cxx_target(SHARED ${name} ${ARGN})
endfunction()

function(s1_add_cxx_object_library name)
  _s1_add_cxx_target(OBJECT ${name} ${ARGN})
endfunction()

# A library file nobody in the tree builds, as s1::imported::<NAME>.
#   s1_add_imported_library(NAME <name> PATH <file>)
# PATH is relative to the current source directory.  .so / .dylib are shared
# libraries, .a static ones.  A .lib is an import library when a .dll of the
# same name is next to it (SDL3.lib + SDL3.dll), else a static library.  The
# runtime files of shared ones are installed next to what links them.
function(s1_add_imported_library)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "NAME;PATH" "")
  if(NOT arg_NAME OR NOT arg_PATH)
    message(FATAL_ERROR "[s1]: s1_add_imported_library needs NAME and PATH.")
  endif()

  cmake_path(ABSOLUTE_PATH arg_PATH BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
  set(target s1::imported::${arg_NAME})
  if(TARGET ${target})
    get_target_property(location ${target} S1_IMPORTED_PATH)
    if(NOT location STREQUAL arg_PATH)
      message(WARNING
        "[s1]: ${target} is ${location}, not ${arg_PATH}.  Using the first.")
    endif()
    return()
  endif()

  cmake_path(GET arg_PATH EXTENSION LAST_ONLY extension)
  string(TOLOWER "${extension}" extension)
  cmake_path(REPLACE_EXTENSION arg_PATH LAST_ONLY .dll OUTPUT_VARIABLE dll)
  if(extension MATCHES "^\\.(so|dylib)$")
    add_library(${target} SHARED IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${arg_PATH}")
  elseif(extension STREQUAL ".lib" AND EXISTS "${dll}")
    add_library(${target} SHARED IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES
      IMPORTED_IMPLIB "${arg_PATH}"
      IMPORTED_LOCATION "${dll}")
  elseif(extension MATCHES "^\\.(a|lib)$")
    add_library(${target} STATIC IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${arg_PATH}")
  else()
    add_library(${target} UNKNOWN IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${arg_PATH}")
  endif()
  set_target_properties(${target} PROPERTIES
    S1_LOCAL_IMPORT ON
    S1_IMPORTED_PATH "${arg_PATH}")
endfunction()
