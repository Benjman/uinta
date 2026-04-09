#include "uinta/scene/scene.h"

#include <absl/log/log.h>

#include <cassert>

namespace uinta {

Scene::Scene(Engine* engine) noexcept : engine_(engine) {}

Scene::Scene(Scene* parent) noexcept : parent_(parent), engine_(parent->engine()) {
  assert(parent && "`Scene*` cannot be null.");
}

EmptyScene::EmptyScene(Engine* engine) noexcept : Scene(engine) { LOG(INFO) << "Empty scene constructed"; }

EmptyScene::~EmptyScene() noexcept { LOG(INFO) << "Empty scene teardown"; }

}  // namespace uinta
