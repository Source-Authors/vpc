// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of string helpers (tier1/strtools.cpp).

#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "tier1/strtools.h"
#include "tier1/utlvector.h"

namespace {

TEST(StrTools, StrncpyTruncatesAndTerminates) {
  char buffer[6];
  std::memset(buffer, 'x', sizeof(buffer));

  V_strncpy(buffer, "hello world", sizeof(buffer));
  EXPECT_STREQ(buffer, "hello");

  V_strncpy(buffer, "hi", sizeof(buffer));
  EXPECT_STREQ(buffer, "hi");
}

TEST(StrTools, SnprintfTruncatesAndTerminates) {
  char buffer[8];
  const intp written{V_snprintf(buffer, sizeof(buffer), "%s-%d", "abcdef", 12345)};

  EXPECT_EQ(std::strlen(buffer), 7u);
  EXPECT_STREQ(buffer, "abcdef-");
  // Truncation is reported either as -1 (Windows) or as the length that would
  // have been written (POSIX): both are "does not fit".
  EXPECT_TRUE(written < 0 || written >= static_cast<intp>(sizeof(buffer)));
}

TEST(StrTools, CaseInsensitiveCompare) {
  EXPECT_EQ(V_stricmp("Hello", "hELLO"), 0);
  EXPECT_LT(V_stricmp("apple", "Banana"), 0);
  EXPECT_GT(V_stricmp("Cherry", "banana"), 0);
  EXPECT_EQ(V_strnicmp("HelloWorld", "helloMARS", 5), 0);
  EXPECT_NE(V_strnicmp("HelloWorld", "helloMARS", 6), 0);
}

TEST(StrTools, LowerAndUpper) {
  char text[] = "MiXeD 123";
  V_strlower(text);
  EXPECT_STREQ(text, "mixed 123");
  V_strupr(text);
  EXPECT_STREQ(text, "MIXED 123");
}

TEST(StrTools, StripExtension) {
  char out[64];

  V_StripExtension("dir/file.cpp", out, sizeof(out));
  EXPECT_STREQ(out, "dir/file");

  V_StripExtension("file", out, sizeof(out));
  EXPECT_STREQ(out, "file");

  // A dot in a directory name is not an extension.
  V_StripExtension("dir.d/file", out, sizeof(out));
  EXPECT_STREQ(out, "dir.d/file");
}

TEST(StrTools, FileExtension) {
  EXPECT_STREQ(V_GetFileExtension("dir/file.cpp"), "cpp");
  EXPECT_TRUE(V_GetFileExtension("dir/file") == nullptr);
  EXPECT_TRUE(V_GetFileExtension("dir.d/file") == nullptr);
}

TEST(StrTools, FileBase) {
  char out[64];
  V_FileBase("some/dir/file.name.txt", out, sizeof(out));
  EXPECT_STREQ(out, "file.name");
}

TEST(StrTools, ExtractFilePath) {
  char out[64];
  ASSERT_TRUE(V_ExtractFilePath("a/b/c.txt", out, sizeof(out)));
  EXPECT_STREQ(out, "a/b/");

  EXPECT_FALSE(V_ExtractFilePath("c.txt", out, sizeof(out)));
}

TEST(StrTools, AppendSlash) {
  char path[32] = "dir";
  V_AppendSlash(path, sizeof(path));
  EXPECT_EQ(path[3], CORRECT_PATH_SEPARATOR);
  EXPECT_EQ(path[4], '\0');

  // Already has one: unchanged.
  const std::string before{path};
  V_AppendSlash(path, sizeof(path));
  EXPECT_EQ(std::string{path}, before);
}

TEST(StrTools, AppendSlashFitsExactly) {
  // "abcd" + separator + terminator is exactly 6 bytes.  (With less room
  // V_AppendSlash reports a fatal error by design.)
  char buffer[6] = {'a', 'b', 'c', 'd', '\0', 'x'};
  V_AppendSlash(buffer, sizeof(buffer));
  EXPECT_EQ(buffer[4], CORRECT_PATH_SEPARATOR);
  EXPECT_EQ(buffer[5], '\0');
}

TEST(StrTools, StripTrailingSlash) {
  char path[32];
  V_strncpy(path, "a/b/", sizeof(path));
  V_StripTrailingSlash(path);
  EXPECT_STREQ(path, "a/b");
}

TEST(StrTools, FixSlashes) {
  char path[] = "a\\b/c\\d";
  V_FixSlashes(path, '/');
  EXPECT_STREQ(path, "a/b/c/d");
}

TEST(StrTools, ComposeFileName) {
  char out[64];
  V_ComposeFileName("dir", "file.txt", out, sizeof(out));
  const std::string expected{std::string("dir") + CORRECT_PATH_SEPARATOR + "file.txt"};
  EXPECT_EQ(std::string{out}, expected);
}

TEST(StrTools, RemoveDotSlashes) {
  char path[] = "a/./b/../c";
  V_RemoveDotSlashes(path, '/');
  EXPECT_STREQ(path, "a/c");
}

// dimhotepus: ".." past the start of a relative path makes it return false,
// and it used to return before applying the separator: Xcode projects
// generated on Windows kept "..\..\game\hl2_osx".
TEST(StrTools, RemoveDotSlashesUsesSeparatorWhenLeavingThePath) {
  char up[] = "..\\..\\game\\hl2_osx";
  EXPECT_FALSE(V_RemoveDotSlashes(up, '/'));
  EXPECT_STREQ(up, "../../game/hl2_osx");

  char back[] = "../../game/hl2_osx";
  EXPECT_FALSE(V_RemoveDotSlashes(back, '\\'));
  EXPECT_STREQ(back, "..\\..\\game\\hl2_osx");
}

TEST(StrTools, StrSubst) {
  char out[64];
  // Replaces every occurrence.
  ASSERT_TRUE(V_StrSubst("hello world, hello", "hello", "bye", out, sizeof(out)));
  EXPECT_STREQ(out, "bye world, bye");

  // Case insensitive by default, case sensitive on request.
  ASSERT_TRUE(V_StrSubst("Hello world", "hello", "bye", out, sizeof(out)));
  EXPECT_STREQ(out, "bye world");
  ASSERT_TRUE(V_StrSubst("Hello world", "hello", "bye", out, sizeof(out), true));
  EXPECT_STREQ(out, "Hello world");
}

TEST(StrTools, StrSubstOverflowIsRejected) {
  char out[8];
  EXPECT_FALSE(V_StrSubst("abc", "abc", "far too long replacement", out, sizeof(out)));
}

TEST(StrTools, CaseInsensitiveFind) {
  const char text[] = "Hello World";
  EXPECT_EQ(V_stristr(text, "WORLD"), text + 6);
  EXPECT_TRUE(V_stristr(text, "planet") == nullptr);
}

TEST(StrTools, SplitString) {
  CUtlStringList parts;
  V_SplitString("one;two;;three", ";", parts);

  // Empty tokens are dropped.
  ASSERT_EQ(parts.Count(), 3);
  EXPECT_STREQ(parts[0], "one");
  EXPECT_STREQ(parts[1], "two");
  EXPECT_STREQ(parts[2], "three");
}

TEST(StrTools, SplitStringSeparatorIsAString) {
  // The separator is a whole string, not a set of characters.
  CUtlStringList parts;
  V_SplitString("a,;b,;c", ",;", parts);
  ASSERT_EQ(parts.Count(), 3);
  EXPECT_STREQ(parts[1], "b");

  CUtlStringList not_split;
  V_SplitString("a,b;c", ",;", not_split);
  EXPECT_EQ(not_split.Count(), 1);
}

TEST(StrTools, HexRoundTrip) {
  const unsigned char data[] = {0x00, 0x0f, 0xa5, 0xff};
  char hex[16];
  V_binarytohex(data, sizeof(data), hex, sizeof(hex));
  EXPECT_STREQ(hex, "000fa5ff");

  unsigned char back[4];
  V_hextobinary(hex, std::strlen(hex), back, sizeof(back));
  EXPECT_EQ(std::memcmp(data, back, sizeof(data)), 0);
}

TEST(StrTools, StrLeftRight) {
  char out[16];
  V_StrLeft("abcdef", 3, out, sizeof(out));
  EXPECT_STREQ(out, "abc");
  V_StrRight("abcdef", 2, out, sizeof(out));
  EXPECT_STREQ(out, "ef");
}

TEST(StrTools, DefaultAndSetExtension) {
  char path[32] = "file";
  V_DefaultExtension(path, ".txt", sizeof(path));
  EXPECT_STREQ(path, "file.txt");

  // Already has one: unchanged.
  V_DefaultExtension(path, ".cpp", sizeof(path));
  EXPECT_STREQ(path, "file.txt");

  V_SetExtension(path, ".cpp", sizeof(path));
  EXPECT_STREQ(path, "file.cpp");
}

}  // namespace
