#ifndef SRC_NET_INCLUDE_UINTA_NET_BYTE_STREAM_H_
#define SRC_NET_INCLUDE_UINTA_NET_BYTE_STREAM_H_

#include <bit>
#include <concepts>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "uinta/types.h"

namespace uinta {

template <typename T, typename... Options>
concept AnyOf = (std::same_as<T, Options> || ...);

// Types with the same size and meaning on every platform.
template <typename T>
concept WireScalar = AnyOf<T, bool, i8, i16, i32, i64, u8, u16, u32, u64, f32, f64>;

static_assert(std::numeric_limits<f32>::is_iec559 && std::numeric_limits<f64>::is_iec559);

// Builds a message. Values are little-endian and unpadded.
class ByteWriter {
 public:
  // The type is always spelled out, because it decides the size of the message: `writer.write<u16>(health)`.
  template <WireScalar T>
  void write(std::type_identity_t<T> value) noexcept {
    if constexpr (std::same_as<T, bool>) {
      write<u8>(value ? 1 : 0);
    } else if constexpr (std::same_as<T, f32>) {
      write<u32>(std::bit_cast<u32>(value));
    } else if constexpr (std::same_as<T, f64>) {
      write<u64>(std::bit_cast<u64>(value));
    } else {
      const auto bits = static_cast<std::make_unsigned_t<T>>(value);
      for (size_t i = 0; i < sizeof(T); ++i) {
        bytes_.push_back(static_cast<u8>(bits >> (8 * i)));
      }
    }
  }

  // Writes a `u32` length, then the contents. Keep within the maximum that the reader passes for the same field.
  void writeBytes(std::span<const u8>) noexcept;
  void writeString(std::string_view) noexcept;

  // Valid until the next write or `clear()`.
  [[nodiscard]] std::span<const u8> data() const noexcept { return bytes_; }

  [[nodiscard]] size_t size() const noexcept { return bytes_.size(); }

  // Keeps the allocated memory, so one writer can be reused for many messages.
  void clear() noexcept { bytes_.clear(); }

 private:
  std::vector<u8> bytes_;
};

// Reads a message from an untrusted sender. After one failed read, every later read fails too and returns a zero or
// empty value, so callers can read a whole message and check `ok()` or `isComplete()` once.
//
// Only the encoding is checked. Callers must still validate the values: floats, for example, can be NaN or infinite.
class ByteReader {
 public:
  // Doesn't copy `data`, which must outlive the reader.
  explicit ByteReader(std::span<const u8> data) noexcept : data_(data) {}

  template <WireScalar T>
  [[nodiscard]] T read() noexcept {
    if constexpr (std::same_as<T, bool>) {
      const auto value = read<u8>();
      if (value > 1) {
        fail();
      }
      return value == 1;
    } else if constexpr (std::same_as<T, f32>) {
      return std::bit_cast<f32>(read<u32>());
    } else if constexpr (std::same_as<T, f64>) {
      return std::bit_cast<f64>(read<u64>());
    } else {
      using Bits = std::make_unsigned_t<T>;
      Bits bits = 0;
      const auto bytes = take(sizeof(T));
      for (size_t i = 0; i < bytes.size(); ++i) {
        bits = static_cast<Bits>(bits | (static_cast<Bits>(bytes[i]) << (8 * i)));
      }
      return static_cast<T>(bits);
    }
  }

  // Reads a `u32` element count, and fails if it's above `max`. Use it before reserving memory for an array.
  [[nodiscard]] u32 readCount(u32 max) noexcept;

  // Fails if the length is above `maxLength`. The result points into the reader's data.
  [[nodiscard]] std::span<const u8> readBytes(u32 maxLength) noexcept;

  // Fails if the length is above `maxLength`, before allocating. The contents may not be valid UTF-8.
  [[nodiscard]] std::string readString(u32 maxLength) noexcept;

  // False once any read has failed.
  [[nodiscard]] bool ok() const noexcept { return ok_; }

  // True if every read succeeded and nothing is left over.
  [[nodiscard]] bool isComplete() const noexcept { return ok_ && data_.empty(); }

  [[nodiscard]] size_t remaining() const noexcept { return data_.size(); }

 private:
  // Returns exactly `count` bytes, or fails and returns none.
  std::span<const u8> take(size_t count) noexcept;

  void fail() noexcept;

  std::span<const u8> data_;
  bool ok_ = true;
};

}  // namespace uinta

#endif  // SRC_NET_INCLUDE_UINTA_NET_BYTE_STREAM_H_
