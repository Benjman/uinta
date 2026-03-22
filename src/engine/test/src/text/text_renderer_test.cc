#include "uinta/text/text_renderer.h"

#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <bit>
#include <filesystem>
#include <fstream>
#include <glm/ext/matrix_transform.hpp>
#include <memory>
#include <string>
#include <vector>

#include "uinta/mock/mock_font.h"
#include "uinta/mock/mock_gl.h"
#include "uinta/mock/mock_stb_image_api.h"
#include "uinta/null_gl.h"

namespace uinta {

class TextRendererTest : public ::testing::Test {
 protected:
  struct DrawCall {
    GLsizei count;
    size_t offset;
  };

  void SetUp() override {
    gl.onGetShaderiv = [](auto, auto, GLint* v) { *v = GL_TRUE; };
    gl.onGetProgramiv = [](auto, auto, GLint* v) { *v = GL_TRUE; };
    first = loadFont();
    second = loadFont();
    renderer = std::make_unique<TextRenderer>(&gl);
    layout = LayoutText(first->data(), "b b", {.size = 10});

    gl.onDrawElements = [this](auto, GLsizei count, auto, const void* offset) {
      drawCalls.push_back({.count = count, .offset = std::bit_cast<size_t>(offset)});
    };
    gl.onBufferData = [this](GLenum target, GLsizeiptr size, const void* data, auto) {
      if (target == GL_ARRAY_BUFFER) {
        const auto* begin = static_cast<const TextVertex*>(data);
        vertices.assign(begin, begin + (size / sizeof(TextVertex)));
      } else {
        ++indexAllocations;
      }
    };
  }

  std::unique_ptr<Font> loadFont() {
    const auto path =
        std::filesystem::path(::testing::TempDir()) / ("uinta_renderer_test_" + std::to_string(getpid()) + ".json");
    std::ofstream(path) << MockFontJson();
    imageApi.onLoad = [this](auto, i32* width, i32* height, auto, auto) {
      *width = 100;
      *height = 200;
      return pixels.data();
    };
    auto font = Font::Load(&gl, path, &imageApi);
    std::filesystem::remove(path);
    return *std::move(font);
  }

  MockOpenGLApi gl;
  MockImageApi imageApi;
  std::array<u8, 4> pixels{};
  std::unique_ptr<Font> first;
  std::unique_ptr<Font> second;
  std::unique_ptr<TextRenderer> renderer;
  TextLayout layout;
  std::vector<DrawCall> drawCalls;
  std::vector<TextVertex> vertices;
  i32 indexAllocations = 0;
};

TEST_F(TextRendererTest, NothingToDraw) {
  renderer->draw(first.get(), LayoutText(first->data(), "  "), {0, 0});
  renderer->flush(glm::mat4(1));
  EXPECT_TRUE(drawCalls.empty());
}

TEST_F(TextRendererTest, DrawsOnlyWhatWasUploaded) {
  renderer->draw(first.get(), layout, {50, 20}, {1, 0, 0, 0});
  renderer->flush(glm::mat4(1));
  ASSERT_EQ(1, drawCalls.size());
  EXPECT_EQ(12, drawCalls[0].count);  // The space isn't drawn.
  ASSERT_EQ(8, vertices.size());
  EXPECT_EQ(glm::vec3(50, 20, 0), vertices[0].position);
  EXPECT_EQ(glm::vec3(50, 30, 0), vertices[1].position);
  EXPECT_EQ(glm::vec3(60, 20, 0), vertices[4].position);
  EXPECT_EQ(0x000000FF, vertices[0].color);
}

TEST_F(TextRendererTest, AppliesTransform) {
  renderer->draw(first.get(), layout, glm::scale(glm::mat4(1), {2, -2, 1}));
  renderer->flush(glm::mat4(1));
  ASSERT_EQ(8, vertices.size());
  EXPECT_EQ(glm::vec3(10, -20, 0), vertices[2].position);
}

TEST_F(TextRendererTest, ConsecutiveTextInAFontIsBatched) {
  renderer->draw(first.get(), layout, {0, 0});
  renderer->draw(first.get(), layout, {0, 20});
  renderer->draw(second.get(), layout, {0, 40});
  renderer->draw(first.get(), layout, {0, 60});
  renderer->flush(glm::mat4(1));
  ASSERT_EQ(3, drawCalls.size());
  EXPECT_EQ(24, drawCalls[0].count);
  EXPECT_EQ(12, drawCalls[1].count);
  EXPECT_EQ(24 * sizeof(u32), drawCalls[1].offset);
  EXPECT_EQ(36 * sizeof(u32), drawCalls[2].offset);
}

TEST_F(TextRendererTest, FlushStartsOver) {
  renderer->draw(first.get(), layout, {0, 0});
  renderer->flush(glm::mat4(1));
  renderer->flush(glm::mat4(1));
  EXPECT_EQ(1, drawCalls.size());
}

TEST_F(TextRendererTest, IndicesAreReusedUntilMoreAreNeeded) {
  for (i32 i = 0; i < 3; ++i) {
    renderer->draw(first.get(), layout, {0, 0});
    renderer->flush(glm::mat4(1));
  }
  EXPECT_EQ(1, indexAllocations);
  renderer->draw(first.get(), layout, {0, 0});
  renderer->draw(first.get(), layout, {0, 0});
  renderer->flush(glm::mat4(1));
  EXPECT_EQ(2, indexAllocations);
}

TEST_F(TextRendererTest, WorksHeadless) {
  TextRenderer headless(NullOpenGLApi::Instance());
  headless.draw(first.get(), layout, {0, 0});
  headless.flush(glm::mat4(1));
}

}  // namespace uinta
