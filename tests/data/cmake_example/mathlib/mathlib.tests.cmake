# Tests of mathlib.  Not generated: s1_add_vpc_project includes it with
# S1_BUILD_TESTS.  The test is compiled with the build options of mathlib.
s1_add_cxx_test(mathlib_test
  SUBJECT mathlib
  SOURCES mathlib_test.cpp)
