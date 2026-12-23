#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include "math/native.h"
#include "simulation/timing.h"

namespace tfx::flight {

enum class joystick_role { auxiliary, generic, flight_stick };
struct joystick_device {
  int slot;
  std::string name;
  std::string id; // GLFW device GUID and occurrence among identical devices.
  int axes;
  int buttons;
  joystick_role role;
  bool gamepad{false}; // Has a standard gamepad layout.
  bool operator==(joystick_device const &) const = default;
};
joystick_role classify_joystick(std::string_view name);
joystick_device const *select_joystick(std::span<joystick_device const> devices, std::string_view saved_id, std::optional<unsigned int> slot_override);

// Normalized digital-device axes enter after the DOS resistance calibration.
// Retain its signed-square response, JOYSCALE, word conversion and +/-512 clamp.
vec2<int16_t> joystick_axes(vec2f const &normalised, float scale);

enum class joystick_action {
  none,
  fire,
  ground_weapon,
  air_weapon,
  cycle_target,
  front_view,
  left_view,
  right_view,
  rear_view
};
struct joystick_buttons {
  // The native dispatcher decrements both profile tables, even when one is idle.
  std::array<std::array<int16_t, 16>, 2> remaining{};
  bool wait_for_trigger_release{false};
  joystick_action advance(uint8_t pressed, uint8_t stick_type, simulation::timer_ticks elapsed, bool repeat_fire = true);
};

} // namespace tfx::flight
