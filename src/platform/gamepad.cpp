#include "gamepad.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace tfx::platform {
namespace {
// Thumb sticks rarely settle at exactly zero. Rescale the remainder so that
// movement starts gently and still reaches full deflection.
vec2f thumb_stick(float const x, float const y) {
  float constexpr dead_zone{0.12f};
  float const length{std::hypot(x, y)};
  if(!(length > dead_zone)) return {0.0f, 0.0f};
  float const scale{std::min((length - dead_zone) / (1.0f - dead_zone), 1.0f) / length};
  return {x * scale, y * scale};
}
} // anonymous namespace

gamepad_input translate_gamepad(GLFWgamepadstate const &state) {
  std::array<std::pair<int, int>, 14> constexpr bindings{{
    {GLFW_GAMEPAD_BUTTON_A, GLFW_KEY_SPACE},
    {GLFW_GAMEPAD_BUTTON_B, GLFW_KEY_BACKSPACE},
    {GLFW_GAMEPAD_BUTTON_X, GLFW_KEY_ENTER},
    {GLFW_GAMEPAD_BUTTON_Y, GLFW_KEY_C},
    {GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, GLFW_KEY_LEFT},                          // Rudder, as joystick steering frees the arrows.
    {GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, GLFW_KEY_RIGHT},
    {GLFW_GAMEPAD_BUTTON_BACK, GLFW_KEY_GRAVE_ACCENT},
    {GLFW_GAMEPAD_BUTTON_START, GLFW_KEY_P},
    {GLFW_GAMEPAD_BUTTON_LEFT_THUMB, GLFW_KEY_KP_MULTIPLY},
    {GLFW_GAMEPAD_BUTTON_DPAD_UP, GLFW_KEY_F10},
    {GLFW_GAMEPAD_BUTTON_DPAD_DOWN, GLFW_KEY_F5},
    {GLFW_GAMEPAD_BUTTON_DPAD_LEFT, GLFW_KEY_B},
    {GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, GLFW_KEY_INSERT},
    {GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, GLFW_KEY_DELETE},
  }};
  gamepad_input result{
    .stick{thumb_stick(state.axes[GLFW_GAMEPAD_AXIS_LEFT_X], state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y])},
    .look{thumb_stick(state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X], state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y])},
    .centre_view{state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_THUMB] == GLFW_PRESS},
  };
  for(auto const &[button, key] : bindings) {
    if(state.buttons[button] == GLFW_PRESS) result.keys[static_cast<size_t>(key)] = true;
  }
  float constexpr trigger_threshold{-0.5f};                                    // Triggers rest at -1 and reach 1.
  result.keys[GLFW_KEY_EQUAL] = state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] > trigger_threshold;
  result.keys[GLFW_KEY_MINUS] = state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] > trigger_threshold;
  return result;
}

} // namespace tfx::platform
