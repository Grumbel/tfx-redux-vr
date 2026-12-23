#pragma once

#include <array>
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

// The bumpers shift the other buttons and the right stick. Whatever is held
// keeps the function it started with, so letting go of a bumper first does not
// turn an arrestor hook into a landing gear command.
class gamepad_controls {
private:
  enum class bank : uint8_t {
    plain,
    systems,                                                                   // Left bumper.
    views                                                                      // Right bumper; wins when both are held.
  };
  std::array<bank, GLFW_GAMEPAD_BUTTON_LAST + 1> banks{};
  std::array<bool, GLFW_GAMEPAD_BUTTON_LAST + 1> held{};
  bool looking{false};
  std::array<bool, 6> directions{};                                            // Thrust up and down, right stick and trigger rudder.

public:
  gamepad_input translate(GLFWgamepadstate const &state);
};

} // namespace tfx::platform
