// Copyright (c) 2024 The Source Authors. All rights reserved.

// Regression tests that run the real vpc executable.
//
// They build a fake source tree in a temporary directory: the real VPC scripts
// (tests/data/vpc_scripts), a static library, a shared library and an executable
// project (tests/data/projects) and fake, empty source files for everything the
// projects list.  Then VPC generates projects and a solution for it.
//
// Generated makefiles are compared with golden files in tests/data/golden, with
// the temporary directory replaced by @ROOT@.  After an intended change in the
// output run the tests with VPC_UPDATE_GOLDEN=1 to rewrite the golden files, and
// review the diff.

#include <gtest/gtest.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <algorithm>  // dimhotepus: std::sort.
#include <iterator>
#include <random>  // dimhotepus: std::random_device, std::mt19937_64.
#include <sstream>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <iostream>
#include <thread>
#endif

#include "vpc_test_config.h"

namespace {

namespace fs = std::filesystem;

constexpr char kExamples[][16] = {"appframework", "vstdlib", "launcher_main"};

std::string ReadFile(const fs::path &path) {
  std::ifstream stream(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}

void WriteFile(const fs::path &path, const std::string &text) {
  fs::create_directories(path.parent_path());
  std::ofstream stream(path, std::ios::binary);
  stream << text;
}

std::string ReplaceAll(std::string text, const std::string &what,
                       const std::string &with) {
  if (what.empty()) return text;
  for (size_t pos{0}; (pos = text.find(what, pos)) != std::string::npos;
       pos += with.size()) {
    text.replace(pos, what.size(), with);
  }
  return text;
}

// dimhotepus: vpc writes absolute paths of Windows hosts in Cygwin form in
// makefiles (C:\dir -> /cygdrive/C/dir, see V_MakeAbsoluteCygwinPath).
// Returns that form of `path`, or "" when it has no drive letter.
std::string CygwinPath(const fs::path &path) {
  const std::string generic{path.generic_string()};
  if (generic.size() < 3 || generic[1] != ':' || generic[2] != '/') return {};
  return "/cygdrive/" + generic.substr(0, 1) + generic.substr(2);
}

// Makes generated text independent of where the test tree lives.
std::string Normalize(std::string text, const fs::path &root) {
  text = ReplaceAll(text, "\r\n", "\n");
  text = ReplaceAll(text, root.generic_string(), "@ROOT@");
  text = ReplaceAll(text, root.string(), "@ROOT@");
  text = ReplaceAll(text, CygwinPath(root), "@ROOT@");
  // dimhotepus: Scripts reach out of the tree ($SRCDIR\..\game), Xcode
  // projects have such paths absolute.  The parent is a unique directory of
  // the test (see TempTree), so this is safe and the same on every host.
  text = ReplaceAll(text, root.parent_path().generic_string(), "@PARENT@");
  text = ReplaceAll(text, root.parent_path().string(), "@PARENT@");
  text = ReplaceAll(text, CygwinPath(root.parent_path()), "@PARENT@");
  return text;
}

// A directory removed when the test ends.
class TempTree {
 public:
  TempTree() {
    static int counter{0};
    static std::mt19937_64 random{std::random_device{}()};
    const fs::path base{fs::temp_directory_path()};
    do {
      top_ = base / ("vpc_test_" + std::to_string(random()) + "_" +
                     std::to_string(counter++));
    } while (!fs::create_directory(top_));
    // Symlinks (macOS /var -> /private/var) must not change what VPC sees.
    top_ = fs::canonical(top_);

    // dimhotepus: The tree is one level down, so paths leaving it
    // ($SRCDIR\..\game) stay in a directory of this test, whose name Normalize
    // can replace.  It was the system temporary directory, which differs per
    // host (/tmp, /var/folders/..., %TEMP%).
    root_ = top_ / "src";
    fs::create_directory(root_);
  }

  ~TempTree() {
    std::error_code ignored;
    fs::remove_all(top_, ignored);
  }

  TempTree(const TempTree &) = delete;
  TempTree &operator=(const TempTree &) = delete;

  const fs::path &root() const { return root_; }

 private:
  fs::path top_;   // unique per test, removed at the end
  fs::path root_;  // the source tree, top_/src
};

struct RunResult {
  int exit_code;
  std::string output;
};

// dimhotepus: On Windows vpc refuses to run unless it is at
// <source root>/devtools/bin/vpc.exe (it is bound to the vpc_scripts next to
// it): "Executable not running from 'devtools/bin'".  Running the one in the build directory failed
// every test.  A real checkout has it there, so the fake tree gets a copy.  The
// check does not exist on POSIX; VPC_TEST_COPY_EXE=1 copies there too, to try
// this on any host.
#if defined(_WIN32)
constexpr bool kVpcMustRunFromSourceTree{true};
#else
constexpr bool kVpcMustRunFromSourceTree{false};
#endif

fs::path VpcExecutable(const fs::path &root) {
  if (!kVpcMustRunFromSourceTree && std::getenv("VPC_TEST_COPY_EXE") == nullptr) {
    return fs::path{VPC_EXE_PATH};
  }

  const fs::path exe{root / "devtools" / "bin" /
                     fs::path{VPC_EXE_PATH}.filename()};
  if (!fs::exists(exe)) {
    fs::create_directories(exe.parent_path());
    fs::copy_file(fs::path{VPC_EXE_PATH}, exe);

    // dimhotepus: Copy DLLs next to vpc too, the copy does not start without
    // them (0xc0000135).  The MSVC ASan runtime is there in sanitizer builds.
    for (const auto &entry :
         fs::directory_iterator(fs::path{VPC_EXE_PATH}.parent_path())) {
      if (entry.is_regular_file() && entry.path().extension() == ".dll") {
        fs::copy_file(entry.path(), exe.parent_path() / entry.path().filename(),
                      fs::copy_options::skip_existing);
      }
    }
  }
  return exe;
}

#if !defined(_WIN32)
// dimhotepus: How long one vpc run may take.  It takes ~2 seconds even under
// sanitizers, so this is a hang.  Must be well below the ctest TIMEOUT (300 s):
// when ctest kills the test there is no output at all to see where vpc hung.
constexpr auto kVpcRunTimeout = std::chrono::seconds(120);

// dimhotepus: Runs vpc with a deadline.  std::system waits forever, and a hung
// vpc (seen on ARM64 GCC ASan) only showed up as an opaque ctest timeout.  On
// timeout vpc gets SIGABRT first: with handle_abort=1 the sanitizers print the
// stack where it hangs, then SIGKILL.  The output so far ends up in the result.
RunResult RunVpcWithTimeout(const fs::path &directory,
                            const std::string &arguments,
                            const fs::path &output_file) {
  const std::string exe{VpcExecutable(directory).string()};

  std::vector<std::string> args{exe};
  {
    std::istringstream split(arguments);
    for (std::string arg; split >> arg;) args.push_back(arg);
  }

  std::vector<char *> argv;
  for (auto &arg : args) argv.push_back(arg.data());
  argv.push_back(nullptr);

  // Everything the child needs is prepared before fork: only async signal safe
  // calls are allowed between fork and exec in a multithreaded process.
  const std::string dir{directory.string()};
  const std::string log{output_file.string()};
  const char *asan_options{std::getenv("ASAN_OPTIONS")};
  const std::string child_asan_options{
      std::string{asan_options ? asan_options : ""} +
      (asan_options && *asan_options ? ":" : "") + "handle_abort=1"};

  std::cerr << "[vpc] " << arguments << std::endl;
  const auto start = std::chrono::steady_clock::now();

  const pid_t pid{fork()};
  if (pid < 0) return {-1, "fork failed"};

  if (pid == 0) {
    if (chdir(dir.c_str()) != 0) _exit(126);
    const int fd{open(log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644)};
    if (fd < 0) _exit(126);
    dup2(fd, STDOUT_FILENO);
    dup2(fd, STDERR_FILENO);
    close(fd);
    setenv("ASAN_OPTIONS", child_asan_options.c_str(), 1);
    execv(argv[0], argv.data());
    _exit(127);
  }

  int status{0};
  bool timed_out{false};
  for (;;) {
    const pid_t done{waitpid(pid, &status, WNOHANG)};
    if (done == pid) break;
    if (done < 0) return {-1, "waitpid failed"};

    if (!timed_out && std::chrono::steady_clock::now() - start > kVpcRunTimeout) {
      timed_out = true;
      kill(pid, SIGABRT);
      // Give the sanitizer time to symbolize and print the stack.
      for (int i = 0; i < 300 && waitpid(pid, &status, WNOHANG) == 0; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }
      kill(pid, SIGKILL);
      waitpid(pid, &status, 0);
      break;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }

  const auto seconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - start)
                           .count() /
                       1000.0;
  std::cerr << "[vpc] finished in " << seconds << " s" << std::endl;

  RunResult result;
  result.output = ReadFile(output_file);
  if (timed_out) {
    result.exit_code = 2000;
    result.output += "\n*** vpc did not finish in " +
                     std::to_string(kVpcRunTimeout.count()) +
                     " seconds and was killed.  Output above is up to the hang.\n";
  } else if (WIFEXITED(status)) {
    result.exit_code = WEXITSTATUS(status);
  } else {
    result.exit_code = 1000 + status;
    if (WIFSIGNALED(status)) {
      result.output += "\n*** vpc was killed by signal " +
                       std::to_string(WTERMSIG(status)) + ".\n";
    }
  }
  return result;
}
#endif

// Runs vpc in `directory` and captures stdout + stderr.
RunResult RunVpc(const fs::path &directory, const std::string &arguments) {
  const fs::path output_file{directory / "vpc_output.log"};

#if !defined(_WIN32)
  // dimhotepus: With a deadline, see RunVpcWithTimeout.
  RunResult timed{RunVpcWithTimeout(directory, arguments, output_file)};
  fs::remove(output_file);
  return timed;
#else
  std::string command{"\"" + VpcExecutable(directory).string() + "\" " + arguments +
                      " > \"" + output_file.string() + "\" 2>&1"};
  // cmd /c strips the outer quotes.
  command = "\"" + command + "\"";

  const fs::path previous{fs::current_path()};
  fs::current_path(directory);
  const int status{std::system(command.c_str())};
  fs::current_path(previous);

  RunResult result;
  result.exit_code = status;
  result.output = ReadFile(output_file);
  fs::remove(output_file);
  return result;
#endif
}

// Creates the VPC scripts, the example projects and the group file VPC includes.
void CreateSourceTree(const fs::path &root) {
  const fs::path data{VPC_TEST_DATA_DIR};

  fs::copy(data / "vpc_scripts", root / "vpc_scripts", fs::copy_options::recursive);

  for (const char *name : kExamples) {
    fs::create_directories(root / name);
    fs::copy_file(data / "projects" / name / (std::string{name} + ".vpc"),
                  root / name / (std::string{name} + ".vpc"));
  }

  // projects.vgc includes the group file of the DirectX proxy projects, which
  // are not interesting here.
  WriteFile(root / "utils" / "dx_proxy" / "dx_proxy_all.vgc", "// Fake.\n");
}

// VPC reports files a project lists that do not exist, and scripts it can not
// open.  Create all of them (empty) so projects see a complete tree, the same
// way a real checkout would have them.  Returns the result of the last run.
RunResult RunVpcWithFakeSources(const fs::path &root, const std::string &arguments) {
  RunResult result;

  for (int attempt = 0; attempt < 8; attempt++) {
    result = RunVpc(root, arguments);

    bool created{false};
    std::string project;
    std::istringstream lines(result.output);
    for (std::string line; std::getline(lines, line);) {
      if (!line.empty() && line.back() == '\r') line.pop_back();

      const std::string kParsing{"Parsing: "};
      const std::string kMissing{"WARNING: File '"};
      const std::string kCannotOpen{"ERROR: Cannot open "};

      if (line.rfind(kParsing, 0) == 0) {
        project = fs::path(line.substr(kParsing.size())).stem().string();
      } else if (line.rfind(kMissing, 0) == 0 && !project.empty()) {
        const size_t end{line.find("' does not exist")};
        if (end == std::string::npos) continue;

        const fs::path file{(root / project / line.substr(kMissing.size(),
                                                           end - kMissing.size()))
                                .lexically_normal()};
        if (!fs::exists(file)) {
          WriteFile(file, "// Fake.\n");
          created = true;
        }
      } else if (line.rfind(kCannotOpen, 0) == 0 && !project.empty()) {
        const fs::path file{
            (root / project / line.substr(kCannotOpen.size())).lexically_normal()};
        if (!fs::exists(file)) {
          WriteFile(file, "// Fake.\n");
          created = true;
        }
      }
    }

    if (!created) break;
  }

  return result;
}

// Re-run the final generation from scratch: fake files exist now, remove outputs.
void RemoveGeneratedFiles(const fs::path &root) {
  std::vector<fs::path> generated;
  for (const auto &entry : fs::recursive_directory_iterator(root)) {
    const std::string name{entry.path().filename().string()};
    if (name.find("_linux") != std::string::npos ||
        name.find("_osx") != std::string::npos ||
        name.find("out_sln") != std::string::npos) {
      generated.push_back(entry.path());
    }
  }

  std::error_code ignored;
  for (const auto &path : generated) fs::remove_all(path, ignored);
}

// dimhotepus: Golden file checks run on every host: vpc generates Linux
// makefiles and Xcode projects on Windows too, and the output must not depend
// on the host.  Visual Studio projects can be generated on Windows hosts only.

// The first line that differs, for readable failures.
std::string FirstDifference(const std::string &expected, const std::string &actual) {
  std::istringstream e(expected), a(actual);
  std::string expected_line, actual_line;
  for (int line = 1;; line++) {
    const bool has_expected{static_cast<bool>(std::getline(e, expected_line))};
    const bool has_actual{static_cast<bool>(std::getline(a, actual_line))};
    if (!has_expected && !has_actual) return "no difference";
    if (has_expected != has_actual || expected_line != actual_line) {
      return "line " + std::to_string(line) + "\n  expected: " +
             (has_expected ? expected_line : "<end>") + "\n  actual:   " +
             (has_actual ? actual_line : "<end>");
    }
  }
}

struct GoldenFile {
  const char *generated;  // relative to the tree root
  const char *golden;     // relative to tests/data/golden
};

const GoldenFile kLinux64Goldens[] = {
    {"vstdlib/vstdlib_linux64.mak", "vstdlib_linux64.mak"},
    {"vstdlib/vstdlib_linux64.project", "vstdlib_linux64.project"},
    {"appframework/appframework_linux64.mak", "appframework_linux64.mak"},
    {"appframework/appframework_linux64.project", "appframework_linux64.project"},
    {"launcher_main/launcher_main_linux64.mak", "launcher_main_linux64.mak"},
    {"launcher_main/launcher_main_linux64.project", "launcher_main_linux64.project"},
    {"out_sln.mak", "out_sln.mak"},
};

constexpr char kLinux64Arguments[] =
    "/linux64 +vstdlib +appframework +launcher_main /mksln out_sln";

// dimhotepus: The ARM64 Linux platform.  The master makefile has the same name
// as for linux64, so its golden file gets the platform suffix.
const GoldenFile kLinuxArm64Goldens[] = {
    {"vstdlib/vstdlib_linuxarm64.mak", "vstdlib_linuxarm64.mak"},
    {"vstdlib/vstdlib_linuxarm64.project", "vstdlib_linuxarm64.project"},
    {"appframework/appframework_linuxarm64.mak", "appframework_linuxarm64.mak"},
    {"appframework/appframework_linuxarm64.project",
     "appframework_linuxarm64.project"},
    {"launcher_main/launcher_main_linuxarm64.mak", "launcher_main_linuxarm64.mak"},
    {"launcher_main/launcher_main_linuxarm64.project",
     "launcher_main_linuxarm64.project"},
    {"out_sln.mak", "out_sln_linuxarm64.mak"},
};

constexpr char kLinuxArm64Arguments[] =
    "/linuxarm64 +vstdlib +appframework +launcher_main /mksln out_sln";

// Compares normalized generated text with tests/data/golden/`golden_name`, or
// rewrites the golden file with VPC_UPDATE_GOLDEN=1.
//
// dimhotepus: On a mismatch or a missing golden file the actual text is saved
// to VPC_GOLDEN_ACTUAL_DIR (build/Testing/golden-actual), which CI uploads with
// the test logs: review it and copy it to tests/data/golden.  This is how
// golden files of a host you do not have (Windows) are created.
//
// `any_host`: the output must be the same on every host (Linux makefiles and
// Xcode projects).  Then a difference seen on one host only is a vpc bug, not a
// golden file to update: the message says so.
void ExpectMatchesGolden(const std::string &generated_name,
                         const std::string &golden_name,
                         const std::string &actual, bool any_host) {
  const fs::path golden{fs::path{VPC_TEST_DATA_DIR} / "golden" / golden_name};
  if (std::getenv("VPC_UPDATE_GOLDEN") != nullptr) {
    WriteFile(golden, actual);
    return;
  }

  const bool exists{fs::exists(golden)};
  const std::string expected{exists ? ReadFile(golden) : std::string{}};
  if (exists && actual == expected) return;

  const fs::path saved{fs::path{VPC_GOLDEN_ACTUAL_DIR} / golden_name};
  WriteFile(saved, actual);

  if (!exists) {
    ADD_FAILURE() << "missing golden file " << golden << " for " << generated_name
                  << ".  Generated text saved to " << saved
                  << ", review it and copy it there.";
    return;
  }

  ADD_FAILURE() << generated_name << " differs from golden " << golden_name
                << ", first difference at " << FirstDifference(expected, actual)
                << "\nGenerated text saved to " << saved
                << (any_host
                        ? "\nThis output must not depend on the host.  If other "
                          "hosts pass, fix vpc, do not copy this file to the "
                          "golden files."
                        : "");
}

// Generates the example projects with `arguments` and compares the generated
// files with their golden files (or rewrites those with VPC_UPDATE_GOLDEN=1).
template <size_t size>
void ExpectGoldenFiles(const char *arguments, const GoldenFile (&goldens)[size]) {
  // dimhotepus: Xcode object ids are salted randomly per run unless asked
  // otherwise.  vpc inherits our environment (each test is its own process).
#if defined(_WIN32)
  _putenv_s("VPC_DETERMINISTIC_XCODE_OIDS", "1");
#else
  setenv("VPC_DETERMINISTIC_XCODE_OIDS", "1", 1);
#endif

  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), arguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;
  EXPECT_EQ(result.output.find("does not exist"), std::string::npos) << result.output;

  for (const GoldenFile &file : goldens) {
    const fs::path generated{tree.root() / file.generated};
    ASSERT_TRUE(fs::exists(generated)) << file.generated << "\n" << result.output;

    const std::string actual{Normalize(ReadFile(generated), tree.root())};
    EXPECT_GT(actual.size(), 100u) << file.generated;

    ExpectMatchesGolden(file.generated, file.golden, actual, true);
  }
}

TEST(VpcRegression, LinuxExamplesMatchGoldenFiles) {
  ExpectGoldenFiles(kLinux64Arguments, kLinux64Goldens);
}

// dimhotepus: ARM64 targets are separate platforms.
TEST(VpcRegression, LinuxArm64ExamplesMatchGoldenFiles) {
  ExpectGoldenFiles(kLinuxArm64Arguments, kLinuxArm64Goldens);
}

// dimhotepus: Xcode projects (macOS targets), generated on every host.
const GoldenFile kOsx64Goldens[] = {
    {"out.xcodeproj/project.pbxproj", "out_osx64.pbxproj"},
};

const GoldenFile kOsxArm64Goldens[] = {
    {"out.xcodeproj/project.pbxproj", "out_osxarm64.pbxproj"},
};

TEST(VpcRegression, MacExamplesMatchGoldenFiles) {
  ExpectGoldenFiles("/osx64 +vstdlib +appframework +launcher_main /mksln out",
                    kOsx64Goldens);
}

TEST(VpcRegression, MacArm64ExamplesMatchGoldenFiles) {
  ExpectGoldenFiles("/osxarm64 +vstdlib +appframework +launcher_main /mksln out",
                    kOsxArm64Goldens);
}

#if defined(_WIN32)

// dimhotepus: Visual Studio projects and solution of `platform` (win64,
// winarm64) against golden files.  The generated files are discovered: every
// .vcxproj, .vcxproj.filters and the .slnx.  Golden names get the platform
// appended when the file name does not have it (out.slnx -> out_win64.slnx).
void ExpectVisualStudioGoldenFiles(const std::string &platform) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/" + platform +
                       " /2026 +vstdlib +appframework +launcher_main /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;

  std::vector<fs::path> generated;
  for (const auto &entry : fs::recursive_directory_iterator(tree.root())) {
    const std::string name{entry.path().filename().string()};
    const auto ends_with = [&name](const std::string &suffix) {
      return name.size() >= suffix.size() &&
             name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
    };
    if (ends_with(".vcxproj") || ends_with(".vcxproj.filters") ||
        ends_with(".slnx")) {
      generated.push_back(entry.path());
    }
  }
  std::sort(generated.begin(), generated.end());

  // 3 projects (+ filters) and the solution.
  EXPECT_GE(generated.size(), 4u) << result.output;

  for (const fs::path &path : generated) {
    std::string golden_name{path.filename().string()};
    if (golden_name.find(platform) == std::string::npos) {
      const size_t dot{golden_name.find('.')};
      golden_name.insert(dot == std::string::npos ? golden_name.size() : dot,
                         "_" + platform);
    }

    const std::string relative{
        fs::relative(path, tree.root()).generic_string()};
    ExpectMatchesGolden(relative, golden_name,
                        Normalize(ReadFile(path), tree.root()), false);
  }
}

TEST(VpcRegression, WindowsExamplesMatchGoldenFiles) {
  ExpectVisualStudioGoldenFiles("win64");
}

TEST(VpcRegression, WindowsArm64ExamplesMatchGoldenFiles) {
  ExpectVisualStudioGoldenFiles("winarm64");
}

#endif  // _WIN32

#if !defined(_WIN32)

TEST(VpcRegression, LinuxArm64HasItsOwnPlatformSettings) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), kLinuxArm64Arguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("Target Platform: linuxarm64"), std::string::npos)
      << result.output;

  // Only ARM64 files: x86-64 ones are not produced.
  EXPECT_FALSE(fs::exists(tree.root() / "vstdlib/vstdlib_linux64.mak"));

  const std::string lib{
      ReadFile(tree.root() / "appframework/appframework_linuxarm64.mak")};
  EXPECT_NE(lib.find("TARGET_PLATFORM=linuxarm64"), std::string::npos);
  // Own output directory ($PLATSUBDIR) and binary suffix.
  EXPECT_NE(lib.find("lib/public/linux_arm64/appframeworkarm64.a"),
            std::string::npos)
      << lib;
  EXPECT_NE(lib.find("-DPLATFORM_64BITS"), std::string::npos);
  // $ARM64 is set, so the scripts' x86 only SSE defines are left out.
  EXPECT_EQ(lib.find("_XM_SSE"), std::string::npos) << lib;

  const std::string dll{ReadFile(tree.root() / "vstdlib/vstdlib_linuxarm64.mak")};
  EXPECT_NE(dll.find("DLL_EXT=arm64.so"), std::string::npos) << dll;

  // No amd64 Steam Runtime chroot for an ARM64 target.
  const std::string solution{ReadFile(tree.root() / "out_sln.mak")};
  EXPECT_EQ(solution.find("amd64"), std::string::npos) << solution;
  EXPECT_EQ(solution.find("CHROOT_CONF :="), std::string::npos) << solution;
}

TEST(VpcRegression, X64HasX86OnlySettingsArm64DoesNot) {
  // The x86-64 counterpart of the check above: $X64 is set, $ARM64 is not.
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), kLinux64Arguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  const std::string lib{
      ReadFile(tree.root() / "appframework/appframework_linux64.mak")};
  EXPECT_NE(lib.find("_XM_SSE"), std::string::npos) << lib;
  EXPECT_NE(lib.find("lib/public/linux64/appframework64.a"), std::string::npos);
  EXPECT_NE(ReadFile(tree.root() / "out_sln.mak").find("steamrt_scout_amd64"),
            std::string::npos);
}

// Adds project "ostest" with `$File "impl_$os.cpp"` and the given candidates.
void CreateOsFileProject(const fs::path &root,
                         std::initializer_list<const char *> candidates) {
  WriteFile(root / "ostest" / "ostest.vpc",
            "$Macro SRCDIR \"..\"\n"
            "$Macro OUTLIBDIR \"$SRCDIR\\lib\\public$PLATSUBDIR\"\n"
            "$Include \"$SRCDIR\\vpc_scripts\\source_lib_base.vpc\"\n"
            "$Project \"ostest\"\n"
            "{\n"
            "  $Folder \"Source Files\"\n"
            "  {\n"
            "    $File \"impl_$os.cpp\"\n"
            "  }\n"
            "}\n");
  for (const char *candidate : candidates) {
    WriteFile(root / "ostest" / (std::string{"impl_"} + candidate + ".cpp"),
              "// Fake.\n");
  }

  const fs::path projects{root / "vpc_scripts" / "projects.vgc"};
  WriteFile(projects, ReadFile(projects) +
                          "\n$Project \"ostest\"\n{\n"
                          "\t\"ostest\\ostest.vpc\"\t[$WINDOWS||$POSIX]\n}\n");
}

// Which impl_$os.cpp the generated makefile of "ostest" compiles.
std::string ResolvedOsFile(const fs::path &root, const char *platform) {
  const std::string makefile{ReadFile(
      root / "ostest" / (std::string{"ostest_"} + platform + ".mak"))};
  const size_t at{makefile.find("impl_")};
  if (at == std::string::npos) return {};
  return makefile.substr(at, makefile.find(".cpp", at) + 4 - at);
}

// The generated Xcode project of `solution`, empty if none.
std::string ReadXcodeProject(const fs::path &root, const char *solution) {
  return ReadFile(root / (std::string{solution} + ".xcodeproj") /
                  "project.pbxproj");
}

TEST(VpcRegression, OsxArm64BuildsForAppleSilicon) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/osxarm64 +vstdlib +appframework /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("Target Platform: osxarm64"), std::string::npos)
      << result.output;

  const std::string project{ReadXcodeProject(tree.root(), "out")};
  ASSERT_FALSE(project.empty()) << result.output;

  // Apple silicon only, no Intel architectures.
  const size_t archs{project.find("ARCHS = (")};
  ASSERT_NE(archs, std::string::npos);
  const std::string archList{
      project.substr(archs, project.find(");", archs) - archs)};
  EXPECT_NE(archList.find("arm64"), std::string::npos) << archList;
  EXPECT_EQ(archList.find("x86_64"), std::string::npos) << archList;
  EXPECT_EQ(archList.find("i386"), std::string::npos) << archList;

  EXPECT_NE(project.find("-arch arm64"), std::string::npos);
  EXPECT_EQ(project.find("-arch x86_64"), std::string::npos);
  EXPECT_NE(project.find("osx_arm64"), std::string::npos);
  EXPECT_NE(project.find("PLATFORM_64BITS"), std::string::npos);
  EXPECT_EQ(project.find("_XM_SSE"), std::string::npos);
}

TEST(VpcRegression, Osx64StaysIntel) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/osx64 +vstdlib +appframework /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  const std::string project{ReadXcodeProject(tree.root(), "out")};
  ASSERT_FALSE(project.empty()) << result.output;
  EXPECT_EQ(project.find("-arch arm64"), std::string::npos);
  EXPECT_NE(project.find("-arch x86_64"), std::string::npos);
  EXPECT_EQ(project.find("osx_arm64"), std::string::npos);

  // dimhotepus: ARCHS was i386 (32 bit) for the 64 bit platform.
  const size_t archs{project.find("ARCHS = (")};
  ASSERT_NE(archs, std::string::npos);
  const std::string archList{
      project.substr(archs, project.find(");", archs) - archs)};
  EXPECT_NE(archList.find("x86_64"), std::string::npos) << archList;
  EXPECT_EQ(archList.find("i386"), std::string::npos) << archList;
}

TEST(VpcRegression, OsFilesPreferTheExactPlatform) {
  // $os resolves to the most specific existing file: the platform, then its
  // OS family, then posix, then any.
  TempTree tree;
  CreateSourceTree(tree.root());
  CreateOsFileProject(tree.root(), {"linuxarm64", "linux64", "linux", "posix"});

  RunResult result{RunVpcWithFakeSources(tree.root(), "/linuxarm64 +ostest")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(ResolvedOsFile(tree.root(), "linuxarm64"), "impl_linuxarm64.cpp");

  result = RunVpcWithFakeSources(tree.root(), "/linux64 +ostest");
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(ResolvedOsFile(tree.root(), "linux64"), "impl_linux64.cpp");
}

TEST(VpcRegression, OsFilesFallBackToTheOsFamily) {
  TempTree tree;
  CreateSourceTree(tree.root());
  CreateOsFileProject(tree.root(), {"linux", "posix", "any"});

  const RunResult result{RunVpcWithFakeSources(tree.root(), "/linuxarm64 +ostest")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(ResolvedOsFile(tree.root(), "linuxarm64"), "impl_linux.cpp");
}

TEST(VpcRegression, OsFilesFallBackToPosixThenAny) {
  TempTree tree;
  CreateSourceTree(tree.root());
  CreateOsFileProject(tree.root(), {"win", "posix", "any"});

  RunResult result{RunVpcWithFakeSources(tree.root(), "/linuxarm64 +ostest")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(ResolvedOsFile(tree.root(), "linuxarm64"), "impl_posix.cpp");

  fs::remove(tree.root() / "ostest" / "impl_posix.cpp");
  result = RunVpcWithFakeSources(tree.root(), "/linuxarm64 +ostest");
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(ResolvedOsFile(tree.root(), "linuxarm64"), "impl_any.cpp");
}

TEST(VpcRegression, ProjectTypesComeFromTheScripts) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), kLinux64Arguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  // vstdlib.vpc is a shared library, appframework.vpc a static one and
  // launcher_main.vpc an executable.
  EXPECT_NE(ReadFile(tree.root() / "vstdlib/vstdlib_linux64.mak").find("CONFTYPE=dll"),
            std::string::npos);
  EXPECT_NE(ReadFile(tree.root() / "appframework/appframework_linux64.mak")
                .find("CONFTYPE=lib"),
            std::string::npos);
  EXPECT_NE(ReadFile(tree.root() / "launcher_main/launcher_main_linux64.mak")
                .find("CONFTYPE=exe"),
            std::string::npos);
}

TEST(VpcRegression, ListedSourcesEndUpInTheProject) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), kLinux64Arguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  const std::string makefile{ReadFile(tree.root() / "vstdlib/vstdlib_linux64.mak")};
  for (const char *source : {"random.cpp", "KeyValuesSystem.cpp", "cvar.cpp"}) {
    EXPECT_NE(makefile.find(source), std::string::npos) << source;
  }
}

TEST(VpcRegression, SecondRunIsUpToDate) {
  TempTree tree;
  CreateSourceTree(tree.root());

  ASSERT_EQ(RunVpcWithFakeSources(tree.root(), kLinux64Arguments).exit_code, 0);

  // Nothing changed: VPC recognizes that and regenerates nothing.
  const RunResult second{RunVpc(tree.root(), kLinux64Arguments)};
  EXPECT_EQ(second.exit_code, 0) << second.output;
  EXPECT_NE(second.output.find("Passes CRC Checks"), std::string::npos)
      << second.output;
  EXPECT_EQ(second.output.find("Requires Rebuild"), std::string::npos)
      << second.output;
}

TEST(VpcRegression, ChangedScriptIsRegenerated) {
  TempTree tree;
  CreateSourceTree(tree.root());

  ASSERT_EQ(RunVpcWithFakeSources(tree.root(), kLinux64Arguments).exit_code, 0);

  // Touch the script content: its CRC no longer matches the generated project.
  const fs::path script{tree.root() / "vstdlib" / "vstdlib.vpc"};
  WriteFile(script, ReadFile(script) + "\n// changed\n");

  const RunResult second{RunVpc(tree.root(), kLinux64Arguments)};
  EXPECT_EQ(second.exit_code, 0) << second.output;
  EXPECT_NE(second.output.find("Requires Rebuild"), std::string::npos)
      << second.output;
}

TEST(VpcRegression, ThirtyTwoBitTargetUsesItsOwnFiles) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/linux32 +vstdlib +appframework /mksln out32")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  EXPECT_TRUE(fs::exists(tree.root() / "vstdlib/vstdlib_linux32.mak"));
  EXPECT_TRUE(fs::exists(tree.root() / "appframework/appframework_linux32.mak"));
  EXPECT_TRUE(fs::exists(tree.root() / "out32.mak"));
  // The 64 bit files are not produced.
  EXPECT_FALSE(fs::exists(tree.root() / "vstdlib/vstdlib_linux64.mak"));
}

TEST(VpcRegression, SingleProjectWithoutSolution) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(tree.root(), "/linux64 +vstdlib")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  EXPECT_TRUE(fs::exists(tree.root() / "vstdlib/vstdlib_linux64.mak"));
  EXPECT_FALSE(fs::exists(tree.root() / "appframework/appframework_linux64.mak"));
}

TEST(VpcRegression, RegeneratesAfterOutputsAreRemoved) {
  TempTree tree;
  CreateSourceTree(tree.root());

  ASSERT_EQ(RunVpcWithFakeSources(tree.root(), kLinux64Arguments).exit_code, 0);
  const std::string first{
      Normalize(ReadFile(tree.root() / "vstdlib/vstdlib_linux64.mak"), tree.root())};

  RemoveGeneratedFiles(tree.root());
  ASSERT_FALSE(fs::exists(tree.root() / "vstdlib/vstdlib_linux64.mak"));

  const RunResult again{RunVpc(tree.root(), kLinux64Arguments)};
  ASSERT_EQ(again.exit_code, 0) << again.output;

  // Generation is deterministic.
  EXPECT_EQ(Normalize(ReadFile(tree.root() / "vstdlib/vstdlib_linux64.mak"),
                      tree.root()),
            first);
}

TEST(VpcRegression, WindowsTargetsAreRejectedOnThisHost) {
  TempTree tree;
  CreateSourceTree(tree.root());

  // Visual Studio generators only exist on Windows.  This used to dereference a
  // null generator.
  const RunResult result{RunVpc(tree.root(), "/win64 /2026 +vstdlib /mksln win.slnx")};
  EXPECT_NE(result.exit_code, 0);
  EXPECT_NE(result.output.find("Unable to generate projects"), std::string::npos)
      << result.output;
}

TEST(VpcRegression, WindowsArm64TargetsAreRejectedOnThisHost) {
  // dimhotepus: Same for the Windows ARM64 platform.
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{
      RunVpc(tree.root(), "/winarm64 /2026 +vstdlib /mksln win.slnx")};
  EXPECT_NE(result.exit_code, 0);
  EXPECT_NE(result.output.find("Unable to generate projects"), std::string::npos)
      << result.output;
}

#else  // _WIN32

TEST(VpcRegression, WindowsExamplesGenerateASolution) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/win64 /2026 +vstdlib +appframework +launcher_main /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;

  EXPECT_TRUE(fs::exists(tree.root() / "out.slnx")) << result.output;
}

// All generated .vcxproj files under `directory`, concatenated.
std::string ReadVcxprojs(const fs::path &directory) {
  std::string all;
  for (const auto &entry : fs::recursive_directory_iterator(directory)) {
    if (entry.path().extension() == ".vcxproj") all += ReadFile(entry.path());
  }
  return all;
}

TEST(VpcRegression, WindowsArm64ExamplesGenerateAnArm64Solution) {
  // dimhotepus: WINARM64 is a separate platform: ARM64 in Visual Studio.
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(),
      "/winarm64 /2026 +vstdlib +appframework +launcher_main /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;

  const std::string solution{ReadFile(tree.root() / "out.slnx")};
  EXPECT_NE(solution.find("<Platform Name=\"ARM64\" />"), std::string::npos)
      << solution;
  EXPECT_EQ(solution.find("x64"), std::string::npos) << solution;

  const std::string projects{ReadVcxprojs(tree.root())};
  ASSERT_FALSE(projects.empty()) << result.output;
  EXPECT_NE(projects.find("|ARM64"), std::string::npos);
  EXPECT_EQ(projects.find("|x64"), std::string::npos);
  EXPECT_NE(projects.find("MachineARM64"), std::string::npos);
  EXPECT_EQ(projects.find("MachineX64"), std::string::npos);
  // x86 only settings are left out.
  EXPECT_EQ(projects.find("StreamingSIMDExtensions2"), std::string::npos);
  EXPECT_EQ(projects.find("_XM_SSE"), std::string::npos);
  EXPECT_NE(projects.find("PLATFORM_64BITS"), std::string::npos);
}

#endif  // _WIN32

// Makes vstdlib.vpc expand $PLATSUBDIR *before* the base script that sets it, and
// export the result as a preprocessor definition, so tests can see the value.
void ExpandPlatSubDirEarly(const fs::path &root) {
  const fs::path script{root / "vstdlib" / "vstdlib.vpc"};
  std::string text{ReplaceAll(ReadFile(script), "\r\n", "\n")};

  const std::string anchor{"$Macro SRCDIR"};
  const size_t at{text.find(anchor)};
  ASSERT_NE(at, std::string::npos);
  text.insert(at, "$Macro EARLY \"$PLATSUBDIR\"\n");

  const std::string define{"\"$BASE;VSTDLIB_DLL_EXPORT\""};
  ASSERT_NE(text.find(define), std::string::npos);
  text = ReplaceAll(text, define, "\"$BASE;EARLY=$EARLY;VSTDLIB_DLL_EXPORT\"");

  WriteFile(script, text);
}

// The value of EARLY=... in a generated file, or "" if absent.
std::string EarlyValue(const std::string &generated) {
  const size_t at{generated.find("EARLY=")};
  if (at == std::string::npos) return {};
  const size_t end{generated.find_first_of(" ;\"<\n\r", at)};
  return generated.substr(at + 6, end - at - 6);
}

#if !defined(_WIN32)

// On Linux VPC's own $PLATSUBDIR equals what platform_dirs.vpc sets, so an
// override that leaks between projects would be invisible.  Make the script
// value different from VPC's.
void MakePlatSubDirScriptDiffer(const fs::path &root) {
  const fs::path script{root / "vpc_scripts" / "platform_dirs.vpc"};
  const std::string text{ReplaceAll(ReadFile(script), "\r\n", "\n")};

  const std::string line{"\"\\linux64\" [$LINUX64]"};
  ASSERT_NE(text.find(line), std::string::npos);
  WriteFile(script, ReplaceAll(text, line, "\"\\scriptdir\" [$LINUX64]"));
}

TEST(VpcRegression, MacroValuesDoNotDependOnProjectOrder) {
  // $PLATSUBDIR is set by VPC and overridden by vpc_scripts/platform_dirs.vpc.
  // Internal macros survived between projects, so the first project saw VPC's
  // value until its script ran and every later project saw the previous
  // project's: the same script gave different results depending on order.
  std::string values[2];
  const char *orders[] = {"+vstdlib +appframework", "+appframework +vstdlib"};

  for (int i = 0; i < 2; i++) {
    TempTree tree;
    CreateSourceTree(tree.root());
    MakePlatSubDirScriptDiffer(tree.root());
    ExpandPlatSubDirEarly(tree.root());

    const RunResult result{RunVpcWithFakeSources(
        tree.root(), std::string{"/linux64 "} + orders[i] + " /mksln out")};
    ASSERT_EQ(result.exit_code, 0) << result.output;

    values[i] = EarlyValue(ReadFile(tree.root() / "vstdlib/vstdlib_linux64.mak"));
  }

  EXPECT_FALSE(values[0].empty());
  EXPECT_EQ(values[0], values[1]);
}

#else  // _WIN32

TEST(VpcRegression, WindowsPlatSubDirIsX64EvenWhenExpandedEarly) {
  // The built in default was "\win64" while platform_dirs.vpc says "\x64".
  TempTree tree;
  CreateSourceTree(tree.root());
  ExpandPlatSubDirEarly(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/win64 /2022 +vstdlib +appframework /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  bool found{false};
  for (const auto &entry : fs::recursive_directory_iterator(tree.root() / "vstdlib")) {
    if (entry.path().extension() != ".vcxproj") continue;

    const std::string value{EarlyValue(ReadFile(entry.path()))};
    EXPECT_EQ(value, "\\x64") << entry.path();
    found = true;
  }
  EXPECT_TRUE(found) << "no .vcxproj generated\n" << result.output;
}

TEST(VpcRegression, WindowsArm64PlatSubDirIsArm64) {
  // dimhotepus: ARM64 output goes to its own directory, VPC's built in value
  // and platform_dirs.vpc agree.
  TempTree tree;
  CreateSourceTree(tree.root());
  ExpandPlatSubDirEarly(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(), "/winarm64 /2022 +vstdlib +appframework /mksln out")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  bool found{false};
  for (const auto &entry : fs::recursive_directory_iterator(tree.root() / "vstdlib")) {
    if (entry.path().extension() != ".vcxproj") continue;

    const std::string value{EarlyValue(ReadFile(entry.path()))};
    EXPECT_EQ(value, "\\arm64") << entry.path();
    found = true;
  }
  EXPECT_TRUE(found) << "no .vcxproj generated\n" << result.output;
}

#endif  // _WIN32

TEST(VpcRegression, UnknownProjectIsAnError) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpc(tree.root(), "+doesnotexist")};
  EXPECT_NE(result.exit_code, 0);
  EXPECT_NE(result.output.find("No recognized project"), std::string::npos)
      << result.output;
}

TEST(VpcRegression, SolutionNeedsAFilename) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpc(tree.root(), "+vstdlib /mksln")};
  EXPECT_NE(result.exit_code, 0);
  EXPECT_NE(result.output.find("requires a filename"), std::string::npos)
      << result.output;
}

TEST(VpcRegression, HelpIsPrinted) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpc(tree.root(), "/?")};
  EXPECT_EQ(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("usage: vpc"), std::string::npos) << result.output;
}

TEST(VpcRegression, ErrorExitIsClean) {
  // The error path used to call exit() and run global destructors, which
  // used already destroyed singletons.  Under sanitizers that is a report and a
  // non zero (different) exit code; here it must be the plain error code 1.
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpc(tree.root(), "/linux64 +vstdlib +appframework +launcher_main")};
  // launcher_main includes ../tier0/tier0_exclude.vpc, which does not exist yet.
  EXPECT_EQ(result.exit_code, 1) << result.output;
  EXPECT_NE(result.output.find("Cannot open"), std::string::npos) << result.output;
}


// dimhotepus: CMake generator (vpc /cmake).  Its output must not depend on the
// host: the golden files are the same for every host.

// The example of the CMake generator, tests/data/cmake_example (without the
// consumer project, which uses the generated package).
void CreateCMakeExampleTree(const fs::path &root) {
  const fs::path example{fs::path{VPC_TEST_DATA_DIR} / "cmake_example"};
  for (const char *directory : {"vpc_scripts", "public", "mathlib", "greeter", "app"}) {
    fs::copy(example / directory, root / directory, fs::copy_options::recursive);
  }
}

// Files vpc /cmake generated, relative to `root` and sorted.  Not the helper
// modules (copies of cmake/s1), not hand written <project>.tests.cmake.
std::vector<std::string> GeneratedCMakeFiles(const fs::path &root) {
  std::vector<std::string> files;
  for (const auto &entry : fs::recursive_directory_iterator(root)) {
    if (!entry.is_regular_file()) continue;
    const std::string relative{entry.path().lexically_relative(root).generic_string()};
    const std::string name{entry.path().filename().string()};
    if (relative.rfind("cmake/s1/", 0) == 0) continue;
    if (name.size() > 12 && name.compare(name.size() - 12, 12, ".tests.cmake") == 0) {
      continue;
    }
    if (name == "CMakeLists.txt" || entry.path().extension() == ".cmake") {
      files.push_back(relative);
    }
  }
  std::sort(files.begin(), files.end());
  return files;
}

// Compares generated files with tests/data/golden/<golden_dir>, both ways:
// a golden file nothing generates any more fails too.
void ExpectCMakeGoldenFiles(const fs::path &root, const std::string &golden_dir) {
  const std::vector<std::string> files{GeneratedCMakeFiles(root)};
  for (const std::string &file : files) {
    ExpectMatchesGolden(file, golden_dir + "/" + file,
                        Normalize(ReadFile(root / file), root), true);
  }

  if (std::getenv("VPC_UPDATE_GOLDEN") != nullptr) return;

  const fs::path goldens{fs::path{VPC_TEST_DATA_DIR} / "golden" / golden_dir};
  if (!fs::exists(goldens)) return;
  for (const auto &entry : fs::recursive_directory_iterator(goldens)) {
    if (!entry.is_regular_file()) continue;
    const std::string relative{
        entry.path().lexically_relative(goldens).generic_string()};
    EXPECT_NE(std::find(files.begin(), files.end(), relative), files.end())
        << "golden file " << golden_dir << "/" << relative
        << " is not generated any more, remove it.";
  }
}

// dimhotepus: /define:LTCG: link time code generation of Release.
constexpr char kCMakeExampleArguments[] =
    "/cmake /example /define:LTCG +everything";

TEST(VpcCMake, ExampleMatchesGoldenFiles) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{RunVpc(tree.root(), kCMakeExampleArguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;

  // Root, platforms, a project list per platform, a CMakeLists.txt per
  // project directory and a data file per project and platform.
  EXPECT_EQ(GeneratedCMakeFiles(tree.root()).size(), 1u + 1u + 9u + 3u + 27u)
      << result.output;
  EXPECT_TRUE(fs::exists(tree.root() / "CMakePresets.json"));
  EXPECT_TRUE(fs::exists(tree.root() / "cmake" / "s1" / "S1CxxTargets.cmake"));
  EXPECT_TRUE(fs::exists(tree.root() / "cmake" / "s1" / "templates" /
                         "S1PackageConfig.cmake.in"));

  ExpectCMakeGoldenFiles(tree.root(), "cmake_example");
}

TEST(VpcCMake, SourceExamplesMatchGoldenFiles) {
  TempTree tree;
  CreateSourceTree(tree.root());

  const RunResult result{RunVpcWithFakeSources(
      tree.root(),
      "/cmake /hl2 /define:LTCG /linux64 /win64 /osxarm64 +vstdlib +appframework "
      "+launcher_main")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("ERROR"), std::string::npos) << result.output;

  EXPECT_EQ(GeneratedCMakeFiles(tree.root()).size(), 1u + 1u + 3u + 3u + 9u)
      << result.output;
  ExpectCMakeGoldenFiles(tree.root(), "cmake_source");
}

TEST(VpcCMake, GeneratesOnlyTheRequestedPlatforms) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{
      RunVpc(tree.root(), "/cmake /example /linuxarm64 +everything")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  const std::string platforms{
      ReadFile(tree.root() / "cmake" / "vpc" / "platforms.cmake")};
  EXPECT_NE(platforms.find("NAME linuxarm64 SYSTEM Linux ARCH arm64"),
            std::string::npos)
      << platforms;
  EXPECT_EQ(platforms.find("linux64"), std::string::npos) << platforms;
  EXPECT_TRUE(fs::exists(tree.root() / "mathlib" / "mathlib_linuxarm64.cmake"));
  EXPECT_FALSE(fs::exists(tree.root() / "mathlib" / "mathlib_win64.cmake"));
  // The game names the root project.
  EXPECT_NE(ReadFile(tree.root() / "CMakeLists.txt").find("project(Example\n"),
            std::string::npos);
}

TEST(VpcCMake, SecondRunWritesNothing) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  ASSERT_EQ(RunVpc(tree.root(), kCMakeExampleArguments).exit_code, 0);
  const RunResult second{RunVpc(tree.root(), kCMakeExampleArguments)};
  ASSERT_EQ(second.exit_code, 0) << second.output;
  EXPECT_NE(second.output.find("CMake: 0 files written"), std::string::npos)
      << second.output;
}

TEST(VpcCMake, FilesNotGeneratedByVpcAreKept) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const std::string mine{"cmake_minimum_required(VERSION 3.28)\nproject(mine)\n"};
  WriteFile(tree.root() / "CMakeLists.txt", mine);

  const RunResult result{RunVpc(tree.root(), kCMakeExampleArguments)};
  EXPECT_NE(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("was not generated by VPC"), std::string::npos)
      << result.output;
  EXPECT_EQ(ReadFile(tree.root() / "CMakeLists.txt"), mine);
}

TEST(VpcCMake, ProjectsNoLongerBuiltLoseTheirData) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  ASSERT_EQ(RunVpc(tree.root(), kCMakeExampleArguments).exit_code, 0);
  ASSERT_TRUE(fs::exists(tree.root() / "app" / "app_win64.cmake"));

  // app is built on POSIX only now.
  const fs::path groups{tree.root() / "vpc_scripts" / "default.vgc"};
  WriteFile(groups, ReplaceAll(ReplaceAll(ReadFile(groups), "\r\n", "\n"),
                               "\"app\\app.vpc\"\n", "\"app\\app.vpc\" [$POSIX]\n"));

  const RunResult result{RunVpc(tree.root(), kCMakeExampleArguments)};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_FALSE(fs::exists(tree.root() / "app" / "app_win64.cmake")) << result.output;
  EXPECT_FALSE(fs::exists(tree.root() / "app" / "app_win64.cmake.vpc_crc"));
  EXPECT_TRUE(fs::exists(tree.root() / "app" / "app_linux64.cmake"));
  EXPECT_EQ(ReadFile(tree.root() / "cmake" / "vpc" / "projects_win64.cmake")
                .find("\"app\""),
            std::string::npos);
}

TEST(VpcCMake, UnknownPlatformListIsAnError) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{
      RunVpc(tree.root(), "/cmake /example /cmakeplatforms:linux64,amiga +everything")};
  EXPECT_NE(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("unknown platform amiga"), std::string::npos)
      << result.output;
}

TEST(VpcCMake, VersionGoesToTheRootProject) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{
      RunVpc(tree.root(), "/cmake /example /cmakeversion:2.1.7 /linux64 +everything")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  // The base version, the tweak is the number of commits (S1Version.cmake).
  // Shared libraries get the project version by default (S1CxxTargets.cmake).
  const std::string root{ReadFile(tree.root() / "CMakeLists.txt")};
  EXPECT_NE(root.find("  BASE 2.1.7\n"), std::string::npos) << root;
  EXPECT_NE(root.find("  VERSION ${s1_version}\n"), std::string::npos) << root;
}

TEST(VpcCMake, InvalidVersionIsAnError) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{
      RunVpc(tree.root(), "/cmake /example /cmakeversion:1.x /linux64 +everything")};
  EXPECT_NE(result.exit_code, 0) << result.output;
  EXPECT_NE(result.output.find("/cmakeversion:1.x is not"), std::string::npos)
      << result.output;
  EXPECT_FALSE(fs::exists(tree.root() / "CMakeLists.txt"));
}

TEST(VpcCMake, NeedsExactlyOneGame) {
  TempTree tree;
  CreateSourceTree(tree.root());

  for (const char *arguments :
       {"/cmake /linux64 +vstdlib", "/cmake /hl2 /episodic /linux64 +vstdlib"}) {
    const RunResult result{RunVpc(tree.root(), arguments)};
    EXPECT_NE(result.exit_code, 0) << arguments << "\n" << result.output;
    EXPECT_NE(result.output.find("needs exactly one game"), std::string::npos)
        << arguments << "\n" << result.output;
  }
  EXPECT_FALSE(fs::exists(tree.root() / "CMakeLists.txt"));
}

TEST(VpcCMake, GroupsBuildWhatTheirProjectsLink) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const RunResult result{RunVpc(tree.root(), "/cmake /example /linux64 +everything")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  // "game" lists app only, app links mathlib and greeter.
  const std::string projects{
      ReadFile(tree.root() / "cmake" / "vpc" / "projects_linux64.cmake")};
  for (const char *project : {"app", "greeter", "mathlib"}) {
    EXPECT_NE(projects.find(std::string{"NAME "} + project + " GROUPS game everything"),
              std::string::npos)
        << projects;
  }

  // An option per group, game is on by default.
  const std::string root{ReadFile(tree.root() / "CMakeLists.txt")};
  EXPECT_NE(root.find("option(S1_BUILD_GAME \"Build $Group game.\" ON)"),
            std::string::npos)
      << root;
  EXPECT_NE(root.find("option(S1_BUILD_EVERYTHING \"Build $Group everything.\" OFF)"),
            std::string::npos)
      << root;
}

TEST(VpcCMake, LtcgIsLinkTimeOptimizationOnEveryPlatform) {
  TempTree tree;
  CreateSourceTree(tree.root());

  // The scripts select LTCG on Windows only, /define:LTCG is for every
  // platform.  Without it there is none.
  const fs::path data{tree.root() / "vstdlib" / "vstdlib_linux64.cmake"};
  for (const bool ltcg : {false, true}) {
    const RunResult result{RunVpcWithFakeSources(
        tree.root(), std::string{"/cmake /hl2 /linux64 /win64 "} +
                         (ltcg ? "/define:LTCG " : "") + "+vstdlib")};
    ASSERT_EQ(result.exit_code, 0) << result.output;
    for (const char *platform : {"linux64", "win64"}) {
      const std::string text{ReadFile(tree.root() / "vstdlib" /
                                      (std::string{"vstdlib_"} + platform +
                                       ".cmake"))};
      EXPECT_EQ(text.find("INTERPROCEDURAL_OPTIMIZATION_CONFIGS Release "
                          "RelWithDebInfo MinSizeRel") != std::string::npos,
                ltcg)
          << platform << "\n"
          << text;
    }
  }
}

TEST(VpcCMake, ScriptsSeeTheCMakeGenerator) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  // $CMAKE tells the CMake generator: files it does not need, or which do not
  // exist when vpc runs (configured by CMake), are [!$CMAKE].
  const fs::path script{tree.root() / "mathlib" / "mathlib.vpc"};
  WriteFile(script,
            ReplaceAll(ReplaceAll(ReadFile(script), "\r\n", "\n"),
                       "\t\t$File \"mathlib.cpp\"\n",
                       "\t\t$File \"mathlib.cpp\"\n"
                       "\t\t$File \"$SRCDIR\\out\\build\\configured.h\" [!$CMAKE]\n"
                       "\t\t$File \"vs_only.cpp\" [!$CMAKE]\n"
                       "\t\t$File \"cmake_only.cpp\" [$CMAKE]\n"));
  WriteFile(tree.root() / "mathlib" / "vs_only.cpp", "// VS.\n");
  WriteFile(tree.root() / "mathlib" / "cmake_only.cpp", "// CMake.\n");

  const RunResult result{RunVpc(tree.root(), "/cmake /example /linux64 +everything")};
  ASSERT_EQ(result.exit_code, 0) << result.output;
  EXPECT_EQ(result.output.find("does not exist"), std::string::npos) << result.output;

  const std::string data{ReadFile(tree.root() / "mathlib" / "mathlib_linux64.cmake")};
  EXPECT_EQ(data.find("configured.h"), std::string::npos) << data;
  EXPECT_NE(data.find("\"cmake_only.cpp\""), std::string::npos) << data;
  EXPECT_EQ(data.find("vs_only.cpp"), std::string::npos) << data;
}

// A $CustomBuildStep runs the command line the scripts select for the
// platform in its shell: cmd with native paths on Windows, sh elsewhere.
TEST(VpcCMake, CustomBuildStepsRunInTheShellOfThePlatform) {
  TempTree tree;
  CreateCMakeExampleTree(tree.root());

  const fs::path script{tree.root() / "mathlib" / "mathlib.vpc"};
  WriteFile(script,
            ReplaceAll(ReplaceAll(ReadFile(script), "\r\n", "\n"),
                       "\t\t$File \"mathlib.cpp\"\n",
                       "\t\t$File \"mathlib.cpp\"\n"
                       "\t\t$File \"tables\\table.def\"\n"
                       "\t\t{\n"
                       "\t\t\t$Configuration\n"
                       "\t\t\t{\n"
                       "\t\t\t\t$CustomBuildStep\n"
                       "\t\t\t\t{\n"
                       "\t\t\t\t\t$Description \"Tables of $(InputFileName)\"\n"
                       "\t\t\t\t\t$CommandLine \"if not exist $(IntDir)gen\\ mkdir $(IntDir)gen\\\" \"\\n\" "
                       "\"tables.exe $QUOTE$(InputPath)$QUOTE $(InputDir). a;b\" [$WINDOWS]\n"
                       "\t\t\t\t\t$CommandLine \"mkdir -p $(IntDir)gen; [ -d $(InputDir) ] && "
                       "tables $(InputDir)$(InputName).def $(uname -s) ${HOME}\" [$POSIX]\n"
                       "\t\t\t\t\t$Outputs \"$(IntDir)gen\\$(InputName).h;$(IntDir)gen\\$(InputName).cpp\"\n"
                       "\t\t\t\t\t$AdditionalDependencies \"tables.py\"\n"
                       "\t\t\t\t}\n"
                       "\t\t\t}\n"
                       "\t\t}\n"
                       "\t\t$File \"bad.def\"\n"
                       "\t\t{\n"
                       "\t\t\t$Configuration\n"
                       "\t\t\t{\n"
                       "\t\t\t\t$CustomBuildStep\n"
                       "\t\t\t\t{\n"
                       "\t\t\t\t\t$CommandLine \"tool $(UnknownMacro)\"\n"
                       "\t\t\t\t\t$Outputs \"bad.h\"\n"
                       "\t\t\t\t}\n"
                       "\t\t\t}\n"
                       "\t\t}\n"));
  fs::create_directories(tree.root() / "mathlib" / "tables");
  WriteFile(tree.root() / "mathlib" / "tables" / "table.def", "table\n");
  WriteFile(tree.root() / "mathlib" / "bad.def", "bad\n");

  const RunResult result{
      RunVpc(tree.root(), "/cmake /example /linux64 /win64 +everything")};
  ASSERT_EQ(result.exit_code, 0) << result.output;

  const std::string linux_data{
      ReadFile(tree.root() / "mathlib" / "mathlib_linux64.cmake")};
  EXPECT_NE(linux_data.find("s1_add_vpc_custom_build_step(mathlib\n"
                            "  INPUT \"tables/table.def\"\n"
                            "  SHELL SH\n"
                            "  COMMENT \"Tables of table.def\"\n"
                            "  COMMANDS\n"
                            "    \"mkdir -p ${CMAKE_CURRENT_BINARY_DIR}/gen; "
                            "[ -d ${CMAKE_CURRENT_SOURCE_DIR}/tables/ ] && "
                            "tables ${CMAKE_CURRENT_SOURCE_DIR}/tables/table.def "
                            "$(uname -s) \\${HOME}\"\n"
                            "  OUTPUTS\n"
                            "    \"${CMAKE_CURRENT_BINARY_DIR}/gen/table.h\"\n"
                            "    \"${CMAKE_CURRENT_BINARY_DIR}/gen/table.cpp\"\n"
                            "  DEPENDS\n"
                            "    \"tables.py\"\n"
                            ")\n"),
            std::string::npos)
      << linux_data;
  EXPECT_NE(linux_data.find("# vpc: custom build step of bad.def is not "
                            "translated: macro $(UnknownMacro) has no "
                            "translation"),
            std::string::npos)
      << linux_data;
  EXPECT_EQ(linux_data.find("\"bad.def\"\n  SHELL"), std::string::npos)
      << linux_data;

  // A line may end with a backslash, ; is no list separator.
  const std::string windows_data{
      ReadFile(tree.root() / "mathlib" / "mathlib_win64.cmake")};
  EXPECT_NE(windows_data.find(
                "  SHELL CMD\n"
                "  COMMENT \"Tables of table.def\"\n"
                "  COMMANDS\n"
                "    \"if not exist ${s1_vpc_native_binary_dir}\\\\gen\\\\ mkdir "
                "${s1_vpc_native_binary_dir}\\\\gen\\\\\"\n"
                "    \"tables.exe \\\"${s1_vpc_native_source_dir}\\\\tables\\\\"
                "table.def\\\" ${s1_vpc_native_source_dir}\\\\tables\\\\. a;b\"\n"
                "  OUTPUTS\n"
                "    \"${s1_vpc_native_binary_dir}\\\\gen\\\\table.h\"\n"
                "    \"${s1_vpc_native_binary_dir}\\\\gen\\\\table.cpp\"\n"),
            std::string::npos)
      << windows_data;
}

}  // namespace
