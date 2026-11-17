#ifndef SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_FORMATS_H_
#define SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_FORMATS_H_

#include "uinta/gl.h"
#include "uinta/texture.h"

namespace uinta {

/*! Texture format factories for the deferred G-buffer. Intentionally
 *  independent of the post-process `RenderTargetFormats`.
 *
 *  | Slot | Format              | Contents                                             |
 *  |------|---------------------|------------------------------------------------------|
 *  | RT0  | GL_SRGB8_ALPHA8     | albedo.rgb (sRGB-encoded), a = ambient occlusion     |
 *  | RT1  | GL_RGBA16F          | world normal.xyz, w = emissive intensity             |
 *  | RT2  | GL_RGBA8            | roughness, metallic, reserved, shadingModel / 255    |
 *  | DS   | GL_DEPTH24_STENCIL8 | depth (position is rebuilt from it), stencil unused  |
 *  | HDR  | GL_RGBA16F          | linear lighting accumulation                         |
 */
struct GBufferFormats final {
  [[nodiscard]] static constexpr TextureFormat AlbedoAo() noexcept {
    return {
        .internalFormat = GL_SRGB8_ALPHA8,
        .pixelFormat = GL_RGBA,
        .pixelType = GL_UNSIGNED_BYTE,
        .levels = 1,
        .immutable = true,
    };
  }

  [[nodiscard]] static constexpr TextureFormat Normal() noexcept {
    return {
        .internalFormat = GL_RGBA16F,
        .pixelFormat = GL_RGBA,
        .pixelType = GL_HALF_FLOAT,
        .levels = 1,
        .immutable = true,
    };
  }

  [[nodiscard]] static constexpr TextureFormat Material() noexcept {
    return {
        .internalFormat = GL_RGBA8,
        .pixelFormat = GL_RGBA,
        .pixelType = GL_UNSIGNED_BYTE,
        .levels = 1,
        .immutable = true,
    };
  }

  [[nodiscard]] static constexpr TextureFormat DepthStencil() noexcept {
    return {
        .internalFormat = GL_DEPTH24_STENCIL8,
        .pixelFormat = GL_DEPTH_STENCIL,
        .pixelType = GL_UNSIGNED_INT_24_8,
        .levels = 1,
        .immutable = true,
    };
  }

  [[nodiscard]] static constexpr TextureFormat Hdr() noexcept {
    return {
        .internalFormat = GL_RGBA16F,
        .pixelFormat = GL_RGBA,
        .pixelType = GL_HALF_FLOAT,
        .levels = 1,
        .immutable = true,
    };
  }
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_DEFERRED_GBUFFER_FORMATS_H_
