# Valve Project Creator

[![Build](https://github.com/Source-Authors/vpc/actions/workflows/build.yml/badge.svg)](https://github.com/Source-Authors/vpc/actions/workflows/build.yml)
[![GitHub Repo Size in Bytes](https://img.shields.io/github/repo-size/Source-Authors/vpc.svg)](https://github.com/Source-Authors/vpc)

Valve Project Creator is a tool to generate build systems for Visual Studio, Xbox 360, PlayStation 3, Xcode and Make.

See https://developer.valvesoftware.com/wiki/Valve_Project_Creator

## Target platforms

Select the target platform with a command line switch, scripts test it with the
conditional of the same name.  ARM64 targets are separate platforms: `$WIN64`,
`$LINUX64` and `$OSX64` mean x86-64.

| Switch         | Conditional    | `$PLATSUBDIR`   | Generator          | Architecture |
|----------------|----------------|-----------------|--------------------|--------------|
| `/win32`       | `$WIN32`       | `\.`            | Visual Studio      | x86          |
| `/win64`       | `$WIN64`       | `\x64`          | Visual Studio      | x86-64       |
| `/winarm64`    | `$WINARM64`    | `\arm64`        | Visual Studio      | ARM64        |
| `/linux32`     | `$LINUX32`     | `\linux32`      | Make               | x86          |
| `/linux64`     | `$LINUX64`     | `\linux64`      | Make               | x86-64       |
| `/linuxarm64`  | `$LINUXARM64`  | `\linux_arm64`  | Make               | ARM64        |
| `/osx32`       | `$OSX32`       | `\osx32`        | Xcode              | x86          |
| `/osx64`       | `$OSX64`       | `\osx64`        | Xcode              | x86-64       |
| `/osxarm64`    | `$OSXARM64`    | `\osx_arm64`    | Xcode              | ARM64        |

Visual Studio projects need a Windows host, Make and Xcode projects can be
generated on any host.

Conditionals set for groups of platforms:

* `$WINDOWS`, `$LINUXALL`, `$OSXALL`: any platform of that OS.
* `$POSIX`: Linux and macOS platforms.
* `$X64`: any x86-64 platform (`$WIN64`, `$LINUX64`, `$OSX64`).
* `$ARM64`: any ARM64 platform (`$WINARM64`, `$LINUXARM64` , `$OSXARM64`).

Linux binaries carry an architecture suffix so they never mix: `tier064.so` for
x86-64 and `tier0arm64.so` for ARM64 (32 bit ones have none).  `$os` in a file
name picks the most specific existing file: the platform (`impl_linuxarm64.cpp`),
its OS (`impl_linux.cpp`), `posix`, then `any`.

## Per-file compiler flags

`$GCC_ExtraCompilerFlags` set on a `$File` is added after the configuration's
flags, for that file only, in makefiles and Xcode projects (the CPU features of
SIMD sources, for example).  Makefiles add them as a `private` target-specific
value, so a precompiled header built for that object does not get them.  Xcode
has one value per file for all configurations: the flags of the first
configuration (Debug, then Release) which has any; vpc warns for every
configuration with other flags or none.

A file with CPU flags of its own can not use a precompiled header built
without them: GCC compiles it without the header (`-Winvalid-pch` warns), Clang
stops.  Give such files `$Create/UsePrecompiledHeader "Not Using Precompiled
Headers"`.

## Linux builds

Master makefiles do not run in the Steam Runtime (scout) schroot any more: run
make inside the Steam Runtime SDK container (x86-64) or a Debian 13 one
(ARM64).

## macOS run paths

Libraries get `@rpath/<name>.dylib` install names. Every library and
executable gets `LD_RUNPATH_SEARCH_PATHS`: its own directory and the engine
bin directory (`$SRCDIR/../game/bin$PLATSUBDIR`) relative to where it is
installed (`$GameOutputFile`, or `$OutputFile` of executables). For example
`game/hl2_osx` gets `@loader_path @loader_path/bin/osx64`, and a mod library in
`game/<mod>/bin/osx64` gets `@loader_path @loader_path/../../../bin/osx64`, as
the RUNPATH (`$ORIGIN`) of Linux binaries. No `DYLD_LIBRARY_PATH` is needed.

## Build dependencies

A project depends on the projects it links by name (`$Lib`, `$ImpLib`; not
`$LibExternal` / `$ImpLibExternal`) and on its `$AdditionalProjectDependencies`.
A library removed again with `-$Lib`, `-$ImpLib` or `-$File` (as the
`*_exclude.vpc` scripts do) is no dependency.  Only projects generated in the
same vpc run count, so the same platform and phase (and game, for game
projects).  Other names, such as external libraries, are skipped; `/v` lists
them.

- Visual Studio projects reference them with `ProjectReference`.  The reference
  sets build order only (`LinkLibraryDependencies` and
  `ReferenceOutputAssembly` are false), and the libraries are still linked
  through `$Lib` / `$ImpLib`.
  `.slnx` solutions get the same build dependencies as `.sln` ones
  (`BuildDependency`).
- Project makefiles list the dependencies' makefiles in `PROJECT_DEPENDENCIES`.
  `devtools/makefile_base_posix.mak` builds them first when a project makefile
  runs on its own.  Master makefiles pass `NO_PROJECT_DEPS=1` because they
  order the projects themselves.

Which projects a run generates is part of each project's up-to-date check.
A project last generated by a run with other projects is regenerated, so the
first run with this vpc regenerates every project; no `/f` is needed.
