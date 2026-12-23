#include "joysticks.h"
#include <algorithm>
#include <map>
#include <vector>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

namespace tfx::platform {
namespace {
bool devices_changed{true};
} // anonymous namespace

void watch_joysticks() {
  devices_changed = true;
  glfwSetJoystickCallback([](int, int){ devices_changed = true; });
}

std::span<flight::joystick_device const> connected_joysticks() {
  static std::vector<flight::joystick_device> devices;
  if(!devices_changed) return devices;
  devices_changed = false;
  devices.clear();
  std::map<std::string, unsigned int> occurrences;
  for(int slot{GLFW_JOYSTICK_1}; slot <= GLFW_JOYSTICK_LAST; ++slot) {
    if(!glfwJoystickPresent(slot)) continue;
    int axes{0}, buttons{0};
    glfwGetJoystickAxes(slot, &axes);
    glfwGetJoystickButtons(slot, &buttons);
    auto const *label{glfwGetJoystickName(slot)};
    if(!label) continue; // Disconnected during enumeration.
    std::string name{label};
    std::ranges::replace_if(name, [](char c){return static_cast<unsigned char>(c) < ' ';}, ' ');
    auto const *guid{glfwGetJoystickGUID(slot)};
    std::string const key{guid && *guid ? guid : name};
    auto const id{key + "/" + std::to_string(occurrences[key]++)};
    auto const role{flight::classify_joystick(name)};
    // Mapping databases also describe flight sticks; keep their raw axes and buttons.
    bool const gamepad{role == flight::joystick_role::generic && glfwJoystickIsGamepad(slot) == GLFW_TRUE};
    devices.push_back({slot, name, id, axes, buttons, role, gamepad});
  }
  return devices;
}

} // namespace tfx::platform
