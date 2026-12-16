#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include "configuration/audio.h"
#include "flight/control_input.h"
#include "render/view_settings.h"

namespace tfx::configuration {

// Redux-only preferences: the original TFX.CFG remains interoperable with DOS/TFX C++.
inline char constexpr graphics_filename[]{"REDUX.CFG"};
enum class graphics_field {
  resolution,
  window_scale,
  field_of_view,
  draw_distance,
  lod_scale,
  max_aircraft_dot_size,
  waypoint_chevron
};
struct graphics_settings {
  render::view_settings video{};
  unsigned int window_scale{0};
  audio_preferences audio{};                                                // Shared REDUX.CFG; graphics edits preserve these choices.
  std::optional<flight::control_source> flight_control{};                    // Unset until the player chooses a device in the flight menu.
  std::string joystick_device{};                                             // Empty selects a steering device automatically.
  std::optional<unsigned int> joystick_slot_override{};                       // --joystick applies only to this launch.
  bool escape_ejects{false};
  bool airspeed_thrust{true};
  std::optional<bool> airspeed_thrust_override{};                            // This launch only. Only the saved choice is written to disk.
  bool airspeed_thrust_enabled() const { return airspeed_thrust_override.value_or(airspeed_thrust); }
};
// Shared by the command line, saved preferences and the runtime editor.
flight::control_source parse_flight_control(std::string_view name);
void set_graphics_value(graphics_settings &settings, graphics_field field, std::string_view value);
std::string graphics_value(graphics_settings const &settings, graphics_field field);
graphics_settings parse_graphics(std::string_view text);
graphics_settings load_graphics(std::filesystem::path const &directory);
void save_graphics(std::filesystem::path const &directory, graphics_settings const &settings);

} // namespace tfx::configuration
