#ifndef SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_
#define SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_

#include <algorithm>
#include <atomic>

#include "uinta/gl.h"

namespace uinta {

// OpenGL API that draws nothing and needs no context, for headless programs. Queries return values that let scenes
// create, use, and destroy GL objects. No state is tracked: `isEnabled(cap)` is false even after `enable(cap)`.
struct NullOpenGLApi final : OpenGLApi {
  static const NullOpenGLApi* Instance() noexcept {
    static const NullOpenGLApi instance;
    return &instance;
  }

  void activeTexture(GLenum /*unused*/) const noexcept override {}

  void attachShader(GLuint /*program*/, GLuint /*shader*/) const noexcept override {}

  void bindBuffer(GLenum /*target*/, GLuint /*buffer*/) const noexcept override {}

  void bindTexture(GLenum /*target*/, GLuint /*texture*/) const noexcept override {}

  void bindVertexArray(GLuint /*array*/) const noexcept override {}

  void blendColor(GLfloat /*red*/, GLfloat /*green*/, GLfloat /*blue*/, GLfloat /*alpha*/) const noexcept override {}

  void blendEquation(GLenum /*mode*/) const noexcept override {}

  void blendEquationi(GLuint /*buf*/, GLenum /*mode*/) const noexcept override {}

  void blendFunc(GLenum /*sfactor*/, GLenum /*dfactor*/) const noexcept override {}

  void blendFuncSeparate(GLenum /*srcRGB*/, GLenum /*dstRGB*/, GLenum /*srcAlpha*/,
                         GLenum /*dstAlpha*/) const noexcept override {}

  void blendFuncSeparatei(GLuint /*buf*/, GLenum /*srcRGB*/, GLenum /*dstRGB*/, GLenum /*srcAlpha*/,
                          GLenum /*dstAlpha*/) const noexcept override {}

  void blendFunci(GLuint /*buf*/, GLenum /*sfactor*/, GLenum /*dfactor*/) const noexcept override {}

  void bufferData(GLenum /*target*/, GLsizeiptr /*size*/, const void* /*data*/,
                  GLenum /*usage*/) const noexcept override {}

  void bufferSubData(GLenum /*target*/, GLintptr /*offset*/, GLsizeiptr /*size*/,
                     const void* /*data*/) const noexcept override {}

  void clear(GLbitfield /*unused*/) const noexcept override {}

  void clearBufferfv(GLenum /*buffer*/, GLint /*drawbuffer*/, const GLfloat* /*value*/) const noexcept override {}

  void clearBufferfi(GLenum /*buffer*/, GLint /*drawbuffer*/, GLfloat /*depth*/,
                     GLint /*stencil*/) const noexcept override {}

  void clearColor(GLfloat /*r*/, GLfloat /*g*/, GLfloat /*b*/, GLfloat /*a*/) const noexcept override {}

  void compileShader(GLuint /*shader*/) const noexcept override {}

  void copyBufferSubData(GLenum /*readTarget*/, GLenum /*writeTarget*/, GLintptr /*readOffset*/,
                         GLintptr /*writeOffset*/, GLsizeiptr /*size*/) const noexcept override {}

  void copyNamedBufferSubData(GLuint /*readBuffer*/, GLuint /*writeBuffer*/, GLintptr /*readOffset*/,
                              GLintptr /*writeOffset*/, GLsizeiptr /*size*/) const noexcept override {}

  [[nodiscard]] GLuint createProgram() const noexcept override { return nextId(); }

  [[nodiscard]] GLuint createShader(GLuint /*shaderType*/) const noexcept override { return nextId(); }

  void cullFace(GLenum /*mode*/) const noexcept override {}

  void deleteBuffers(GLsizei /*n*/, GLuint* /*buffers*/) const noexcept override {}

  void deleteProgram(GLuint /*program*/) const noexcept override {}

  void deleteShader(GLuint /*unused*/) const noexcept override {}

  void deleteTextures(GLsizei /*n*/, const GLuint* /*textures*/) const noexcept override {}

  void deleteVertexArrays(GLsizei /*unused*/, GLuint* /*unused*/) const noexcept override {}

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

  void enableVertexAttribArray(GLuint /*index*/) const noexcept override {}

  void enableVertexArrayAttrib(GLuint /*vaobj*/, GLuint /*index*/) const noexcept override {}

  void enablei(GLenum /*cap*/, GLuint /*index*/) const noexcept override {}

  [[nodiscard]] const GLubyte* errorString(GLenum /*error*/) const noexcept override {
    return reinterpret_cast<const GLubyte*>("");
  }

  void genBuffers(GLsizei n, GLuint* ids) const noexcept override { genIds(n, ids); }

  void genTextures(GLsizei n, GLuint* ids) const noexcept override { genIds(n, ids); }

  void genVertexArrays(GLsizei n, GLuint* ids) const noexcept override { genIds(n, ids); }

  void generateMipmap(GLenum /*target*/) const noexcept override {}

  void getBooleanv(GLenum /*pname*/, GLboolean* data) const noexcept override { *data = 0; }

  void getProgramInfoLog(GLuint /*program*/, GLsizei maxLength, GLsizei* length,
                         GLchar* infoLog) const noexcept override {
    emptyLog(maxLength, length, infoLog);
  }

  void getProgramiv(GLuint /*program*/, GLenum pname, GLint* params) const noexcept override {
    *params = pname == GL_LINK_STATUS ? GL_TRUE : 0;
  }

  void getShaderInfoLog(GLuint /*shader*/, GLsizei maxLength, GLsizei* length,
                        GLchar* infoLog) const noexcept override {
    emptyLog(maxLength, length, infoLog);
  }

  void getShaderiv(GLuint /*shader*/, GLenum pname, GLint* params) const noexcept override {
    *params = pname == GL_COMPILE_STATUS ? GL_TRUE : 0;
  }

  GLint getUniformLocation(GLuint /*unused*/, const GLchar* /*unused*/) const noexcept override { return 0; }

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

  void linkProgram(GLuint /*program*/) const noexcept override {}

  void namedBufferSubData(GLuint /*buffer*/, GLintptr /*offset*/, GLsizeiptr /*size*/,
                          const void* /*data*/) const noexcept override {}

  void objectLabel(GLenum /*identifier*/, GLuint /*name*/, GLsizei /*length*/,
                   const GLchar* /*label*/) const noexcept override {}

  void pointSize(GLfloat /*size*/) const noexcept override {}

  void polygonMode(GLenum /*face*/, GLenum /*mode*/) const noexcept override {}

  void shaderSource(GLuint /*shader*/, GLsizei /*count*/, const GLchar** /*source*/,
                    const GLint* /*length*/) const noexcept override {}

  void texImage2D(GLenum /*target*/, GLint /*level*/, GLint /*internalformat*/, GLsizei /*width*/, GLsizei /*height*/,
                  GLint /*border*/, GLenum /*format*/, GLenum /*type*/, const void* /*data*/) const noexcept override {}

  void texParameterIiv(GLenum /*target*/, GLenum /*pname*/, const GLint* /*params*/) const noexcept override {}

  void texParameterIuiv(GLenum /*target*/, GLenum /*pname*/, const GLuint* /*params*/) const noexcept override {}

  void texParameterf(GLenum /*target*/, GLenum /*pname*/, GLfloat /*param*/) const noexcept override {}

  void texParameterfv(GLenum /*target*/, GLenum /*pname*/, const GLfloat* /*params*/) const noexcept override {}

  void texParameteri(GLenum /*target*/, GLenum /*pname*/, GLint /*param*/) const noexcept override {}

  void texParameteriv(GLenum /*target*/, GLenum /*pname*/, const GLint* /*params*/) const noexcept override {}

  void textureParameterIiv(GLuint /*texture*/, GLenum /*pname*/, const GLint* /*params*/) const noexcept override {}

  void textureParameterIuiv(GLuint /*texture*/, GLenum /*pname*/, const GLuint* /*params*/) const noexcept override {}

  void textureParameterf(GLuint /*texture*/, GLenum /*pname*/, GLfloat /*param*/) const noexcept override {}

  void textureParameterfv(GLuint /*texture*/, GLenum /*pname*/, const GLfloat* /*params*/) const noexcept override {}

  void textureParameteri(GLuint /*texture*/, GLenum /*pname*/, GLint /*param*/) const noexcept override {}

  void textureParameteriv(GLuint /*texture*/, GLenum /*pname*/, const GLint* /*params*/) const noexcept override {}

  void texStorage2D(GLenum /*target*/, GLsizei /*levels*/, GLenum /*internalformat*/, GLsizei /*width*/,
                    GLsizei /*height*/) const noexcept override {}

  void uniform1f(GLint /*location*/, GLfloat /*v0*/) const noexcept override {}

  void uniform2f(GLint /*location*/, GLfloat /*v0*/, GLfloat /*v1*/) const noexcept override {}

  void uniform3f(GLint /*location*/, GLfloat /*v0*/, GLfloat /*v1*/, GLfloat /*v2*/) const noexcept override {}

  void uniform4f(GLint /*location*/, GLfloat /*v0*/, GLfloat /*v1*/, GLfloat /*v2*/,
                 GLfloat /*v3*/) const noexcept override {}

  void uniform1i(GLint /*location*/, GLint /*v0*/) const noexcept override {}

  void uniform2i(GLint /*location*/, GLint /*v0*/, GLint /*v1*/) const noexcept override {}

  void uniform3i(GLint /*location*/, GLint /*v0*/, GLint /*v1*/, GLint /*v2*/) const noexcept override {}

  void uniform4i(GLint /*location*/, GLint /*v0*/, GLint /*v1*/, GLint /*v2*/, GLint /*v3*/) const noexcept override {}

  void uniform1ui(GLint /*location*/, GLuint /*v0*/) const noexcept override {}

  void uniform2ui(GLint /*location*/, GLuint /*v0*/, GLuint /*v1*/) const noexcept override {}

  void uniform3ui(GLint /*location*/, GLuint /*v0*/, GLuint /*v1*/, GLuint /*v2*/) const noexcept override {}

  void uniform4ui(GLint /*location*/, GLuint /*v0*/, GLuint /*v1*/, GLuint /*v2*/,
                  GLuint /*v3*/) const noexcept override {}

  void uniform1fv(GLint /*location*/, GLsizei /*count*/, const GLfloat* /*value*/) const noexcept override {}

  void uniform2fv(GLint /*location*/, GLsizei /*count*/, const GLfloat* /*value*/) const noexcept override {}

  void uniform3fv(GLint /*location*/, GLsizei /*count*/, const GLfloat* /*value*/) const noexcept override {}

  void uniform4fv(GLint /*location*/, GLsizei /*count*/, const GLfloat* /*value*/) const noexcept override {}

  void uniform1iv(GLint /*location*/, GLsizei /*count*/, const GLint* /*value*/) const noexcept override {}

  void uniform2iv(GLint /*location*/, GLsizei /*count*/, const GLint* /*value*/) const noexcept override {}

  void uniform3iv(GLint /*location*/, GLsizei /*count*/, const GLint* /*value*/) const noexcept override {}

  void uniform4iv(GLint /*location*/, GLsizei /*count*/, const GLint* /*value*/) const noexcept override {}

  void uniform1uiv(GLint /*location*/, GLsizei /*count*/, const GLuint* /*value*/) const noexcept override {}

  void uniform2uiv(GLint /*location*/, GLsizei /*count*/, const GLuint* /*value*/) const noexcept override {}

  void uniform3uiv(GLint /*location*/, GLsizei /*count*/, const GLuint* /*value*/) const noexcept override {}

  void uniform4uiv(GLint /*location*/, GLsizei /*count*/, const GLuint* /*value*/) const noexcept override {}

  void uniformMatrix2fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                        const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix3fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                        const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix4fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                        const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix2x3fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix3x2fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix2x4fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix4x2fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix3x4fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void uniformMatrix4x3fv(GLint /*location*/, GLsizei /*count*/, GLboolean /*transpose*/,
                          const GLfloat* /*value*/) const noexcept override {}

  void useProgram(GLuint /*program*/) const noexcept override {}

  void vertexAttribPointer(GLuint /*index*/, GLint /*size*/, GLenum /*type*/, GLboolean /*normalized*/,
                           GLsizei /*stride*/, const void* /*pointer*/) const noexcept override {}

  void vertexAttribIPointer(GLuint /*index*/, GLint /*size*/, GLenum /*type*/, GLsizei /*stride*/,
                            const void* /*pointer*/) const noexcept override {}

  void vertexAttribLPointer(GLuint /*index*/, GLint /*size*/, GLenum /*type*/, GLsizei /*stride*/,
                            const void* /*pointer*/) const noexcept override {}

  void viewport(GLint /*x*/, GLint /*y*/, GLsizei /*width*/, GLsizei /*height*/) const noexcept override {}

  void genFramebuffers(GLsizei n, GLuint* ids) const noexcept override { genIds(n, ids); }

  void deleteFramebuffers(GLsizei /*n*/, GLuint* /*ids*/) const noexcept override {}

  void bindFramebuffer(GLenum /*target*/, GLuint /*framebuffer*/) const noexcept override {}

  void framebufferTexture2D(GLenum /*target*/, GLenum /*attachment*/, GLenum /*textarget*/, GLuint /*texture*/,
                            GLint /*level*/) const noexcept override {}

  void framebufferRenderbuffer(GLenum /*target*/, GLenum /*attachment*/, GLenum /*renderbuffertarget*/,
                               GLuint /*renderbuffer*/) const noexcept override {}

  [[nodiscard]] GLenum checkFramebufferStatus(GLenum /*target*/) const noexcept override {
    return GL_FRAMEBUFFER_COMPLETE;
  }

  void drawBuffers(GLsizei /*n*/, const GLenum* /*bufs*/) const noexcept override {}

  void depthMask(GLboolean /*flag*/) const noexcept override {}

 private:
  mutable std::atomic<GLuint> lastId_ = 0;

  NullOpenGLApi() noexcept = default;

  [[nodiscard]] GLuint nextId() const noexcept { return ++lastId_; }

  void genIds(GLsizei n, GLuint* ids) const noexcept {
    std::generate_n(ids, n, [this] { return nextId(); });
  }

  static void emptyLog(GLsizei maxLength, GLsizei* length, GLchar* infoLog) noexcept {
    if (length != nullptr) {
      *length = 0;
    }
    if (infoLog != nullptr && maxLength > 0) {
      *infoLog = '\0';
    }
  }
};

}  // namespace uinta

#endif  // SRC_PLATFORM_INCLUDE_UINTA_NULL_GL_H_
