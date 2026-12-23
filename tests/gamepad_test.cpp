#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include "platform/gamepad.h"

namespace {
void require(bool const ok, char const *const message) {
  if(!ok) throw std::runtime_error{message};
}
GLFWgamepadstate resting() {
  GLFWgamepadstate state{};
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = -1.0f;
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = -1.0f;
  return state;
}
bool holds_only(tfx::platform::gamepad_input const &input, std::initializer_list<int> const keys) {
  return std::ranges::count(input.keys, true) == static_cast<std::ptrdiff_t>(keys.size())
    && std::ranges::all_of(keys, [&](int const key){return input.keys[static_cast<size_t>(key)];});
}
} // anonymous namespace

int main() try {
  using tfx::platform::translate_gamepad;
  auto state{resting()};
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_X] = 0.08f;
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -0.08f;
  auto const idle{translate_gamepad(state)};
  require(holds_only(idle, {}) && !idle.centre_view, "an idle pad pressed something");
  require(idle.stick.x == 0 && idle.stick.y == 0 && idle.look.x == 0 && idle.look.y == 0, "stick drift reached the aircraft or view");

  state = resting();
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_X] = 1.0f;
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -1.0f;
  auto const full{translate_gamepad(state)};
  require(std::abs(full.stick.x - 1) < 1e-5f && full.stick.y == 0, "full roll was not reached");
  require(std::abs(full.look.y + 1) < 1e-5f && full.look.x == 0, "full look was not reached");
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = 1.0f;
  auto const corner{translate_gamepad(state)};
  require(std::hypot(corner.stick.x, corner.stick.y) < 1.0001f, "a square gate exceeded full deflection");

  state = resting();
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = 0.0f;
  require(holds_only(translate_gamepad(state), {GLFW_KEY_EQUAL}), "right trigger did not increase thrust");
  state = resting();
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = 0.0f;
  require(holds_only(translate_gamepad(state), {GLFW_KEY_MINUS}), "left trigger did not reduce thrust");
  state = resting();
  state.buttons[GLFW_GAMEPAD_BUTTON_A] = GLFW_PRESS;
  require(holds_only(translate_gamepad(state), {GLFW_KEY_SPACE}), "A did not fire");
  state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = GLFW_PRESS;
  require(holds_only(translate_gamepad(state), {GLFW_KEY_SPACE, GLFW_KEY_RIGHT}), "rudder and fire did not combine");
  state = resting();
  state.buttons[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] = GLFW_PRESS;
  require(holds_only(translate_gamepad(state), {GLFW_KEY_INSERT, GLFW_KEY_DELETE}), "countermeasures did not release both kinds");
  state = resting();
  state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_THUMB] = GLFW_PRESS;
  require(translate_gamepad(state).centre_view, "right stick press did not centre the view");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
