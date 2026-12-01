// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of the boolean expression evaluator (tier1/exprevaluator.cpp).
//
// Grammar: constants (0, 1), symbols ($NAME, looked up by a callback), C style
// operators (&&, ||), !, and parentheses.  Whitespace is a space.

#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "tier1/exprevaluator.h"

namespace {

bool IsSymbolDefined(const char *name) {
  return std::strcmp(name, "$WINDOWS") == 0 || std::strcmp(name, "$X64") == 0;
}

bool g_syntax_error_reported;
void OnSyntaxError(const char *) { g_syntax_error_reported = true; }

// Returns true if the expression is valid, stores its value.
bool Eval(const char *expression, bool &value) {
  CExpressionEvaluator evaluator;
  g_syntax_error_reported = false;
  return evaluator.Evaluate(value, expression, IsSymbolDefined, OnSyntaxError);
}

TEST(ExprEvaluator, Constants) {
  bool value{false};
  ASSERT_TRUE(Eval("1", value));
  EXPECT_TRUE(value);

  ASSERT_TRUE(Eval("0", value));
  EXPECT_FALSE(value);

  ASSERT_TRUE(Eval("  1  ", value));
  EXPECT_TRUE(value);
}

TEST(ExprEvaluator, Operators) {
  bool value{false};

  ASSERT_TRUE(Eval("1&&1", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("1 && 0", value));
  EXPECT_FALSE(value);
  ASSERT_TRUE(Eval("0 || 1", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("0||0", value));
  EXPECT_FALSE(value);
  ASSERT_TRUE(Eval("!0", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("!1", value));
  EXPECT_FALSE(value);
}

TEST(ExprEvaluator, Parentheses) {
  bool value{false};

  ASSERT_TRUE(Eval("(1 || 0) && 0", value));
  EXPECT_FALSE(value);
  ASSERT_TRUE(Eval("1 || (0 && 0)", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("(1)", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("((0))", value));
  EXPECT_FALSE(value);
}

TEST(ExprEvaluator, Symbols) {
  bool value{false};

  ASSERT_TRUE(Eval("$WINDOWS", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("$LINUX", value));
  EXPECT_FALSE(value);
  ASSERT_TRUE(Eval("$WINDOWS && $X64", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("$WINDOWS && !$LINUX", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("$LINUX || $OSX", value));
  EXPECT_FALSE(value);
  ASSERT_TRUE(Eval("$linux_like_name_1 || $X64", value));
  EXPECT_TRUE(value);
}

TEST(ExprEvaluator, EnclosingBracketsAreStripped) {
  // VPC passes conditions as written in scripts: "[$WINDOWS]".
  bool value{false};
  ASSERT_TRUE(Eval("[$WINDOWS]", value));
  EXPECT_TRUE(value);
  ASSERT_TRUE(Eval("[!$WINDOWS]", value));
  EXPECT_FALSE(value);
}

TEST(ExprEvaluator, SingleCharacterOperatorsAreErrors) {
  // C style operators are required.
  bool value{false};

  EXPECT_FALSE(Eval("1&0", value));
  EXPECT_TRUE(g_syntax_error_reported);

  EXPECT_FALSE(Eval("1|0", value));
  EXPECT_TRUE(g_syntax_error_reported);
}

TEST(ExprEvaluator, BadTokensAreErrors) {
  bool value{false};

  EXPECT_FALSE(Eval(")", value));
  EXPECT_TRUE(g_syntax_error_reported);

  EXPECT_FALSE(Eval("&&1", value));
  EXPECT_FALSE(Eval("@", value));
  EXPECT_FALSE(Eval("", value));
}

TEST(ExprEvaluator, NullExpressionIsAnError) {
  bool value{false};
  CExpressionEvaluator evaluator;
  EXPECT_FALSE(evaluator.Evaluate(value, nullptr, IsSymbolDefined, OnSyntaxError));
}

TEST(ExprEvaluator, TruncatedInputNeverReadsPastTheEnd) {
  // Each of these used to step over the terminating NUL (reported by
  // AddressSanitizer as a global-buffer-overflow).  Whether a lenient parser
  // accepts them or not is not the point: they must not touch memory past the
  // string.
  const char *inputs[] = {
      "(",   "(1",  "((1", "1&",    "1|",   "1&&",  "1||",  "!",
      "!!",  "$",   "$ ",  "1 &",   "(1 &", "[",    "[]",   "[1",
      "1]",  "((",  "(()", "1 && (", "!(",   "1 ||", "$A &&"};

  for (const char *input : inputs) {
    // Heap copies make a read past the end visible to AddressSanitizer even
    // for strings the compiler would put next to other data.
    const std::string copy{input};
    bool value{false};
    (void)Eval(copy.c_str(), value);
  }
  SUCCEED();
}

TEST(ExprEvaluator, NonAsciiInputIsHandled) {
  // Characters above 127 are negative as `char`; they were passed to isalnum
  // and isdigit, which is undefined behavior.
  bool value{false};
  const std::string text{"$\xe9\xe8 || 1"};
  EXPECT_FALSE(Eval("\xff", value));
  (void)Eval(text.c_str(), value);
  SUCCEED();
}

TEST(ExprEvaluator, OverlongIdentifierIsRejected) {
  const std::string name{"$" + std::string(300, 'A')};

  bool value{false};
  EXPECT_FALSE(Eval(name.c_str(), value));
}

TEST(ExprEvaluator, ReusableAfterError) {
  CExpressionEvaluator evaluator;
  bool value{false};

  EXPECT_FALSE(evaluator.Evaluate(value, "1&", IsSymbolDefined, OnSyntaxError));
  // A failed parse must not leave state (or leak nodes) behind.
  ASSERT_TRUE(evaluator.Evaluate(value, "1 && 1", IsSymbolDefined, OnSyntaxError));
  EXPECT_TRUE(value);
}

TEST(ExprEvaluator, DeepNestingDoesNotCrash) {
  std::string expression;
  for (int i = 0; i < 200; i++) expression += "(";
  expression += "1";
  for (int i = 0; i < 200; i++) expression += ")";

  bool value{false};
  ASSERT_TRUE(Eval(expression.c_str(), value));
  EXPECT_TRUE(value);
}

}  // namespace
