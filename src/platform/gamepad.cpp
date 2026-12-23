#include "gamepad.h"
#include <algorithm>
#include <array>
#include <cmath>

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

gamepad_input gamepad_controls::translate(GLFWgamepadstate const &state) {
  struct binding {
    int button;
    bank shift;
    int key;
  };
  std::array constexpr bindings{
    binding{GLFW_GAMEPAD_BUTTON_A, bank::plain, GLFW_KEY_SPACE},
    binding{GLFW_GAMEPAD_BUTTON_B, bank::plain, GLFW_KEY_BACKSPACE},
    binding{GLFW_GAMEPAD_BUTTON_X, bank::plain, GLFW_KEY_ENTER},
    binding{GLFW_GAMEPAD_BUTTON_Y, bank::plain, GLFW_KEY_C},
    binding{GLFW_GAMEPAD_BUTTON_LEFT_THUMB, bank::plain, GLFW_KEY_F},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_UP, bank::plain, GLFW_KEY_B},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_DOWN, bank::plain, GLFW_KEY_G},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_LEFT, bank::plain, GLFW_KEY_E},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, bank::plain, GLFW_KEY_INSERT},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, bank::plain, GLFW_KEY_DELETE},
    binding{GLFW_GAMEPAD_BUTTON_START, bank::plain, GLFW_KEY_P},
    binding{GLFW_GAMEPAD_BUTTON_BACK, bank::plain, GLFW_KEY_GRAVE_ACCENT},

    binding{GLFW_GAMEPAD_BUTTON_A, bank::systems, GLFW_KEY_Z},
    binding{GLFW_GAMEPAD_BUTTON_B, bank::systems, GLFW_KEY_X},
    binding{GLFW_GAMEPAD_BUTTON_X, bank::systems, GLFW_KEY_1},
    binding{GLFW_GAMEPAD_BUTTON_Y, bank::systems, GLFW_KEY_R},
    binding{GLFW_GAMEPAD_BUTTON_LEFT_THUMB, bank::systems, GLFW_KEY_T},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_UP, bank::systems, GLFW_KEY_W},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_DOWN, bank::systems, GLFW_KEY_H},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_LEFT, bank::systems, GLFW_KEY_A},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, bank::systems, GLFW_KEY_I},
    binding{GLFW_GAMEPAD_BUTTON_START, bank::systems, GLFW_KEY_P},
    binding{GLFW_GAMEPAD_BUTTON_BACK, bank::systems, GLFW_KEY_GRAVE_ACCENT},

    binding{GLFW_GAMEPAD_BUTTON_A, bank::views, GLFW_KEY_F7},
    binding{GLFW_GAMEPAD_BUTTON_B, bank::views, GLFW_KEY_F4},
    binding{GLFW_GAMEPAD_BUTTON_X, bank::views, GLFW_KEY_F8},
    binding{GLFW_GAMEPAD_BUTTON_Y, bank::views, GLFW_KEY_F9},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_UP, bank::views, GLFW_KEY_F10},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_DOWN, bank::views, GLFW_KEY_F5},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_LEFT, bank::views, GLFW_KEY_F2},
    binding{GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, bank::views, GLFW_KEY_F3},
    binding{GLFW_GAMEPAD_BUTTON_START, bank::views, GLFW_KEY_P},
    binding{GLFW_GAMEPAD_BUTTON_BACK, bank::views, GLFW_KEY_GRAVE_ACCENT},
  };
  bool const view_shift{state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] == GLFW_PRESS};
  auto const shift{view_shift ? bank::views : state.buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] == GLFW_PRESS ? bank::systems : bank::plain};
  for(size_t button{0}; button != held.size(); ++button) {
    bool const down{state.buttons[button] == GLFW_PRESS};
    if(down && !held[button]) banks[button] = shift;
    held[button] = down;
  }
  auto const right{thumb_stick(state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X], state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y])};
  // After looking around, the stick must return before it moves the thrust.
  if(view_shift) looking = true;
  else if(right.x == 0 && right.y == 0) looking = false;
  gamepad_input result{
    .stick{thumb_stick(state.axes[GLFW_GAMEPAD_AXIS_LEFT_X], state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y])},
    .look{view_shift ? right : vec2f{0.0f, 0.0f}},
    .centre_view{held[GLFW_GAMEPAD_BUTTON_RIGHT_THUMB]},
  };
  for(auto const &[button, required, key] : bindings) {
    auto const index{static_cast<size_t>(button)};
    if(held[index] && banks[index] == required) result.keys[static_cast<size_t>(key)] = true;
  }
  // These commands are on or off. The gap between pressing and releasing stops
  // a trembling thumb from stepping through the afterburner stages.
  auto const engage{[](bool &active, float const deflection){
    float constexpr press{0.5f};
    float constexpr release{0.35f};
    active = deflection > (active ? release : press);
    return active;
  }};
  // Ignore the slight sideways lean of a thumb that pushes the thrust.
  float constexpr diagonal{0.6f};
  auto const along{[&](float const value, float const other){return looking || std::abs(value) < diagonal * std::abs(other) ? 0.0f : value;}};
  float const sideways{along(right.x, right.y)};
  float const upwards{-along(right.y, right.x)};
  auto const trigger{[&](int const axis){return (state.axes[axis] + 1) / 2;}}; // Triggers rest at -1 and reach 1.
  result.keys[GLFW_KEY_EQUAL] = engage(directions[0], upwards);
  result.keys[GLFW_KEY_MINUS] = engage(directions[1], -upwards);
  // Joystick steering frees the arrows for the rudder.
  bool const stick_left{engage(directions[2], -sideways)};
  bool const stick_right{engage(directions[3], sideways)};
  bool const trigger_left{engage(directions[4], trigger(GLFW_GAMEPAD_AXIS_LEFT_TRIGGER))};
  bool const trigger_right{engage(directions[5], trigger(GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER))};
  result.keys[GLFW_KEY_LEFT] = stick_left || trigger_left;
  result.keys[GLFW_KEY_RIGHT] = stick_right || trigger_right;
  return result;
}

} // namespace tfx::platform
