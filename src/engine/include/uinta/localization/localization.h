#ifndef SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_H_
#define SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_H_

#include "uinta/localization/message.h"

namespace uinta {

// The engine's own messages. Their text is in `res/localization/uinta`. Add new ones to the `validate()` call in
// `localization_system_test.cc`.
inline constexpr Message<> HelloLocalization{"uinta:hello_localization"};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_LOCALIZATION_LOCALIZATION_H_
