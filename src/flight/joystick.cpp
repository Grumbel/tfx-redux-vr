#include "joystick.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace tfx::flight {
namespace {
unsigned int constexpr combination_count{16};
int16_t constexpr native_axis_limit{512}, firing_repeat_ticks{10}, command_repeat_ticks{25};
struct binding {
  joystick_action action{joystick_action::none};
  int16_t repeat{0};
};
constexpr auto bindings(bool const flightstick) {
  std::array<binding, combination_count> result{};
  result[7] = {
    .action{joystick_action::fire},
    .repeat{firing_repeat_ticks},
  };
  result[11] = {
    .action{joystick_action::ground_weapon},
    .repeat{command_repeat_ticks},
  };
  result[13] = {
    .action{joystick_action::air_weapon},
    .repeat{command_repeat_ticks},
  };
  result[14] = {
    .action{joystick_action::cycle_target},
    .repeat{command_repeat_ticks},
  };
  if(flightstick) {
    std::array constexpr views{joystick_action::front_view, joystick_action::rear_view, joystick_action::right_view, joystick_action::left_view};
    for(unsigned int index{0}; index != views.size(); ++index) {
      result[index] = {
        .action{views[index]},
        .repeat{command_repeat_ticks},
      };
    }
  }
  return result;
}
std::array constexpr profiles{bindings(false), bindings(true)};
} // anonymous namespace

joystick_role classify_joystick(std::string_view const name) {
  std::string lower{name};
  for(char &c : lower) {
    if(c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  }
  // A driver can call both halves a joystick; look for the auxiliary device first.
  if(lower.contains("throttle") || lower.contains("pedal") || lower.contains("rudder")) return joystick_role::auxiliary;
  // This flight stick has a gamepad mapping but does not call itself a stick.
  if(lower.contains("extreme 3d")) return joystick_role::flight_stick;
  if(lower.contains("stick") || lower.contains("yoke") || lower.contains("hotas")) return joystick_role::flight_stick;
  return joystick_role::generic;
}

joystick_device const *select_joystick(std::span<joystick_device const> const devices, std::string_view const saved_id, std::optional<unsigned int> const slot_override) {
  joystick_device const *best{nullptr};
  for(auto const &device : devices) {
    if(device.axes < 2) continue;
    if(slot_override) {
      if(device.slot == static_cast<int>(*slot_override)) return &device;
    } else if(!saved_id.empty()) {
      if(device.id == saved_id) return &device;
    } else if(device.role != joystick_role::auxiliary && (!best || device.role > best->role)) {
      best = &device;
    }
  }
  return best;
}

vec2<int16_t> joystick_axes(vec2f const &normalised, float const scale) {
  vec2<int16_t> result;
  for(unsigned int axis{0}; axis != 2; ++axis) {
    float const ratio{std::clamp(normalised[axis], -1.0f, 1.0f)};
    double const scaled{std::abs(static_cast<double>(ratio)) * ratio * scale};
    int32_t const integer{std::isfinite(scaled) && scaled >= std::numeric_limits<int32_t>::min() && scaled < 2147483648.0 ? static_cast<int32_t>(scaled) : std::numeric_limits<int32_t>::min()};
    result[axis] = std::clamp(math::signed_word(static_cast<uint16_t>(integer)), static_cast<int16_t>(-native_axis_limit), native_axis_limit);
  }
  return result;
}

joystick_action joystick_buttons::advance(uint8_t const pressed, uint8_t const stick_type, simulation::timer_ticks const elapsed, bool const repeat_fire) {
  // Native 0x86530: timers are signed words; subtraction can wrap.
  for(auto &profile : remaining) {
    for(auto &timer : profile) timer = timer > 0 ? math::signed_word(static_cast<uint16_t>(timer - elapsed)) : 0;
  }
  unsigned int index{combination_count - 1};
  for(unsigned int button{0}; button != 4; ++button) {
    if(pressed & (1u << button)) index ^= 8u >> button;
  }
  unsigned int const profile{stick_type == 1 ? 1u : 0u};
  auto &timer{remaining[profile][index]};
  auto const &command{profiles[profile][index]};
  if(!(pressed & 1u)) wait_for_trigger_release = false;
  if(command.action == joystick_action::fire) {
    if(wait_for_trigger_release) return joystick_action::none;
    if(!repeat_fire) {
      wait_for_trigger_release = true;
      timer = 0;                                                               // A fresh press can confirm a mark immediately.
    }
  }
  if(timer > 0) return joystick_action::none;
  timer = command.repeat;
  return command.action;
}

} // namespace tfx::flight
