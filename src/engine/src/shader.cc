#include "uinta/shader.h"

#include <absl/log/log.h>
#include <absl/strings/str_format.h>

#include <algorithm>
#include <string>
#include <string_view>

#include "uinta/file.h"
#include "uinta/gl.h"
#include "uinta/status.h"

namespace uinta {

namespace {

std::string_view StageName(GLenum stage) noexcept {
  switch (stage) {
    case GL_VERTEX_SHADER:
      return "vertex";
    case GL_FRAGMENT_SHADER:
      return "fragment";
    case GL_GEOMETRY_SHADER:
      return "geometry";
    case GL_TESS_CONTROL_SHADER:
      return "tess control";
    case GL_TESS_EVALUATION_SHADER:
      return "tess evaluation";
    case GL_COMPUTE_SHADER:
      return "compute";
    default:
      return "unknown";
  }
}

Status CheckStageCompiled(GLuint shaderId, GLenum stage, const OpenGLApi* gl) noexcept {
  GLint isCompiled = GL_ZERO;
  gl->getShaderiv(shaderId, GL_COMPILE_STATUS, &isCompiled);
  if (isCompiled != GL_ZERO) {
    return OkStatus();
  }

  GLint logLength = 0;
  gl->getShaderiv(shaderId, GL_INFO_LOG_LENGTH, &logLength);
  std::string info(std::max(logLength, 1), '\0');
  GLsizei written = 0;
  gl->getShaderInfoLog(shaderId, static_cast<GLsizei>(info.size()), &written, info.data());
  info.resize(written);
  return InternalError(absl::StrFormat("Failed to compile %s shader: %s", StageName(stage), info));
}

Status CheckProgramLinked(GLuint programId, const OpenGLApi* gl) noexcept {
  GLint success = GL_ZERO;
  gl->getProgramiv(programId, GL_LINK_STATUS, &success);
  if (success != GL_ZERO) {
    return OkStatus();
  }

  GLint logLength = 0;
  gl->getProgramiv(programId, GL_INFO_LOG_LENGTH, &logLength);
  std::string info(std::max(logLength, 1), '\0');
  GLsizei written = 0;
  gl->getProgramInfoLog(programId, static_cast<GLsizei>(info.size()), &written, info.data());
  info.resize(written);
  return InternalError(absl::StrFormat("Failed to link shader program: %s", info));
}

}  // namespace

StatusOr<ShaderSources> LoadShaderSources(const ShaderPaths& stagePaths) noexcept {
  ShaderSources sources;
  for (const auto& [stage, path] : stagePaths) {
    auto resolvedPath = FindFile(path);
    if (!resolvedPath.has_value()) {
      return NotFoundError(absl::StrFormat("Shader file not found: %s", path));
    }

    std::string src;
    if (auto status = ReadFile(resolvedPath.value(), src); !status.ok()) {
      return status;
    }

    LOG(INFO) << "Loaded " << StageName(stage) << " shader: " << resolvedPath.value().string();
    sources.emplace(stage, std::move(src));
  }
  return sources;
}

namespace {

ShaderSources LoadShaderSourcesOrDie(const ShaderPaths& stagePaths) noexcept {
  auto sources = LoadShaderSources(stagePaths);
  if (!sources.ok()) {
    LOG(FATAL) << sources.status().message();
  }
  return std::move(sources).value();
}

}  // namespace

Shader Shader::FromFiles(const ShaderPaths& stagePaths, const OpenGLApi* gl) noexcept { return {stagePaths, gl}; }

Shader Shader::FromSources(const ShaderSources& stageSources, const OpenGLApi* gl) noexcept {
  return {SourcesTag{}, stageSources, gl};
}

Shader::Shader(const ShaderPaths& stagePaths, const OpenGLApi* gl) noexcept
    : Shader(SourcesTag{}, LoadShaderSourcesOrDie(stagePaths), gl) {}

Shader::Shader(SourcesTag /*unused*/, const ShaderSources& stageSources, const OpenGLApi* gl) noexcept
    : id_(gl->createProgram()), gl_(gl) {
  for (const auto& [stage, src] : stageSources) {
    const GLchar* data = src.data();
    auto len = static_cast<GLint>(src.size());
    auto shaderId = gl_->createShader(stage);
    gl_->shaderSource(shaderId, 1, &data, &len);
    gl_->compileShader(shaderId);
    if (auto status = CheckStageCompiled(shaderId, stage, gl_); !status.ok()) {
      gl_->deleteShader(shaderId);
      LOG(FATAL) << status.message();
    }
    gl_->attachShader(id_, shaderId);
    gl_->deleteShader(shaderId);
  }

  gl_->linkProgram(id_);
  if (auto status = CheckProgramLinked(id_, gl_); !status.ok()) {
    LOG(FATAL) << status.message();
  }
  LOG(INFO) << "Created shader: " << id_;
}

Shader::~Shader() noexcept {
  gl_->deleteProgram(id_);
  id_ = 0;
}

}  // namespace uinta
