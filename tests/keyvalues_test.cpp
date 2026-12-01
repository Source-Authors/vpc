// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of KeyValues and the KeyValues string table (vstdlib/keyvaluessystem.cpp).

#include <gtest/gtest.h>

#include <string>

#include "tier1/keyvalues.h"
#include "vstdlib/ikeyvaluessystem.h"

namespace {

TEST(KeyValuesTest, SetAndGetValues) {
  KeyValues *kv{new KeyValues("Root")};
  kv->SetString("name", "vpc");
  kv->SetInt("count", 42);
  kv->SetFloat("ratio", 0.5f);

  EXPECT_STREQ(kv->GetName(), "Root");
  EXPECT_STREQ(kv->GetString("name", "none"), "vpc");
  EXPECT_EQ(kv->GetInt("count", -1), 42);
  EXPECT_FLOAT_EQ(kv->GetFloat("ratio", 0.0f), 0.5f);

  // Missing keys return the default.
  EXPECT_STREQ(kv->GetString("missing", "default"), "default");
  EXPECT_EQ(kv->GetInt("missing", 7), 7);

  kv->deleteThis();
}

TEST(KeyValuesTest, KeyLookupIgnoresCase) {
  KeyValues *kv{new KeyValues("Root")};
  kv->SetString("MixedCaseKey", "value");

  EXPECT_STREQ(kv->GetString("mixedcasekey", ""), "value");
  EXPECT_STREQ(kv->GetString("MIXEDCASEKEY", ""), "value");

  kv->deleteThis();
}

TEST(KeyValuesTest, NamesKeepTheirOriginalSpelling) {
  // The string table links alternative spellings of one name through 3 bytes
  // stored right after the NUL terminator of each string, at any alignment.
  // Those were accessed through misaligned uint32 pointers.
  const char *spellings[] = {"Alpha", "ALPHA", "alpha", "aLpHa", "AlPhA"};

  KeyValues *roots[5];
  for (int i = 0; i < 5; i++) roots[i] = new KeyValues(spellings[i]);

  for (int i = 0; i < 5; i++) {
    EXPECT_STREQ(roots[i]->GetName(), spellings[i]);
  }

  for (KeyValues *root : roots) root->deleteThis();
}

TEST(KeyValuesTest, ManyDistinctNamesOfOddLengths) {
  // Strings of different lengths put the packed links at every alignment.
  KeyValues *kv{new KeyValues("Root")};

  for (int i = 0; i < 500; i++) {
    const std::string name(1 + (i % 17), static_cast<char>('a' + i % 26));
    const std::string key{name + std::to_string(i)};
    kv->SetInt(key.c_str(), i);
  }

  for (int i = 0; i < 500; i++) {
    const std::string name(1 + (i % 17), static_cast<char>('a' + i % 26));
    const std::string key{name + std::to_string(i)};
    ASSERT_EQ(kv->GetInt(key.c_str(), -1), i) << key;
  }

  kv->deleteThis();
}

TEST(KeyValuesTest, ParsesText) {
  KeyValues *kv{new KeyValues("Config")};

  const char text[] =
      "\"Config\"\n"
      "{\n"
      "  \"width\"  \"1280\"\n"
      "  \"title\"  \"Hello\"\n"
      "  \"Nested\"\n"
      "  {\n"
      "    \"depth\" \"2\"\n"
      "  }\n"
      "}\n";

  ASSERT_TRUE(kv->LoadFromBuffer("test", text));
  EXPECT_EQ(kv->GetInt("width", 0), 1280);
  EXPECT_STREQ(kv->GetString("title", ""), "Hello");

  KeyValues *nested{kv->FindKey("nested")};
  ASSERT_TRUE(nested != nullptr);
  EXPECT_EQ(nested->GetInt("depth", 0), 2);

  kv->deleteThis();
}

TEST(KeyValuesTest, FindKeyCanCreate) {
  KeyValues *kv{new KeyValues("Root")};

  EXPECT_TRUE(kv->FindKey("child") == nullptr);
  KeyValues *child{kv->FindKey("child", true)};
  ASSERT_TRUE(child != nullptr);
  EXPECT_TRUE(kv->FindKey("child") == child);

  kv->deleteThis();
}

TEST(KeyValuesTest, SurvivesStaticDestruction) {
  // The KeyValues system is created on first use and has to outlive every
  // other global: asking for it has to keep returning the same live object.
  EXPECT_TRUE(KeyValuesSystem() != nullptr);
  EXPECT_EQ(KeyValuesSystem(), KeyValuesSystem());
}

}  // namespace
