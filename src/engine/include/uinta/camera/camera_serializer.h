#ifndef SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_SERIALIZER_H_
#define SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_SERIALIZER_H_

#include <absl/log/log.h>
#include <absl/strings/str_format.h>

#include <string>

#include "uinta/app_config.h"
#include "uinta/camera/camera_config.h"
#include "uinta/camera/camera_keybindings.h"
#include "uinta/camera/projection.h"
#include "uinta/input.h"
#include "uinta/input/input_token.h"
#include "uinta/math/smooth_float.h"
#include "uinta/math/smooth_vec.h"

namespace uinta {

inline CameraConfig deserialize(const AppConfig* appConfig) noexcept {
  auto getSmoothFloat = [&](const std::string& key, f32 fallbackValue, f32 fallbackAgility) -> SmoothFloat {
    return SmoothFloat(appConfig->getFloat(key + ".agility").value_or(fallbackAgility),
                       appConfig->getFloat(key + ".value").value_or(fallbackValue));
  };

  auto getSmoothVec3 = [&](const std::string& key, f32 fallbackX, f32 fallbackY, f32 fallbackZ,
                           f32 fallbackAgility) -> SmoothVec3 {
    f32 x = appConfig->getFloat(key + ".x").value_or(fallbackX);
    f32 y = appConfig->getFloat(key + ".y").value_or(fallbackY);
    f32 z = appConfig->getFloat(key + ".z").value_or(fallbackZ);
    f32 agility = appConfig->getFloat(key + ".agility").value_or(fallbackAgility);
    return SmoothVec3(agility, x, y, z);
  };

  CameraConfig config;

  constexpr auto DefaultFlags = CameraConfig::Flags::DefaultFlags;
  config.dstMax = appConfig->getFloat("camera.distanceMax").value_or(30);
  config.dstMin = appConfig->getFloat("camera.distanceMin").value_or(3);
  config.angle = getSmoothFloat("camera.angle", 315.0, 8.0);
  config.dist = getSmoothFloat("camera.distance", 13.0, 8.0);
  config.flags = appConfig->getInt("camera.flags").value_or(DefaultFlags);
  config.pitch = getSmoothFloat("camera.pitch", 22.0, 8.0);
  config.target = getSmoothVec3("camera.target", 0, 0, 0, 8.0);
  config.pitchMax = appConfig->getFloat("camera.pitchMax").value_or(89);
  config.pitchMin = appConfig->getFloat("camera.pitchMin").value_or(2);
  config.vertOff = appConfig->getFloat("camera.verticalOffset").value_or(0);

  // The projection keeps the keys from when it belonged to the viewport, so that existing files still apply.
  auto& projection = config.projection;
  projection.type = toProjectionType(appConfig->getString("viewport.projection").value_or("Perspective"));
  projection.fov = appConfig->getFloat("viewport.fov").value_or(45);
  projection.near = appConfig->getFloat("viewport.near").value_or(0.1);
  projection.far = appConfig->getFloat("viewport.far").value_or(100);
  projection.orthoSize = appConfig->getFloat("viewport.orthoSize").value_or(5);

  return config;
}

inline CameraKeybindings deserializeKeybindings(const AppConfig* appConfig) noexcept {
  auto getInputKey = [&](const std::string& key, Key fallback) -> Key {
    if (auto opt = appConfig->getString(key); opt.has_value()) {
      if (auto keyOpt = Input::GetKeyFromStr(opt.value()); keyOpt.has_value()) {
        return toKey(keyOpt.value());
      }
      LOG(WARNING) << absl::StrFormat("Could not find InputKey from %s.", opt.value());
    }
    return fallback;
  };

  auto getMouseButton = [&](const std::string& key, MouseBtn fallback) -> MouseBtn {
    if (auto opt = appConfig->getString(key); opt.has_value()) {
      if (auto keyOpt = Input::GetMouseButtonFromStr(opt.value()); keyOpt.has_value()) {
        return toMouseButton(keyOpt.value());
      }
      LOG(WARNING) << absl::StrFormat("Could not find MouseButton from %s.", opt.value());
    }
    return fallback;
  };

  CameraKeybindings kb;

  // Keyboard keys
  kb.anglNegK = getInputKey("camera.mappings.keyboard.angleNegative", Key::E);
  kb.anglPosK = getInputKey("camera.mappings.keyboard.anglePositive", Key::Q);
  kb.dstDecK = getInputKey("camera.mappings.keyboard.distanceNegative", Key::C);
  kb.dstIncK = getInputKey("camera.mappings.keyboard.distancePositive", Key::V);
  kb.pitchNegK = getInputKey("camera.mappings.keyboard.pitchNegative", Key::F);
  kb.pitchPosK = getInputKey("camera.mappings.keyboard.pitchPositive", Key::R);
  kb.backwardK = getInputKey("camera.mappings.keyboard.backward", Key::S);
  kb.forwardK = getInputKey("camera.mappings.keyboard.forward", Key::W);
  kb.leftK = getInputKey("camera.mappings.keyboard.left", Key::A);
  kb.rightK = getInputKey("camera.mappings.keyboard.right", Key::D);

  // Mouse buttons
  kb.angleM = getMouseButton("camera.mappings.mouse.angle", MouseBtn::Right);
  kb.pitchM = getMouseButton("camera.mappings.mouse.pitch", MouseBtn::Right);
  kb.trnslM = getMouseButton("camera.mappings.mouse.translation", MouseBtn::Middle);

  // Speed settings
  kb.anglSpdK = appConfig->getFloat("camera.angleSpeedKeyboard").value_or(90);
  kb.anglSpdM = appConfig->getFloat("camera.angleSpeedMouse").value_or(0.1);
  kb.pitchSpdK = appConfig->getFloat("camera.pitchSpeedKeyboard").value_or(90);
  kb.pitchSpdM = appConfig->getFloat("camera.pitchSpeedMouse").value_or(0.1);
  // Keys differ from the former `translationSpeed*` and `distanceSpeed*`, whose values were in other units.
  kb.trnslSpdK = appConfig->getFloat("camera.panSpeedKeyboard").value_or(1.5);
  kb.trnslSpdM = appConfig->getFloat("camera.panSpeedMouse").value_or(1);
  kb.zoomSpdK = appConfig->getFloat("camera.zoomSpeedKeyboard").value_or(1.85);
  kb.zoomSpdM = appConfig->getFloat("camera.zoomSpeedMouse").value_or(0.025);

  return kb;
}

inline void serialize(AppConfig* appConfig, CameraConfig config) noexcept {
  auto setFloat = [&](float value, const std::string& appConfigKey) -> void {
    if (auto status = appConfig->setFloat(appConfigKey, value); !status.ok()) {
      LOG(WARNING) << status.message();
    }
  };

  auto setInt = [&](i32 value, const std::string& appConfigKey) -> void {
    if (auto status = appConfig->setInt(appConfigKey, value); !status.ok()) {
      LOG(WARNING) << status.message();
    }
  };

  auto setSmoothFloat = [&](SmoothFloat* value, const std::string& appConfigKey) -> void {
    setFloat(value->target(), appConfigKey + ".value");
    setFloat(value->agility(), appConfigKey + ".agility");
  };

  auto setSmoothVec3 = [&](SmoothVec3* value, const std::string& appConfigKey) -> void {
    setFloat(value->x().target(), appConfigKey + ".x");
    setFloat(value->y().target(), appConfigKey + ".y");
    setFloat(value->z().target(), appConfigKey + ".z");
    setFloat(value->x().agility(), appConfigKey + ".agility");
  };

  setFloat(config.dstMax, "camera.distanceMax");
  setFloat(config.dstMin, "camera.distanceMin");
  setSmoothFloat(&config.angle, "camera.angle");
  setSmoothFloat(&config.dist, "camera.distance");
  setInt(config.flags, "camera.flags");
  setSmoothFloat(&config.pitch, "camera.pitch");
  setSmoothVec3(&config.target, "camera.target");
  setFloat(config.pitchMax, "camera.pitchMax");
  setFloat(config.pitchMin, "camera.pitchMin");
  setFloat(config.vertOff, "camera.verticalOffset");

  if (auto status = appConfig->setString("viewport.projection", toString(config.projection.type)); !status.ok()) {
    LOG(WARNING) << status.message();
  }
  setFloat(config.projection.fov, "viewport.fov");
  setFloat(config.projection.near, "viewport.near");
  setFloat(config.projection.far, "viewport.far");
  setFloat(config.projection.orthoSize, "viewport.orthoSize");

  LOG(INFO) << absl::StrFormat(
      "Camera properties serialized: target=(%.2f,%.2f,%.2f), distance=%.2f, pitch=%.2f, angle=%.2f",
      config.target.x().target(), config.target.y().target(), config.target.z().target(), config.dist.target(),
      config.pitch.target(), config.angle.target());
}

inline void serializeKeybindings(AppConfig* appConfig, const CameraKeybindings& kb) noexcept {
  auto setInputKey = [&](Key key, const std::string& appConfigKey) -> void {
    if (auto opt = Input::GetKeyStr(fromKey(key)); opt.has_value()) {
      if (auto status = appConfig->setString(appConfigKey, opt.value()); !status.ok()) {
        LOG(WARNING) << status.message();
      }
    }
  };

  auto setMouseButton = [&](MouseBtn button, const std::string& appConfigKey) -> void {
    if (auto opt = Input::GetMouseButtonStr(fromMouseButton(button)); opt.has_value()) {
      if (auto status = appConfig->setString(appConfigKey, opt.value()); !status.ok()) {
        LOG(WARNING) << status.message();
      }
    }
  };

  auto setFloat = [&](float value, const std::string& appConfigKey) -> void {
    if (auto status = appConfig->setFloat(appConfigKey, value); !status.ok()) {
      LOG(WARNING) << status.message();
    }
  };

  // Keyboard keys
  setInputKey(kb.anglNegK, "camera.mappings.keyboard.angleNegative");
  setInputKey(kb.anglPosK, "camera.mappings.keyboard.anglePositive");
  setInputKey(kb.dstDecK, "camera.mappings.keyboard.distanceNegative");
  setInputKey(kb.dstIncK, "camera.mappings.keyboard.distancePositive");
  setInputKey(kb.pitchNegK, "camera.mappings.keyboard.pitchNegative");
  setInputKey(kb.pitchPosK, "camera.mappings.keyboard.pitchPositive");
  setInputKey(kb.backwardK, "camera.mappings.keyboard.backward");
  setInputKey(kb.forwardK, "camera.mappings.keyboard.forward");
  setInputKey(kb.leftK, "camera.mappings.keyboard.left");
  setInputKey(kb.rightK, "camera.mappings.keyboard.right");

  // Mouse buttons
  setMouseButton(kb.angleM, "camera.mappings.mouse.angle");
  setMouseButton(kb.pitchM, "camera.mappings.mouse.pitch");
  setMouseButton(kb.trnslM, "camera.mappings.mouse.translation");

  // Speed settings
  setFloat(kb.anglSpdK, "camera.angleSpeedKeyboard");
  setFloat(kb.anglSpdM, "camera.angleSpeedMouse");
  setFloat(kb.pitchSpdK, "camera.pitchSpeedKeyboard");
  setFloat(kb.pitchSpdM, "camera.pitchSpeedMouse");
  setFloat(kb.trnslSpdK, "camera.panSpeedKeyboard");
  setFloat(kb.trnslSpdM, "camera.panSpeedMouse");
  setFloat(kb.zoomSpdK, "camera.zoomSpeedKeyboard");
  setFloat(kb.zoomSpdM, "camera.zoomSpeedMouse");
}

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_SERIALIZER_H_
