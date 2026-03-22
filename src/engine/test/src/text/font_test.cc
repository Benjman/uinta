#include "uinta/text/font.h"

#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <filesystem>
#include <fstream>
#include <string>

#include "uinta/mock/mock_font.h"
#include "uinta/mock/mock_gl.h"
#include "uinta/mock/mock_stb_image_api.h"

namespace uinta {

class FontTest : public ::testing::Test {
 protected:
  void SetUp() override {
    path = std::filesystem::path(::testing::TempDir()) / ("uinta_font_test_" + std::to_string(getpid()) + ".json");
    std::ofstream(path) << MockFontJson();
    imageApi.onLoad = [this](const char* file, i32* width, i32* height, i32* channels, i32 desired) {
      loadedPath = file;
      *width = imageWidth;
      *height = 200;
      *channels = 3;
      EXPECT_EQ(4, desired);
      return pixels.data();
    };
    imageApi.onImageFree = [this](bool) { ++freeCount; };
  }

  void TearDown() override { std::filesystem::remove(path); }

  MockOpenGLApi gl;
  MockImageApi imageApi;
  std::filesystem::path path;
  std::array<u8, 4> pixels{};
  i32 imageWidth = 100;
  i32 freeCount = 0;
  std::string loadedPath;
};

TEST_F(FontTest, UploadsAtlasWithoutColorConversion) {
  const void* uploaded = nullptr;
  GLint format = 0;
  gl.onTexImage2D = [&](auto, auto, GLint internalFormat, auto, auto, auto, auto, auto, const void* data) {
    format = internalFormat;
    uploaded = data;
  };
  const auto font = Font::Load(&gl, path, &imageApi);
  ASSERT_TRUE(font.ok()) << font.status();
  EXPECT_EQ(pixels.data(), uploaded);
  EXPECT_EQ(GL_RGBA8, format);
  EXPECT_EQ(100, (*font)->atlas().width());
  EXPECT_EQ(200, (*font)->atlas().height());
  EXPECT_EQ(std::filesystem::path(path).replace_extension(".png"), loadedPath);
  EXPECT_EQ(1, freeCount);
}

TEST_F(FontTest, MissingDataFile) {
  EXPECT_TRUE(IsNotFound(Font::Load(&gl, "/nonexistent/font.json", &imageApi).status()));
}

TEST_F(FontTest, MissingImage) {
  imageApi.onLoad = [](auto, auto, auto, auto, auto) { return nullptr; };
  EXPECT_TRUE(IsNotFound(Font::Load(&gl, path, &imageApi).status()));
}

TEST_F(FontTest, ImageThatDoesNotMatchDataIsRejectedAndFreed) {
  imageWidth = 50;
  EXPECT_TRUE(IsInvalidArgument(Font::Load(&gl, path, &imageApi).status()));
  EXPECT_EQ(1, freeCount);
}

}  // namespace uinta
