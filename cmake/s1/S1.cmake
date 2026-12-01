# S1 CMake helpers.  One include brings all of them:
#
#   list(PREPEND CMAKE_MODULE_PATH "<directory of this file>")
#   include(S1)
#
# Targets:
#   s1_add_cxx_executable(<name> ...)      S1CxxTargets.cmake
#   s1_add_cxx_static_library(<name> ...)
#   s1_add_cxx_shared_library(<name> ...)
#   s1_add_cxx_object_library(<name> ...)
#   s1_add_cxx_test(<name> SUBJECT <target> ...)
#   s1_add_imported_library(NAME <name> PATH <file>)
# Versions:
#   s1_project_version(<out var> BASE 1.2.3)            S1Version.cmake
# Packages:
#   s1_install_package(NAME <package> NAMESPACE s1::)   S1Install.cmake
# Code quality:
#   s1_add_clang_format_targets()                      S1CodeQuality.cmake
# VPC generated trees:
#   s1_detect_platform(<out var>)                      S1Platform.cmake
#   s1_add_vpc_projects(PLATFORM <p> LIST_FILE <f>)    S1Vpc.cmake
#
# Every function takes what it needs as arguments.  The S1_* cache options
# (S1Options.cmake) are only defaults for arguments that are not given.
#
# This directory is copied into every tree `vpc /cmake` generates: change it
# in the vpc repository (cmake/s1), not in a generated tree.

include_guard(GLOBAL)

include(S1Version)
include(S1Options)
include(S1Platform)
include(S1Sanitizers)
include(S1CodeQuality)
include(S1CxxTargets)
include(S1Testing)
include(S1Install)
include(S1Vpc)
