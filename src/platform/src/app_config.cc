#include "uinta/app_config.h"

#include <absl/log/log.h>
#include <absl/strings/str_format.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>

#include "uinta/args.h"

namespace uinta {

AppConfig::AppConfig(const std::filesystem::path& filePath, const ArgsProcessor* args) noexcept {
  // Allow command-line override via --opt=<path>
  if (auto filePathOpt = args->get(args::AppConfigFilePath); filePathOpt.has_value()) {
    if (!filePathOpt->empty() && !std::all_of(filePathOpt.value().begin(), filePathOpt.value().end(), isspace)) {
      filePath_ = filePathOpt.value();
      return;
    }
  }

  if (!std::filesystem::exists(filePath)) {
    LOG(WARNING) << absl::StrFormat("AppConfig path '%s' not found; creating a default config.", filePath.string());

    std::error_code ec;
    if (auto parent = filePath.parent_path(); !parent.empty()) {
      std::filesystem::create_directories(parent, ec);
    }
    if (!ec) {
      if (std::ofstream out(filePath); out) {
        out << absl::StrFormat("schemaVersion: %d\n", CurrentSchemaVersion);
      }
    }
    if (ec || !std::filesystem::exists(filePath)) {
      LOG(FATAL) << absl::StrFormat("Failed to create default AppConfig at '%s': %s", filePath.string(), ec.message());
    }
  }

  filePath_ = filePath.string();
}

// TODO: Replace this discard-on-mismatch behavior with a proper strategy once
// the config format stabilizes. Suggestions:
//  - Older file (schemaVersion() < Current): run an ordered chain of migration
//    steps (v0->v1, v1->v2, ...), each a small function that renames, moves,
//    converts, or drops keys. Bump the version after each step and flush the
//    result, so the user keeps their settings. Write steps against the
//    `AppConfig` get/set API so they work for any implementation.
//  - Newer file (schemaVersion() > Current, e.g. after a downgrade): don't
//    overwrite it. Load it read-only, or read only the keys this build
//    understands and refuse to flush, so the newer build's settings survive.
//  - Before any destructive change (migration or reset), back up the original
//    to `<filePath>.v<N>.bak`.
//  - Merge at key level: keep values that are still valid under the current
//    schema and drop/default only the ones that aren't. That needs a per-key
//    schema (type, default, range) to validate against.
//  - Surface the outcome (migrated / reset / read-only) in the log and,
//    eventually, in the UI.
void AppConfig::enforceSchemaVersion() noexcept {
  if (auto version = schemaVersion(); version != CurrentSchemaVersion) {
    LOG(WARNING) << absl::StrFormat(
        "AppConfig '%s' has schema version %d but %d is expected; using defaults for everything outside '%s'.",
        filePath_, version, CurrentSchemaVersion, ClientSection);
    resetToDefaults();
  }
}

}  // namespace uinta
