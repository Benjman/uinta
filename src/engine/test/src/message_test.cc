#include "uinta/localization/message.h"

#include <gtest/gtest.h>

#include <limits>
#include <string>
#include <string_view>

namespace uinta {

namespace {

using Joined = Message<Param<"player", std::string_view>, Param<"count", i64>>;
using Weight = Message<Param<"weight", f64>>;

using Player = Arg<"player", std::string_view>;
using Count = Arg<"count", i64>;

// Valid calls
static_assert(CheckArgs<Message<>> == ArgsError::None);
static_assert(CheckArgs<Joined, Player, Count> == ArgsError::None);
static_assert(CheckArgs<Joined, Count, Player> == ArgsError::None);

// Each kind of invalid call
static_assert(CheckArgs<Joined, Player> == ArgsError::Missing);
static_assert(CheckArgs<Joined> == ArgsError::Missing);
static_assert(CheckArgs<Joined, Player, Count, Count> == ArgsError::Duplicate);
static_assert(CheckArgs<Joined, Player, Count, Arg<"other", i64>> == ArgsError::Unknown);
static_assert(CheckArgs<Message<>, Count> == ArgsError::Unknown);
static_assert(CheckArgs<Joined, Player, Arg<"count", f64>> == ArgsError::WrongType);
static_assert(CheckArgs<Joined, Arg<"player", i64>, Arg<"count", std::string_view>> == ArgsError::WrongType);
static_assert(CheckArgs<Joined, Player, int> == ArgsError::NotAnArg);

// What `arg()` makes of each C++ type
template <typename MessageT, FixedString Name, typename T>
constexpr bool Accepts = CheckArgs<MessageT, decltype(arg<Name>(std::declval<const T&>()))> == ArgsError::None;

template <typename T>
constexpr bool IsI64 = Accepts<Message<Param<"x", i64>>, "x", T>;
template <typename T>
constexpr bool IsF64 = Accepts<Message<Param<"x", f64>>, "x", T>;
template <typename T>
constexpr bool IsText = Accepts<Message<Param<"x", std::string_view>>, "x", T>;

static_assert(IsI64<i8> && IsI64<u8> && IsI64<i16> && IsI64<u16> && IsI64<i32> && IsI64<u32> && IsI64<i64>);
static_assert(IsI64<u64> && IsI64<long long> && IsI64<unsigned long long>);  // NOLINT
static_assert(!IsI64<bool> && !IsI64<char> && !IsI64<wchar_t> && !IsI64<char8_t> && !IsI64<char32_t>);
static_assert(!IsI64<f32> && !IsI64<f64> && !IsI64<std::string>);
static_assert(IsF64<f32> && IsF64<f64>);
static_assert(!IsF64<i32> && !IsF64<long double> && !IsF64<bool>);
static_assert(IsText<std::string> && IsText<std::string_view> && IsText<const char*> && IsText<char[4]>);  // NOLINT
static_assert(!IsText<char> && !IsText<i32> && !IsText<std::nullptr_t> && !IsText<bool>);

// Keys
template <FixedString Key>
concept CanDeclare = requires { typename std::bool_constant<(Message<>(Key.data), true)>; };

static_assert(CanDeclare<"bz:inventory.title">);
static_assert(!CanDeclare<"inventory.title">);
static_assert(!CanDeclare<":title">);
static_assert(!CanDeclare<"bz:">);
static_assert(!CanDeclare<"">);

static_assert(isValidPlaceholderName("a") && isValidPlaceholderName("item_2"));
static_assert(!isValidPlaceholderName("") && !isValidPlaceholderName("2a") && !isValidPlaceholderName("_a"));
static_assert(!isValidPlaceholderName("Player") && !isValidPlaceholderName("a-b") && !isValidPlaceholderName("a:b"));

constexpr Joined PlayerJoined{"bz:player.joined"};
static_assert(PlayerJoined.key() == "bz:player.joined");

}  // namespace

TEST(MessageTest, ArgConvertsValues) {
  EXPECT_EQ(-5, arg<"x">(i8{-5}).value);
  EXPECT_EQ(0.5, arg<"x">(0.5f).value);
  EXPECT_EQ("abc", arg<"x">(std::string("abc")).value);
  EXPECT_EQ("", arg<"x">(static_cast<const char*>(nullptr)).value);
}

TEST(MessageTest, ArgClampsLargeIntegers) {
  constexpr auto max = std::numeric_limits<i64>::max();
  EXPECT_EQ(max, arg<"x">(static_cast<u64>(max)).value);
  EXPECT_EQ(max, arg<"x">(static_cast<u64>(max) + 1).value);
  EXPECT_EQ(max, arg<"x">(std::numeric_limits<u64>::max()).value);
  EXPECT_EQ(std::numeric_limits<i64>::min(), arg<"x">(std::numeric_limits<i64>::min()).value);
}

}  // namespace uinta
