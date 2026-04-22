#ifndef SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_SYSTEM_H_
#define SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_SYSTEM_H_

#include <array>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>

#include "uinta/engine/service_handle.h"
#include "uinta/localization/locale.h"
#include "uinta/localization/message.h"
#include "uinta/status.h"

namespace uinta {

class Engine;
class TextPattern;

// Looks up text in the requested locale, then in `en-us`. If neither has it, the key itself is shown.
//
// Reading text is thread-safe, but add every source before other threads start doing so.
class LocalizationSystem {
 public:
  LocalizationSystem(Engine* engine, Locale locale) noexcept;
  ~LocalizationSystem() noexcept;

  LocalizationSystem(const LocalizationSystem&) = delete;
  LocalizationSystem& operator=(const LocalizationSystem&) = delete;
  LocalizationSystem(LocalizationSystem&&) = delete;
  LocalizationSystem& operator=(LocalizationSystem&&) = delete;

  // The requested locale, even if no source has text for it.
  [[nodiscard]] const Locale& locale() const noexcept { return locale_; }

  // Loads `<locale>.yml` from `directory`, for `en-us` and the requested locale. Within a locale, text from later
  // sources replaces text from earlier ones. Either file may be missing, but not both. On error, nothing changes.
  Status addSource(const std::filesystem::path& directory) noexcept;

  // Arguments can be in any order: `getString(PlayerJoined, arg<"player">(name), arg<"count">(3))`.
  template <typename... Params, typename... Args>
  [[nodiscard]] std::string getString(const Message<Params...>& message, const Args&... args) const noexcept {
    constexpr auto error = CheckArgs<Message<Params...>, Args...>;
    static_assert(error != ArgsError::NotAnArg, "Pass arguments to this message as arg<\"name\">(value)");
    static_assert(error != ArgsError::Duplicate, "An argument for this message is given twice");
    static_assert(error != ArgsError::Unknown, "This message has no parameter with that name");
    static_assert(error != ArgsError::Missing, "Missing an argument for this message");
    static_assert(error != ArgsError::WrongType, "An argument for this message has the wrong type");
    if constexpr (error == ArgsError::None) {
      const std::array<TextArg, sizeof...(Args)> textArgs{TextArg{.name = Args::Name, .value = args.value}...};
      return getDynamicString(message.key(), textArgs);
    } else {
      return {};
    }
  }

  // For messages that don't exist when the C++ is compiled, such as those from plugins. Prefer `getString()`, because
  // argument names are only checked at runtime here.
  [[nodiscard]] std::string getDynamicString(std::string_view key, std::span<const TextArg> args = {}) const noexcept;

  // Checks that each message has `en-us` text that uses exactly its declared placeholders. The error lists every
  // problem. Intended for tests.
  template <typename... Messages>
  [[nodiscard]] Status validate(const Messages&... messages) const noexcept {
    const std::array<Declaration, sizeof...(Messages)> declarations{
        Declaration{.key = messages.key(), .placeholders = Messages::ParamNames}...};
    return validateAll(declarations);
  }

 private:
  struct Texts;

  struct Declaration {
    std::string_view key;
    std::span<const std::string_view> placeholders;
  };

  ServiceHandle<LocalizationSystem> serviceHandle_;
  Locale locale_;
  std::unique_ptr<Texts> texts_;
  mutable std::mutex warnedMutex_;
  mutable std::unordered_set<std::string> warned_;

  [[nodiscard]] const TextPattern* find(std::string_view key) const noexcept;

  [[nodiscard]] Status validateAll(std::span<const Declaration> declarations) const noexcept;

  // Logs `message`, unless this has already been called with the same `id`.
  void warnOnce(std::string id, std::string_view message) const noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_SYSTEM_H_
