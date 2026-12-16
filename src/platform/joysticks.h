#pragma once

#include "flight/joystick.h"

namespace tfx::platform {

void watch_joysticks();
std::span<flight::joystick_device const> connected_joysticks();

} // namespace tfx::platform
