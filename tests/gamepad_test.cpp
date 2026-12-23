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
  using tfx::platform::gamepad_controls;
  auto const once{[](GLFWgamepadstate const &state){return gamepad_controls{}.translate(state);}};
  auto const pressing{[](std::initializer_list<int> const buttons){
    auto state{resting()};
    for(int const button : buttons) state.buttons[button] = GLFW_PRESS;
    return state;
  }};
  auto const axis{[](int const index, float const value){
    auto state{resting()};
    state.axes[index] = value;
    return state;
  }};
  auto state{resting()};
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_X] = 0.08f;
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = -0.08f;
  auto const idle{once(state)};
  require(holds_only(idle, {}) && !idle.centre_view, "an idle pad pressed something");
  require(idle.stick.x == 0 && idle.stick.y == 0 && idle.look.x == 0 && idle.look.y == 0, "stick drift reached the aircraft or view");

  state = axis(GLFW_GAMEPAD_AXIS_LEFT_X, 1.0f);
  auto const full{once(state)};
  require(std::abs(full.stick.x - 1) < 1e-5f && full.stick.y == 0, "full roll was not reached");
  state.axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = 1.0f;
  auto const corner{once(state)};
  require(std::hypot(corner.stick.x, corner.stick.y) < 1.0001f, "a square gate exceeded full deflection");

  // Right stick: thrust and rudder, or looking around with the right bumper.
  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, -1.0f)), {GLFW_KEY_EQUAL}), "pushing did not increase thrust");
  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, 1.0f)), {GLFW_KEY_MINUS}), "pulling did not reduce thrust");
  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_RIGHT_X, -1.0f)), {GLFW_KEY_LEFT}), "right stick did not steer left");
  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_RIGHT_X, 1.0f)), {GLFW_KEY_RIGHT}), "right stick did not steer right");
  state = axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, -0.9f);
  state.axes[GLFW_GAMEPAD_AXIS_RIGHT_X] = 0.4f;
  require(holds_only(once(state), {GLFW_KEY_EQUAL}), "a leaning thumb moved the rudder");
  gamepad_controls pad;
  state = axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, -1.0f);
  state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = GLFW_PRESS;
  auto const looking{pad.translate(state)};
  require(holds_only(looking, {}) && std::abs(looking.look.y + 1) < 1e-5f, "the right bumper did not turn thrust into looking");
  state.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] = GLFW_RELEASE;
  auto const released{pad.translate(state)};
  require(holds_only(released, {}) && released.look.y == 0, "releasing the bumper pushed the thrust");
  pad.translate(resting());
  require(holds_only(pad.translate(state), {GLFW_KEY_EQUAL}), "thrust stayed off after the stick was centred");
  require(holds_only(pad.translate(axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, -0.5f)), {GLFW_KEY_EQUAL}), "a trembling thumb released the thrust");
  require(holds_only(pad.translate(axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, -0.3f)), {}), "the thrust did not release");

  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_LEFT_TRIGGER, 0.5f)), {GLFW_KEY_LEFT}), "left trigger did not move the rudder");
  require(holds_only(once(axis(GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.5f)), {GLFW_KEY_RIGHT}), "right trigger did not move the rudder");

  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_A})), {GLFW_KEY_SPACE}), "A did not fire");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_DPAD_DOWN})), {GLFW_KEY_G}), "D-pad down did not move the gear");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_DPAD_UP})), {GLFW_KEY_B}), "D-pad up did not move the airbrake");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_DPAD_RIGHT})), {GLFW_KEY_INSERT, GLFW_KEY_DELETE}), "countermeasures did not release both kinds");
  require(once(pressing({GLFW_GAMEPAD_BUTTON_RIGHT_THUMB})).centre_view, "right stick press did not centre the view");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER})), {}), "a bumper alone did something");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, GLFW_GAMEPAD_BUTTON_DPAD_DOWN})), {GLFW_KEY_F5}), "the right bumper did not select a view");
  require(holds_only(once(pressing({GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, GLFW_GAMEPAD_BUTTON_START})), {GLFW_KEY_P}), "a bumper blocked the pause button");

  // Held buttons keep their function whichever is released first.
  gamepad_controls shifted;
  require(holds_only(shifted.translate(pressing({GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, GLFW_GAMEPAD_BUTTON_DPAD_DOWN})), {GLFW_KEY_H}), "the left bumper did not select the hook");
  require(holds_only(shifted.translate(pressing({GLFW_GAMEPAD_BUTTON_DPAD_DOWN})), {GLFW_KEY_H}), "releasing the bumper moved the gear");
  shifted.translate(resting());
  require(holds_only(shifted.translate(pressing({GLFW_GAMEPAD_BUTTON_DPAD_DOWN})), {GLFW_KEY_G}), "the bumper stayed active");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
