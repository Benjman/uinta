#include "uinta/mesh.h"

#include <absl/random/random.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_geometric.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/trigonometric.hpp>
#include <random>
#include <utility>
#include <vector>

#include "uinta/math/defs.h"
#include "uinta/math/direction.h"

namespace uinta {

Mesh::Mesh(const std::span<const Mesh> collection) noexcept {
  std::ranges::for_each(collection.begin(), collection.end(), [this](auto& mesh) {
    vertices_.insert(vertices_.end(), mesh.vertices().begin(), mesh.vertices().end());
    elements_.insert(elements_.end(), mesh.elements().begin(), mesh.elements().end());
  });
}

Mesh::Mesh(const std::span<const Vertex> vertices) noexcept {
  vertices_.insert(vertices_.begin(), vertices.begin(), vertices.end());
}

Mesh::Mesh(const Mesh& other) noexcept = default;

Mesh& Mesh::operator=(const Mesh& other) noexcept {
  if (this != &other) {
    vertices_ = other.vertices_;
    elements_ = other.elements_;
  }
  return *this;
}

Mesh::Mesh(Mesh&& other) noexcept : vertices_(std::move(other.vertices_)), elements_(std::move(other.elements_)) {}

Mesh& Mesh::operator=(const Mesh&& other) noexcept {
  if (this != &other) {
    vertices_ = other.vertices_;
    elements_ = other.elements_;
  }
  return *this;
}

void Mesh::merge(const Mesh& other) noexcept {
  vertices_.insert(vertices_.end(), other.vertices_.begin(), other.vertices_.end());
  elements_.insert(elements_.end(), other.elements_.begin(), other.elements_.end());
}

void Mesh::merge(const std::span<const Mesh> others) noexcept {
  std::ranges::for_each(others.begin(), others.end(), [&](const auto& other) {
    vertices_.insert(vertices_.end(), other.vertices_.begin(), other.vertices_.end());
    elements_.insert(elements_.end(), other.elements_.begin(), other.elements_.end());
  });
}

void Mesh::recalculateNormals(size_t idxOffset) noexcept {
  std::ranges::for_each(vertices_.begin(), vertices_.end(), [](auto& v) { v.normal = glm::vec3(0); });
  for (size_t i = 0; i < elements_.size(); i += 3) {
    auto idx0 = elements_.at(i) - idxOffset;
    auto idx1 = elements_.at(i + 1) - idxOffset;
    auto idx2 = elements_.at(i + 2) - idxOffset;

    auto edgeAB = vertices_.at(idx1).position - vertices_.at(idx0).position;
    auto edgeAC = vertices_.at(idx2).position - vertices_.at(idx0).position;

    auto weightedNormal = glm::cross(edgeAB, edgeAC);

    vertices_.at(idx0).normal += weightedNormal;
    vertices_.at(idx1).normal += weightedNormal;
    vertices_.at(idx2).normal += weightedNormal;
  }
  std::ranges::for_each(vertices_.begin(), vertices_.end(), [](auto& v) {
    auto len = glm::length(v.normal);
    if (len > 0.0f) {
      v.normal = v.normal / len;
    }
  });
}

void Mesh::scale(glm::vec3 scale, glm::mat4 transform) noexcept { transformPositions(glm::scale(transform, scale)); }

void Mesh::rotate(f32 angle, glm::vec3 axis, glm::mat4 transform) noexcept {
  transformPositions(glm::rotate(transform, angle, axis));
  recalculateNormals();
}

void Mesh::translate(glm::vec3 translation, glm::mat4 transform) noexcept {
  transformPositions(glm::translate(transform, translation));
}

void Mesh::transformPositions(glm::mat4 transform) noexcept {
  for (auto& vertex : vertices_) {
    vertex.position = glm::vec3(transform * glm::vec4(vertex.position, 1.0));
  }
}

Mesh Mesh::Cube(idx_t* idxOffset, const glm::mat4& transform) noexcept {
  u32 idx = (idxOffset != nullptr) ? *idxOffset : 0;
  constexpr auto faceCount = 6;
  constexpr std::array<glm::vec3, faceCount> translations = {
      glm::vec3(1, 0, 1),  // right
      glm::vec3(0, 0, 0),  // left
      glm::vec3(0, 1, 1),  // top
      glm::vec3(0, 0, 0),  // bottom
      glm::vec3(0, 0, 1),  // forward
      glm::vec3(1, 0, 0),  // back
  };
  constexpr std::array<f32, faceCount> angles = {
      90,   // right
      270,  // left
      270,  // top
      90,   // bottom
      0,    // forward
      180,  // back
  };
  constexpr std::array<glm::vec3, faceCount> axes = {
      glm::vec3(0, 1, 0),  // right
      glm::vec3(0, 1, 0),  // left
      glm::vec3(1, 0, 0),  // top
      glm::vec3(1, 0, 0),  // bottom
      glm::vec3(0, 1, 0),  // forward
      glm::vec3(0, 1, 0),  // back
  };
  std::array<Mesh, faceCount> faces;
  for (size_t i = 0; i < faceCount; i++) {
    auto& face = faces.at(i) = Plane(&idx);
    auto translate = translations.at(i) - glm::vec3(0.5);
    const auto& axis = axes.at(i);
    const auto& angle = angles.at(i);
    for (auto& vertex : face.vertices()) {
      auto localTransform = glm::translate(transform, translate);
      localTransform = glm::rotate(localTransform, glm::radians(angle), axis);
      vertex.position = localTransform * glm::vec4(vertex.position, 1);
      vertex.normal = glm::normalize(glm::inverseTranspose(glm::mat3(localTransform)) * vertex.normal);
    }
  }

  if (idxOffset != nullptr) {
    *idxOffset += idx - *idxOffset;
  }
  return Mesh(faces);
}

Mesh Mesh::Plane(idx_t* idxOffset, const glm::mat4& transform) noexcept {
  size_t idx = (idxOffset != nullptr) ? *idxOffset : 0;
  constexpr Vertex::normal_type normal(0, 0, 1);

  std::vector<Vertex> vertices;
  vertices.reserve(4);
  vertices.push_back(Vertex{.position = {0, 0, 0}, .normal = normal});
  vertices.push_back(Vertex{.position = {1, 0, 0}, .normal = normal});
  vertices.push_back(Vertex{.position = {1, 1, 0}, .normal = normal});
  vertices.push_back(Vertex{.position = {0, 1, 0}, .normal = normal});

  std::ranges::for_each(vertices.begin(), vertices.end(), [transform](auto& vertex) {
    vertex.position = transform * glm::vec4(vertex.position, 1);
    vertex.normal = glm::normalize(glm::inverseTranspose(glm::mat3(transform)) * vertex.normal);
  });

  std::vector<idx_t> elements = {1, 3, 0, 1, 2, 3};
  std::ranges::for_each(elements.begin(), elements.end(), [idx](auto& i) { i += idx; });
  if (idxOffset != nullptr) {
    *idxOffset += 4;
  }
  return {vertices, elements};
}

void Mesh::color(const Vertex::color_type color) noexcept {
  std::ranges::for_each(vertices_.begin(), vertices_.end(), [&color](auto& vertex) { vertex.color = color; });
}

void displacePositions(Mesh* mesh, const glm::vec3& range) {
  absl::BitGen bitgen;
  absl::uniform_real_distribution<f32> displacement_x(-range.x, range.x);
  absl::uniform_real_distribution<f32> displacement_y(-range.y, range.y);
  absl::uniform_real_distribution<f32> displacement_z(-range.z, range.z);
  std::vector<std::pair<glm::vec3, glm::vec3>> map;
  for (auto& vertex : mesh->vertices()) {
    auto& position = vertex.position;
    if (std::ranges::find_if(map.begin(), map.end(), [&position](auto& kvp) {
          return glm::length(kvp.first - position) < epsilon_f;
        }) == map.end()) {
      map.emplace_back(position, glm::vec3(displacement_x(bitgen), displacement_y(bitgen), displacement_z(bitgen)));
    }
  }
  std::for_each(mesh->vertices().begin(), mesh->vertices().end(), [&map](auto& vertex) {
    auto rand = std::find_if(map.begin(), map.end(),
                             [&vertex](auto& kvp) { return glm::length(kvp.first - vertex.position) < epsilon_f; });
    vertex.position = glm::translate(glm::mat4(1), rand->second) * glm::vec4(vertex.position, 1);
  });
}

void displaceRotation(Mesh* mesh, f32 deg, const glm::vec3& axis) {
  absl::BitGen bitgen;
  absl::uniform_real_distribution<f32> displacement(-deg, deg);
  std::vector<std::pair<glm::vec3, glm::vec3>> map;
  for (auto& vertex : mesh->vertices()) {
    auto& rotation = vertex.position;
    if (std::ranges::find_if(map.begin(), map.end(), [&rotation](auto& kvp) {
          return glm::length(kvp.first - rotation) < epsilon_f;
        }) == map.end()) {
      map.emplace_back(rotation, glm::vec3(displacement(bitgen), displacement(bitgen), displacement(bitgen)) * axis);
    }
  }
  std::for_each(mesh->vertices().begin(), mesh->vertices().end(), [&map](auto& vertex) {
    auto rand = std::find_if(map.begin(), map.end(),
                             [&vertex](auto& kvp) { return glm::length(kvp.first - vertex.position) < epsilon_f; });
    auto rotation = glm::rotate(glm::mat4(1), glm::radians(rand->second.x), glm::vec3(1, 0, 0));
    rotation = glm::rotate(rotation, glm::radians(rand->second.y), WorldUp);
    rotation = glm::rotate(rotation, glm::radians(rand->second.z), glm::vec3(0, 0, 1));
    vertex.position = rotation * glm::vec4(vertex.position, 1.0);
  });
}

namespace {

// Builds flat-shaded, low-poly trees with their base at the origin. Triangles don't share vertices, which keeps every
// facet crisp and lets each one have its own tint.
class TreeBuilder {
 public:
  Mesh build(idx_t* idxOffset, const glm::mat4& transform) noexcept {
    if (absl::Bernoulli(rng_, 0.45)) {
      conifer();
    } else {
      broadleaf();
    }

    auto model = glm::rotate(transform, uniform(0, 2 * PI), WorldUp);
    model = glm::scale(model, glm::vec3(uniform(0.8f, 1.25f)));

    std::vector<idx_t> elements;
    elements.reserve(vertices_.size());
    for (size_t i = 0; i < vertices_.size(); i += 3) {
      for (size_t j = i; j < i + 3; ++j) {
        vertices_[j].position = glm::vec3(model * glm::vec4(vertices_[j].position, 1));
        elements.push_back((*idxOffset)++);
      }
      const auto& a = vertices_[i].position;
      const auto normal = glm::normalize(glm::cross(vertices_[i + 1].position - a, vertices_[i + 2].position - a));
      for (size_t j = i; j < i + 3; ++j) {
        vertices_[j].normal = normal;
      }
    }
    return {vertices_, elements};
  }

 private:
  // Foliage fades from `shade`, low and deep in the canopy, to `lit` at the top.
  struct Palette {
    glm::vec3 shade;
    glm::vec3 lit;
  };

  absl::BitGen rng_;
  std::vector<Vertex> vertices_;

  f32 uniform(f32 min, f32 max) noexcept { return absl::Uniform<f32>(rng_, min, max); }

  // Counter-clockwise, as seen from outside.
  void triangle(const std::array<glm::vec3, 3>& positions, const std::array<glm::vec3, 3>& colors) noexcept {
    const f32 tint = uniform(0.94f, 1.06f);
    for (size_t i = 0; i < 3; ++i) {
      vertices_.push_back({.position = positions[i], .color = colors[i] * tint});
    }
  }

  static glm::vec3 onCircle(f32 turn, f32 radius, f32 y) noexcept {
    return {std::cos(turn * 2 * PI) * radius, y, std::sin(turn * 2 * PI) * radius};
  }

  void trunk(f32 height, f32 radius, const glm::vec3& color) noexcept {
    constexpr i32 sides = 6;
    const std::array<f32, 3> heights = {0, height * 0.18f, height};
    const std::array<f32, 3> radii = {radius * 1.7f, radius, radius * 0.6f};  // Flares out at the roots
    for (size_t ring = 0; ring + 1 < heights.size(); ++ring) {
      for (i32 i = 0; i < sides; ++i) {
        const f32 from = static_cast<f32>(i) / sides;
        const f32 to = static_cast<f32>(i + 1) / sides;
        const auto a = onCircle(from, radii[ring], heights[ring]);
        const auto b = onCircle(to, radii[ring], heights[ring]);
        const auto c = onCircle(to, radii[ring + 1], heights[ring + 1]);
        const auto d = onCircle(from, radii[ring + 1], heights[ring + 1]);
        triangle({a, d, c}, {color, color, color});
        triangle({a, c, b}, {color, color, color});
      }
    }
  }

  void conifer() noexcept {
    const std::array<Palette, 3> palettes = {
        Palette{{0.05f, 0.21f, 0.19f}, {0.24f, 0.54f, 0.36f}},
        Palette{{0.07f, 0.24f, 0.15f}, {0.35f, 0.60f, 0.30f}},
        Palette{{0.06f, 0.22f, 0.26f}, {0.32f, 0.58f, 0.52f}},
    };
    const auto& palette = palettes[absl::Uniform<size_t>(rng_, 0, palettes.size())];
    trunk(0.8f, 0.12f, {0.33f, 0.22f, 0.17f});

    const i32 tiers = absl::Uniform(absl::IntervalClosed, rng_, 3, 5);
    constexpr i32 points = 7;
    f32 bottom = 0.45f;
    for (i32 tier = 0; tier < tiers; ++tier) {
      const f32 t = static_cast<f32>(tier) / static_cast<f32>(tiers);
      const f32 radius = glm::mix(0.85f, 0.3f, t);
      const f32 height = glm::mix(0.95f, 0.75f, t);
      const f32 twist = uniform(0, 1);

      // Alternate long, drooping branch tips with short, raised gaps.
      std::array<glm::vec3, points * 2> rim;
      for (size_t i = 0; i < rim.size(); ++i) {
        const bool isTip = i % 2 == 0;
        const f32 reach = radius * (isTip ? uniform(0.95f, 1.12f) : 0.72f);
        const f32 y = bottom + (isTip ? uniform(-0.07f, 0.0f) : 0.08f);
        rim[i] = onCircle(twist + static_cast<f32>(i) / rim.size(), reach, y);
      }

      const glm::vec3 apex(0, bottom + height, 0);
      const glm::vec3 inside(0, bottom + 0.22f, 0);
      const auto tipColor = glm::mix(palette.shade, palette.lit, 0.45f + 0.55f * t);
      const auto apexColor = glm::mix(palette.shade, palette.lit, 0.15f + 0.85f * t);
      for (size_t i = 0; i < rim.size(); ++i) {
        const auto& from = rim[i];
        const auto& to = rim[(i + 1) % rim.size()];
        triangle({from, apex, to}, {tipColor, apexColor, tipColor});
        triangle({from, to, inside}, {palette.shade, palette.shade, palette.shade});
      }
      bottom += height * 0.52f;
    }
  }

  void broadleaf() noexcept {
    const std::array<Palette, 6> palettes = {
        Palette{{0.10f, 0.30f, 0.14f}, {0.50f, 0.72f, 0.28f}},  // Fresh green
        Palette{{0.10f, 0.30f, 0.14f}, {0.42f, 0.68f, 0.32f}},  // Green
        Palette{{0.16f, 0.32f, 0.12f}, {0.66f, 0.76f, 0.30f}},  // Lime
        Palette{{0.52f, 0.20f, 0.08f}, {0.96f, 0.62f, 0.22f}},  // Autumn orange
        Palette{{0.45f, 0.10f, 0.10f}, {0.88f, 0.36f, 0.22f}},  // Autumn red
        Palette{{0.56f, 0.24f, 0.36f}, {0.98f, 0.72f, 0.78f}},  // Cherry blossom
    };
    // Mostly greens, with the occasional showpiece.
    const auto& palette = palettes[std::discrete_distribution<size_t>({6, 6, 5, 2, 1, 2})(rng_)];

    const f32 trunkHeight = uniform(1.0f, 1.4f);
    trunk(trunkHeight + 0.2f, 0.13f, {0.42f, 0.29f, 0.21f});

    struct Clump {
      glm::vec3 center;
      f32 radius;
    };
    std::vector<Clump> clumps = {{{0, trunkHeight + 0.5f, 0}, uniform(0.62f, 0.75f)}};
    const i32 sideClumps = absl::Uniform(absl::IntervalClosed, rng_, 3, 4);
    const f32 twist = uniform(0, 1);
    for (i32 i = 0; i < sideClumps; ++i) {
      const f32 turn = twist + (static_cast<f32>(i) + uniform(-0.15f, 0.15f)) / static_cast<f32>(sideClumps);
      clumps.push_back(
          {onCircle(turn, uniform(0.42f, 0.55f), trunkHeight + uniform(0.1f, 0.4f)), uniform(0.4f, 0.52f)});
    }

    f32 low = clumps.front().center.y;
    f32 high = low;
    for (const auto& clump : clumps) {
      low = std::min(low, clump.center.y - clump.radius);
      high = std::max(high, clump.center.y + clump.radius);
    }
    for (const auto& clump : clumps) {
      foliage(clump.center, clump.radius, palette, low, high);
    }
  }

  // A lumpy sphere: an icosahedron, subdivided once.
  void foliage(const glm::vec3& center, f32 radius, const Palette& palette, f32 low, f32 high) noexcept {
    constexpr f32 g = 1.618034f;  // Golden ratio
    const std::array<glm::vec3, 12> corners = {
        glm::vec3{-1, g, 0}, {1, g, 0},  {-1, -g, 0}, {1, -g, 0}, {0, -1, g},  {0, 1, g},
        {0, -1, -g},         {0, 1, -g}, {g, 0, -1},  {g, 0, 1},  {-g, 0, -1}, {-g, 0, 1},
    };
    constexpr std::array<std::array<u8, 3>, 20> faces = {{
        {0, 11, 5},  {0, 5, 1},  {0, 1, 7},  {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4},
        {11, 10, 2}, {10, 7, 6}, {7, 1, 8},  {3, 9, 4},  {3, 4, 2},   {3, 2, 6}, {3, 6, 8},
        {3, 8, 9},   {4, 9, 5},  {2, 4, 11}, {6, 2, 10}, {8, 6, 7},   {9, 8, 1},
    }};

    // Displacement depends only on direction, so that neighboring triangles stay joined.
    const glm::vec3 phase(uniform(0, 2 * PI), uniform(0, 2 * PI), uniform(0, 2 * PI));
    auto emit = [&](const std::array<glm::vec3, 3>& directions) {
      std::array<glm::vec3, 3> positions;
      std::array<glm::vec3, 3> colors;
      for (size_t i = 0; i < 3; ++i) {
        const auto d = glm::normalize(directions[i]);
        const auto wave = glm::sin(d * 3.7f + phase);
        const f32 lump = 1 + 0.09f * (wave.x + wave.y + wave.z);
        positions[i] = center + d * radius * lump * glm::vec3(1, 0.88f, 1);
        const f32 t = glm::clamp((positions[i].y - low) / (high - low), 0.0f, 1.0f);
        colors[i] = glm::mix(palette.shade, palette.lit, t);
      }
      triangle(positions, colors);
    };

    for (const auto& face : faces) {
      const auto a = glm::normalize(corners[face[0]]);
      const auto b = glm::normalize(corners[face[1]]);
      const auto c = glm::normalize(corners[face[2]]);
      emit({a, a + b, a + c});
      emit({b, b + c, a + b});
      emit({c, a + c, b + c});
      emit({a + b, b + c, a + c});
    }
  }
};

}  // namespace

Mesh Mesh::Environment::Tree(idx_t* idxOffset, glm::mat4 transform) noexcept {
  assert(idxOffset && "`*idxOffset` cannot be null.");
  return TreeBuilder().build(idxOffset, transform);
}

}  // namespace uinta
