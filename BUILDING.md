# Building vpc

Supported targets: **Windows, Linux, macOS** on **x86, x86-64 and ARM64**.

## Requirements

* CMake 3.28 or newer.
* A C++17 compiler: MSVC 2022, GCC 9+, Clang 10+, Apple Clang.
* Git, to fetch the googletest submodule used by the tests.

## Get the sources

```sh
git clone --recurse-submodules <repository>
# or, in an existing clone:
git submodule update --init --recursive
```

## Build and test

With presets:

```sh
cmake --list-presets
cmake --preset release            # Linux, macOS
cmake --build --preset release
ctest --preset release
```

```bat
cmake --preset windows-x64
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
```

Without presets:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Windows (multi-config generator, the architecture is chosen with `-A`):

```bat
cmake -S . -B build -G "Visual Studio 18 2026" -A x64        :: or Win32, ARM64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

macOS universal binary: `-DS1_MACOS_UNIVERSAL=ON`.

32 bit x86 on a 64 bit Linux host (needs `gcc-multilib` / `g++-multilib`):

```sh
cmake --preset linux-x86
```

## Golden files

The regression tests generate projects for the example scripts in `tests/data` and compare
them with `tests/data/golden`:

| Platforms                  | Files                         | Checked on      |
|----------------------------|-------------------------------|-----------------|
| `linux64`, `linuxarm64`    | makefiles, CodeLite projects  | every host      |
| `osx64`, `osxarm64`        | Xcode project                 | every host      |
| `win64`, `winarm64`        | `.vcxproj`, filters, `.slnx`  | Windows hosts   |

After an intended change of the output regenerate them and review the diff:

```sh
VPC_UPDATE_GOLDEN=1 ctest --test-dir build -R Golden
```

A test that fails (or has no golden file yet) saves what it generated to
`build/Testing/golden-actual`, CI uploads it as the `golden-actual-<job>` artifact.  Golden
files of a host you do not have (Visual Studio ones without Windows) are created that way:
review the files and copy them to `tests/data/golden`.  Only do that for Visual Studio files:
Linux and Xcode output must be identical on every host, so when one of those fails on a single
host (e.g. Windows only) vpc has a host dependent bug to fix.  Xcode projects are compared with
`VPC_DETERMINISTIC_XCODE_OIDS=1`, otherwise vpc salts their object ids randomly per run.

## Options

| Option | Default | Meaning |
| --- | --- | --- |
| `S1_BUILD_TESTS` | `ON` | Build the unit and regression tests. |
| `S1_SANITIZERS` | empty | Sanitizers: any of `address`, `undefined`, `thread`, `leak`, `memory` (`;` or `,` separated). |
| `S1_SANITIZERS_FATAL` | `ON` | Abort on the first undefined behavior report. |
| `S1_WARNINGS_AS_ERRORS` | `OFF` | `-Werror` / `/WX`.  CI turns it on. |
| `S1_FORCE_PORTABLE_ARCH` | `OFF` | Use the generic fallbacks instead of x86 / ARM64 code. |
| `S1_MSVC_STATIC_RUNTIME` | `ON` | MSVC static runtime (`/MT`). |
| `S1_PDB_IN_RELEASE` | `ON` | PDB files for Release with MSVC. |
| `S1_MACOS_UNIVERSAL` | `OFF` | x86_64 + arm64 on macOS. |
| `S1_GTEST_SOURCE_DIR` | `extern/googletest` | googletest sources. |

All options have the `S1_` prefix: vpc uses the options of the `cmake/s1`
helpers (`S1Options.cmake`) and has the defaults above.

vpc is built with the helpers of `cmake/s1` (see
[docs/cmake-generator.md](docs/cmake-generator.md)), their options work too:
`S1_ENABLE_CLANG_TIDY=ON` runs clang-tidy while compiling, the `format` and
`format-check` targets run clang-format.  Executables are in `<build>/bin`.

## Sanitizers

```sh
cmake --preset asan-ubsan && cmake --build --preset asan-ubsan && ctest --preset asan-ubsan
cmake --preset tsan       && cmake --build --preset tsan       && ctest --preset tsan
```

* AddressSanitizer + UndefinedBehaviorSanitizer + LeakSanitizer (Linux): `address,undefined`.
  macOS has no LeakSanitizer.
* ThreadSanitizer can not be combined with the address sanitizer.
* MSVC supports only `address`; use `-DS1_MSVC_STATIC_RUNTIME=OFF` with it.

The sanitizers are target settings (`cmake/s1/S1Sanitizers.cmake`).  googletest gets them
too: mixing instrumented and plain code gives false reports.

## Tests

`vpc_tests` has two kinds of tests:

* **Unit tests** of tier0 / tier1 / vstdlib / mathlib code and the architecture helpers.
* **Regression tests** (`vpc_regression_test.cpp`) that run the real `vpc` executable on a
  fake source tree.  The tree is made of the real VPC scripts (`tests/data/vpc_scripts`), a
  shared library, a static library and an executable project (`tests/data/projects`) and
  empty fake sources.  Generated makefiles are compared with `tests/data/golden`.
* **CMake generator tests** (`VpcCMake.*`): golden files of `vpc /cmake`, and an end to end
  test that builds, tests and installs the generated `tests/data/cmake_example` with the
  compiler of the build (`tests/cmake_example_test.cmake`).

On Windows `vpc.exe` refuses to run unless it is at `<source root>\devtools\bin\vpc.exe`
(it is bound to the `vpc_scripts` next to it).  The tests therefore run a copy of it placed
there inside the fake tree.  Set `VPC_TEST_COPY_EXE=1` to do the same on Linux or macOS.

If generated output changes on purpose, regenerate the golden files and review the diff:

```sh
VPC_UPDATE_GOLDEN=1 ctest --test-dir build -R "VpcRegression|VpcCMake"
git diff tests/data/golden
```

## Debugging a sanitizer failure

```sh
ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1:detect_stack_use_after_return=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  ./build/bin/vpc_tests --gtest_filter=Suite.Name
```

## Project layout

```
CMakeLists.txt            top level: options, vpc_core (objects), vpc (executable)
cmake/VpcSources.cmake  the source lists
cmake/VpcCompilerOptions.cmake
cmake/VpcEmbedFiles.cmake builds cmake/s1 into vpc for vpc /cmake
cmake/s1/                 target helpers of vpc and of generated CMake trees
tests/                    googletest tests and test data
extern/googletest         git submodule
```

`vpc_core` is an object library, not a static one: tier0 relies on static constructors in
object files nobody references (the clock speed initialization in `fasttimer.cpp`), which a
static library lets the linker drop.
