#ifndef SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_
#define SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_

#include <algorithm>

#include "uinta/gl.h"

namespace uinta {

// OpenGL API that draws nothing and needs no context, for headless programs. Queries return values that let scenes
// create, use, and destroy GL objects. No state is tracked: `isEnabled(cap)` is false even after `enable(cap)`.
struct NullOpenGLApi final : OpenGLApi {
  static const NullOpenGLApi* Instance() noexcept {
    static const NullOpenGLApi instance;
    return &instance;
  }

  void clear(GLbitfield /*unused*/) const noexcept override {}

  void clearColor(GLfloat /*r*/, GLfloat /*g*/, GLfloat /*b*/, GLfloat /*a*/) const noexcept override {}

  void disable(GLenum /*cap*/) const noexcept override {}

  void disablei(GLenum /*cap*/, GLuint /*index*/) const noexcept override {}

  void drawArrays(GLenum /*mode*/, GLint /*first*/, GLsizei /*count*/) const noexcept override {}

  void drawArraysInstanced(GLenum /*mode*/, GLint /*first*/, GLsizei /*count*/,
                           GLsizei /*instancecount*/) const noexcept override {}

  void drawElements(GLenum /*mode*/, GLsizei /*count*/, GLenum /*type*/,
                    const void* /*indices*/) const noexcept override {}

  void drawRangeElements(GLenum /*mode*/, GLuint /*start*/, GLuint /*end*/, GLsizei /*count*/, GLenum /*type*/,
                         const void* /*indices*/) const noexcept override {}

  void enable(GLenum /*cap*/) const noexcept override {}

  void enablei(GLenum /*cap*/, GLuint /*index*/) const noexcept override {}

  [[nodiscard]] const GLubyte* errorString(GLenum /*error*/) const noexcept override {
    return reinterpret_cast<const GLubyte*>("");
  }

  void getBooleanv(GLenum /*pname*/, GLboolean* data) const noexcept override { *data = 0; }

  void getDoublev(GLenum /*pname*/, GLdouble* data) const noexcept override { *data = 0; }

  void getFloatv(GLenum /*pname*/, GLfloat* data) const noexcept override { *data = 0; }

  void getInteger64i_v(GLenum /*target*/, GLuint /*index*/, GLint64* data) const noexcept override { *data = 0; }

  void getInteger64v(GLenum /*pname*/, GLint64* data) const noexcept override { *data = 0; }

  void getIntegeri_v(GLenum /*target*/, GLuint /*index*/, GLint* data) const noexcept override { *data = 0; }

  void getIntegerv(GLenum pname, GLint* data) const noexcept override {
    switch (pname) {
      case GL_ACTIVE_TEXTURE:
        *data = GL_TEXTURE0;
        break;
      case GL_VIEWPORT:
        std::fill_n(data, 4, 0);
        break;
      default:
        *data = 0;
        break;
    }
  }

  [[nodiscard]] bool isEnabled(GLenum /*cap*/) const noexcept override { return false; }

  [[nodiscard]] bool isEnabledi(GLenum /*cap*/, GLuint /*index*/) const noexcept override { return false; }

  void lineWidth(GLfloat /*width*/) const noexcept override {}

  void pointSize(GLfloat /*size*/) const noexcept override {}

  void viewport(GLint /*x*/, GLint /*y*/, GLsizei /*width*/, GLsizei /*height*/) const noexcept override {}

 private:
  NullOpenGLApi() noexcept = default;
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_
