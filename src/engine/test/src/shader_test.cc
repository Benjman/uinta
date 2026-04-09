#include "uinta/shader.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "uinta/mock/mock_gl.h"

namespace uinta {

class ShaderTest : public ::testing::Test {
 protected:
  MockOpenGLApi gl;
};

// Shader factory tests
TEST_F(ShaderTest, ConstructorCreatesProgramId) {
  GLuint expectedProgramId = 42;
  gl.onCreateProgram = [&]() -> GLuint { return expectedProgramId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  EXPECT_EQ(expectedProgramId, shader.id());
}

TEST_F(ShaderTest, ConstructorStoresGlPointer) {
  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  EXPECT_EQ(&gl, shader.gl());
}

TEST_F(ShaderTest, ConstructorLinksProgram) {
  bool linkProgramCalled = false;
  GLuint linkedProgramId = 0;
  gl.onLinkProgram = [&](GLuint program) {
    linkProgramCalled = true;
    linkedProgramId = program;
  };

  GLuint expectedProgramId = 99;
  gl.onCreateProgram = [&]() -> GLuint { return expectedProgramId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  EXPECT_TRUE(linkProgramCalled);
  EXPECT_EQ(expectedProgramId, linkedProgramId);
}

// Shader destructor tests
TEST_F(ShaderTest, DestructorDeletesProgram) {
  bool deleteProgramCalled = false;
  GLuint deletedProgramId = 0;
  gl.onDeleteProgram = [&](GLuint program) {
    deleteProgramCalled = true;
    deletedProgramId = program;
  };

  GLuint expectedProgramId = 77;
  gl.onCreateProgram = [&]() -> GLuint { return expectedProgramId; };

  {
    ShaderPaths stagePaths;
    auto shader = Shader::FromFiles(stagePaths, &gl);
  }

  EXPECT_TRUE(deleteProgramCalled);
  EXPECT_EQ(expectedProgramId, deletedProgramId);
}

// Shader getter tests
TEST_F(ShaderTest, IdGetterReturnsCorrectValue) {
  GLuint expectedId = 123;
  gl.onCreateProgram = [&]() -> GLuint { return expectedId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  EXPECT_EQ(expectedId, shader.id());
}

TEST_F(ShaderTest, GlGetterReturnsCorrectPointer) {
  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  EXPECT_EQ(&gl, shader.gl());
}

// ShaderGuard tests
class ShaderGuardTest : public ::testing::Test {
 protected:
  MockOpenGLApi gl;
};

TEST_F(ShaderGuardTest, ConstructorCallsUseProgram) {
  bool useProgramCalled = false;
  GLuint usedProgramId = 0;
  gl.onUseProgram = [&](GLuint program) {
    useProgramCalled = true;
    usedProgramId = program;
  };

  GLuint expectedProgramId = 55;
  gl.onCreateProgram = [&]() -> GLuint { return expectedProgramId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  useProgramCalled = false;  // Reset after shader construction
  usedProgramId = 0;

  ShaderGuard guard(&shader);

  EXPECT_TRUE(useProgramCalled);
  EXPECT_EQ(expectedProgramId, usedProgramId);
}

TEST_F(ShaderGuardTest, DestructorCallsUseProgramWithZero) {
  GLuint lastUsedProgramId = 999;
  gl.onUseProgram = [&](GLuint program) { lastUsedProgramId = program; };

  GLuint shaderProgramId = 88;
  gl.onCreateProgram = [&]() -> GLuint { return shaderProgramId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  {
    ShaderGuard guard(&shader);
    EXPECT_EQ(shaderProgramId, lastUsedProgramId);
  }

  EXPECT_EQ(0u, lastUsedProgramId);
}

TEST_F(ShaderGuardTest, ScopedUsage) {
  std::vector<GLuint> useProgramCalls;
  gl.onUseProgram = [&](GLuint program) { useProgramCalls.push_back(program); };

  GLuint shaderProgramId = 33;
  gl.onCreateProgram = [&]() -> GLuint { return shaderProgramId; };

  ShaderPaths stagePaths;
  auto shader = Shader::FromFiles(stagePaths, &gl);

  useProgramCalls.clear();  // Clear calls from shader construction

  {
    ShaderGuard guard(&shader);
    // ShaderGuard should have called useProgram with shader's id
  }
  // ShaderGuard destructor should have called useProgram with 0

  ASSERT_EQ(2u, useProgramCalls.size());
  EXPECT_EQ(shaderProgramId, useProgramCalls[0]);
  EXPECT_EQ(0u, useProgramCalls[1]);
}

// File path tests
TEST_F(ShaderTest, PathConstructorCompilesFileContents) {
  constexpr std::string_view kSrc = "#version 330 core\nvoid main() {}\n";
  auto path = std::filesystem::temp_directory_path() / "uinta_shader_ctor_test.frag";
  {
    std::ofstream out(path);
    out << kSrc;
  }

  GLenum createdStage = GL_ZERO;
  gl.onCreateShader = [&](GLenum stage) -> GLuint {
    createdStage = stage;
    return 5;
  };
  std::string receivedSource;
  gl.onShaderSource = [&](GLuint, GLsizei, const GLchar** source, const GLint* length) {
    receivedSource.assign(source[0], static_cast<size_t>(length[0]));
  };

  {
    ShaderPaths stagePaths = {{GL_FRAGMENT_SHADER, path.string()}};
    auto shader = Shader::FromFiles(stagePaths, &gl);
  }
  std::filesystem::remove(path);

  EXPECT_EQ(static_cast<GLenum>(GL_FRAGMENT_SHADER), createdStage);
  EXPECT_EQ(kSrc, receivedSource);
}

TEST(ShaderPathDeathTest, MissingFileIsFatal) {
  MockOpenGLApi gl;
  ShaderPaths stagePaths = {{GL_VERTEX_SHADER, "/definitely/not/a/real/shader.vert"}};
  EXPECT_DEATH({ auto shader = Shader::FromFiles(stagePaths, &gl); }, "Shader file not found");
}

// Inline source tests
TEST_F(ShaderTest, ConstructorCompilesInlineSource) {
  constexpr std::string_view kVertexSrc = R"glsl(#version 330 core
void main() { gl_Position = vec4(0.0); }
)glsl";

  std::vector<GLenum> createdStages;
  gl.onCreateShader = [&](GLenum stage) -> GLuint {
    createdStages.push_back(stage);
    return 7;
  };

  std::string receivedSource;
  GLuint receivedShaderId = 0;
  gl.onShaderSource = [&](GLuint shader, GLsizei count, const GLchar** source, const GLint* length) {
    ASSERT_EQ(1, count);
    receivedShaderId = shader;
    receivedSource.assign(source[0], static_cast<size_t>(length[0]));
  };

  std::vector<GLuint> compiled;
  gl.onCompileShader = [&](GLuint shader) { compiled.push_back(shader); };

  GLuint attachedProgram = 0;
  GLuint attachedShader = 0;
  gl.onAttachShader = [&](GLuint program, GLuint shader) {
    attachedProgram = program;
    attachedShader = shader;
  };

  gl.onCreateProgram = []() -> GLuint { return 21; };

  ShaderSources sources = {{GL_VERTEX_SHADER, std::string(kVertexSrc)}};
  auto shader = Shader::FromSources(sources, &gl);

  ASSERT_EQ(1u, createdStages.size());
  EXPECT_EQ(static_cast<GLenum>(GL_VERTEX_SHADER), createdStages[0]);
  EXPECT_EQ(7u, receivedShaderId);
  EXPECT_EQ(kVertexSrc, receivedSource);
  ASSERT_EQ(1u, compiled.size());
  EXPECT_EQ(7u, compiled[0]);
  EXPECT_EQ(21u, attachedProgram);
  EXPECT_EQ(7u, attachedShader);
}

TEST_F(ShaderTest, ConstructorCompilesEachStage) {
  std::vector<GLenum> createdStages;
  gl.onCreateShader = [&](GLenum stage) -> GLuint {
    createdStages.push_back(stage);
    return static_cast<GLuint>(createdStages.size());
  };

  std::vector<GLuint> deleted;
  gl.onDeleteShader = [&](GLuint shader) { deleted.push_back(shader); };

  ShaderSources sources = {
      {GL_VERTEX_SHADER, "void main() {}"},
      {GL_FRAGMENT_SHADER, "void main() {}"},
  };
  auto shader = Shader::FromSources(sources, &gl);

  ASSERT_EQ(2u, createdStages.size());
  EXPECT_NE(std::ranges::find(createdStages, GL_VERTEX_SHADER), createdStages.end());
  EXPECT_NE(std::ranges::find(createdStages, GL_FRAGMENT_SHADER), createdStages.end());
  EXPECT_EQ(2u, deleted.size());  // Stage objects are released once attached.
}

// Shader validation tests
using ShaderDeathTest = ShaderTest;

TEST_F(ShaderDeathTest, CompileFailureIsFatalAndNamesStage) {
  static constexpr std::string_view kMsg = "syntax error";
  gl.onGetShaderiv = [](GLuint, GLenum pname, GLint* params) {
    switch (pname) {
      case GL_COMPILE_STATUS:
        *params = GL_ZERO;
        break;
      case GL_INFO_LOG_LENGTH:
        *params = static_cast<GLint>(kMsg.size() + 1);  // includes null terminator
        break;
      default:
        *params = 1;
    }
  };
  gl.onGetShaderInfoLog = [](GLuint, GLsizei bufSize, GLsizei* length, GLchar* infoLog) {
    // Mirror GL: write at most bufSize - 1 chars plus a null terminator.
    auto n = std::min(static_cast<std::size_t>(std::max(bufSize - 1, 0)), kMsg.size());
    std::copy_n(kMsg.begin(), n, infoLog);
    infoLog[n] = '\0';
    *length = static_cast<GLsizei>(n);
  };

  ShaderSources sources = {{GL_FRAGMENT_SHADER, "not glsl"}};
  EXPECT_DEATH({ auto shader = Shader::FromSources(sources, &gl); }, "fragment shader: syntax error");
}

TEST_F(ShaderDeathTest, LinkFailureIsFatal) {
  gl.onGetProgramiv = [](GLuint, GLenum pname, GLint* params) {
    *params = pname == GL_LINK_STATUS ? GL_ZERO : 1;
  };

  ShaderPaths stagePaths;
  EXPECT_DEATH({ auto shader = Shader::FromFiles(stagePaths, &gl); }, "Failed to link shader program");
}

// Subclass tests
static_assert(!std::is_convertible_v<ShaderSources, ShaderPaths>);
static_assert(!std::is_convertible_v<ShaderPaths, ShaderSources>);

TEST_F(ShaderTest, SubclassLoadsSourcesFromPaths) {
  struct FileShader : Shader {
    FileShader(const std::string& path, const OpenGLApi* gl) noexcept : Shader({{GL_VERTEX_SHADER, path}}, gl) {}
  };
  const auto path = std::filesystem::path(::testing::TempDir()) / "uinta_subclass_shader.vert";
  std::ofstream(path) << "void main() {}";

  std::string compiled;
  gl.onShaderSource = [&](GLuint, GLsizei, const GLchar** source, const GLint* length) {
    compiled.assign(source[0], static_cast<size_t>(length[0]));
  };
  FileShader shader(path.string(), &gl);
  std::filesystem::remove(path);

  EXPECT_EQ("void main() {}", compiled);
}

// LoadShaderSources tests
TEST(LoadShaderSourcesTest, ReadsFileContents) {
  constexpr std::string_view kSrc = "#version 330 core\nvoid main() {}\n";
  auto path = std::filesystem::temp_directory_path() / "uinta_shader_test.vert";
  {
    std::ofstream out(path);
    out << kSrc;
  }

  auto result = LoadShaderSources({{GL_VERTEX_SHADER, path.string()}});
  std::filesystem::remove(path);

  ASSERT_TRUE(result.ok()) << result.status();
  ASSERT_EQ(1u, result->size());
  EXPECT_EQ(kSrc, result->at(GL_VERTEX_SHADER));
}

TEST(LoadShaderSourcesTest, MissingFileReturnsNotFound) {
  auto result = LoadShaderSources({{GL_VERTEX_SHADER, "/definitely/not/a/real/shader.vert"}});

  ASSERT_FALSE(result.ok());
  EXPECT_TRUE(IsNotFound(result.status()));
}

TEST(LoadShaderSourcesTest, EmptyPathsReturnsEmptySources) {
  auto result = LoadShaderSources({});

  ASSERT_TRUE(result.ok()) << result.status();
  EXPECT_TRUE(result->empty());
}

}  // namespace uinta
