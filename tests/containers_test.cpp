// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of tier1 containers: mempool, vectors, buffers, symbols.

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <set>
#include <string>

#include "tier1/characterset.h"
#include "tier1/mempool.h"
#include "tier1/strtools.h"
#include "tier1/utlbuffer.h"
#include "tier1/utlstring.h"
#include "tier1/utlsymbol.h"
#include "tier1/utlvector.h"

namespace {

TEST(MemPool, BlocksAreAlignedForPointers) {
  // The free list stores pointers inside the blocks; with the default
  // alignment (1) and a block size like 12 they were misaligned.
  for (int block_size : {1, 3, 8, 12, 13, 20, 33}) {
    CUtlMemoryPool pool(block_size, 16, CUtlMemoryPool::GROW_SLOW, "test");

    std::vector<void *> blocks;
    for (int i = 0; i < 100; i++) {
      void *block{pool.Alloc()};
      ASSERT_TRUE(block != nullptr) << "block size " << block_size;
      EXPECT_EQ(reinterpret_cast<uintptr_t>(block) % alignof(void *), 0u)
          << "block size " << block_size << " index " << i;
      blocks.push_back(block);
    }

    // Blocks never overlap.
    std::set<void *> unique(blocks.begin(), blocks.end());
    EXPECT_EQ(unique.size(), blocks.size());

    for (void *block : blocks) pool.Free(block);
  }
}

TEST(MemPool, HonorsRequestedAlignment) {
  CUtlMemoryPool pool(24, 8, CUtlMemoryPool::GROW_SLOW, "aligned", 64);

  for (int i = 0; i < 40; i++) {
    void *block{pool.Alloc()};
    ASSERT_TRUE(block != nullptr);
    EXPECT_EQ(reinterpret_cast<uintptr_t>(block) % 64, 0u);
  }
}

TEST(MemPool, ReusesFreedBlocks) {
  CUtlMemoryPool pool(32, 4, CUtlMemoryPool::GROW_NONE, "fixed");

  void *a{pool.Alloc()};
  ASSERT_TRUE(a != nullptr);
  pool.Free(a);
  EXPECT_EQ(pool.Alloc(), a);
}

TEST(MemPool, FixedPoolRunsOut) {
  CUtlMemoryPool pool(32, 3, CUtlMemoryPool::GROW_NONE, "fixed");

  EXPECT_TRUE(pool.Alloc() != nullptr);
  EXPECT_TRUE(pool.Alloc() != nullptr);
  EXPECT_TRUE(pool.Alloc() != nullptr);
  // GROW_NONE: no more memory, reported as null and not as a crash.
  EXPECT_TRUE(pool.Alloc() == nullptr);
}

TEST(UtlVector, AddFindRemove) {
  CUtlVector<int> values;
  for (int i = 0; i < 100; i++) values.AddToTail(i * 2);

  EXPECT_EQ(values.Count(), 100);
  EXPECT_EQ(values.Find(50), 25);
  EXPECT_EQ(values.Find(51), -1);

  EXPECT_TRUE(values.FindAndRemove(50));
  EXPECT_FALSE(values.FindAndRemove(50));
  EXPECT_EQ(values.Count(), 99);

  values.InsertBefore(0, -1);
  EXPECT_EQ(values[0], -1);
  EXPECT_EQ(values[1], 0);

  values.Purge();
  EXPECT_EQ(values.Count(), 0);
}

TEST(UtlVector, FastRemoveSwapsLast) {
  CUtlVector<int> values;
  for (int i = 0; i < 5; i++) values.AddToTail(i);

  values.FastRemove(1);
  EXPECT_EQ(values.Count(), 4);
  EXPECT_EQ(values[1], 4);
}

TEST(UtlVector, CopyArrayIsDeep) {
  CUtlVector<int> a;
  a.AddToTail(1);
  a.AddToTail(2);

  CUtlVector<int> b;
  b.CopyArray(a.Base(), a.Count());
  a[0] = 100;

  ASSERT_EQ(b.Count(), 2);
  EXPECT_EQ(b[0], 1);
  EXPECT_EQ(b[1], 2);
}

TEST(UtlVector, PurgeAndDeleteElementsDeletesObjects) {
  static int alive;
  alive = 0;

  struct Tracked {
    Tracked() { ++alive; }
    ~Tracked() { --alive; }
  };

  CUtlVector<Tracked *> objects;
  for (int i = 0; i < 10; i++) objects.AddToTail(new Tracked);
  EXPECT_EQ(alive, 10);

  objects.PurgeAndDeleteElements();
  EXPECT_EQ(alive, 0);
  EXPECT_EQ(objects.Count(), 0);
}

TEST(UtlVector, StringListFreesArrayAllocatedStrings) {
  // Strings are allocated with new[]; freeing them with scalar delete is
  // undefined behavior that AddressSanitizer reports as a mismatch.
  {
    CUtlStringList list;
    list.CopyAndAddToTail("alpha");
    list.CopyAndAddToTail("beta");
    EXPECT_EQ(list.Count(), 2);
    EXPECT_STREQ(list[1], "beta");
  }

  {
    CUtlStringList list;
    V_SplitString("a,b,,c", ",", list);
    EXPECT_EQ(list.Count(), 3);
    list.PurgeAndDeleteElements();
    EXPECT_EQ(list.Count(), 0);
  }
  SUCCEED();
}

// A literal 0 is also a null pointer constant, so it is ambiguous between the
// size and the pointer constructors of CUtlBuffer.
constexpr intp kNoSize{0};

TEST(UtlBuffer, TextRoundTrip) {
  CUtlBuffer buffer(kNoSize, kNoSize, CUtlBuffer::TEXT_BUFFER);
  buffer.PutString("hello 42 world");

  char word[32];
  buffer.GetString(word, sizeof(word));
  EXPECT_STREQ(word, "hello");
  EXPECT_EQ(buffer.GetInt(), 42);
  buffer.EatWhiteSpace();
  buffer.GetString(word, sizeof(word));
  EXPECT_STREQ(word, "world");
}

TEST(UtlBuffer, BinaryRoundTrip) {
  CUtlBuffer buffer;
  buffer.PutInt(0x01020304);
  buffer.PutChar('x');
  buffer.PutString("abc");

  EXPECT_EQ(buffer.GetInt(), 0x01020304);
  EXPECT_EQ(buffer.GetChar(), 'x');
  char text[8];
  buffer.GetString(text, sizeof(text));
  EXPECT_STREQ(text, "abc");
}

TEST(UtlBuffer, GrowsWhenWritten) {
  constexpr intp kGrow{4};
  CUtlBuffer buffer(kGrow, kNoSize);
  for (int i = 0; i < 1000; i++) buffer.PutInt(i);

  EXPECT_EQ(buffer.TellPut(), static_cast<intp>(1000 * sizeof(int)));
  for (int i = 0; i < 1000; i++) ASSERT_EQ(buffer.GetInt(), i);
}

TEST(UtlSymbol, SameStringSameSymbol) {
  CUtlSymbolTable table(0, 16, true);  // Case insensitive.

  const CUtlSymbol a{table.AddString("Hello")};
  const CUtlSymbol b{table.AddString("hELLO")};
  const CUtlSymbol c{table.AddString("World")};

  EXPECT_TRUE(a == b);
  EXPECT_FALSE(a == c);
  EXPECT_TRUE(table.Find("HELLO") == a);
  EXPECT_FALSE(table.Find("missing").IsValid());
}

TEST(UtlSymbol, StringIsKept) {
  CUtlSymbolTable table;
  const CUtlSymbol symbol{table.AddString("kept")};

  // Add enough to force the table to grow: strings must not move out from
  // under earlier symbols.
  for (int i = 0; i < 5000; i++) {
    table.AddString(std::to_string(i).c_str());
  }

  EXPECT_STREQ(table.String(symbol), "kept");
}

TEST(UtlString, Basics) {
  CUtlString text{"hello"};
  EXPECT_EQ(text.Length(), 5);
  EXPECT_STREQ(text.Get(), "hello");

  text += " world";
  EXPECT_STREQ(text.Get(), "hello world");

  CUtlString copy{text};
  text = "changed";
  EXPECT_STREQ(copy.Get(), "hello world");
}

TEST(UtlString, EmptyIsNotNull) {
  CUtlString text;
  EXPECT_TRUE(text.IsEmpty());
  EXPECT_TRUE(text.Get() != nullptr);
  EXPECT_STREQ(text.Get(), "");
}

TEST(CharacterSet, MatchesBuiltSet) {
  characterset_t set;
  CharacterSetBuild(&set, "{}()'\":");

  EXPECT_TRUE(IN_CHARACTERSET(set, '{'));
  EXPECT_TRUE(IN_CHARACTERSET(set, ':'));
  EXPECT_FALSE(IN_CHARACTERSET(set, 'a'));
  // Characters above 127 (negative as char) index the table safely.
  EXPECT_FALSE(IN_CHARACTERSET(set, static_cast<char>(0xff)));
}

}  // namespace
