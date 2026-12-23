#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include "math/native.h"

struct GLFWwindow;

namespace tfx::platform {

// Poses use the game's axes: x right, y down, z forward, in metres.
struct headset_pose {
  mat3d rotation;
  vec3d position{0, 0, 0};
};
struct headset_eye {
  headset_pose pose;
  vec2d low;                                                                   // Tangents of the left and upper edges.
  vec2d high;
};
struct headset_frame {
  bool visible{false};
  std::array<headset_eye, 2> eyes;
};
// Field of view, seen from the head, that covers both eyes and some head
// movement: a recorded scene is drawn again until the next simulation step.
struct headset_coverage {
  vec2d reach;                                                                 // Tangents to either side.
  double focal_distance;                                                       // In eye pixels.
};
headset_coverage cover_eyes(headset_pose const &head, std::array<headset_eye, 2> const &eyes, int eye_width);

// One OpenXR session. The window's context must be current for every call.
class headset {
private:
  struct implementation;
  std::unique_ptr<implementation> state;

public:
  explicit headset(GLFWwindow *host);
  ~headset();
  headset(headset const &) = delete;
  headset &operator=(headset const &) = delete;
  // Follows the runtime's session state. Call regularly, also between frames.
  void poll();
  bool running() const;
  // The session shows frames and has a head position.
  bool showing() const;
  headset_pose const &head() const;
  headset_coverage const &coverage() const;
  vec2<int> const &eye_size() const;
  // Takes the present position and heading as the pilot's.
  void recentre();
  // Waits for the next display frame; nothing when the session is not running.
  std::optional<headset_frame> begin();
  // Paint receives a GL_SRGB8_ALPHA8 texture whose first row is the bottom one.
  void eye(unsigned int index, std::function<void(unsigned int)> const &paint);
  void finish();
  // A flat screen in front of the user, for everything but the flight itself.
  void screen(double aspect, std::function<void(unsigned int, vec2<int> const &)> const &paint);
  // Shows the last screen again unless a frame was finished since the last call.
  void keep_screen();
};

} // namespace tfx::platform
