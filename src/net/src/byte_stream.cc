#include "uinta/net/byte_stream.h"

#include <cassert>

namespace uinta {

void ByteWriter::writeBytes(std::span<const u8> bytes) noexcept {
  assert(bytes.size() <= std::numeric_limits<u32>::max() && "Length must fit in a u32.");
  write<u32>(static_cast<u32>(bytes.size()));
  bytes_.insert(bytes_.end(), bytes.begin(), bytes.end());
}

void ByteWriter::writeString(std::string_view string) noexcept {
  assert(string.size() <= std::numeric_limits<u32>::max() && "Length must fit in a u32.");
  write<u32>(static_cast<u32>(string.size()));
  bytes_.insert(bytes_.end(), string.begin(), string.end());
}

u32 ByteReader::readCount(u32 max) noexcept {
  const auto count = read<u32>();
  if (count > max) {
    fail();
    return 0;
  }
  return count;
}

std::span<const u8> ByteReader::readBytes(u32 maxLength) noexcept { return take(readCount(maxLength)); }

std::string ByteReader::readString(u32 maxLength) noexcept {
  const auto bytes = readBytes(maxLength);
  return {bytes.begin(), bytes.end()};
}

std::span<const u8> ByteReader::take(size_t count) noexcept {
  if (count > data_.size()) {
    fail();
    return {};
  }
  const auto bytes = data_.first(count);
  data_ = data_.subspan(count);
  return bytes;
}

void ByteReader::fail() noexcept {
  ok_ = false;
  data_ = {};
}

}  // namespace uinta
