// Copyright Valve Corporation, All rights reserved.

#include "greeter/greeter.h"

#include <gtest/gtest.h>

TEST(Greeter, Greets) {
  char text[64];
  EXPECT_EQ(greeter::Greet("vpc", text, sizeof(text)), 14);
  EXPECT_STREQ(text, "Hello, vpc! 42");
}

TEST(Greeter, ReportsSmallBuffers) {
  char text[4];
  EXPECT_EQ(greeter::Greet("vpc", text, sizeof(text)), -1);
}
