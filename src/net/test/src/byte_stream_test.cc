#include "uinta/net/byte_stream.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <string>
#include <vector>

#include "uinta/types.h"

namespace uinta {

template <typename T>
void expectRoundTrip(T value) {
  ByteWriter writer;
  writer.write<T>(value);
  EXPECT_EQ(sizeof(T), writer.size());
  ByteReader reader(writer.data());
  EXPECT_EQ(value, reader.read<T>());
  EXPECT_TRUE(reader.isComplete());
}

template <typename T>
class ByteStreamScalar : public testing::Test {};

using Scalars = testing::Types<i8, i16, i32, i64, u8, u16, u32, u64, f32, f64>;
TYPED_TEST_SUITE(ByteStreamScalar, Scalars);

TYPED_TEST(ByteStreamScalar, RoundTrip) {
  using Limits = std::numeric_limits<TypeParam>;
  for (const auto value : {Limits::lowest(), Limits::min(), Limits::max(), TypeParam{0}, TypeParam{1}}) {
    expectRoundTrip<TypeParam>(value);
  }
}

TYPED_TEST(ByteStreamScalar, Truncated) {
  ByteWriter writer;
  writer.write<TypeParam>(TypeParam{1});
  ByteReader reader(writer.data().first(sizeof(TypeParam) - 1));
  EXPECT_EQ(TypeParam{0}, reader.read<TypeParam>());
  EXPECT_FALSE(reader.ok());
}

TEST(ByteStream, SpecialFloats) {
  ByteWriter writer;
  writer.write<f32>(-0.0f);
  writer.write<f32>(std::numeric_limits<f32>::infinity());
  writer.write<f64>(std::numeric_limits<f64>::quiet_NaN());
  ByteReader reader(writer.data());
  EXPECT_TRUE(std::signbit(reader.read<f32>()));
  EXPECT_EQ(std::numeric_limits<f32>::infinity(), reader.read<f32>());
  EXPECT_TRUE(std::isnan(reader.read<f64>()));
  EXPECT_TRUE(reader.isComplete());
}

TEST(ByteStream, WritesLittleEndian) {
  ByteWriter writer;
  writer.write<u32>(0x01020304);
  writer.write<i16>(-2);
  writer.write<f32>(1.0f);
  writer.write<bool>(true);
  writer.writeString("hi");
  const std::vector<u8> expected = {4, 3, 2, 1, 0xfe, 0xff, 0, 0, 0x80, 0x3f, 1, 2, 0, 0, 0, 'h', 'i'};
  EXPECT_TRUE(std::ranges::equal(expected, writer.data()));
}

TEST(ByteStream, Bool) {
  const std::array<u8, 3> bytes = {0, 1, 2};
  ByteReader reader(bytes);
  EXPECT_FALSE(reader.read<bool>());
  EXPECT_TRUE(reader.read<bool>());
  EXPECT_TRUE(reader.ok());
  EXPECT_FALSE(reader.read<bool>());
  EXPECT_FALSE(reader.ok());
}

TEST(ByteStream, StringsAndBytes) {
  const std::array<u8, 3> bytes = {1, 0, 255};
  const std::string string("a\0b", 3);
  ByteWriter writer;
  writer.writeString(string);
  writer.writeBytes(bytes);
  writer.writeString("");
  ByteReader reader(writer.data());
  EXPECT_EQ(string, reader.readString(3));
  EXPECT_TRUE(std::ranges::equal(bytes, reader.readBytes(3)));
  EXPECT_EQ("", reader.readString(0));
  EXPECT_TRUE(reader.isComplete());
}

TEST(ByteStream, RejectsLengthAboveMaximum) {
  ByteWriter writer;
  writer.writeString("four");
  EXPECT_EQ("four", ByteReader(writer.data()).readString(4));

  ByteReader reader(writer.data());
  EXPECT_EQ("", reader.readString(3));
  EXPECT_FALSE(reader.ok());
}

TEST(ByteStream, RejectsLengthAboveRemaining) {
  ByteWriter writer;
  writer.write<u32>(std::numeric_limits<u32>::max());
  writer.write<u8>(1);
  ByteReader reader(writer.data());
  EXPECT_EQ("", reader.readString(std::numeric_limits<u32>::max()));
  EXPECT_FALSE(reader.ok());
}

TEST(ByteStream, ReadCount) {
  ByteWriter writer;
  writer.write<u32>(5);
  EXPECT_EQ(5, ByteReader(writer.data()).readCount(5));

  ByteReader reader(writer.data());
  EXPECT_EQ(0, reader.readCount(4));
  EXPECT_FALSE(reader.ok());
}

TEST(ByteStream, FailureIsPermanent) {
  const std::array<u8, 3> bytes = {1, 1, 1};
  ByteReader reader(bytes);
  EXPECT_EQ(0, reader.read<u32>());
  // Would have succeeded if it had come first.
  EXPECT_EQ(0, reader.read<u8>());
  EXPECT_FALSE(reader.ok());
  EXPECT_FALSE(reader.isComplete());
  EXPECT_EQ(0, reader.remaining());
}

TEST(ByteStream, LeftoverBytesAreNotComplete) {
  const std::array<u8, 2> bytes = {1, 1};
  ByteReader reader(bytes);
  EXPECT_EQ(1, reader.read<u8>());
  EXPECT_TRUE(reader.ok());
  EXPECT_FALSE(reader.isComplete());
  EXPECT_EQ(1, reader.remaining());
}

TEST(ByteStream, ClearAllowsReuse) {
  ByteWriter writer;
  writer.write<u32>(1);
  writer.clear();
  EXPECT_EQ(0, writer.size());
  writer.write<u8>(2);
  EXPECT_EQ(1, writer.size());
}

// Every strict prefix of a valid message must fail.
TEST(ByteStream, EveryTruncationFails) {
  ByteWriter writer;
  writer.write<u8>(1);
  writer.writeString("name");
  writer.write<f32>(2.5f);
  writer.writeBytes(std::array<u8, 3>{1, 2, 3});
  writer.write<bool>(true);

  const auto isComplete = [](std::span<const u8> data) {
    ByteReader reader(data);
    (void)reader.read<u8>();
    (void)reader.readString(16);
    (void)reader.read<f32>();
    (void)reader.readBytes(16);
    (void)reader.read<bool>();
    return reader.isComplete();
  };

  EXPECT_TRUE(isComplete(writer.data()));
  for (size_t length = 0; length < writer.size(); ++length) {
    // An exact-size copy, so that AddressSanitizer notices any read past the end.
    const std::vector<u8> truncated(writer.data().begin(), writer.data().begin() + static_cast<i64>(length));
    EXPECT_FALSE(isComplete(truncated)) << length;
  }
}

// Reads random data with random operations. Mostly useful with sanitizers.
TEST(ByteStream, RandomInput) {
  constexpr u32 MaxLength = 32;
  std::mt19937 random(1234);  // NOLINT(bugprone-random-generator-seed): must be reproducible
  const auto next = [&](u32 limit) { return static_cast<u32>(random() % limit); };

  for (u32 i = 0; i < 20'000; ++i) {
    std::vector<u8> bytes(next(64));
    // Small values are common, so that many lengths are plausible.
    std::ranges::generate(bytes, [&] { return static_cast<u8>(next(2) == 0 ? 0 : next(256)); });

    ByteReader reader(bytes);
    for (u32 j = 0; j < 16; ++j) {
      const auto wasOk = reader.ok();
      const auto before = reader.remaining();
      switch (next(6)) {
        case 0:
          (void)reader.read<u8>();
          break;
        case 1:
          (void)reader.read<bool>();
          break;
        case 2:
          (void)reader.read<f64>();
          break;
        case 3:
          EXPECT_LE(reader.readCount(MaxLength), MaxLength);
          break;
        case 4:
          EXPECT_LE(reader.readBytes(MaxLength).size(), MaxLength);
          break;
        default:
          EXPECT_LE(reader.readString(MaxLength).size(), MaxLength);
          break;
      }
      ASSERT_LE(reader.remaining(), before);
      ASSERT_TRUE(wasOk || !reader.ok());
    }
  }
}

}  // namespace uinta
