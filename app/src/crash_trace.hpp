#pragma once

#include "media.hpp"
#include <cstddef>

namespace camera {

constexpr int kMaxCrumbDepth = 16;
constexpr size_t kMaxCrumbRows = 4096;
constexpr size_t kMaxScopeEvents = 256;

json build_crash_trace(const json& body);

} // namespace camera
