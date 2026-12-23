#pragma once

#include "media.hpp"
#include <cstddef>

namespace camera {

constexpr int kMaxPathMs = 600000;
constexpr int kMaxPathFps = 240;
constexpr size_t kMaxPathEdits = 256;
constexpr size_t kMaxDollySteps = 2048;
constexpr size_t kMaxSeedBytes = 16;

json preview_camera_path(const json& body);

} // namespace camera
