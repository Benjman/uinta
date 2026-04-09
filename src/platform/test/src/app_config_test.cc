#include "uinta/app_config.h"

#include <gtest/gtest.h>

#include "uinta/mock/mock_app_config.h"

namespace uinta {

TEST(AppConfigTest, MatchingSchemaVersionKeepsContents) {
  MockAppConfig appConfig;
  bool reset = false;
  appConfig.onResetToDefaults = [&reset]() { reset = true; };

  appConfig.enforceSchemaVersion();

  ASSERT_FALSE(reset);
  ASSERT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
}

TEST(AppConfigTest, NewerSchemaVersionResetsToDefaults) {
  MockAppConfig appConfig;
  appConfig.schemaVersion_ = AppConfig::CurrentSchemaVersion + 1;
  bool reset = false;
  appConfig.onResetToDefaults = [&reset]() { reset = true; };

  appConfig.enforceSchemaVersion();

  ASSERT_TRUE(reset);
  ASSERT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
}

TEST(AppConfigTest, OlderSchemaVersionResetsToDefaults) {
  MockAppConfig appConfig;
  appConfig.schemaVersion_ = 0;
  bool reset = false;
  appConfig.onResetToDefaults = [&reset]() { reset = true; };

  appConfig.enforceSchemaVersion();

  ASSERT_TRUE(reset);
  ASSERT_EQ(AppConfig::CurrentSchemaVersion, appConfig.schemaVersion());
}

}  // namespace uinta
