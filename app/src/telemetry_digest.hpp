#pragma once

#include "media.hpp"
#include <cstddef>

namespace camera {

constexpr int kMaxFrameMs = 1000;
constexpr size_t kMaxFrames = 1024;
constexpr size_t kMaxMarks = 128;
constexpr size_t kMaxCaptureOps = 256;

json digest_telemetry(const json& body);

} // namespace camera
