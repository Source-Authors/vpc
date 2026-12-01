// Copyright Valve Corporation, All rights reserved.
//
// Purpose: CMake generator.
//
// dimhotepus: New generator.  `vpc /cmake` runs the scripts once per target
// platform and writes one CMake tree for all of them.  See
// projectgenerator_cmake.cpp.

#ifndef VPC_PROJECTGENERATOR_CMAKE_H_
#define VPC_PROJECTGENERATOR_CMAKE_H_

#include <cstddef>

namespace vpc::cmake {

// A file of the CMake helper modules (cmake/s1 in the vpc repository), built
// into vpc so a generated tree is complete.  The text is split in chunks: MSVC
// limits one string literal to 16 KiB.
struct EmbeddedFile {
  const char *path;  // relative to the generated cmake/s1 directory
  const char *const *chunks;
  std::size_t chunk_count;
};

// Defined in the source CMake generates from cmake/s1 (VpcEmbedFiles.cmake).
extern const EmbeddedFile kEmbeddedFiles[];
extern const std::size_t kEmbeddedFileCount;

// Called by every vpc pass before projects are parsed: collects the game and
// the groups, and fails unless exactly one game is given.
void CMakePassStarted();

// True when the command line asks for CMake generation (/cmake).
[[nodiscard]] bool IsCMakeGenerationRequested(int argc, char **argv);

// Runs vpc once per target platform and writes the CMake tree.  Returns the
// process exit code.
[[nodiscard]] int RunCMakeGeneration(int argc, char **argv);

}  // namespace vpc::cmake

#endif  // !VPC_PROJECTGENERATOR_CMAKE_H_
