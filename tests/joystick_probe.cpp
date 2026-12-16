#include <bit>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>
#include "flight/joystick.h"

int main(int const argc, char const *const argv[]) try {
  using tfx::flight::classify_joystick;
  using tfx::flight::joystick_device;
  using tfx::flight::select_joystick;
  std::vector<joystick_device> devices{
    {0, "X56 Throttle Joystick", "throttle", 8, 32, classify_joystick("X56 Throttle Joystick")},
    {1, "Gamepad", "pad", 4, 8, classify_joystick("Gamepad")},
    {2, "X56 Stick", "stick", 5, 16, classify_joystick("X56 Stick")},
    {3, "Trim stick", "trim", 1, 4, classify_joystick("Trim stick")}
  };
  if(select_joystick(devices, {}, {}) != &devices[2]
      || select_joystick(devices, "throttle", {}) != &devices[0]
      || select_joystick(devices, "stick", 0) != &devices[0]
      || select_joystick(devices, "stick", 3)
      || select_joystick(devices, "disconnected", {})
      || select_joystick(devices, {}, 15)) throw std::runtime_error{"split HOTAS selection or explicit overrides failed"};
  devices.erase(devices.begin()); // The same stick returns in a different USB slot.
  devices[1].slot = 0;
  if(select_joystick(devices, "stick", {}) != &devices[1]) throw std::runtime_error{"the saved stick was tied to its previous slot"};
  devices.resize(1);
  if(select_joystick(devices, {}, {}) != &devices.front()) throw std::runtime_error{"ordinary controllers must still steer"};
  devices.front().role = classify_joystick("Rudder Pedals");
  if(select_joystick(devices, {}, {})) throw std::runtime_error{"automatic steering selected pedals"};

  for(uint8_t profile{0}; profile != 2; ++profile) {
    tfx::flight::joystick_buttons stick;
    using tfx::flight::joystick_action;
    if(stick.advance(1, profile, 1, false) != joystick_action::fire
        || stick.advance(1, profile, 25, false) != joystick_action::none
        || stick.advance(3, profile, 1, false) == joystick_action::fire
        || stick.advance(1, profile, 25, true) != joystick_action::none
        || stick.advance(0, profile, 1, false) != joystick_action::none
        || stick.advance(1, profile, 1, false) != joystick_action::fire
        || stick.advance(0, profile, 1, false) != joystick_action::none
        || stick.advance(1, profile, 1, false) != joystick_action::fire) throw std::runtime_error{"Maverick designation needs a separate trigger press for release"};
  }
  std::ifstream fixture;
  if(argc == 2) fixture.open(argv[1]);
  if(argc > 2 || (argc == 2 && !fixture)) throw std::runtime_error{"expected [FILE]"};
  auto &input{argc == 2 ? fixture : std::cin};
  tfx::flight::joystick_buttons buttons;
  int x;
  int y;
  unsigned int scale;
  unsigned int mask;
  unsigned int type;
  unsigned int ticks;
  unsigned int reset;
  unsigned int cases{0};
  while(input >> x >> y >> scale >> mask >> type >> ticks >> reset) {
    if(reset) buttons = {};
    auto const axes{tfx::flight::joystick_axes({static_cast<float>(x) / 4096.0f, static_cast<float>(y) / 4096.0f}, std::bit_cast<float>(scale))};
    auto const action{buttons.advance(static_cast<uint8_t>(mask), static_cast<uint8_t>(type), static_cast<tfx::simulation::timer_ticks>(ticks))};
    std::vector<int> values{axes.x, axes.y, static_cast<int>(action)};
    for(auto const &profile : buttons.remaining) {
      for(auto const value : profile) values.push_back(value);
    }
    for(auto const value : values) {
      if(argc == 2) {
        int expected;
        if(!(input >> expected) || expected != value) throw std::runtime_error{"joystick mismatch in case " + std::to_string(cases)};
      } else {
        std::cout << value << ' ';
      }
    }
    if(argc != 2) std::cout << '\n';
    ++cases;
  }
  return cases ? EXIT_SUCCESS : EXIT_FAILURE;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
