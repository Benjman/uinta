#ifndef SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_H_
#define SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_H_

#include <filesystem>
#include <memory>

#include "uinta/gl.h"
#include "uinta/lib/stb_image_api.h"
#include "uinta/status.h"
#include "uinta/text/font_data.h"
#include "uinta/texture.h"

namespace uinta {

// A font and its atlas texture. One font can be drawn at any size.
class Font {
 public:
  // `path` is the atlas's JSON file. Its image must be beside it, with the same name and a .png extension.
  [[nodiscard]] static StatusOr<std::unique_ptr<Font>> Load(
      const OpenGLApi* gl, const std::filesystem::path& path,
      const StbImageApi* imageApi = StbImageApiImpl::Instance()) noexcept;

  Font(const Font&) noexcept = delete;
  Font& operator=(const Font&) noexcept = delete;
  Font(Font&&) noexcept = delete;
  Font& operator=(Font&&) noexcept = delete;

  [[nodiscard]] const FontData& data() const noexcept { return data_; }

  [[nodiscard]] const Texture& atlas() const noexcept { return atlas_; }

 private:
  FontData data_;
  Texture atlas_;

  // `pixels` are RGBA, and match the size in `data`.
  Font(const OpenGLApi* gl, FontData data, const u8* pixels) noexcept;
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_TEXT_FONT_H_
