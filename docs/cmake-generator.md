# CMake generator

`vpc /cmake` turns VPC scripts into one CMake tree that builds on Windows,
Linux and macOS for x86, x86-64 and ARM64.

```sh
vpc /cmake /hl2 +everything                        # all platforms
vpc /cmake /hl2 /linux64 /winarm64 +tier0 +tier1   # only these platforms
vpc /cmake /hl2 /cmakeversion:1.3.2 +everything    # 1.3.2.<commits>
```

Exactly one game is required: it names the root project (`/hl2` -> `Hl2`,
`/episodic` -> `Episodic`).

vpc runs the scripts once per platform and writes:

| File | What |
| --- | --- |
| `CMakeLists.txt` | Root project, named after the game, with an option per `$Group`. |
| `CMakePresets.json` | Presets for every host, architecture and sanitizer. |
| `cmake/s1/*.cmake` | Helper modules (copies of `cmake/s1` of this repository). |
| `cmake/vpc/platforms.cmake` | Platforms the tree has data for. |
| `cmake/vpc/projects_<platform>.cmake` | Project directories of a platform. |
| `<project dir>/CMakeLists.txt` | Projects of the directory, for every platform. |
| `<project dir>/<project>_<platform>.cmake` | What the scripts say for the platform. |

Run vpc from the directory the root should be in (where `vpc_scripts` is), not
from a project directory.  vpc never overwrites a file it did not generate,
and it deletes data files of projects the scripts no longer build for a
platform.

At configure time `s1_detect_platform` picks the platform from the target
system and the compiler architecture (Visual Studio `-A`, `-m32`,
`CMAKE_OSX_ARCHITECTURES`).  `-DS1_PLATFORM=<platform>` overrides it.

```sh
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake -S . -B build -G "Visual Studio 18 2026" -A ARM64       # winarm64
```

## From a Visual Studio solution to CMake

A solution of a game is usually generated like this, from the source root:

```bat
devtools\bin\vpc.exe /2026 /windows /define:WORKSHOP_IMPORT_DISABLE ^
  /define:SIXENSE_DISABLE /define:NO_X360_XDK /define:RAD_TELEMETRY_DISABLED ^
  /define:DISABLE_ETW /define:NO_STEAM /define:NO_ATI_COMPRESS /define:NO_NVTC ^
  /define:LTCG /no_ceg /nofpo /%GAME_NAME% +game /mksln %SOLUTION_NAME% ^
  /slnitems .slnitems
```

The CMake tree for all platforms comes from the same command, with `/cmake`,
also from the source root:

```bat
devtools\bin\vpc.exe /cmake /cmakeversion:1.3.2 ^
  /define:WORKSHOP_IMPORT_DISABLE /define:SIXENSE_DISABLE /define:NO_X360_XDK ^
  /define:RAD_TELEMETRY_DISABLED /define:DISABLE_ETW /define:NO_STEAM ^
  /define:NO_ATI_COMPRESS /define:NO_NVTC /define:LTCG /no_ceg /nofpo ^
  /%GAME_NAME% +everything
```

* `/2026 /windows /mksln <name> /slnitems <file>` are not needed: `/cmake`
  generates every platform and the game names the root project.  They do no
  harm when left in.
* `+everything` instead of `+game`: only generated projects can be built,
  `S1_BUILD_<GROUP>` options choose among them.  `game` and `hammer` are on
  by default, the game and its tools.
* `/cmakeversion:1.3.2` is the base version, the project version is
  `1.3.2.<number of commits>`.
* `/define:` switches, `/no_ceg` and `/nofpo` work as for Visual Studio, for
  every platform.
* Generate all platforms in one run.  Platforms on the command line
  (`/win64`) restrict `cmake/vpc/platforms.cmake` to them, and the others do
  not configure.  The generated files have no paths of the host: generate on
  any host, commit them if you like.

Build and install on Windows (`windows-x86`, `windows-arm64` presets too):

```bat
cmake --preset windows-x64
cmake --build --preset windows-x64-release
cmake --install out\build\windows-x64 --config Release
```

On Linux and macOS (`macos-x64-release`, `macos-arm64-release` and
`linux-x86-release` presets select the architecture):

```sh
cmake --preset release -DS1_OUTPUT_NAMING=VPC
cmake --build --preset release
cmake --install out/build/release
```

* `S1_OUTPUT_NAMING=VPC`: Source loads its modules by the names of the
  scripts (`engine64.so`), see [File names](#file-names).  Windows names are
  the same both ways (`engine.dll`).
* `cmake --install` puts files where the post-build events copied them:
  `game\bin\x64`, ... under the parent of the source root.  `--prefix <dir>`
  installs elsewhere.
* Groups: `-DS1_BUILD_HAMMER=OFF` for the game only,
  `-DS1_BUILD_EVERYTHING=ON` for every project.
* `/define:LTCG` is link time optimization of Release on every platform
  (see [Data files](#data-files)), not only on Windows like the scripts.

## Data files

A data file is one call of a helper, with what the scripts produced:

```cmake
s1_add_cxx_shared_library(greeter
  SOURCES
    "greeter.cpp"
    "$<$<CONFIG:Debug>:greeter_debug.cpp>"
  PRIVATE_DEFINITIONS
    "GREETER_DLL_EXPORT"
    "$<$<CONFIG:Debug>:EXAMPLE_DEBUG>"
  PRIVATE_INCLUDE_DIRECTORIES
    "../public"
  PRIVATE_LINK_LIBRARIES
    s1::mathlib
)
```

* Values of one configuration only get `$<CONFIG:...>`.  VPC `Release` is
  CMake `Release`, `RelWithDebInfo` and `MinSizeRel`.
* Library files are mapped to the targets of the projects that produce them
  (`s1::<project>`).  Files no project produces become imported targets
  (`s1::imported::<name>`).
* Symbol visibility, warnings as errors and the Windows subsystem are kept.
  The file name of `$OutputFile` is `VPC_OUTPUT_NAME` (and prefix / suffix),
  see [File names](#file-names).
* Visual Studio macros: `$(TargetName)` / `$(TargetFileName)` are the file
  name of the target without / with the extension
  (`$<TARGET_FILE_BASE_NAME>` / `$<TARGET_FILE_NAME>`), `$(SolutionDir)` is
  the root (`${CMAKE_SOURCE_DIR}`), `$(SolutionDir)out` and `<root>/out` the
  binary directory (`${CMAKE_BINARY_DIR}`), `$(ProjectDir)`, `$(IntDir)` and
  `$(Configuration)` the project directories and `$<CONFIG>`.  NAME=\"value\"
  definitions lose the escapes of the Visual Studio command line.
* Link time code generation (`$WholeProgramOptimization` of `$General` and
  `$Compiler`, `$LinkTimeCodeGeneration`) is `INTERPROCEDURAL_OPTIMIZATION`
  of the configurations having it: `/GL` + `/LTCG` with MSVC, `-flto` with
  GCC and Clang.  `/define:LTCG` turns it on for every configuration but
  Debug on every platform, whatever the scripts say.  `S1_INTERPROCEDURAL_OPTIMIZATION=OFF` turns it off,
  compilers without it build without.  Profile guided optimization is not
  translated.
* Scripts can tell the CMake generator from the others with `$CMAKE`:
  `$File "vs_only.cpp" [!$CMAKE]`.  Files the old CMake build configured into
  `out` (`$SRCDIR\out\manifests\enable-visual-styles.manifest`) do not exist
  when vpc runs: make such `$File` entries `[!$CMAKE]`.  `$(SolutionDir)out`
  include directories and `$AdditionalManifestFiles` need nothing, they are
  not checked and point to the binary directory.
* `$LanguageStandard` is `CXX_STANDARD`, `S1_CXX_STANDARD` (17) when the
  scripts set none.  `$AdditionalManifestFiles` are sources of Windows
  executables and DLLs.
* Build events are replaced by `cmake --install` (see [Install](#install)).
  Other macros have no portable translation, the data file lists them as
  `# vpc:` notes.

### Custom build steps

A `$CustomBuildStep` of a `$File` becomes `s1_add_vpc_custom_build_step` in
the data file.  The scripts select the command line of a platform with
conditionals, as for Visual Studio and the makefiles:

```
$File "$SRCDIR\gcsdk\steammessages.proto"
{
	$Configuration
	{
		$CustomBuildStep
		{
			$Description	"Running Protocol Buffer Compiler on $(InputFileName)..."
			$CommandLine	"if not exist $GENERATED_PROTO_DIR mkdir $GENERATED_PROTO_DIR" "\n" \
							"$PROTOBUFDIR\protoc.exe --proto_path=$QUOTE$(InputDir).$QUOTE" \
							" --cpp_out=$GENERATED_PROTO_DIR $QUOTE$(InputPath)$QUOTE" [$WINDOWS]
			$CommandLine	"mkdir $GENERATED_PROTO_DIR 2> /dev/null;" "$LIBCOMMON/protoc" \
							" --proto_path=$QUOTE$(InputDir).$QUOTE" \
							" --cpp_out=$GENERATED_PROTO_DIR $QUOTE$(InputPath)$QUOTE" [$POSIX]
			$Outputs		"$GENERATED_PROTO_DIR\$(InputName).pb.cc;$GENERATED_PROTO_DIR\$(InputName).pb.h"
		}
	}
}
```

* Each line of `$CommandLine` (`"\n"` in the scripts) runs in the project
  directory, in `cmd` for Windows platforms and in `/bin/sh` for the others.
  The first failing line fails the step, like in Visual Studio.
* `$(InputPath)` is the absolute path of the file, `$(InputDir)` its
  directory with a trailing separator, `$(InputName)` the file name without
  and `$(InputFileName)` with the extension
  (`DoStandardVisualStudioReplacements`, as for the makefiles).  Windows
  commands get native paths with backslashes (cmd builtins as `copy` and
  `mkdir` need them) and keep the backslashes of the scripts; commands of
  other platforms get `/`.  `$(IntDir)` is the binary directory of the
  project, `%(FullPath)` and `%(Filename)` are `$(InputPath)` and
  `$(InputName)`, the other macros as above.  A step with a macro without
  translation (`$(VC_ExecutablePath_x64_x64)`) is a `# vpc:` note.
* `$Description` is the comment of the step, `$AdditionalDependencies` rerun
  it as the file itself does.
* `$Outputs` are added to the sources of the target (generated `.cpp` files
  are compiled, generated headers exist before the sources including them
  compile).  Relative outputs are relative to the project directory.  The
  build fails when the step does not write one of them.
* A step is the same for every configuration: when configurations differ,
  the first one is used and the data file notes it.

## Groups

Every `$Group` of groups.vgc is an option, `S1_BUILD_<GROUP>`
(`S1_BUILD_GAME`, `S1_BUILD_SHADERCOMPILE`, ...).  An enabled group builds its
projects and every project they link, directly or not: vpc computes that per
platform (`cmake/vpc/projects_<platform>.cmake`).  `game` and `hammer` are on
by default: the game and its tools.

```sh
cmake --preset release -DS1_BUILD_HAMMER=OFF          # the game only
cmake --preset release -DS1_BUILD_EVERYTHING=ON       # every project
```

## Install

`cmake --install` replaces the copies of post-build events: executables,
DLLs, shared libraries and PDBs go where the scripts put them, relative to
the parent of the root (`$GameOutputFile`, `$OUTBINDIR`, `$LIBPUBLIC`):
`<prefix>/game/bin`, `<prefix>/src/lib/public/x64`, ...  The prefix is that
parent by default, so files land where Visual Studio builds put them.
Shared libraries no project builds (SDL3, steam_api) are installed next to
what links them: a `.lib` with a `.dll` of the same name next to it is an
import library.

The root also configures the version headers and the manifest of
`build/*.cmake.in` into `${CMAKE_BINARY_DIR}` (`s1_configure_vpc_files`),
where `$(SolutionDir)out\build` points.

## Helpers

`cmake/s1` is shared by generated trees and by the build of vpc itself.
`include(S1)` brings all of them.  Functions take everything as arguments, the
`S1_*` cache options are only defaults.

| Function | |
| --- | --- |
| `s1_add_cxx_executable`, `s1_add_cxx_static_library`, `s1_add_cxx_shared_library`, `s1_add_cxx_object_library` | A target, its `s1::` alias, install and export. See `S1CxxTargets.cmake` for the arguments. |
| `s1_add_cxx_test` | A googletest executable.  `SUBJECT <target>` compiles it with the private build options of the target and links it. |
| `s1_add_imported_library` | A library file as `s1::imported::<name>`. |
| `s1_add_vpc_custom_build_step` | A `$CustomBuildStep` of a source file: its command lines in the shell of the platform, its outputs checked and added to the target. |
| `s1_install_package` | Install rules, `<package>Config.cmake` and the version file, for the install tree and the build tree. |
| `s1_add_clang_format_targets` | `format` and `format-check` targets. |
| `s1_target_sanitizers` | Sanitizers for one target. |

### Tests

Tests are not in VPC scripts.  Put them next to the script, into
`<project>.tests.cmake`, vpc does not touch it:

```cmake
s1_add_cxx_test(mathlib_test
  SUBJECT mathlib
  SOURCES mathlib_test.cpp)
```

The test gets the definitions, include directories, compile options and
features of `mathlib` for the same platform and configuration, its symbol
visibility and MSVC runtime, and links it.  Tests of executables can not link
them: list the sources the test needs.

googletest comes from `S1_GTEST_SOURCE_DIR` (built with the runtime and the
sanitizers of the tests) or `find_package(GTest)`.

### Packages

```cmake
find_package(everything CONFIG REQUIRED)   # install prefix or <build>/s1/package/everything
target_link_libraries(app PRIVATE s1::tier1)
```

VPC scripts do not say which headers are public, packages have none: add your
include directories.

## File names

Libraries get the names of the platform by default
(`S1_OUTPUT_NAMING=PLATFORM`): `libtier1.a` and `libengine.so` on Linux,
`libengine.dylib` on macOS, `tier1.lib` and `engine.dll` on Windows.  One
tree builds one architecture, so the architecture suffix of the scripts
(`tier164.a`, `engine64.so`) is dropped.

`S1_OUTPUT_NAMING=VPC` keeps the names of the scripts.  Source needs them:
it loads its modules at run time by those names
(`Sys_LoadModule("engine" DLL_EXT_STRING)`, `_DLL_EXT` is `64.so` on
linux64).  With platform names change that code too.  Executables always keep
the names of the scripts (`hl2_linux`), people and scripts run them.
`OUTPUT_NAMING` of a target overrides it.

## Versions

The root project has the version `<base>.<number of commits>`, like vpc:
`git rev-list --count HEAD` of the tree is the tweak, 0 without Git or
history (source archives).  `vpc /cmake /cmakeversion:1.2.3 ...` sets the
base, 1.0.0 without it.  `-DS1_PROJECT_VERSION=1.2.3.4` sets the whole
version.  It is `s1_project_version` (`S1Version.cmake`), vpc gets its own
version with it too.

Shared libraries get the version of the project.  `S1_LIBRARY_VERSION=1.2.3`
sets another one, `S1_LIBRARY_VERSION=OFF` none.  The result:
`libengine.so.1.2.3` with the `SONAME` `libengine.so.1` and the
`libengine.so` link on Linux, `libengine.1.dylib` on macOS, the image version
of the DLL on Windows.  The ABI version is the major version, or
`S1_LIBRARY_SOVERSION`.  `VERSION`, `SOVERSION` and `NO_VERSION` of a target
override them.

## Options

| Option | Default | |
| --- | --- | --- |
| `S1_PLATFORM` | detected | VPC platform of the projects. |
| `S1_PROJECT_VERSION` | from Git | Version of the root project instead of `<base>.<commits>`. |
| `S1_BUILD_TESTS` | top level | Build `<project>.tests.cmake` tests. |
| `S1_GTEST_SOURCE_DIR` | empty | googletest sources, empty: `find_package(GTest)`. |
| `S1_SANITIZERS` | empty | `address`, `undefined`, `leak`, `memory`, `thread`. |
| `S1_SANITIZERS_FATAL` | `ON` | Stop at the first UndefinedBehaviorSanitizer report. |
| `S1_ENABLE_CLANG_TIDY` | `OFF` | Run clang-tidy while compiling. |
| `S1_CLANG_TIDY_WARNINGS_AS_ERRORS` | `OFF` | |
| `S1_CLANG_FORMAT_ON_BUILD` | `OFF` | Reformat sources before building. |
| `S1_WARNINGS_AS_ERRORS` | `ON` | Honor `$TreatWarningsAsErrors` of the scripts. |
| `S1_INTERPROCEDURAL_OPTIMIZATION` | `ON` | Honor link time code generation of the scripts (LTCG, LTO). |
| `S1_MSVC_STATIC_RUNTIME` | `OFF` | `/MT` instead of `/MD`. |
| `S1_OUTPUT_NAMING` | `PLATFORM` | Library names: `PLATFORM` (`libengine.so`) or `VPC` (`engine64.so`). |
| `S1_LIBRARY_VERSION` | project version | Version of shared libraries (`libengine.so.1.2.3`), `OFF`: none. |
| `S1_LIBRARY_SOVERSION` | major version | ABI version (`libengine.so.1`). |
| `S1_RUNTIME_OUTPUT_DIRECTORY` | `<build>/bin` | Executables and DLLs, together. |
| `S1_INSTALL` | top level | Install rules and package files. |

Sanitizers per compiler: MSVC `address`; Apple Clang `address`, `undefined`,
`thread`; GCC `address`, `undefined`, `leak`, `thread`; Clang on Linux also
`memory`.  Unsupported ones and invalid combinations fail at configure time.

## Adding a platform

1. A platform conditional in `utils/vpc/conditionals.cpp` (and its macros in
   `CVPC::SetMacrosAndConditionals`), like `LINUXRISCV64`.
2. A row in `kPlatforms` of `utils/vpc/projectgenerator_cmake.cpp`: the VPC
   name, `CMAKE_SYSTEM_NAME` and the architecture.
3. If compilers call the architecture something new, a row in
   `s1_normalize_arch` (`cmake/s1/S1Platform.cmake`).

## CMake version

Generated trees and vpc need CMake 3.28 (Ubuntu 24.04, CI runners) and use the
policies of CMake 4.2: `cmake_minimum_required(VERSION 3.28...4.2)`.  It is
`kCMakeMinimumRequired` in `projectgenerator_cmake.cpp` and the top of
`CMakeLists.txt`.

## Tests of the generator

* `VpcCMake.*Golden*` compare the generated files of `tests/data/cmake_example`
  (all platforms) and of the Source example projects (`linux64`, `win64`,
  `osxarm64`) with `tests/data/golden/cmake_*`.  The output does not depend on
  the host: the golden files are the same everywhere.
* `VpcCMake.ExampleBuildsTestsAndInstalls` generates the example, builds it
  with the compiler, architecture and sanitizers of the vpc build, runs its
  tests, installs it and builds a consumer of its package from the build tree
  and from the install tree (`tests/cmake_example_test.cmake`).
