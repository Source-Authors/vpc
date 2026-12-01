# Install rules and package files, for find_package(<package>).
#
#   s1_install_package(
#     [NAME <package>]                 default PROJECT_NAME
#     [NAMESPACE <ns::>]               default s1::
#     [TARGETS <target>...]            default: s1 targets without NO_INSTALL
#     [VERSION <version>]              default PROJECT_VERSION
#     [COMPATIBILITY <mode>]           default SameMajorVersion
#     [DEPENDENCIES <package>...]      find_dependency() in the config file
#     [INSTALL ON|OFF])                default S1_INSTALL
#
# Consumers use the build tree or the install tree:
#
#   find_package(<package> CONFIG REQUIRED)    # <package>_DIR or prefix path
#   target_link_libraries(app PRIVATE s1::<target>)

include_guard(GLOBAL)

function(s1_install_package)
  cmake_parse_arguments(PARSE_ARGV 0 arg ""
    "NAME;NAMESPACE;VERSION;COMPATIBILITY;INSTALL" "TARGETS;DEPENDENCIES")

  if(NOT arg_NAME)
    set(arg_NAME "${PROJECT_NAME}")
  endif()
  if(NOT DEFINED arg_NAMESPACE)
    set(arg_NAMESPACE "s1::")
  endif()
  if(NOT arg_VERSION)
    set(arg_VERSION "${PROJECT_VERSION}")
  endif()
  if(NOT arg_VERSION)
    set(arg_VERSION "0.0.0")
  endif()
  if(NOT arg_COMPATIBILITY)
    set(arg_COMPATIBILITY SameMajorVersion)
  endif()
  if(NOT DEFINED arg_INSTALL)
    set(arg_INSTALL "${S1_INSTALL}")
  endif()
  if(NOT arg_TARGETS)
    get_property(arg_TARGETS GLOBAL PROPERTY S1_INSTALL_TARGETS)
  endif()
  if(NOT arg_TARGETS OR NOT arg_INSTALL)
    return()
  endif()

  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)

  set(export_set ${arg_NAME}Targets)
  set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/${arg_NAME}")
  set(build_dir "${CMAKE_BINARY_DIR}/s1/package/${arg_NAME}")

  # Destinations: INSTALL_RUNTIME_DESTINATION / INSTALL_ARCHIVE_DESTINATION of
  # the target (S1CxxTargets.cmake) or the GNU ones.  A shared library goes to
  # its runtime destination too: Source loads them from game/bin.
  set(library_dirs "")
  foreach(target IN LISTS arg_TARGETS)
    get_target_property(type ${target} TYPE)
    get_target_property(runtime ${target} S1_INSTALL_RUNTIME_DESTINATION)
    get_target_property(archive ${target} S1_INSTALL_ARCHIVE_DESTINATION)
    if(runtime)
      set(library "${runtime}")
    else()
      set(runtime "${CMAKE_INSTALL_BINDIR}")
      set(library "${CMAKE_INSTALL_LIBDIR}")
    endif()
    if(NOT archive)
      set(archive "${CMAKE_INSTALL_LIBDIR}")
    endif()

    # Where the file of the target lands.
    if(type STREQUAL "EXECUTABLE" OR (WIN32 AND type STREQUAL "SHARED_LIBRARY"))
      set(own_dir "${runtime}")
    elseif(type MATCHES "^(SHARED|MODULE)_LIBRARY$")
      set(own_dir "${library}")
      list(APPEND library_dirs "${library}")
    else()
      set(own_dir "${archive}")
    endif()
    set_property(TARGET ${target} PROPERTY S1_INSTALL_DIR "${own_dir}")

    install(TARGETS ${target}
      EXPORT ${export_set}
      RUNTIME DESTINATION "${runtime}"
      LIBRARY DESTINATION "${library}"
      ARCHIVE DESTINATION "${archive}")
  endforeach()
  list(REMOVE_DUPLICATES library_dirs)

  foreach(target IN LISTS arg_TARGETS)
    get_target_property(type ${target} TYPE)
    get_target_property(own_dir ${target} S1_INSTALL_DIR)
    if(NOT type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
      continue()
    endif()

    # Installed executables and libraries find the installed libraries.
    get_target_property(rpath ${target} INSTALL_RPATH)
    if(NOT WIN32 AND NOT rpath)
      if(APPLE)
        set(origin "@loader_path")
      else()
        set(origin "$ORIGIN")
      endif()
      set(rpath "")
      foreach(library_dir IN LISTS library_dirs)
        cmake_path(RELATIVE_PATH library_dir BASE_DIRECTORY "${own_dir}"
          OUTPUT_VARIABLE relative)
        if(relative STREQUAL "." OR relative STREQUAL "")
          list(APPEND rpath "${origin}")
        else()
          list(APPEND rpath "${origin}/${relative}")
        endif()
      endforeach()
      if(NOT rpath)
        list(APPEND rpath "${origin}")
      endif()
      list(REMOVE_DUPLICATES rpath)
      set_target_properties(${target} PROPERTIES INSTALL_RPATH "${rpath}")
    endif()

    # Debug databases next to DLLs and executables.
    if(MSVC)
      install(FILES "$<TARGET_PDB_FILE:${target}>" DESTINATION "${own_dir}" OPTIONAL)
    endif()

    # Shared libraries nobody in the tree builds (SDL3, steam_api) next to
    # what links them, like the copies of the post-build events did.
    get_target_property(links ${target} LINK_LIBRARIES)
    foreach(link IN LISTS links)
      if(NOT TARGET "${link}")
        continue()
      endif()
      get_target_property(local_import ${link} S1_LOCAL_IMPORT)
      get_target_property(link_type ${link} TYPE)
      if(NOT local_import OR NOT link_type STREQUAL "SHARED_LIBRARY")
        continue()
      endif()
      get_property(installed GLOBAL PROPERTY S1_INSTALLED_IMPORTS)
      if("${link}|${own_dir}" IN_LIST installed)
        continue()
      endif()
      set_property(GLOBAL APPEND PROPERTY S1_INSTALLED_IMPORTS "${link}|${own_dir}")
      install(FILES "$<TARGET_FILE:${link}>" DESTINATION "${own_dir}" OPTIONAL)
    endforeach()
  endforeach()

  install(EXPORT ${export_set}
    NAMESPACE ${arg_NAMESPACE}
    DESTINATION "${package_dir}")

  # The build tree is a package too.
  export(EXPORT ${export_set}
    NAMESPACE ${arg_NAMESPACE}
    FILE "${build_dir}/${export_set}.cmake")

  # Variables of the config template.
  set(S1_PACKAGE_NAME "${arg_NAME}")
  set(S1_PACKAGE_FIND_DEPENDENCIES "")
  foreach(dependency IN LISTS arg_DEPENDENCIES)
    string(APPEND S1_PACKAGE_FIND_DEPENDENCIES "find_dependency(${dependency})\n")
  endforeach()

  set(template "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/templates/S1PackageConfig.cmake.in")
  configure_package_config_file("${template}"
    "${build_dir}/${arg_NAME}Config.cmake"
    INSTALL_DESTINATION "${package_dir}")
  write_basic_package_version_file("${build_dir}/${arg_NAME}ConfigVersion.cmake"
    VERSION "${arg_VERSION}"
    COMPATIBILITY ${arg_COMPATIBILITY})

  install(FILES
    "${build_dir}/${arg_NAME}Config.cmake"
    "${build_dir}/${arg_NAME}ConfigVersion.cmake"
    DESTINATION "${package_dir}")

  message(STATUS "[s1]: Package ${arg_NAME} ${arg_VERSION}: ${arg_TARGETS}.")
endfunction()
