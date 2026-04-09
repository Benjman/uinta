#ifndef SRC_ENGINE_INCLUDE_UINTA_SHADER_H_
#define SRC_ENGINE_INCLUDE_UINTA_SHADER_H_

#include <string>
#include <unordered_map>

#include "uinta/gl.h"
#include "uinta/status.h"

namespace uinta {

class Vao;

// Shader stages mapped to GLSL code, and to the files that hold it. These are distinct types, rather than aliases, so
// that passing one in place of the other doesn't compile.
struct ShaderSources : std::unordered_map<GLenum, std::string> {
  using unordered_map::unordered_map;
};
struct ShaderPaths : std::unordered_map<GLenum, std::string> {
  using unordered_map::unordered_map;
};

[[nodiscard]] StatusOr<ShaderSources> LoadShaderSources(const ShaderPaths& stagePaths) noexcept;

class Shader {
 public:
  [[nodiscard]] static Shader FromFiles(const ShaderPaths& stagePaths, const OpenGLApi* gl) noexcept;
  [[nodiscard]] static Shader FromSources(const ShaderSources& stageSources, const OpenGLApi* gl) noexcept;

  virtual ~Shader() noexcept;

  Shader(const Shader&) noexcept = delete;
  Shader& operator=(const Shader&) noexcept = delete;
  Shader(Shader&&) noexcept = delete;
  Shader& operator=(Shader&&) noexcept = delete;

  [[nodiscard]] GLuint id() const noexcept { return id_; }

  [[nodiscard]] const OpenGLApi* gl() const noexcept { return gl_; }

  virtual void linkAttributes(const Vao* /*unused*/) const noexcept {}

 protected:
  // Loads, compiles, and links the given files. Any failure is fatal.
  Shader(const ShaderPaths& stagePaths, const OpenGLApi* gl) noexcept;

 private:
  // Tagged so that a braced list of stages always means paths.
  struct SourcesTag {};
  Shader(SourcesTag, const ShaderSources& stageSources, const OpenGLApi* gl) noexcept;

  GLuint id_ = 0;
  const OpenGLApi* gl_;
};

class ShaderGuard {
 public:
  explicit ShaderGuard(const Shader* shader) noexcept : gl_(shader->gl()) { gl_->useProgram(shader->id()); }

  ~ShaderGuard() noexcept { gl_->useProgram(0); }

  ShaderGuard(const ShaderGuard&) noexcept = delete;
  ShaderGuard& operator=(const ShaderGuard&) noexcept = delete;
  ShaderGuard(ShaderGuard&&) noexcept = delete;
  ShaderGuard& operator=(ShaderGuard&&) noexcept = delete;

 protected:
  const OpenGLApi* gl_;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_SHADER_H_
