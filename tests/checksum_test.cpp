// Copyright (c) 2024 The Source Authors. All rights reserved.

// Tests of checksums and hashes (tier1/checksum_*.cpp, tier1/generichash.cpp).

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

#include "tier1/checksum_crc.h"
#include "tier1/checksum_md5.h"
#include "tier1/generichash.h"

namespace {

// Bit by bit reference CRC-32 (the IEEE one used by zlib).
uint32_t ReferenceCrc32(const unsigned char *data, size_t size) {
  uint32_t crc{0xffffffffu};
  for (size_t i = 0; i < size; i++) {
    crc ^= data[i];
    for (int bit = 0; bit < 8; bit++) {
      crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
  }
  return ~crc;
}

TEST(Crc32, KnownCheckValue) {
  // The standard check value of CRC-32 for "123456789".
  const char kInput[] = "123456789";
  EXPECT_EQ(CRC32_ProcessSingleBuffer(kInput, 9), 0xcbf43926u);
}

TEST(Crc32, EmptyBuffer) {
  EXPECT_EQ(CRC32_ProcessSingleBuffer("", 0), 0u);
}

TEST(Crc32, MatchesReferenceForAllSmallSizes) {
  std::vector<unsigned char> data(300);
  for (size_t i = 0; i < data.size(); i++) {
    data[i] = static_cast<unsigned char>(i * 131 + 7);
  }

  for (size_t size = 0; size <= data.size(); size++) {
    ASSERT_EQ(CRC32_ProcessSingleBuffer(data.data(), size),
              ReferenceCrc32(data.data(), size))
        << "size " << size;
  }
}

TEST(Crc32, AnyAlignmentGivesTheSameResult) {
  // The implementation reads 32 bit words from the buffer: they were read
  // through a misaligned pointer cast, which UBSan reports.
  std::vector<unsigned char> source(64);
  for (size_t i = 0; i < source.size(); i++) {
    source[i] = static_cast<unsigned char>(255 - i * 3);
  }

  for (size_t size : {4u, 5u, 7u, 8u, 9u, 15u, 16u, 17u, 31u, 32u}) {
    const uint32_t expected{ReferenceCrc32(source.data(), size)};

    for (size_t offset = 0; offset < 8; offset++) {
      // Copy to a buffer where the data starts at `offset` bytes after an
      // aligned address.
      alignas(16) unsigned char storage[64 + 16];
      std::memcpy(storage + offset, source.data(), size);

      ASSERT_EQ(CRC32_ProcessSingleBuffer(storage + offset, size), expected)
          << "size " << size << " offset " << offset;
    }
  }
}

TEST(Crc32, IncrementalEqualsSingleShot) {
  const std::string text{"The quick brown fox jumps over the lazy dog"};

  CRC32_t crc;
  CRC32_Init(&crc);
  CRC32_ProcessBuffer(&crc, text.data(), 10);
  CRC32_ProcessBuffer(&crc, text.data() + 10, 1);
  CRC32_ProcessBuffer(&crc, text.data() + 11, text.size() - 11);
  CRC32_Final(&crc);

  EXPECT_EQ(crc, CRC32_ProcessSingleBuffer(text.data(), text.size()));
  EXPECT_EQ(crc, 0x414fa339u);
}

TEST(Md5, KnownDigests) {
  struct Case {
    const char *input;
    const char *digest;
  };
  const Case cases[] = {
      {"", "d41d8cd98f00b204e9800998ecf8427e"},
      {"abc", "900150983cd24fb0d6963f7d28e17f72"},
      {"message digest", "f96b697d7cb7938d525a2f31aaf161d0"},
      {"The quick brown fox jumps over the lazy dog",
       "9e107d9d372bb6826bd81d3542a419d6"},
  };

  for (const Case &c : cases) {
    MD5Context_t context;
    MD5Init(&context);
    MD5Update(&context, reinterpret_cast<const unsigned char *>(c.input),
              std::strlen(c.input));

    unsigned char digest[MD5_DIGEST_LENGTH];
    MD5Final(digest, &context);

    EXPECT_STREQ(MD5_Print(digest, MD5_DIGEST_LENGTH), c.digest)
        << "input '" << c.input << "'";
  }
}

TEST(Md5, ChunkedUpdateEqualsSingleUpdate) {
  std::vector<unsigned char> data(100000);
  for (size_t i = 0; i < data.size(); i++) {
    data[i] = static_cast<unsigned char>(i ^ (i >> 8));
  }

  MD5Context_t whole;
  MD5Init(&whole);
  MD5Update(&whole, data.data(), data.size());
  unsigned char whole_digest[MD5_DIGEST_LENGTH];
  MD5Final(whole_digest, &whole);

  // Odd chunk sizes cross the 64 byte block boundary at every offset.
  MD5Context_t chunked;
  MD5Init(&chunked);
  size_t position{0};
  size_t chunk{1};
  while (position < data.size()) {
    const size_t n{std::min(chunk, data.size() - position)};
    MD5Update(&chunked, data.data() + position, n);
    position += n;
    chunk = chunk * 3 + 1;
    if (chunk > 777) chunk = 1;
  }
  unsigned char chunked_digest[MD5_DIGEST_LENGTH];
  MD5Final(chunked_digest, &chunked);

  EXPECT_EQ(std::memcmp(whole_digest, chunked_digest, MD5_DIGEST_LENGTH), 0);
}

TEST(Md5, PseudoRandomIsDeterministic) {
  EXPECT_EQ(MD5_PseudoRandom(1), MD5_PseudoRandom(1));
  EXPECT_NE(MD5_PseudoRandom(1), MD5_PseudoRandom(2));
}

TEST(GenericHash, StringHashIsDeterministic) {
  EXPECT_EQ(HashString("hello"), HashString("hello"));
  EXPECT_NE(HashString("hello"), HashString("hellp"));
  EXPECT_NE(HashString("hello"), HashString("Hello"));
}

TEST(GenericHash, CaselessHashIgnoresCase) {
  EXPECT_EQ(HashStringCaseless("Hello World"), HashStringCaseless("hELLO wORLD"));
  EXPECT_EQ(HashStringCaselessConventional("Hello World"),
            HashStringCaselessConventional("hELLO wORLD"));
  EXPECT_NE(HashStringCaseless("Hello"), HashStringCaseless("Hellp"));
}

TEST(GenericHash, FixedSizeHashesAreEqualOnEqualData) {
  const unsigned char a[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
  unsigned char b[16];
  std::memcpy(b, a, sizeof(b));

  EXPECT_EQ(Hash4(a), Hash4(b));
  EXPECT_EQ(Hash8(a), Hash8(b));
  EXPECT_EQ(Hash12(a), Hash12(b));
  EXPECT_EQ(Hash16(a), Hash16(b));
  EXPECT_EQ(HashBlock(a, 16), HashBlock(b, 16));

  b[15] ^= 1;
  EXPECT_NE(Hash16(a), Hash16(b));
  EXPECT_NE(HashBlock(a, 16), HashBlock(b, 16));
}

TEST(GenericHash, BlockHashAnyAlignment) {
  // Hashing reads data in words; any alignment must give the same result.
  unsigned char source[40];
  for (int i = 0; i < 40; i++) source[i] = static_cast<unsigned char>(i * 7 + 1);

  const unsigned expected{HashBlock(source, 33)};
  for (size_t offset = 1; offset < 8; offset++) {
    alignas(16) unsigned char storage[64];
    std::memcpy(storage + offset, source, 33);
    EXPECT_EQ(HashBlock(storage + offset, 33), expected) << "offset " << offset;
  }
}

TEST(GenericHash, IntHashesSpread) {
  EXPECT_NE(HashInt(1), HashInt(2));
  EXPECT_EQ(HashIntConventional(7), HashIntConventional(7));
  EXPECT_NE(HashIntAlternate(1), HashIntAlternate(2));
  EXPECT_EQ(HashItem<int>(5), HashInt(5));
}

}  // namespace
