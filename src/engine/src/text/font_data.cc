#include "uinta/text/font_data.h"

#include <absl/strings/str_format.h>
#include <yaml-cpp/yaml.h>

#include <string>

#include "uinta/text/utf8.h"

namespace uinta {

namespace {

u64 KerningKey(char32_t left, char32_t right) noexcept { return (static_cast<u64>(left) << 32) | right; }

}  // namespace

StatusOr<FontData> FontData::Parse(const std::string& json) noexcept {
  FontData font;
  try {
    const auto root = YAML::Load(json);  // JSON is a subset of YAML.

    const auto atlas = root["atlas"];
    const auto type = atlas["type"].as<std::string>();
    if (type != "msdf" && type != "mtsdf") {
      return InvalidArgumentError(absl::StrFormat("Unsupported font atlas type: %s", type));
    }
    if (atlas["yOrigin"].as<std::string>() != "bottom") {
      return InvalidArgumentError("Font atlas must be generated with `-yorigin bottom`.");
    }
    font.atlasWidth_ = atlas["width"].as<i32>();
    font.atlasHeight_ = atlas["height"].as<i32>();
    font.distanceRange_ = atlas["distanceRange"].as<f32>();
    if (font.atlasWidth_ <= 0 || font.atlasHeight_ <= 0 || font.distanceRange_ <= 0) {
      return InvalidArgumentError("Font atlas size and distance range must be positive.");
    }

    const auto metrics = root["metrics"];
    font.metrics_ = {
        .ascender = metrics["ascender"].as<f32>(),
        .descender = -metrics["descender"].as<f32>(),
        .lineHeight = metrics["lineHeight"].as<f32>(),
    };

    const auto width = static_cast<f32>(font.atlasWidth_);
    const auto height = static_cast<f32>(font.atlasHeight_);
    for (const auto& node : root["glyphs"]) {
      Glyph glyph{.advance = node["advance"].as<f32>(), .quad = std::nullopt};
      const auto plane = node["planeBounds"];
      const auto texels = node["atlasBounds"];
      if (plane && texels) {
        glyph.quad = Glyph::Quad{
            .bounds = {.min = {plane["left"].as<f32>(), -plane["top"].as<f32>()},
                       .max = {plane["right"].as<f32>(), -plane["bottom"].as<f32>()}},
            .uv = {.min = {texels["left"].as<f32>() / width, 1 - (texels["top"].as<f32>() / height)},
                   .max = {texels["right"].as<f32>() / width, 1 - (texels["bottom"].as<f32>() / height)}},
        };
      }
      font.glyphs_.emplace(static_cast<char32_t>(node["unicode"].as<u32>()), glyph);
    }

    for (const auto& node : root["kerning"]) {
      const auto key = KerningKey(node["unicode1"].as<u32>(), node["unicode2"].as<u32>());
      font.kerning_.emplace(key, node["advance"].as<f32>());
    }
  } catch (const YAML::Exception& e) {
    return InvalidArgumentError(absl::StrFormat("Invalid font data: %s", e.what()));
  }
  return font;
}

const Glyph* FontData::glyph(char32_t codepoint) const noexcept {
  for (const auto candidate : {codepoint, ReplacementCharacter, U'?'}) {
    if (const auto it = glyphs_.find(candidate); it != glyphs_.end()) {
      return &it->second;
    }
  }
  return nullptr;
}

f32 FontData::kerning(char32_t left, char32_t right) const noexcept {
  const auto it = kerning_.find(KerningKey(left, right));
  return it != kerning_.end() ? it->second : 0;
}

}  // namespace uinta
