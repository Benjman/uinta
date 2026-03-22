#ifndef SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_KEYBINDINGS_H_
#define SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_KEYBINDINGS_H_

#include "uinta/input/input_token.h"
#include "uinta/types.h"

namespace uinta {

struct CameraKeybindings {
  // Keyboard keys
  Key anglNegK = Key::Unspecified;   // Negative angle
  Key anglPosK = Key::Unspecified;   // Positive angle
  Key dstDecK = Key::Unspecified;    // Decreasing distance
  Key dstIncK = Key::Unspecified;    // Increasing distance
  Key pitchNegK = Key::Unspecified;  // Negative pitch
  Key pitchPosK = Key::Unspecified;  // Positive pitch
  Key backwardK = Key::Unspecified;  // Translation backward
  Key forwardK = Key::Unspecified;   // Translation forward
  Key leftK = Key::Unspecified;      // Translation left
  Key rightK = Key::Unspecified;     // Translation right

  // Mouse buttons
  MouseBtn angleM = MouseBtn::Unspecified;  // Mouse input for angle
  MouseBtn pitchM = MouseBtn::Unspecified;  // Mouse input for pitch
  MouseBtn trnslM = MouseBtn::Unspecified;  // Mouse button for translate

  // Keyboard speed settings, per second
  f32 anglSpdK = 0;   // Angle delta from keyboard input
  f32 pitchSpdK = 0;  // Pitch delta from keyboard input
  f32 trnslSpdK = 0;  // Translation from keyboard input, in viewport heights
  f32 zoomSpdK = 0;   // Zoom from keyboard input, as the natural log of the distance factor

  // Mouse speed settings, per pixel of cursor movement or scroll step
  f32 anglSpdM = 0;   // Angle delta from mouse input
  f32 pitchSpdM = 0;  // Pitch delta from mouse input
  f32 trnslSpdM = 0;  // Translation from mouse input, where 1 tracks the cursor
  f32 zoomSpdM = 0;   // Zoom from scroll input, as the natural log of the distance factor
};

}  // namespace uinta

#endif  // SRC_ENGINE_INCLUDE_UINTA_CAMERA_CAMERA_KEYBINDINGS_H_
