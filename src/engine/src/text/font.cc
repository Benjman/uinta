#include "uinta/text/font.h"

#include <absl/log/log.h>
#include <absl/strings/str_format.h>

#include <string>
#include <utility>

#include "uinta/file.h"

namespace uinta {

namespace {

// Distances aren't colors, so this must not be an sRGB format. RGBA rows are always aligned for upload, unlike RGB.
constexpr TextureFormat AtlasFormat = {
    .internalFormat = GL_RGBA8,
    .pixelFormat = GL_RGBA,
    .pixelType = GL_UNSIGNED_BYTE,
    .levels = 1,
    .immutable = false,
};
constexpr i32 AtlasChannels = 4;

}  // namespace

StatusOr<std::unique_ptr<Font>> Font::Load(const OpenGLApi* gl, const std::filesystem::path& path,
                                           const StbImageApi* imageApi) noexcept {
  const auto dataPath = FindFile(path);
  if (!dataPath.has_value()) {
    return NotFoundError(absl::StrFormat("Font file not found: %s", path.string()));
  }
  std::string json;
  if (auto status = ReadFile(*dataPath, json); !status.ok()) {
    return status;
  }
  auto data = FontData::Parse(json);
  if (!data.ok()) {
    return data.status();
  }

  const auto imagePath = std::filesystem::path(*dataPath).replace_extension(".png");
  i32 width = 0;
  i32 height = 0;
  i32 channels = 0;
  imageApi->setFlipVerticallyOnLoad(false);
  auto* pixels = imageApi->load(imagePath.c_str(), &width, &height, &channels, AtlasChannels);
  if (pixels == nullptr) {
    return NotFoundError(absl::StrFormat("Unable to load font image: %s", imagePath.string()));
  }
  if (width != data->atlasWidth() || height != data->atlasHeight()) {
    imageApi->imageFree(pixels);
    return InvalidArgumentError(absl::StrFormat("Font image is %ix%i, but its data expects %ix%i: %s", width, height,
                                                data->atlasWidth(), data->atlasHeight(), imagePath.string()));
  }

  std::unique_ptr<Font> font(new Font(gl, *std::move(data), pixels));
  imageApi->imageFree(pixels);
  LOG(INFO) << "Loaded font: " << dataPath->string();
  return font;
}

// There are no mipmaps, because averaging distances breaks the shapes that they describe.
Font::Font(const OpenGLApi* gl, FontData data, const u8* pixels) noexcept
    : data_(std::move(data)),
      atlas_(gl, GL_TEXTURE_2D, data_.atlasWidth(), data_.atlasHeight(), AtlasFormat, GL_LINEAR, GL_LINEAR,
             GL_CLAMP_TO_EDGE) {
  TextureGuard guard(&atlas_);
  gl->texImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(AtlasFormat.internalFormat), atlas_.width(), atlas_.height(), 0,
                 AtlasFormat.pixelFormat, AtlasFormat.pixelType, pixels);
}

}  // namespace uinta
