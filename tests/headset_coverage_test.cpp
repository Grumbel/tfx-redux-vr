#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include "platform/headset.h"

namespace {
void require(bool const ok, char const *const message) {
  if(!ok) throw std::runtime_error{message};
}
mat3d turned(double const heading) {
  return mat3d{std::cos(heading), 0.0, -std::sin(heading), 0.0, 1.0, 0.0, std::sin(heading), 0.0, std::cos(heading)};
}
} // anonymous namespace

int main() try {
  using namespace tfx::platform;
  double constexpr degree{std::numbers::pi / 180};
  auto const eyes{[&](double const cant, double const heading){
    return std::array<headset_eye, 2>{{
      {.pose{.rotation{turned(heading - cant)}}, .low{-std::tan(50 * degree), -std::tan(45 * degree)}, .high{std::tan(40 * degree), std::tan(48 * degree)}},
      {.pose{.rotation{turned(heading + cant)}}, .low{-std::tan(40 * degree), -std::tan(45 * degree)}, .high{std::tan(50 * degree), std::tan(48 * degree)}},
    }};
  }};
  auto const angle{[&](double const tangent){return std::atan(tangent) / degree;}};
  auto const flat{cover_eyes({}, eyes(0, 0), 2000)};
  require(angle(flat.reach.x) > 57 && angle(flat.reach.x) < 60, "parallel displays are not covered sideways with a margin");
  require(angle(flat.reach.y) > 55 && angle(flat.reach.y) < 58, "parallel displays are not covered vertically with a margin");
  require(std::abs(flat.focal_distance * (std::tan(50 * degree) + std::tan(40 * degree)) - 2000) < 1e-6, "the recording has another resolution than an eye");
  auto const canted{cover_eyes({}, eyes(5 * degree, 0), 2000)};
  require(angle(canted.reach.x) > angle(flat.reach.x) + 4, "canted displays were cut off");
  // Only the eyes' pose within the head matters.
  auto const turned_head{cover_eyes({.rotation{turned(1.2)}}, eyes(5 * degree, 1.2), 2000)};
  require(std::abs(turned_head.reach.x - canted.reach.x) < 1e-9, "turning the head changed the field of view");
  auto const wide{cover_eyes({}, eyes(40 * degree, 0), 2000)};
  require(std::isfinite(wide.reach.x) && angle(wide.reach.x) < 76, "a very wide display has no usable limit");
  return EXIT_SUCCESS;
} catch(std::exception const &error) {
  std::cerr << error.what() << '\n';
  return EXIT_FAILURE;
}
