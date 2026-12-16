#pragma once
#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include "render/continuous_pose.h"

namespace tfx::cockpit {

// The authored heading tape has one column per two degrees. Its right clip is exclusive.
inline constexpr int heading_tape_left{128}, heading_tape_centre{160}, heading_tape_right{200};
inline constexpr double heading_pixels_per_radian{90 / std::numbers::pi};

inline std::optional<double> waypoint_bearing(std::span<vec3<int32_t> const> route, int const route_index, vec3<int32_t> const &player) {
  if(route_index < 1 || static_cast<size_t>(route_index) > route.size()) return {};
  auto const &waypoint{route[static_cast<size_t>(route_index - 1)]};
  double const east{static_cast<double>(waypoint.x) - player.x};
  double const north{static_cast<double>(waypoint.z) - player.z};
  if(east == 0 && north == 0) return {};
  return std::atan2(east, north);
}

inline std::array<vec2d, 3> waypoint_chevron(double const bearing, double const tape_heading) {
  double const x{heading_tape_centre + render::wrapped_radians(bearing - tape_heading) * heading_pixels_per_radian};
  double constexpr left{heading_tape_left}, right{heading_tape_right - 1};
  if(x < left) return {vec2d{left + 3, 12}, {left, 14}, {left + 3, 16}};
  if(x > right) return {vec2d{right - 3, 12}, {right, 14}, {right - 3, 16}};
  return {vec2d{x - 3, 15}, {x, 12}, {x + 3, 15}};
}

// Pitch ladder geometry before rasterisation. Keep the authored 1820-unit
// ten-degree spacing, while removing Q15 sine, depth and screen rounding.
inline vec2d pitch_mark_position(unsigned const index, vec2d const &projection_angles, vec2d const &origin, double const focal_distance) {
  unsigned const ordinal{(index + 33) % 36};                                   // Three wraparound marks on each side.
  double const mark{ordinal * 1820.0 * (2 * std::numbers::pi / 65536)};
  auto const [sm, cm] = render::sin_cos(mark);
  auto const [sp, cp] = render::sin_cos(projection_angles.x);
  auto const [sr, cr] = render::sin_cos(projection_angles.y);
  double const depth{std::max(1.0 / 128, cm * cp - sm * sp)};
  double const height{(sm * cp + cm * sp) * focal_distance / depth};
  return origin + vec2d{std::clamp(height * sr, -32000.0, 32000.0), std::clamp(height * cr, -32000.0, 32000.0)};
}
inline unsigned pitch_mark_first(double pitch) {
  pitch = std::fmod(pitch, 2 * std::numbers::pi);
  if(pitch < 0) pitch += 2 * std::numbers::pi;
  return std::min(37u, static_cast<unsigned>(pitch * (65536 / (2 * std::numbers::pi)) / 1820) + 1);
}

} // namespace tfx::cockpit
