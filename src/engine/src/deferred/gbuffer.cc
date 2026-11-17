#include "uinta/deferred/gbuffer.h"

#include <absl/log/log.h>

#include <array>
#include <memory>
#include <string_view>

#include "uinta/deferred/gbuffer_formats.h"

namespace uinta {

namespace {

void label(const OpenGLApi* gl, GLenum identifier, GLuint name, std::string_view text) noexcept {
  gl->objectLabel(identifier, name, static_cast<GLsizei>(text.size()), text.data());
}

bool checkComplete(const Fbo* fbo, std::string_view name) noexcept {
  const GLenum status = fbo->checkStatus();
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    LOG(ERROR) << "GBuffer '" << name << "' FBO incomplete (status=" << std::hex << status << std::dec << ")";
    return false;
  }
  return true;
}

}  // namespace

GBuffer::GBuffer(u32 width, u32 height, const OpenGLApi* gl) noexcept : gl_(gl), width_(width), height_(height) {
  if (width_ != 0 && height_ != 0) {
    allocate();
  }
}

void GBuffer::resize(u32 width, u32 height) noexcept {
  if (width == width_ && height == height_) {
    return;
  }
  release();
  width_ = width;
  height_ = height;
  if (width_ != 0 && height_ != 0) {
    allocate();
  }
}

void GBuffer::release() noexcept {
  // FBOs first, then the textures they reference.
  forwardFbo_.reset();
  lightingFbo_.reset();
  geometryFbo_.reset();
  hdr_.reset();
  depthStencil_.reset();
  for (auto& color : colors_) {
    color.reset();
  }
  complete_ = false;
}

void GBuffer::allocate() noexcept {
  const auto w = static_cast<i32>(width_);
  const auto h = static_cast<i32>(height_);

  constexpr std::array<std::string_view, GBufferColorAttachmentCount> colorLabels = {
      "deferred::albedoAo",
      "deferred::normal",
      "deferred::material",
  };
  const std::array<TextureFormat, GBufferColorAttachmentCount> colorFormats = {
      GBufferFormats::AlbedoAo(),
      GBufferFormats::Normal(),
      GBufferFormats::Material(),
  };
  for (size_t i = 0; i < GBufferColorAttachmentCount; ++i) {
    colors_.at(i) = std::make_unique<Texture>(GL_TEXTURE_2D, w, h, colorFormats.at(i), GL_NEAREST, GL_NEAREST,
                                              GL_CLAMP_TO_EDGE, gl_);
    label(gl_, GL_TEXTURE, colors_.at(i)->id(), colorLabels.at(i));
  }

  depthStencil_ = std::make_unique<Texture>(GL_TEXTURE_2D, w, h, GBufferFormats::DepthStencil(), GL_NEAREST, GL_NEAREST,
                                            GL_CLAMP_TO_EDGE, gl_);
  label(gl_, GL_TEXTURE, depthStencil_->id(), "deferred::depthStencil");

  hdr_ = std::make_unique<Texture>(GL_TEXTURE_2D, w, h, GBufferFormats::Hdr(), GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_EDGE,
                                   gl_);
  label(gl_, GL_TEXTURE, hdr_->id(), "deferred::hdr");

  bool complete = true;

  geometryFbo_ = std::make_unique<Fbo>(gl_);
  {
    FboGuard guard(geometryFbo_.get());
    for (size_t i = 0; i < GBufferColorAttachmentCount; ++i) {
      geometryFbo_->attachColorTexture(colors_.at(i).get(), static_cast<GLuint>(i));
    }
    geometryFbo_->attachDepthStencilTexture(depthStencil_.get());
    geometryFbo_->setDrawBuffers();
    complete = checkComplete(geometryFbo_.get(), "geometry") && complete;
    label(gl_, GL_FRAMEBUFFER, geometryFbo_->id(), "deferred::geometryFbo");
  }

  lightingFbo_ = std::make_unique<Fbo>(gl_);
  {
    FboGuard guard(lightingFbo_.get());
    lightingFbo_->attachColorTexture(hdr_.get(), 0);
    lightingFbo_->setDrawBuffers();
    complete = checkComplete(lightingFbo_.get(), "lighting") && complete;
    label(gl_, GL_FRAMEBUFFER, lightingFbo_->id(), "deferred::lightingFbo");
  }

  forwardFbo_ = std::make_unique<Fbo>(gl_);
  {
    FboGuard guard(forwardFbo_.get());
    forwardFbo_->attachColorTexture(hdr_.get(), 0);
    forwardFbo_->attachDepthStencilTexture(depthStencil_.get());
    forwardFbo_->setDrawBuffers();
    complete = checkComplete(forwardFbo_.get(), "forward") && complete;
    label(gl_, GL_FRAMEBUFFER, forwardFbo_->id(), "deferred::forwardFbo");
  }

  complete_ = complete;
}

void GBuffer::clearGeometry() const noexcept {
  constexpr std::array<GLfloat, 4> albedoClear = {0, 0, 0, 1};
  constexpr std::array<GLfloat, 4> zero = {0, 0, 0, 0};
  gl_->clearBufferfv(GL_COLOR, static_cast<GLint>(GBufferAttachment::AlbedoAo), albedoClear.data());
  gl_->clearBufferfv(GL_COLOR, static_cast<GLint>(GBufferAttachment::Normal), zero.data());
  gl_->clearBufferfv(GL_COLOR, static_cast<GLint>(GBufferAttachment::Material), zero.data());
  gl_->clearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

void GBuffer::clearLighting(const glm::vec4& background) const noexcept {
  const std::array<GLfloat, 4> color = {background.r, background.g, background.b, background.a};
  gl_->clearBufferfv(GL_COLOR, 0, color.data());
}

}  // namespace uinta
