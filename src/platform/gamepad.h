#pragma once

#include <GLFW/glfw3.h>
#include "platform/pause_input.h"
#include "math/native.h"

namespace tfx::platform {

// Buttons stand in for the keys of the same commands, so pausing, key
// repeats and flight restrictions treat both devices alike.
struct gamepad_input {
  vec2f stick;                                                                 // Roll and pitch, -1..1.
  vec2f look;                                                                  // View movement, -1..1.
  bool centre_view{false};
  pause_input::snapshot keys{};
};
gamepad_input translate_gamepad(GLFWgamepadstate const &state);

} // namespace tfx::platform
