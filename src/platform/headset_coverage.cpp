#include "headset.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace tfx::platform {

headset_coverage cover_eyes(headset_pose const &head, std::array<headset_eye, 2> const &eyes, int const eye_width) {
  double constexpr margin{8 * std::numbers::pi / 180};
  double constexpr widest{75 * std::numbers::pi / 180};
  vec2d angle{0, 0};
  mat3d const to_head{head.rotation.transpose()};
  for(auto const &eye : eyes) {
    for(auto const &[x, y] : {std::pair{eye.low.x, eye.low.y}, std::pair{eye.low.x, eye.high.y}, std::pair{eye.high.x, eye.low.y}, std::pair{eye.high.x, eye.high.y}}) {
      auto const ray{to_head * (eye.pose.rotation * vec3d{x, y, 1})};
      angle.x = std::max(angle.x, std::atan2(std::abs(ray.x), ray.z));
      angle.y = std::max(angle.y, std::atan2(std::abs(ray.y), ray.z));
    }
  }
  return {
    .reach{std::tan(std::min(angle.x + margin, widest)), std::tan(std::min(angle.y + margin, widest))},
    .focal_distance{eye_width / (eyes[0].high.x - eyes[0].low.x)},
  };
}

} // namespace tfx::platform
