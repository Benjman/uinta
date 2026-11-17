#ifndef SRC_ENGINE_TEST_SRC_DEFERRED_DEFERRED_TEST_UTILS_H_
#define SRC_ENGINE_TEST_SRC_DEFERRED_DEFERRED_TEST_UTILS_H_

#include <absl/strings/str_format.h>

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

#include "uinta/mock/mock_gl.h"

namespace uinta {

/*! Minimal GL state machine on top of `MockOpenGLApi`. Hands out unique
 *  object ids, tracks framebuffer bindings, viewport, capabilities, depth
 *  mask, cull mode, blend factors and the active texture unit so getters
 *  return what setters set, and optionally logs state-changing calls as
 *  strings for ordering assertions. */
struct GlStateTracker {
  GLuint nextTexture = 100;
  GLuint nextFramebuffer = 10;
  GLuint drawFbo = 0;
  GLuint readFbo = 0;
  std::array<GLint, 4> viewport = {0, 0, 0, 0};
  std::map<GLenum, bool> capabilities;
  GLboolean depthMask = GL_TRUE;
  GLenum cullMode = GL_BACK;
  GLenum activeTexture = GL_TEXTURE0;
  GLenum blendSrc = GL_ONE;
  GLenum blendDst = GL_ZERO;
  std::vector<std::string> log;
  bool logging = false;

  void install(MockOpenGLApi* gl) noexcept {
    gl->onGenTextures = [this](GLsizei n, GLuint* ids) {
      for (GLsizei i = 0; i < n; ++i) {
        ids[i] = nextTexture++;
      }
    };
    gl->onGenFramebuffers = [this](GLsizei n, GLuint* ids) {
      for (GLsizei i = 0; i < n; ++i) {
        ids[i] = nextFramebuffer++;
      }
    };
    gl->onBindFramebuffer = [this](GLenum target, GLuint id) {
      if (target == GL_FRAMEBUFFER || target == GL_DRAW_FRAMEBUFFER) {
        drawFbo = id;
      }
      if (target == GL_FRAMEBUFFER || target == GL_READ_FRAMEBUFFER) {
        readFbo = id;
      }
      record(absl::StrFormat("bindFramebuffer(%s,%u)", targetName(target), id));
    };
    gl->onViewport = [this](GLuint x, GLuint y, GLuint w, GLuint h) {
      viewport = {static_cast<GLint>(x), static_cast<GLint>(y), static_cast<GLint>(w), static_cast<GLint>(h)};
      record(absl::StrFormat("viewport(%u,%u,%u,%u)", x, y, w, h));
    };
    gl->onIsEnabled = [this](GLenum cap) -> bool {
      auto it = capabilities.find(cap);
      return it != capabilities.end() && it->second;
    };
    gl->onEnable = [this](GLenum cap) {
      capabilities[cap] = true;
      record(absl::StrFormat("enable(%s)", capName(cap)));
    };
    gl->onDisable = [this](GLenum cap) {
      capabilities[cap] = false;
      record(absl::StrFormat("disable(%s)", capName(cap)));
    };
    gl->onGetBooleanv = [this](GLenum pname, GLboolean* out) {
      if (pname == GL_DEPTH_WRITEMASK) {
        *out = depthMask;
      }
    };
    gl->onDepthMask = [this](GLboolean flag) {
      depthMask = flag;
      record(absl::StrFormat("depthMask(%s)", flag == GL_TRUE ? "true" : "false"));
    };
    gl->onCullFace = [this](GLenum mode) {
      cullMode = mode;
      record(absl::StrFormat("cullFace(%s)", mode == GL_BACK ? "back" : (mode == GL_FRONT ? "front" : "other")));
    };
    gl->onBlendFunc = [this](GLenum s, GLenum d) {
      blendSrc = s;
      blendDst = d;
      record(absl::StrFormat("blendFunc(0x%x,0x%x)", s, d));
    };
    gl->onBlendFuncSeparate = [this](GLenum s, GLenum d, GLenum, GLenum) {
      blendSrc = s;
      blendDst = d;
      record(absl::StrFormat("blendFuncSeparate(0x%x,0x%x)", s, d));
    };
    gl->onActiveTexture = [this](GLenum unit) {
      activeTexture = unit;
      record(absl::StrFormat("activeTexture(%u)", unit - GL_TEXTURE0));
    };
    gl->onBindTexture = [this](GLenum, GLuint id) { record(absl::StrFormat("bindTexture(%u)", id)); };
    gl->onClearBufferfv = [this](GLenum buffer, GLint drawbuffer, const GLfloat*) {
      record(absl::StrFormat("clearBufferfv(%s,%d)", buffer == GL_COLOR ? "color" : "other", drawbuffer));
    };
    gl->onClearBufferfi = [this](GLenum, GLint, GLfloat, GLint) { record("clearBufferfi"); };
    gl->onGetIntegerv = [this](GLenum pname, GLint* out) {
      switch (pname) {
        case GL_DRAW_FRAMEBUFFER_BINDING:
          *out = static_cast<GLint>(drawFbo);
          break;
        case GL_READ_FRAMEBUFFER_BINDING:
          *out = static_cast<GLint>(readFbo);
          break;
        case GL_VIEWPORT:
          std::copy(viewport.begin(), viewport.end(), out);
          break;
        case GL_CULL_FACE_MODE:
          *out = static_cast<GLint>(cullMode);
          break;
        case GL_ACTIVE_TEXTURE:
          *out = static_cast<GLint>(activeTexture);
          break;
        case GL_BLEND_SRC_RGB:
        case GL_BLEND_SRC_ALPHA:
          *out = static_cast<GLint>(blendSrc);
          break;
        case GL_BLEND_DST_RGB:
        case GL_BLEND_DST_ALPHA:
          *out = static_cast<GLint>(blendDst);
          break;
        default:
          *out = 0;
          break;
      }
    };
  }

  [[nodiscard]] bool isEnabled(GLenum cap) const noexcept {
    auto it = capabilities.find(cap);
    return it != capabilities.end() && it->second;
  }

  void record(const std::string& entry) {
    if (logging) {
      log.push_back(entry);
    }
  }

  void startLogging() noexcept {
    log.clear();
    logging = true;
  }

  static const char* targetName(GLenum target) noexcept {
    switch (target) {
      case GL_DRAW_FRAMEBUFFER:
        return "draw";
      case GL_READ_FRAMEBUFFER:
        return "read";
      default:
        return "fb";
    }
  }

  static const char* capName(GLenum cap) noexcept {
    switch (cap) {
      case GL_DEPTH_TEST:
        return "depth";
      case GL_BLEND:
        return "blend";
      case GL_CULL_FACE:
        return "cull";
      case GL_STENCIL_TEST:
        return "stencil";
      case GL_FRAMEBUFFER_SRGB:
        return "srgb";
      default:
        return "other";
    }
  }
};

}  // namespace uinta

#endif  // SRC_ENGINE_TEST_SRC_DEFERRED_DEFERRED_TEST_UTILS_H_
