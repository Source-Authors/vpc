// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of VPC string utilities (utils/vpc/sys_utils.cpp).

#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "utils/vpc/sys_utils.h"

namespace {

TEST(SysReplaceString, ReplacesEveryOccurrence) {
  char out[64];
  EXPECT_TRUE(Sys_ReplaceString("a $X b $X c", "$X", "1", out, sizeof(out)));
  EXPECT_STREQ(out, "a 1 b 1 c");
}

TEST(SysReplaceString, SearchIgnoresCase) {
  char out[64];
  EXPECT_TRUE(Sys_ReplaceString("path$platsubdir\\end", "$PLATSUBDIR", "\\x64",
                                out, sizeof(out)));
  EXPECT_STREQ(out, "path\\x64\\end");
}

TEST(SysReplaceString, NoMatchCopiesTheText) {
  char out[64];
  EXPECT_FALSE(Sys_ReplaceString("nothing here", "$X", "1", out, sizeof(out)));
  EXPECT_STREQ(out, "nothing here");
}

TEST(SysReplaceString, EmptySearchTerminates) {
  // An empty search string matched everywhere without advancing: endless loop.
  char out[64];
  EXPECT_FALSE(Sys_ReplaceString("abc", "", "X", out, sizeof(out)));
  EXPECT_STREQ(out, "abc");
}

TEST(SysReplaceString, ExactFitKeepsTheTerminator) {
  // "a1b" is 3 characters: needs 4 bytes with the terminator.
  char out[4];
  EXPECT_TRUE(Sys_ReplaceString("a$Xb", "$X", "1", out, sizeof(out)));
  EXPECT_STREQ(out, "a1b");
}

TEST(SysReplaceString, TooSmallBufferNeverWritesOutOfBounds) {
  // Output that does not fit used to be skipped, but the terminator was then
  // written past the end of the buffer (AddressSanitizer: overflow).  Heap
  // allocations make the redzone check precise.
  for (size_t size = 1; size <= 12; size++) {
    char *out{new char[size]};
    std::memset(out, 'x', size);

    (void)Sys_ReplaceString("prefix $LONGMACRO suffix", "$LONGMACRO",
                            "a replacement that is much longer", out,
                            static_cast<int>(size));

    EXPECT_LT(std::strlen(out), size) << "size " << size;
    delete[] out;
  }
}

TEST(SysReplaceString, EmptyBufferIsRejected) {
  char out[1] = {'x'};
  EXPECT_FALSE(Sys_ReplaceString("abc", "b", "c", out, 0));
  EXPECT_EQ(out[0], 'x');
}

}  // namespace
